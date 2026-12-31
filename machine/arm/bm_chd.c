/* bm_chd.c - Pi4000 v2.05: see bm_chd.h.
 *
 * A .chd holds the disc's sectors in packed pieces ("hunks", 8 sectors as
 * chdman makes them). The last few unpacked ones are kept: a file system
 * asks for one sector after the other, and music comes in steps of 8.
 * All calls come from core 2, as those of bm_cd.c.
 *
 * SPDX-License-Identifier: MIT
 */
#include "bm_chd_port.h"
#include "ext/libchdr/include/libchdr/chd.h"
#include "bm_chd.h"

#define KEEP 8u                            /* unpacked hunks: 157 KB as chdman makes them */

struct bm_chd {
    bm_chd_read_t rd;
    void     *ctx;
    uint64_t  size, pos;
    chd_file *f;
    uint32_t  hunk, per, nhunk;            /* bytes a hunk, frames in it, how many */
    uint8_t  *mem;
    uint32_t  no[KEEP], age[KEEP], now;    /* no: hunk + 1, 0 = empty */
};

/* ---- the heap ------------------------------------------------------------ */
#if defined(BM_CHD_HOST_TEST)
#undef malloc
#undef calloc
#undef realloc
#undef free
void *bm_chd_malloc(size_t n) { return malloc(n); }
void *bm_chd_calloc(size_t n, size_t s) { return calloc(n, s); }
void *bm_chd_realloc(void *p, size_t n) { return realloc(p, n); }
void  bm_chd_free(void *p) { free(p); }
#else
#include <tlsf.h>
extern void *tlsf;
/* a full CD takes about 1 MB; more only a broken file asks for */
void *bm_chd_malloc(size_t n) { return n > 32u << 20 ? NULL : tlsf_malloc(tlsf, n ? n : 1u); }
void *bm_chd_calloc(size_t n, size_t s)
{
    if (s && n > (size_t)-1 / s) return NULL;
    void *p = bm_chd_malloc(n * s);
    if (p) memset(p, 0, n * s);
    return p;
}
void *bm_chd_realloc(void *p, size_t n) { return p ? tlsf_realloc(tlsf, p, n) : bm_chd_malloc(n); }
void  bm_chd_free(void *p) { if (p) tlsf_free(tlsf, p); }
#endif

/* ---- the file, as libchdr wants it ---------------------------------------- */
static uint64_t cb_size(void *v) { return ((struct bm_chd *)v)->size; }
static size_t cb_read(void *d, size_t s, size_t n, void *v)
{
    struct bm_chd *c = v;
    uint64_t want = (uint64_t)s * n;
    if (!s || c->pos >= c->size) return 0;
    if (want > c->size - c->pos) want = c->size - c->pos;
    if (want > 0x7fffffffu || c->rd(c->ctx, c->pos, (uint32_t)want, d)) return 0;
    c->pos += want;
    return (size_t)(want / s);
}
static int cb_close(void *v) { (void)v; return 0; }
static int cb_seek(void *v, int64_t o, int w)
{
    struct bm_chd *c = v;
    int64_t p = w == SEEK_SET ? o : w == SEEK_CUR ? (int64_t)c->pos + o : (int64_t)c->size + o;
    if (p < 0) return -1;
    c->pos = (uint64_t)p;
    return 0;
}
static const core_file_callbacks cbs = { cb_size, cb_read, cb_close, cb_seek };

/* ---- the table of contents ------------------------------------------------ */

/* "TRACK:1 TYPE:MODE1 SUBTYPE:NONE FRAMES:1234 PREGAP:0 ...": what stands behind key */
static const char *field(const char *t, const char *key)
{
    size_t k = strlen(key);
    for (const char *p = t; *p; ) {
        if (!strncmp(p, key, k) && p[k] == ':') return p + k + 1;
        while (*p && *p != ' ') p++;
        while (*p == ' ') p++;
    }
    return NULL;
}
static uint32_t num(const char *t, const char *key)
{
    const char *p = field(t, key);
    uint32_t v = 0;
    for (; p && *p >= '0' && *p <= '9' && v < 100000000u; p++) v = v * 10u + (uint32_t)(*p - '0');
    return v;
}
static int is(const char *p, const char *w)
{
    size_t n = strlen(w);
    return p && !strncmp(p, w, n) && (!p[n] || p[n] == ' ');
}
static int tracks(struct bm_chd *c, uint32_t frames, struct bm_chd_track *trk, int max, int *ntrk, uint32_t *leadout)
{
    static const struct { const char *n; uint16_t ss, doff; uint8_t ctl; } kind[] = {
        { "MODE1", 2048, 0, 4 }, { "MODE1/2048", 2048, 0, 4 }, { "MODE1_RAW", 2352, 16, 4 }, { "MODE1/2352", 2352, 16, 4 },
        { "MODE2_FORM1", 2048, 0, 4 }, { "MODE2/2048", 2048, 0, 4 }, { "MODE2", 2336, 8, 4 }, { "MODE2/2336", 2336, 8, 4 },
        { "MODE2_FORM_MIX", 2336, 8, 4 }, { "MODE2_RAW", 2352, 24, 4 }, { "MODE2/2352", 2352, 24, 4 }, { "AUDIO", 2352, 0, 0 } };
    uint32_t at = 0, lba = 0;
    int n = 0;
    for (; ; n++) {
        char t[256];
        uint32_t len = 0;
        memset(t, 0, sizeof t);
        if (chd_get_metadata(c->f, CDROM_TRACK_METADATA2_TAG, (uint32_t)n, t, sizeof t - 1u, &len, NULL, NULL) != CHDERR_NONE &&
            chd_get_metadata(c->f, CDROM_TRACK_METADATA_TAG, (uint32_t)n, t, sizeof t - 1u, &len, NULL, NULL) != CHDERR_NONE) break;
        if (n >= max || num(t, "TRACK") != (uint32_t)n + 1u) return -13;
        const char *ty = field(t, "TYPE"), *pg = field(t, "PGTYPE");
        uint32_t k = 0, nf = num(t, "FRAMES"), gap = num(t, "PREGAP"), post = num(t, "POSTGAP");
        while (k < sizeof kind / sizeof *kind && !is(ty, kind[k].n)) k++;
        if (k == sizeof kind / sizeof *kind) return -14;
        int kept = pg && *pg == 'V';                     /* the gap before the track lies in the file, and FRAMES counts it */
        if (!nf || nf > frames - at || (kept && gap >= nf) || gap > 450000u || post > 450000u) return -15;
        struct bm_chd_track *r = &trk[n];
        r->first = at;
        r->start = at + (kept ? gap : 0u);
        r->end = at + nf;
        r->lba = lba + gap;
        r->ss = kind[k].ss; r->doff = kind[k].doff; r->ctl = kind[k].ctl;
        lba += nf + (kept ? 0u : gap) + post;
        at += (nf + 3u) & ~3u;                           /* each track begins at a multiple of 4 */
        if (at > frames) at = frames;
    }
    *ntrk = n;
    *leadout = lba;
    return n ? 0 : -12;                                  /* a hard disk or a DVD */
}

/* ---- the outside --------------------------------------------------------- */

void bm_chd_close(struct bm_chd *c)
{
    if (!c) return;
    if (c->f) chd_close(c->f);
    bm_chd_free(c->mem);
    bm_chd_free(c);
}

int bm_chd_open(struct bm_chd **out, bm_chd_read_t rd, void *ctx, uint64_t size,
                struct bm_chd_track *trk, int max, int *ntrk, uint32_t *leadout)
{
    *out = NULL;
    struct bm_chd *c = bm_chd_calloc(1, sizeof *c);
    if (!c) return -1;
    c->rd = rd; c->ctx = ctx; c->size = size;
    chd_error e = chd_open_core_file_callbacks(&cbs, c, CHD_OPEN_READ, NULL, &c->f);
    if (e != CHDERR_NONE) { c->f = NULL; bm_chd_close(c); return e == CHDERR_REQUIRES_PARENT ? -10 : -100 - (int)e; }
    const chd_header *h = chd_get_header(c->f);
    int rc = -11;
    if (h->hunkbytes && h->hunkbytes <= 1u << 20 && h->hunkbytes % BM_CHD_FRAME == 0 && h->logicalbytes / BM_CHD_FRAME < 0x7fffffffu) {
        c->hunk = h->hunkbytes;
        c->per = c->hunk / BM_CHD_FRAME;
        c->nhunk = h->totalhunks;
        c->mem = bm_chd_malloc((size_t)KEEP * c->hunk);
        rc = c->mem ? tracks(c, (uint32_t)(h->logicalbytes / BM_CHD_FRAME), trk, max, ntrk, leadout) : -1;
    }
    if (rc) { bm_chd_close(c); return rc; }
    *out = c;
    return 0;
}

const uint8_t *bm_chd_frame(struct bm_chd *c, uint32_t frame)
{
    uint32_t h = frame / c->per, old = 0;
    if (h >= c->nhunk) return NULL;
    c->now++;
    for (uint32_t i = 0; i < KEEP; i++) {
        if (c->no[i] == h + 1u) { c->age[i] = c->now; return c->mem + (size_t)i * c->hunk + frame % c->per * BM_CHD_FRAME; }
        if (!c->no[i] || (c->no[old] && c->now - c->age[i] > c->now - c->age[old])) old = i;
    }
    uint8_t *m = c->mem + (size_t)old * c->hunk;
    c->no[old] = 0;
    if (chd_read(c->f, h, m) != CHDERR_NONE) return NULL;
    c->no[old] = h + 1u;
    c->age[old] = c->now;
    return m + frame % c->per * BM_CHD_FRAME;
}

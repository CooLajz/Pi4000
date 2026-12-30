/* bm_lang.h - Pi4000: the menu in another language, from a text file.
 *
 * amiga/sys/lang/<code>.txt (on the network share too), UTF-8, one text a line:
 *
 *     # a comment
 *     language = "Français"
 *     "Floppy drives" = "Lecteurs disquette"
 *     "Enter = yes"   = "Entrée = oui"
 *
 * The key is the English text exactly as the menu shows it, spaces included;
 * an empty translation, or a text not in the file, stays English. The menu
 * itself runs in English and each text is looked up as it is drawn
 * (aga_hvs.c, osd_text and osd_len), so texts put together from pieces at run
 * time ("DF0 (disk in)") are only found when the whole of them is in the file.
 * Letters beyond ASCII are kept as Latin-1, as far as the menu's font has
 * them; others become '?'. German stays built in (lang=de).
 *
 * Included by bm_cfg.c, which reads the files; tests/test_lang.c runs it on
 * the PC. SPDX-License-Identifier: MIT */
#ifndef BM_LANG_H
#define BM_LANG_H
#include <stdint.h>
#include <string.h>
#define BM_LANG_FILES 8                       /* languages from files, besides English and German */
#define BM_LANG_MAXFILE (128u * 1024u)
struct bm_lang {
    char code[16], name[32];                  /* "fr", "Français" (Latin-1) */
    char *text;                               /* the strings, one after the other */
    uint32_t *slot;                           /* hash table: offset of a key in text + 1, 0 free */
    uint32_t nslot, n;
};
static uint32_t bm_lang_hash(const char *s) { uint32_t h = 2166136261u; while (*s) h = (h ^ (uint8_t)*s++) * 16777619u; return h; }
/* one quoted string from p: UTF-8 -> Latin-1, \" and \\ as escapes; NULL if there is none */
static const char *bm_lang_quoted(const char *p, const char *e, char *out, uint32_t *n)
{
    while (p < e && (*p == ' ' || *p == '\t')) p++;
    if (p >= e || *p != '"') return 0;
    for (p++; p < e && *p != '"' && *p != '\n'; ) {
        unsigned c = (uint8_t)*p++;
        if (c == '\\' && p < e && (*p == '"' || *p == '\\')) c = (uint8_t)*p++;
        else if (c >= 0xC0 && c < 0xE0 && p < e && ((uint8_t)*p & 0xC0) == 0x80) {
            c = (c & 0x1Fu) << 6 | ((uint8_t)*p++ & 0x3Fu);
            if (c > 0xFF) c = '?';
        } else if (c >= 0x80) {                   /* longer sequences, or broken ones */
            while (p < e && ((uint8_t)*p & 0xC0) == 0x80) p++;
            c = '?';
        }
        out[(*n)++] = (char)c;
    }
    if (p >= e || *p != '"') return 0;
    out[(*n)++] = 0;
    return p + 1;
}
/* the file's text -> l; the language's name only when names_only. 0: ok */
static int bm_lang_parse(struct bm_lang *l, const char *t, uint32_t len, int names_only,
                         void *(*alloc)(uint32_t), void (*release)(void *))
{
    const char *e = t + len;
    if (len >= 3 && !memcmp(t, "\xEF\xBB\xBF", 3)) t += 3, len -= 3;      /* the mark Windows' Notepad puts first */
    uint32_t lines = 1;
    for (const char *p = t; p < e; p++) lines += *p == '\n';
    if (!names_only) {
        l->text = alloc(len + 2u * lines + 2u);
        l->nslot = 64; while (l->nslot < 2u * lines) l->nslot <<= 1;
        l->slot = alloc(l->nslot * (uint32_t)sizeof *l->slot);
        if (!l->text || !l->slot) { if (l->text) release(l->text); if (l->slot) release(l->slot); l->text = 0; l->slot = 0; return -1; }
    }
    uint32_t at = 0;
    l->n = 0;
    for (const char *p = t; p < e; ) {
        const char *nl = p; while (nl < e && *nl != '\n') nl++;
        const char *q = p; while (q < nl && (*q == ' ' || *q == '\t' || *q == '\r')) q++;
        if (q + 8 < nl && !strncmp(q, "language", 8)) {          /* language = "Français" */
            q += 8; while (q < nl && (*q == ' ' || *q == '=')) q++;
            char b[96]; uint32_t n = 0;
            if (nl - q < 90 && bm_lang_quoted(q, nl, b, &n) && n > 1) { memcpy(l->name, b, n < sizeof l->name ? n : sizeof l->name - 1); l->name[sizeof l->name - 1] = 0; }
        } else if (!names_only && q < nl && *q == '"') {
            uint32_t k = at, n = 0;
            const char *r = bm_lang_quoted(q, nl, l->text + at, &n);
            while (r && r < nl && (*r == ' ' || *r == '\t')) r++;
            if (r && r < nl && *r == '=') {
                uint32_t v = at + n, m = 0;
                if (bm_lang_quoted(r + 1, nl, l->text + v, &m) && m > 1) {         /* an empty one stays English */
                    uint32_t h = bm_lang_hash(l->text + k) & (l->nslot - 1);
                    while (l->slot[h] && strcmp(l->text + l->slot[h] - 1, l->text + k)) h = (h + 1) & (l->nslot - 1);
                    if (!l->slot[h]) l->n++;
                    l->slot[h] = k + 1;                                            /* a key twice: the last one counts */
                    at = v + m;
                }
            }
        }
        p = nl + 1;
    }
    return 0;
}
static const char *bm_lang_find(const struct bm_lang *l, const char *s)
{
    if (!l || !l->slot || !s || !*s) return s;
    uint32_t h = bm_lang_hash(s) & (l->nslot - 1);
    for (uint32_t k; (k = l->slot[h]); h = (h + 1) & (l->nslot - 1)) {
        const char *key = l->text + k - 1;
        if (!strcmp(key, s)) return key + strlen(key) + 1;
    }
    return s;
}
#endif

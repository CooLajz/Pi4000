/* Pi4000 v2.05: CD images as .chd - bm_cd.c, bm_chd.c and libchdr with small
 * discs made by MAME's chdman (tests/data/chd/make-chd.py, same rules for the
 * contents), one for each way it packs.
 * SPDX-License-Identifier: MIT */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bm_fat.h"
static uint8_t *card; static uint32_t card_len; static char now[256];
static unsigned long reads;
void *tlsf;
int bm_fat_find(const char *p, bm_file_t *e)
{
    memset(e, 0, sizeof *e);
    if (strcmp(p, now)) return -1;
    e->size = card_len; return 0;
}
/* in two pieces, the second first on the card */
int bm_fat_runs(const bm_file_t *f, uint32_t *s, uint32_t *c, int max)
{
    (void)f; uint32_t n = (card_len + 511) / 512, a = n / 3 + 1;
    if (max >= 2) { s[0] = n - a; c[0] = a; s[1] = 0; c[1] = n - a; }
    return 2;
}
int bm_fat_read(const bm_file_t *f, void *d, uint32_t n) { (void)f; (void)d; (void)n; return -1; }
int bm_sd_read(uint32_t lba, uint32_t n, void *b)
{
    uint32_t t = (card_len + 511) / 512, a = t / 3 + 1;
    reads++;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t k = lba + i, at = k >= t - a ? k - (t - a) : k + a, l = card_len - at * 512 < 512 ? card_len - at * 512 : 512;
        memset((uint8_t *)b + i * 512, 0xee, 512); memcpy((uint8_t *)b + i * 512, card + at * 512, l);
    }
    return 0;
}
#ifndef ROOT
#define ROOT "."
#endif
#include "bm_cd_host.c"

static int bad;
#define CHECK(x, ...) do { if (!(x)) { bad++; printf("FAIL %s:%d ", now, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static void put_in(const char *dir, const char *name)
{
    char p[512]; snprintf(p, sizeof p, "%s/%s", dir, name);
    FILE *f = fopen(p, "rb");
    if (!f) { printf("%s missing\n", p); exit(1); }
    free(card); card = malloc(4u << 20); card_len = (uint32_t)fread(card, 1, 4u << 20, f); fclose(f);
    snprintf(now, sizeof now, "amiga/iso/%s", name);
    bm_cd_insert(now); bm_cd_poll();
}
static int user_ok(uint32_t i, const uint8_t *b)
{
    for (uint32_t j = 0; j < 2048; j++) if (b[j] != (uint8_t)(i * 7 + j / 16 + (j * i >> 9))) return 0;
    return 1;
}
static int tri(uint32_t t, int p, int h)
{
    int d = (int)(t % (uint32_t)p) - p / 2, v = ((d < 0 ? -d : d) * 4 - p) * h;
    return v >= 0 ? v / p : -((-v + p - 1) / p);
}
static int audio_ok(uint32_t n, const uint8_t *b)
{
    for (uint32_t f = 0; f < 588; f++, b += 4) {
        uint32_t t = n * 588 + f;
        int l = tri(t, 200, 12000) + (int)(t * 37 & 15), r = tri(t, 334, 9000) - (int)(t * 11 & 7);
        if ((int16_t)(b[0] | b[1] << 8) != l || (int16_t)(b[2] | b[3] << 8) != r) return 0;
    }
    return 1;
}
static int silent(const uint8_t *b) { for (int i = 0; i < 2352; i++) if (b[i]) return 0; return 1; }

int main(int c, char **v)
{
    const char *dir = c > 1 ? v[1] : ROOT "/tests/data/chd";
    static uint8_t o[8 * 2448 * 8];
    static const char *const mixed[] = { "lzma.chd", "zlib.chd", "zstd.chd", "flac.chd" }, *const plain[] = { "iso.chd", "none.chd" };
    for (int m = 0; m < 4; m++) {
        put_in(dir, mixed[m]);
        CHECK(ki.present && ntr == 3 && leadout == 45 + 35 + 10 + 21, "toc: %d tracks, %u", ntr, leadout);
        if (!ki.present) continue;
        CHECK(!tr[0].lba && tr[1].lba == 50 && tr[2].lba == 90 && tr[0].ctl == 4 && !tr[1].ctl && !tr[2].ctl, "starts %u %u", tr[1].lba, tr[2].lba);
        for (uint32_t i = 0; i < 45; i++) CHECK(bm_cd_read(i, 1, o) == 1 && user_ok(i, o), "sector %u", i);
        for (uint32_t i = 40; i-- > 0; ) CHECK(bm_cd_read(i, 5, o) == 5 && user_ok(i, o) && user_ok(i + 4, o + 4 * 2048), "backwards %u", i);
        CHECK(bm_cd_read(44, 2, o) < 0 && bm_cd_read(60, 1, o) == -3, "data out of audio");
        CHECK(!cdda_read(43, 2, o) && silent(o), "data as sound");
        for (uint32_t s = 45; s < leadout; s++) {
            CHECK(!cdda_read(s, 1, o), "audio %u", s);
            if (s < 80) CHECK(audio_ok(s - 45, o), "audio %u", s);
            else if (s < 90) CHECK(silent(o), "gap %u", s);
            else CHECK(audio_ok(s - 90 + 35, o), "audio %u", s);
        }
        CHECK(!cdda_read(76, 16, o) && audio_ok(34, o + 3 * 2352) && silent(o + 4 * 2352) && silent(o + 13 * 2352) && audio_ok(36, o + 15 * 2352), "across the gap");
        bm_cd_raw(50, 1, o); CHECK(audio_ok(5, o), "raw");
    }
    for (int m = 0; m < 2; m++) {
        put_in(dir, plain[m]);
        CHECK(ki.present && ntr == 1 && leadout == 45, "toc: %d, %u", ntr, leadout);
        for (uint32_t i = 0; ki.present && i < 45; i++) CHECK(bm_cd_read(i, 1, o) == 1 && user_ok(i, o), "sector %u", i);
        CHECK(bm_cd_read(45, 1, o) == -2, "behind the end");
    }
    /* the unpacked pieces are kept */
    put_in(dir, "lzma.chd"); bm_cd_read(0, 1, o); reads = 0;
    for (uint32_t i = 0; i < 8; i++) bm_cd_read(i, 1, o);
    CHECK(!reads, "%lu reads", reads);
    /* broken files: refused or an error, never more than that */
    put_in(dir, "zstd.chd");
    uint8_t *whole = malloc(card_len); uint32_t len = card_len; memcpy(whole, card, len);
    uint32_t x = 1; unsigned fine = 0, no = 0;
    for (int n = 0; n < 1500; n++) {
        static const char *const all[] = { "lzma.chd", "zlib.chd", "zstd.chd", "flac.chd", "iso.chd" };
        put_in(dir, all[n % 5]); bm_cd_insert(""); bm_cd_poll();
        x = x * 1103515245u + 12345u;
        if (n & 1) card_len = (x >> 8) % card_len;
        else for (int k = 0; k < 4; k++) { x = x * 1103515245u + 12345u; card[(x >> 4) % (n & 2 ? 400 : card_len)] = (uint8_t)(x >> 20); }
        bm_cd_insert(now); bm_cd_poll();
        if (!ki.present) { no++; continue; }
        fine++;
        for (uint32_t i = 0; i < leadout && i < 200; i++) { bm_cd_read(i, 1, o); cdda_read(i, 1, o); }
    }
    free(whole);
    CHECK(no > 100 && fine > 100, "%u refused, %u taken", no, fine);
    bm_cd_insert(""); bm_cd_poll();
    printf("%s (%u broken ones refused, %u read as far as they go)\n", bad ? "FAIL" : "ok", no, fine);
    return bad != 0;
}

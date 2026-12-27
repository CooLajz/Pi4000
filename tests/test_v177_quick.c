/* v1.77: quick start (bm_quick.h) with the real config.txt: a normal first
 * start, quick from the second one, a Pi with a board on top, the card in
 * another Pi, the switch. SPDX-License-Identifier: MIT */
#include "bm_cfg_host.c"
#include <assert.h>
#include <stdio.h>
static char boot[16384], card[INI_CAP + 1]; static uint32_t boot_n; static int part = 2, w_boot, w_ini, dead;
int bm_fat_mount(int n) { part = n; return 0; }
int bm_fat_find(const char *p, bm_file_t *f)
{ memset(f, 0, sizeof *f); if (part == 1) { assert(!strcmp(p, "config.txt")); f->size = boot_n; } else assert(!strcmp(p, "amiga/dat/bm-amiga.ini")); return 0; }
int bm_fat_read(const bm_file_t *f, void *b, uint32_t m) { assert(part == 1); (void)f; memcpy(b, boot, m); return (int)m; }
int bm_fat_rewrite(bm_file_t *f, const void *d, uint32_t n)
{ (void)f; if (part == 1) { w_boot++; if (!dead) { memcpy(boot, d, n); boot[n] = 0; boot_n = n; } } else { w_ini++; if (!dead) { memcpy(card, d, n); card[n] = 0; } } return 0; }
void *tlsf; void *tlsf_malloc(void *t, size_t n) { (void)t; return malloc(n); } void tlsf_free(void *t, void *p) { (void)t; free(p); }
void *tlsf_malloc_aligned(void *t, size_t n, size_t a) { (void)t; (void)a; return malloc(n); }
static const char *serial = "10000000aabbccdd"; static int board;
void bm_board_look(char *s, int n, int *e) { (void)n; strcpy(s, serial); *e = board; }
static int lines(void) { return strstr(boot, "force_eeprom_read=0") != 0; }
/* one start: what the firmware did (looked or not) and what Pi4000 makes of it */
static int start(int *looked)
{
    strcpy(ini_text, card); ini_len = (uint32_t)strlen(card);
    *looked = !lines(); int b = board; if (!*looked) board = 0;      /* not looked for: not in the tree */
    w_boot = w_ini = 0; quick_start(); board = b; assert(part == 2);
    return qs_fast;
}
static void run(const char *orig)
{
    static char ini[INI_CAP + 1]; ini_text = ini; int l;
    strcpy(boot, orig); boot_n = (uint32_t)strlen(orig); strcpy(card, "lang=en\r\nmaus=120\r\n"); board = 0; serial = "10000000aabbccdd";
    assert(!start(&l) && l && lines());                              /* the first one: normal, noted */
    assert(strstr(card, "hw=10000000aabbccdd none") && strstr(card, "maus=120"));
    /* the lines stand above the first section, the rest is as it was */
    char *q = strstr(boot, QS_NOTE), *sec = strstr(boot, "\n["); assert(q && sec && q < sec && q[-1] == '\n');
    for (int i = 0; i < 5; i++) assert(start(&l) && !l && !w_boot && !w_ini);   /* quick from now on, nothing written */
    /* config.txt replaced by a new image's: quick, and the lines are back */
    strcpy(boot, orig); boot_n = (uint32_t)strlen(orig);
    assert(start(&l) && l && lines()); assert(start(&l) && !l && !w_boot);
    /* another Pi, with a PoE board: one start not looked, one that learns, then quick - with the fan */
    serial = "10000000aabbccde"; board = 1;
    assert(!start(&l) && !l && !lines()); assert(!start(&l) && l && !lines() && strstr(card, "hw=10000000aabbccde board"));
    assert(start(&l) && l && !w_boot && !w_ini);
    /* a longer number that begins the same is another Pi */
    serial = "10000000aabbccde1"; assert(!start(&l));
    /* switched off and on again: looked anew */
    serial = "10000000aabbccdd"; board = 0; start(&l); assert(start(&l)); start(&l); assert(lines());
    strcpy(card + strlen(card), "quickstart=off\r\n");
    assert(!start(&l) && !lines() && strstr(card, "hw=-")); assert(!strcmp(boot, orig) && boot_n == strlen(orig));
    assert(!start(&l) && l && !w_boot && !w_ini);
    strcpy(strstr(card, "quickstart=off"), "quickstart=on\r\n"); board = 1;
    assert(!start(&l) && l && !lines() && strstr(card, " board")); assert(start(&l));
    /* a card that no longer takes anything: it starts, over and over */
    board = 0; strcpy(card, "lang=en\n"); strcpy(boot, orig); boot_n = (uint32_t)strlen(orig); dead = 1;
    for (int i = 0; i < 3; i++) assert(!start(&l) && l); dead = 0;
}
int main(void)
{
    static char o[16384], c[16384];
    FILE *f = fopen(ROOT "/image/config.txt", "rb"); assert(f); o[fread(o, 1, 8000, f)] = 0; fclose(f);
    run(o);
    char *w = c; for (const char *r = o; *r; r++) { if (*r == '\n') *w++ = '\r'; *w++ = *r; }         /* edited on Windows */
    *w = 0; run(c);
    /* the same lines set by hand stay when it is switched off */
    static char h[16384]; strcpy(h, "force_eeprom_read=0\ndisable_poe_fan=1\n"); strcat(h, o);
    uint32_t n = (uint32_t)strlen(h); assert(!qs_edit(h, &n, sizeof h, 0) && strstr(h, "force_eeprom_read=0"));
    /* no section, or no room: hands off */
    char s[400] = "arm_64bit=1\n"; n = 12; assert(!qs_edit(s, &n, sizeof s, 1) && n == 12);
    strcpy(s, "a=1\n[all]\n"); n = 10; assert(!qs_edit(s, &n, 60, 1) && n == 10);
    ini_text = 0; quick_start(); assert(!qs_fast);
    puts("quick start: ok");
    return 0;
}

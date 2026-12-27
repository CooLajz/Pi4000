/* v1.76: controller setups under names of one's own (bm_padprof.h), with the
 * real menu and bm-amiga.ini code of bm_cfg.c. SPDX-License-Identifier: MIT */
#include "bm_cfg_host.c"
#include <assert.h>
#include <stdio.h>
#define K 0x08100001u
static char card[INI_CAP + 1]; static uint32_t card_n; static int writes, broken;
int bm_fat_find(const char *p, bm_file_t *f) { (void)f; assert(!strcmp(p, "amiga/dat/bm-amiga.ini")); return broken; }
int bm_fat_rewrite(bm_file_t *f, const void *d, uint32_t n) { (void)f; memcpy(card, d, n); card[n] = 0; card_n = n; writes++; return 0; }
void bm_fat_invalidate(void) {}
static uint32_t press(int b, int *up, int *af) { uint16_t j = 0; return bm_pad_map(bm_pad_setup(K, 0, 1, 1u << (b - 1), &j), 1, up, af); }
static void again(void) { memcpy(ini_text, card, card_n + 1); ini_len = card_n; pm_load(); pp_load(); }
static int is(int f, int f2, int up, int au, int rate) { return bm_pad_fire == f && bm_pad_fire2 == f2 && bm_pad_up == up && bm_pad_auto == au && bm_pad_rate == rate; }
int main(void)
{
    static char ini[INI_CAP + 1]; ini_text = ini; sd_ok = 1; first_start_pending = 0;
    strcpy(ini, "lang=en\r\nmaus=120\r\n"); ini_len = (uint32_t)strlen(ini);
    int up, af;
    bm_pad_default();
    assert(is(1, 2, 0, 0, 1) && bm_pad_play == 8 && bm_pad_l2 == 12 && !bm_pad_sel);
    bm_pp_step(1); assert(bm_pp_current() < 0 && bm_pp_delete() == -1 && !writes);      /* none there */

    /* a shooter with autofire on the first button, racing without */
    bm_pad_fire = 4; bm_pad_auto = 1; bm_pad_up = 3; bm_pad_rate = 2; bm_pad_menu = 9;
    assert(bm_pp_save("  Shooter ") == 0 && writes == 1 && !strcmp(bm_pp_name(0), "Shooter") && !bm_pp_changed());
    press(1, &up, &af); assert(af);
    bm_pad_default(); assert(is(1, 2, 0, 0, 1) && bm_pad_menu == 9 && bm_pp_current() < 0);
    bm_pad_port1 = 1; assert(bm_pp_save("Autorennen") == 0 && bm_pp_count() == 2);
    press(1, &up, &af); assert(!af);
    bm_pp_step(1); assert(is(4, 2, 3, 1, 2) && !bm_pad_port1 && bm_pp_current() == 0 && bm_pad_menu == 9);
    bm_pp_step(-1); assert(is(1, 2, 0, 0, 1) && bm_pad_port1 && bm_pp_current() == 1);
    bm_pad_fire = 5; assert(bm_pp_changed()); bm_pp_step(0); assert(bm_pad_fire == 1 && !bm_pp_changed());

    /* on the card, and there again after a restart; the other lines untouched */
    assert(strstr(card, "maus=120\r\n") && strstr(card, "pad_setup=Autorennen\r\n") && strstr(card, " Shooter\r\n"));
    pp_n = 0; again(); assert(bm_pp_count() == 2 && bm_pp_current() == 1);
    bm_pp_step(1); assert(is(4, 2, 3, 1, 2));
    /* the same name: replaced, not a second one */
    bm_pad_fire2 = 6; assert(bm_pp_save("Shooter") == 0 && bm_pp_count() == 2); again(); assert(bm_pp_current() == 0 && !strcmp(bm_pp_name(0), "Shooter"));

    /* names: umlauts whole, never half of one; nothing but blanks is none; signs of an ini file */
    assert(bm_pp_save("   ") == -1 && bm_pp_save("") == -1);
    assert(bm_pp_save("aaaaaaaaaaaaaaaaaaa\xC3\xA4xx") == 0 && !strcmp(bm_pp_name(2), "aaaaaaaaaaaaaaaaaaa"));
    assert(bm_pp_save(";a=b # [x]") == 0); again(); assert(bm_pp_current() == 3 && !strcmp(bm_pp_name(3), ";a=b # [x]"));
    for (int i = 4; i < 8; i++) { char n[8] = "Nr 0"; n[3] = (char)('0' + i); assert(bm_pp_save(n) == 0); }
    assert(bm_pp_save("one more") == -2 && bm_pp_count() == 8 && bm_pp_save("Nr 5") == 0);
    /* gone means gone, after a restart too */
    assert(bm_pp_delete() == 0 && bm_pp_count() == 7 && bm_pp_current() < 0); again();
    assert(bm_pp_count() == 7 && bm_pp_find("Nr 5") < 0 && bm_pp_find("Nr 7") == 6 && bm_pp_current() < 0);
    broken = 1; assert(bm_pp_save("x") == -4); broken = 0; again(); assert(bm_pp_find("x") < 0);

    /* "Assign all" afterwards: the adapter's 1 is triangle (name 4), 3 cross, 4 square (3) */
    uint8_t x[BM_PADSET_N] = { 3, 2, 4, 1, 7, 8, 5, 6, 9, 10, 11, 12, 13, 29, 30, 31, 32 };
    while (bm_pp_count()) { bm_pp_step(1); bm_pp_delete(); }
    bm_pad_default(); bm_pad_menu = 0; bm_pad_fire = 4; bm_pad_auto = 1; bm_pad_up = 3; assert(!bm_pp_save("raw"));
    bm_padset_put(K, x); bm_pad_default();
    assert(is(1, 2, 0, 0, 1) && bm_pad_play == 10 && bm_pad_sel == 9 && bm_pad_home == 13 && bm_padset_has());
    bm_pp_step(1); assert(is(3, 2, 1, 4, 1) && bm_pad_sel == 9 && bm_pad_play == 10 && !bm_pp_changed());   /* the same buttons under the thumb */
    press(1, &up, &af); assert(af); press(3, &up, &af); assert(up);
    assert(press(9, &up, &af) == 1024u);                                      /* and Select arrives */
    assert(!bm_pp_save("named")); again(); assert(bm_pp_current() == 1);
    bm_padset_put(K, 0); bm_pp_step(0); assert(bm_pad_fire >= 1);              /* without the setup: numbers again, never without fire */

    /* rubbish on the card is no setup */
    strcpy(ini, "padset1=xx\npadset2=\npadset3=abcdefghijklm9000 X\npadset4=-bcdefghijklm1000 ok\npadset5=abcdefghijklm1000 \npad_setup=ok\n"); ini_len = (uint32_t)strlen(ini);
    pp_load(); assert(bm_pp_count() == 1 && bm_pp_current() == 0 && pps[0].b[0] == 1);
    puts("ok");
    return 0;
}

/* v1.71: a controller's setup sets the rows of F11 -> Controller by the names -
 * once; what is changed by hand afterwards stays, also over bm-amiga.ini.
 * SPDX-License-Identifier: MIT */
#include "bm_cfg_host.c"
#include <assert.h>
#include <stdio.h>
#define K 0x08100001u
static int named(void) { return bm_pad_green == 3 && bm_pad_yellow == 4 && bm_pad_rew == 5 && bm_pad_ffw == 6 && bm_pad_l2 == 7 &&
                                bm_pad_r2 == 8 && bm_pad_sel == 9 && bm_pad_play == 10 && bm_pad_home == 13 && bm_pad_red == 1 && bm_pad_blue == 2 && bm_pad_cd32; }
static void factory(void)
{
    bm_pad_fire = 1; bm_pad_fire2 = 2; bm_pad_up = bm_pad_auto = bm_pad_menu = bm_pad_cd32 = bm_pad_sel = bm_pad_home = pm_named = 0; bm_pad_red = 1; bm_pad_blue = 2;
    bm_pad_green = 3; bm_pad_yellow = 4; bm_pad_rew = 5; bm_pad_ffw = 6; bm_pad_play = 8; bm_pad_l2 = 12; bm_pad_r2 = 13;
}
static uint32_t press(int b) { uint16_t j = 0; int u, a; return bm_pad_map(bm_pad_setup(K, 0, 1, 1u << (b - 1), &j), 1, &u, &a); }
int main(void)
{
    static char ini[4097]; ini_text = ini;
    /* an adapter: 1 triangle, 2 circle, 3 cross, 4 square, 5 6 L2 R2, 7 8 L1 R1, 9 select, 10 start */
    uint8_t x[BM_PADSET_N] = { 3, 2, 4, 1, 7, 8, 5, 6, 9, 10, 11, 12, 13, 29, 30, 31, 32 };
    static const uint32_t want[13] = { 16, 2, 1, 8, 256, 512, 64, 32, 1024, 128, 0, 0, 2048 };
    factory(); press(1);
    assert(!bm_pad_cd32);
    bm_padset_put(K, x);
    assert(named() && bm_pad_fire == 1 && bm_pad_fire2 == 2);
    for (int b = 1; b <= 13; b++) assert(press(b) == want[b - 1]);
    /* fire moved to another button by hand: that one is fire and nothing else, cross is free, the rest as before;
       also after Save, a restart and a correction of the setup elsewhere */
    static const int src_of[11] = { 0, 3, 2, 4, 1, 7, 8, 5, 6, 9, 10 };       /* name -> the adapter's button */
    for (int nm = 3; nm <= 10; nm++) {
        bm_pad_fire = nm; bm_pad_cd32 = 1;
        for (int b = 1; b <= 13; b++) assert(press(b) == want[b - 1]);      /* CD32 pad on: as on the CD32, whatever fire is */
        bm_pad_cd32 = 0;                                                     /* off: as set */
        for (int again = 0; again < 3; again++) {
            for (int b = 1; b <= 10; b++) assert(press(b) == (b == src_of[nm] ? 1u : b == 2 ? 2u : b == 4 && nm != 3 ? 4u : 0u));
            if (again == 0) { pm_save(); pm_load(); }
            if (again == 1) { uint8_t t = x[10]; x[10] = x[11]; x[11] = t; bm_padset_put(K, x); }
        }
        assert(bm_pad_fire == nm);
    }
    /* cross fire, triangle autofire; nothing else on the triangle */
    bm_pad_fire = 1; bm_pad_auto = 4;
    { uint16_t j = 0; int u, a;
      assert(bm_pad_map(bm_pad_setup(K, 0, 1, 1, &j), 1, &u, &a) == 0 && a && !u);
      assert(bm_pad_map(bm_pad_setup(K, 0, 1, 4, &j), 1, &u, &a) == 1 && !a);
      bm_pad_cd32 = 1; assert(bm_pad_map(bm_pad_setup(K, 0, 1, 1, &j), 1, &u, &a) == 16 && !a); }
    bm_pad_auto = 0;
    /* Start as the menu button stays that */
    bm_pad_menu = 10; assert(press(10) == 0 && bm_pad_menu_held); bm_pad_menu = 0;
    /* changed by hand, then a button of the setup corrected, then the CD32 pad off: all stays */
    bm_pad_green = 5; bm_pad_rew = 3; bm_pad_cd32 = 0;
    x[10] = 12; x[11] = 11; bm_padset_put(K, x);
    assert(bm_pad_green == 5 && bm_pad_rew == 3 && !bm_pad_cd32 && bm_pad_play == 10);
    /* saved and read again: still by hand */
    pm_save(); pm_load();
    assert(pm_named && pm_find(K) && bm_pad_green == 5 && !bm_pad_cd32);
    /* saved by v1.70: a setup, but not the rows - done once */
    ini_len = 0; ini_text[0] = 0; pm_named = 0; pm_save();
    factory(); bm_pad_fire = 4; bm_pad_menu = 9; pm_load();
    assert(named() && bm_pad_fire == 4 && bm_pad_menu == 9);
    /* without a setup: untouched */
    bm_padset_put(K, NULL); assert(!pm_named);
    ini_len = 0; ini_text[0] = 0; factory(); pm_save(); pm_load();
    assert(!bm_pad_cd32 && bm_pad_play == 8 && bm_pad_l2 == 12 && !bm_pad_sel && !pm_named && !strstr(ini_text, "pad_names"));
    puts("controller rows: ok");
    return 0;
}

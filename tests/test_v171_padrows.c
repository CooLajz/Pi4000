/* v1.71: a controller's setup is binding: with the CD32 pad off every one of
 * its buttons reaches the Amiga, as set in F11 -> Controller; on, the buttons
 * lie as on the CD32's pad. Also over bm-amiga.ini.
 * SPDX-License-Identifier: MIT */
#include "bm_cfg_host.c"
#include "frf_cd32pad.h"
#include <assert.h>
#include <stdio.h>
#define K 0x08100001u
static int named(void) { return bm_pad_green == 3 && bm_pad_yellow == 4 && bm_pad_rew == 5 && bm_pad_ffw == 6 && bm_pad_l2 == 7 &&
                                bm_pad_r2 == 8 && bm_pad_sel == 9 && bm_pad_play == 10 && bm_pad_home == 13; }
static void factory(void)
{
    bm_pad_fire = 1; bm_pad_fire2 = 2; bm_pad_up = bm_pad_auto = bm_pad_menu = bm_pad_cd32 = bm_pad_sel = bm_pad_home = pm_named = 0;
    bm_pad_green = 3; bm_pad_yellow = 4; bm_pad_rew = 5; bm_pad_ffw = 6; bm_pad_play = 8; bm_pad_l2 = 12; bm_pad_r2 = 13;
}
static int up, af;
static uint32_t press_on(uint32_t key, int kind, int b) { uint16_t j = 0; return bm_pad_map(bm_pad_setup(key, kind, 1, 1u << (b - 1), &j), 1, &up, &af); }
static uint32_t press(int b) { return press_on(K, 0, b); }
/* what a program reads that asks for a CD32 pad: seven bits, a one, a zero */
static unsigned reads(uint32_t held)
{
    struct frf_cd32pad p; unsigned v = 0;
    frf_cd32_reset(&p);
    frf_cd32_cia(&p, 0x2000, 0x80, 0x80);
    for (int i = 0; i < 9; i++) {
        v |= (unsigned)!(frf_cd32_potgor(&p, 0xffff, 0x2000, 1, held) & 0x4000) << i;
        frf_cd32_cia(&p, 0x2000, 0, 0x80); frf_cd32_cia(&p, 0x2000, 0x80, 0x80);
    }
    return v;
}
int main(void)
{
    static char ini[4097]; ini_text = ini;
    /* an adapter: 1 triangle, 2 circle, 3 cross, 4 square, 5 6 L2 R2, 7 8 L1 R1, 9 select, 10 start, 13 the middle one */
    uint8_t x[BM_PADSET_N] = { 3, 2, 4, 1, 7, 8, 5, 6, 9, 10, 11, 12, 13, 29, 30, 31, 32 };
    static const uint32_t want[13] = { 16, 2, 1, 8 | 4, 256, 512, 64, 32, 1024, 128, 0, 0, 2048 };      /* square: fire 3 as well, as before */

    /* no setup: fire, fire 2, fire 3 and nothing else, as ever */
    factory();
    for (int b = 1; b <= 28; b++) assert(press(b) == (b <= 3 ? 1u << (b - 1) : 0u));
    assert(!bm_pad_own);

    /* the setup: every button arrives, with the CD32 pad off - and it stays off */
    bm_padset_put(K, x);
    assert(named() && !bm_pad_cd32 && bm_pad_own && bm_pad_fire == 1 && bm_pad_fire2 == 2);
    for (int b = 1; b <= 13; b++) assert(press(b) == want[b - 1]);
    static const unsigned bit[13] = { 4, 1, 2, 8, 0, 0, 32, 16, 0, 64, 0, 0, 0 };                        /* blue red yellow green R1 L1 play */
    for (int b = 1; b <= 13; b++) assert(reads(press(b)) == (bit[b - 1] | 256u));                        /* then the one, then a zero */

    /* binding: whatever fire is set to, that is fire and nothing else; the rest as before; also after Save and a
       restart, and after a correction of the setup elsewhere */
    static const int src_of[11] = { 0, 3, 2, 4, 1, 7, 8, 5, 6, 9, 10 };       /* name -> the adapter's button */
    for (int nm = 3; nm <= 10; nm++) {
        bm_pad_fire = nm;
        for (int again = 0; again < 3; again++) {
            for (int b = 1; b <= 13; b++) assert(press(b) == (b == src_of[nm] ? 1u : b == 3 ? 0u : want[b - 1]));
            if (again == 0) { pm_save(); pm_load(); }
            if (again == 1) { uint8_t t = x[10]; x[10] = x[11]; x[11] = t; bm_padset_put(K, x); }
        }
        assert(bm_pad_fire == nm && !bm_pad_cd32);
    }
    /* cross fire, triangle autofire, start the menu */
    bm_pad_fire = 1; bm_pad_auto = 4; bm_pad_menu = 10;
    assert(press(1) == 0 && af && !up && press(3) == 1 && !af && press(10) == 0 && bm_pad_menu_held && press(9) == 1024);
    /* the CD32 pad on: laid out as that is, whatever is set; the menu's button stays */
    bm_pad_cd32 = 1; bm_pad_fire = 5; bm_pad_up = 1; bm_pad_green = 9; bm_pad_play = 3;
    for (int b = 1; b <= 13; b++) assert(press(b) == (b == 10 ? 0 : b == 4 ? 8 : want[b - 1]) && !up && !af);
    bm_pad_menu = 0; assert(press(10) == 128);
    /* off again: as set */
    bm_pad_cd32 = 0;
    assert(press(7) == 1 && press(3) == 0 && up && press(9) == (8 | 1024) && bm_pad_fire == 5);
    /* a second controller without a setup is not touched by the first one's */
    bm_pad_fire = 1; bm_pad_up = bm_pad_auto = 0;
    for (int b = 1; b <= 28; b++) assert(press_on(99, 0, b) == (b <= 3 ? 1u << (b - 1) : 0u));
    press(3);

    /* v1.70 took fire and fire 2 along to the buttons 1 and 2 of the controller: back, once; menu and others stay */
    ini_len = 0; ini_text[0] = 0; pm_named = 0; pm_save();
    factory(); bm_pad_fire = 4; bm_pad_fire2 = 2; bm_pad_menu = 9; pm_load();
    assert(named() && bm_pad_fire == 1 && bm_pad_fire2 == 2 && bm_pad_menu == 9 && !bm_pad_cd32 && bm_pad_own);
    /* the first v1.71 (pad_names=on): the same. v1.76: the other buttons go by the names, whatever was saved */
    kv_set(ini_text, &ini_len, 4096, "pad_names", "on");
    bm_pad_fire = 4; bm_pad_green = 5; pm_load();
    assert(bm_pad_fire == 1 && named());
    /* set by hand and saved: fire stays */
    bm_pad_fire = 4; bm_pad_green = 5; pm_save(); pm_load(); assert(bm_pad_fire == 4 && named() && pm_named == 2);
    bm_pad_fire = 7; kv_set(ini_text, &ini_len, 4096, "pad_names", "on"); pm_load(); assert(bm_pad_fire == 7);

    /* the setup removed: as without one */
    bm_padset_put(K, NULL); assert(!pm_named && !bm_pad_own);
    ini_len = 0; ini_text[0] = 0; factory(); pm_save(); pm_load();
    for (int b = 1; b <= 28; b++) assert(press(b) == (b <= 3 ? 1u << (b - 1) : 0u));
    assert(!bm_pad_sel && !pm_named && !strstr(ini_text, "pad_names"));
    /* the CD32 pad on without a setup: an Xbox 360's and a Bluetooth controller's Start is play */
    bm_pad_cd32 = 1; assert(press_on(7, 1, 8) == 128 && press_on(7, 1, 12) == 256 && press_on(8, 2, 10) == 128 && press_on(8, 2, 7) == 256);
    puts("controller rows: ok");
    return 0;
}

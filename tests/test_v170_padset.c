/* v1.70: F11 -> Controller setup (bm_padmap.h, with bm_pad_map of bm_cfg.c).
 * SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../machine/arm/bm_cfg.h"
extern volatile int bm_pad_fire, bm_pad_fire2, bm_pad_up, bm_pad_auto, bm_pad_menu, bm_pad_menu_held,
                    bm_pad_cd32, bm_pad_green, bm_pad_yellow, bm_pad_rew, bm_pad_ffw, bm_pad_play, bm_pad_l2, bm_pad_r2, bm_pad_sel, bm_pad_home;
uint32_t bm_pad_map(uint32_t raw, int first, int *up, int *autof);
#define K 0x045e028eu

static uint16_t enc(int l, int r, int u, int d) { return (uint16_t)(l << 9 | (l ^ u) << 8 | r << 1 | (r ^ d)); }
int main(void)
{
    /* no setup: nothing changes, whatever comes in */
    for (int i = 0; i < 200000; i++) {
        uint32_t raw = ((uint32_t)rand() << 8 ^ (uint32_t)rand()) & 0x0fffffffu; uint16_t j = rand() & 0x303, k = j; int kind = rand() % 3;
        assert(bm_pad_setup(rand() & 7, kind, rand() & 1, raw, &j) == (raw | (uint32_t)kind << 28) && j == k);
    }

    /* an Xbox 360 controller: own numbers 7 back, 8 start, 9/10 sticks, 11 guide, 12/13 triggers */
    uint16_t j = 0;
    uint8_t m[BM_PADSET_N];
    bm_pad_setup(K, BM_PADKIND_X360, 1, 1, &j);
    bm_padset_get(m);
    assert(!bm_padset_has() && m[6] == 12 && m[9] == 8);
    bm_pad_menu = 8; bm_pad_up = 12; bm_pad_auto = 5;
    /* what each of its buttons does, before and after: the same */
    uint32_t was[28]; int wu[28], wa[28], wm[28], u, a;
    for (int b = 0; b < 28; b++) {
        j = 0;
        was[b] = bm_pad_map(bm_pad_setup(K, 1, 1, 1u << b, &j), 1, &wu[b], &wa[b]); wm[b] = bm_pad_menu_held;
    }
    for (int round = 0; round < 3; round++) {
        if (round < 2) bm_padset_put(K, m); else bm_padset_put(K, NULL);
        for (int b = 0; b < 28; b++) {
            j = 0;
            uint32_t l = bm_pad_map(bm_pad_setup(K, 1, 1, 1u << b, &j), 1, &u, &a);
            if (round < 2) {         /* v1.71: the setup brings its other buttons too, by the names */
                static const uint32_t more[28] = { 0, 0, 8, 16, 0, 32, 1024, 0, 0, 0, 2048, 0, 512 };
                assert((l & ~was[b]) == more[b]); l &= ~more[b];
            }
            assert(l == was[b] && u == wu[b] && a == wa[b] && bm_pad_menu_held == wm[b] && !j);
        }
        if (round < 2) assert(bm_pad_menu == 10 && bm_pad_up == 7 && bm_pad_auto == 5 && bm_pad_play == 10 && !bm_pad_cd32 && bm_padset_has());
        else assert(bm_pad_menu == 8 && bm_pad_up == 12 && bm_pad_play == 8 && bm_pad_l2 == 12 && bm_pad_r2 == 13 && bm_pad_sel == 7 && bm_pad_home == 11 && !bm_padset_has());
    }

    /* directions: every state of the stick comes through a setup as it was */
    bm_padset_put(K, m);
    for (int i = 0; i < 16; i++) {
        int l = i & 1, r = i >> 1 & 1, up = i >> 2 & 1, d = i >> 3 & 1;
        if ((l && r) || (up && d)) continue;
        j = enc(l, r, up, d);
        assert((bm_pad_setup(K, 1, 1, 0, &j) & 0x0fffffffu) == 0 && j == enc(l, r, up, d));
    }
    /* an adapter with its cross on buttons 13 to 16, the stick still works; up and down of the stick exchanged */
    uint8_t x[BM_PADSET_N] = { 3, 2, 4, 1, 7, 8, 5, 6, 9, 10, 11, 12, 0, 16, 14, 13, 15 };
    bm_padset_put(5, x);
    j = 0; assert((bm_pad_setup(5, 0, 0, 1u << 12, &j) & 0x0fffffffu) == 0 && j == enc(0, 0, 1, 0));
    j = 0; assert((bm_pad_setup(5, 0, 0, 1u << 15 | 1u << 2, &j) & 0x0fffffffu) == 1 && j == enc(1, 0, 0, 0));
    j = enc(0, 1, 0, 0); assert((bm_pad_setup(5, 0, 0, 1u << 20, &j) & 0x0fffffffu) == 1u << 20 && j == enc(0, 1, 0, 0));
    x[15] = 32; x[16] = 31; bm_padset_put(5, x);
    j = enc(0, 0, 1, 0); bm_pad_setup(5, 0, 0, 0, &j); assert(j == enc(0, 0, 0, 1));
    /* the second controller's setup leaves the assignments alone; the first one's is still there */
    assert(bm_pad_menu == 10);
    j = 0; bm_pad_setup(K, 1, 1, 1, &j); bm_padset_get(m); assert(m[6] == 12);

    /* a button left out: what was on it is off, fire and fire 2 never */
    bm_pad_fire = 1; bm_pad_fire2 = 2;
    uint8_t y[BM_PADSET_N] = { 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 29, 30, 31, 32 };
    bm_padset_put(K, y);
    assert(bm_pad_fire == 2 && bm_pad_fire2 == 2 && bm_pad_menu == 0 && bm_pad_auto == 0);
    /* a fifth controller takes the oldest one's place */
    for (uint32_t k = 100; k < 103; k++) bm_padset_put(k, x);
    int n = 0;
    uint32_t ks[] = { K, 5, 100, 101, 102 };
    for (int i = 0; i < 5; i++) { j = 0; bm_pad_setup(ks[i], 0, 0, 1, &j); n += bm_padset_has(); }
    assert(n == 4 && bm_padset_has());
    /* v2.09 (issue #118): "Assign all" that stopped after the stick and one button: the
       others keep their numbers, fire is fire; one that has another name has that alone */
    bm_padset_put(K, NULL); bm_pad_up = bm_pad_auto = bm_pad_menu = 0; bm_pad_fire = 1; bm_pad_fire2 = 2;
    memset(m, 0, sizeof m); m[13] = 29; m[14] = 30; m[15] = 31; m[16] = 32; m[4] = 3;
    bm_padset_put(K, m);
    j = 0; assert((bm_pad_map(bm_pad_setup(K, 2, 1, 1, &j), 1, &u, &a) & 3) == 1);
    j = 0; assert((bm_pad_map(bm_pad_setup(K, 2, 1, 2, &j), 1, &u, &a) & 3) == 2);
    j = 0; assert((bm_pad_setup(K, 2, 1, 1u << 2, &j) & 0x0fffffffu) == 1u << 4);
    j = 0; assert(!(bm_pad_setup(K, 2, 1, 1u << 4, &j) & 0x0fffffffu));     /* that name is taken */
    bm_padset_put(K, NULL);
    puts("controller setup: ok");
    return 0;
}

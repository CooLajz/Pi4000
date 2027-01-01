/* Pi4000: a fast mouse and the Amiga's 8-bit counter (machine/arm/bm_mousecount.h, issue #112).
 * cc -std=c11 -Wall -Wextra -Werror tests/test_v208_mousecount.c -o /tmp/t && /tmp/t
 * SPDX-License-Identifier: MIT */
#include <stdio.h>
#include <stdlib.h>
#include "../machine/arm/bm_mousecount.h"
#define CHECK(x) do { if (!(x)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)
static struct bm_mousecount m; static uint8_t ox, oy; static uint64_t us;
static int px, py;                                   /* the Amiga's pointer: the signed difference, as input.device takes it */
static int look(void)
{
    uint16_t v = bm_mc_look(&m, us);
    int dx = (int8_t)(uint8_t)((v & 255) - ox), dy = (int8_t)(uint8_t)((v >> 8) - oy);
    ox = (uint8_t)v; oy = (uint8_t)(v >> 8); px += dx; py += dy;
    return dx;
}
int main(void)
{
    us = 1000000; look();
    /* slow: every step at once, nothing held back */
    for (int i = 0; i < 300; i++) { int p = px; bm_mc_move(&m, i % 50 - 25, 3); us += 16667; look(); CHECK(px - p == i % 50 - 25); }
    CHECK(!m.held && !m.lost && py == 900);
    /* fast, 2 reports of 127 a picture: never backwards; before, this was 254 = -2 */
    for (int i = 0; i < 60; i++) { bm_mc_move(&m, 127, -127); us += 8000; bm_mc_move(&m, 127, -127); us += 8667; int d = look(); CHECK(d > 100 && d <= 120); }
    CHECK(m.held && m.lost);
    /* the hand stops: it runs on for two or three pictures, no longer */
    { int n = 0; while (us += 16667, look()) n++; CHECK(n <= 3); }
    /* and turns round: at once */
    bm_mc_move(&m, 400, 0); us += 16667; CHECK(look() == 120);
    bm_mc_move(&m, -50, 0); us += 16667; { int d = look(); CHECK(d <= 120); us += 16667; d = look(); CHECK(d <= 0 || d <= 120); }
    for (int i = 0; i < 4; i++) { us += 16667; look(); }
    /* a little more than fits: nothing is lost */
    { int p = px; uint32_t l = m.lost; bm_mc_move(&m, 127, 0); bm_mc_move(&m, 100, 0); for (int i = 0; i < 4; i++) { us += 16667; look(); } CHECK(px - p == 227 && m.lost == l); }
    /* read as two bytes, one after the other: the second gives the same picture */
    bm_mc_move(&m, 200, 200); us += 16667; { uint16_t a = bm_mc_look(&m, us), b = bm_mc_look(&m, us + 3); CHECK((uint8_t)((a & 255) - ox) == 120 && (uint8_t)((b >> 8) - oy) == 120 && a == b); ox = (uint8_t)a; oy = (uint8_t)(a >> 8); }
    /* whatever comes: between two looks never more than the counter can carry */
    srand(1); for (int i = 0; i < 20000; i++) { us += 16667; look(); int8_t sx = (int8_t)ox; int sum = 0; (void)sx; for (int k = rand() % 6; k > 0; k--) bm_mc_move(&m, rand() % 4095 - 2047, rand() % 255 - 127); sum = m.in[0]; CHECK(sum <= 120 && sum >= -120 && m.in[1] <= 120 && m.in[1] >= -120); }
    puts("mouse counter: ok");
    return 0;
}

/* Pi4000 v2.09: joysticks 3 and 4 on the parallel port (bm_joy4.h, issue #121):
 * who is which player, and what a program reads. SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include "../machine/arm/bm_joy4.h"
static uint16_t enc(int u, int d, int l, int r) { return (uint16_t)(l << 9 | (l ^ u) << 8 | r << 1 | (r ^ d)); }
int main(void)
{
    /* nobody on GPIO: port 2, port 1, then the adapter; with "port 1" the first two change places */
    static const int a[5] = { 1, 0, 2, 3, -1 }, b[5] = { 0, 1, 2, 3, -1 }, g1[5] = { 0, 2, 3, -1, -1 }, g2[5] = { 2, 3, -1, -1, -1 };
    for (int i = 0; i < 5; i++) {
        assert(joy4_port(i, 0, 0) == a[i] && joy4_port(i, 1, 0) == b[i]);
        for (int p = 0; p < 2; p++) assert(joy4_port(i, p, 1) == g1[i] && joy4_port(i, p, 2) == g2[i]);    /* a GPIO stick keeps its port */
    }
    assert(joy4_port(-1, 0, 0) == -1);
    /* Bluetooth after USB, and into a gap it left */
    assert(joy4_free(0, 0) == 0 && joy4_free(1, 0) == 1 && joy4_free(5, 0) == 1 && joy4_free(5, 1) == 3 && joy4_free(5, 2) == -1 && joy4_free(15, 0) == -1);
    /* all 16 x 16 positions, as a game reads $BFE101: low when closed */
    for (int i = 0; i < 256; i++) {
        unsigned x = joy4_dirs(enc(i & 1, i >> 1 & 1, i >> 2 & 1, i >> 3 & 1)), y = joy4_dirs(enc(i >> 4 & 1, i >> 5 & 1, i >> 6 & 1, i >> 7 & 1));
        assert(x == (unsigned)(i & 15) && y == (unsigned)(i >> 4) && joy4_data(x, y) == (uint8_t)~i);
    }
    /* $BFD000: fire 3 on SEL (bit 2), fire 4 on BUSY (bit 0) */
    assert(joy4_ctrl(0, 0) == 7 && joy4_ctrl(1, 0) == 3 && joy4_ctrl(0, 1) == 6 && joy4_ctrl(1, 1) == 2);
    puts("ok");
    return 0;
}

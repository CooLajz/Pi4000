/* Pi4000: Caps Lock locks (machine/arm/bm_caps.h, issue #112).
 * cc -std=c11 -Wall -Wextra -Werror tests/test_v207_caps.c -o /tmp/t && /tmp/t
 * SPDX-License-Identifier: MIT */
#include <stdio.h>
#include "../machine/arm/bm_caps.h"
#define CHECK(x) do { if (!(x)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)
int main(void)
{
    volatile int on = 0;
    for (int i = 0; i < 3; i++) {
        CHECK(bm_caps_key(&on, 0x62) == 0x62 && on == 1 && bm_caps_key(&on, 0xe2) == 0xff && on == 1);
        for (unsigned r = 0; r < 0x100; r++) if ((r & 0x7f) != 0x62) CHECK(bm_caps_key(&on, r) == r && on == 1);
        CHECK(bm_caps_key(&on, 0x62) == 0xe2 && on == 0 && bm_caps_key(&on, 0xe2) == 0xff && on == 0);
    }
    puts("caps lock: ok");
    return 0;
}

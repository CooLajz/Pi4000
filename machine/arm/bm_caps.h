/* bm_caps.h - Pi4000 v2.07 (issue #112): Caps Lock as on the Amiga's keyboard.
 *
 * There the key itself locks: the keyboard says "down" when its light goes on
 * and "up" when it goes off, at the next press. Letting go of it says nothing.
 * USB keyboards report it like any other key; passed on as it came, it was a
 * second Shift.
 * Plain C: tests/test_v207_caps.c. SPDX-License-Identifier: MIT */
#ifndef BM_CAPS_H
#define BM_CAPS_H
#define BM_CAPS_RAW 0x62u
/* raw: as the USB keyboard has it. What the Amiga gets, or 0xff: nothing */
static inline unsigned bm_caps_key(volatile int *on, unsigned raw)
{
    if ((raw & 0x7fu) != BM_CAPS_RAW) return raw;
    if (raw & 0x80u) return 0xffu;
    *on = !*on;
    return *on ? BM_CAPS_RAW : BM_CAPS_RAW | 0x80u;
}
#endif

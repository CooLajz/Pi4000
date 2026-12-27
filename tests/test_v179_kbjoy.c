/* v1.79 (issue #55): the keyboard joystick with a second button: arrows, fire
 * on Ctrl, button 2 on Alt, both sides; the old layouts as they were; what the
 * Amiga gets as keys; the setting in the .uae. SPDX-License-Identifier: MIT */
#include "bm_cfg_host.c"
#include "../machine/Emu68/src/frf_usb/native/frf_native_keyboard.c"
#include <assert.h>
#include <stdio.h>
void frf_vcia_guest_soft_reset_request(void) {}
void frf_vcia_osd_hotkey(void) {}
static unsigned D, F; static uint8_t out[64]; static int n;
void aga_virtual_kbjoy_set(unsigned d, unsigned f) { D = d; F = f; }
static void emit(void *c, uint8_t raw) { (void)c; out[n++] = raw; }
static struct frf_native_keyboard kb;
static void rep(uint8_t mod, uint8_t k0, uint8_t k1) { uint8_t r[8] = { mod, 0, k0, k1 }; n = 0; frf_native_keyboard_report(&kb, r, emit, 0); }
enum { LC = 1, LA = 4, RC = 0x10, RA = 0x40, UP = 0x52, RIGHT = 0x4F, C = 6, Q = 0x14 };
int main(void)
{
    bm_rctrl_ramiga = 0;
    bm_kbjoy_layout = 4;
    static const uint8_t c[2] = { LC, RC }, a[2] = { LA, RA };
    for (int i = 0; i < 2; i++) {
        rep(c[i], 0, 0); assert(F == 1 && n == 0);                       /* fire: no key for the Amiga */
        rep(c[i] | a[i], 0, 0); assert(F == 3 && n == 0);
        rep(a[i], RIGHT, 0); assert(F == 2 && D == 8 && n == 1);         /* jump to the right: the arrow is a key as before */
        rep(a[i], RIGHT, UP); assert(F == 2 && D == 9);
        rep(0, 0, 0); assert(!F && !D && n == 2 && out[0] & 0x80 && out[1] & 0x80);    /* and nothing stays held */
    }
    /* with another key they are keys: Ctrl+C, AltGr+Q, Ctrl+Alt+C */
    rep(LC, 0, 0); rep(LC, C, 0); assert(n == 2 && out[0] == 0x63 && out[1] == 0x33);
    rep(0, 0, 0); assert(n == 2);
    rep(RA, 0, 0); rep(RA, Q, 0); assert(n == 2 && out[0] == 0x65 && out[1] == 0x10);
    rep(RA, 0, 0); rep(0, 0, 0); assert(n == 1 && out[0] == 0xE5);
    rep(LC | LA, C, 0); assert(n == 3 && out[0] == 0x63 && out[1] == 0x64 && out[2] == 0x33);
    rep(LC | LA, RIGHT, C); assert(n == 1); rep(0, 0, 0); assert(n == 4);
    /* right Ctrl as the right Amiga key: a key, not fire */
    bm_rctrl_ramiga = 1; rep(RC, 0, 0); assert(F == 0 && n == 1); rep(0, 0, 0); assert(n == 1); rep(LC, 0, 0); assert(F == 1 && !n); rep(0, 0, 0); bm_rctrl_ramiga = 0;
    /* the others as before */
    bm_kbjoy_layout = 1; rep(LC, UP, 0); assert(F == 1 && D == 1 && n == 1); rep(0, 0, 0); assert(n == 1);
    rep(RC | LA | RA, 0, 0); assert(F == 0 && n == 3); rep(0, 0, 0); assert(n == 3);
    rep(LC, C, 0); assert(n == 2 && out[0] == 0x63); rep(0, 0, 0); assert(n == 2);
    bm_kbjoy_layout = 3; rep(LA, 0x1A, 0); assert(F == 1 && D == 1 && n == 1); rep(LA, Q, 0); assert(out[n - 2] == 0x64); rep(0, 0, 0); assert(n == 2);
    bm_kbjoy_layout = 2; rep(LC | LA, 0x60, 0x62); assert(F == 1 && D == 1 && n == 3); rep(0, 0, 0);
    bm_kbjoy_layout = 0; rep(LC | LA, UP, 0); assert(!F && !D && n == 3); rep(0, 0, 0);
    /* the .uae */
    assert(kbjoy_from_text("joyport1=kbd2\n") == 1 && kbjoy_from_text("a=1\n") == 1 && kbjoy_from_text("joyport1=joy0\n") == 0);
    assert(kbjoy_from_text("joyport1=kbd2\njoyport1_fire2=alt\n") == 4 && kbjoy_from_text("joyport1_fire2=alt\njoyport1=kbd2\n") == 4);
    assert(kbjoy_from_text("joyport1=kbd2\njoyport1_fire2=none\n") == 1 && kbjoy_from_text("joyport1=kbd1\njoyport1_fire2=alt\n") == 2);
    puts("keyboard joystick: ok");
    return 0;
}

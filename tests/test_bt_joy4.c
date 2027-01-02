/* Pi4000 v2.09 (issue #121): Bluetooth controllers and the 4 player adapter
 * (bm_joy4.h): off, all of them are one player; on, each is one, after those on
 * USB. The real bm_bt.c. SPDX-License-Identifier: GPL-2.0-only */
#include <stdint.h>
static uint64_t now_ms(void);
static int tx(const uint8_t *b, int n);
#include "bm_bt_host.c"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static unsigned joy[4], fire[4], firsts;
static uint64_t ms = 100000;
static uint64_t now_ms(void) { return ms; }
volatile int bm_pad_port1, bm_gpio_joy_mode, bm_joy4;
uint32_t bm_pad_setup(uint32_t k, int kind, int first, uint32_t raw, uint16_t *j) { firsts += first; return raw; }
uint32_t bm_pad_map(uint32_t raw, int f, int *u, int *a) { *u = *a = 0; return raw; }
void aga_virtual_joy_set(int p, uint16_t j, int f) { joy[p] = j; fire[p] = f; }
void aga_virtual_pad_buttons(int p, uint32_t b) { }
void aga_virtual_pad_auto(int p, int h) { }
void bm_log_ev(int a, int b, int c, uint32_t d) { }
int bm_fat_find(const char *p, bm_file_t *f) { return 0; }
int bm_fat_rewrite(bm_file_t *f, const void *d, uint32_t n) { return 0; }
int bm_fat_create(const char *d, const char *n, int s, bm_file_t *f) { return 0; }
int bm_fat_read(const bm_file_t *f, void *d, uint32_t n) { return 0; }
int bm_dat_dir(void) { return 0; }
void emu68_serial_off(void) { }
int aga_fw_gpio_out(uint32_t g, uint32_t v) { return 0; }
int aga_fw_gpio_set(uint32_t g, uint32_t v) { return 0; }
uint32_t aga_fw_clock(uint32_t c) { return 0; }
static int tx(const uint8_t *b, int n) { if (b[0] == 2) acl_credits++; return 0; }
static void ev(uint8_t code, const uint8_t *p, int n) { uint8_t e[260] = { code, (uint8_t)n }; memcpy(e + 2, p, (size_t)n); on_event(e, n + 2); }
static unsigned usb;
unsigned bm_usb_pad_mask(void) { return usb; }
static void hold(int i, uint32_t w) { conns[i].want = w; pad_cur = &conns[i]; pad_out(); }
static void later(void) { ms += 100; for (int i = 0; i < MAXCONN; i++) if (pv[i].shown) { pad_out(); break; } }
#define IS(a, b, c, d) assert(fire[1] == a && fire[0] == b && fire[2] == c && fire[3] == d)
int main(void)
{
    for (int i = 0; i < 4; i++) { conns[i].used = 1; strcpy(conns[i].name, "Pad"); }
    /* off: one player, whoever presses */
    for (int i = 0; i < 4; i++) { hold(i, 1); IS(1, 0, 0, 0); hold(i, 0); later(); IS(0, 0, 0, 0); }
    hold(0, 1 | D_L); hold(1, D_R); assert(joy[1]);
    /* switched on meanwhile: each in its own place */
    bm_joy4 = 1; hold(0, 1); assert(fire[1] && joy[0] == 3 && !joy[1]);
    for (int i = 0; i < 4; i++) hold(i, 1);
    IS(1, 1, 1, 1);
    hold(2, 0); later(); IS(1, 1, 0, 1);
    /* the first is gone: nobody is left pressing, and the others move up */
    conns[0].used = 0; conns[0].want = 0; pad_cur = 0; pad_out(); later(); pad_out();
    IS(1, 0, 1, 0);                                          /* 1 (holds), 2 (not), 3 (holds) */
    /* gone while it held: what it pressed must not be taken from the one that moved up */
    conns[0].used = 1; conns[0].want = 1; pad_out(); later(); assert(fire[1] && fire[0]); conns[0].used = 0; conns[0].want = 0; pad_out(); assert(fire[1]);
    for (int i = 0; i < 5; i++) { later(); assert(fire[1] && !fire[0] && fire[2]); }
    /* two USB controllers come: Bluetooth is players 3 and 4, and the last has no place */
    usb = 3; fire[1] = fire[0] = 0; pad_out(); later();
    IS(0, 0, 1, 0);
    hold(2, 1); IS(0, 0, 1, 1);
    firsts = 0; hold(1, 3); assert(!firsts);                 /* not the one that works the menu */
    /* an audio device is no player */
    usb = 0; conns[1].audio = 1; conns[1].want = 0; pad_out(); later(); IS(1, 1, 0, 0);
    /* off again: one player */
    bm_joy4 = 0; pad_out(); later(); assert(fire[1] && !fire[0] && !fire[2] && !fire[3]);
    puts("ok");
    return 0;
}

#include <assert.h>
#include <stdint.h>
#include <string.h>

/* v2.08, issue #113: gpiojoypins= - what is taken and what is refused, and the
   RetroPie pins on a Pi 4/400 (BCM2711) from the setting to the Amiga's port.
   With -DAGA_PI5 (tests/test_v208_gpiopins_rp1.c) the same on a made-up RP1. */
#define BM_GPIO_JOY_HOST_TEST
static uint64_t clock_ticks;
static uint64_t ticks(void) { return clock_ticks; }
static uint64_t timer_hz(void) { return 54000000; }
static uint32_t levels = UINT32_MAX, writes;
#ifdef AGA_PI5
#define RP1 0x9000000000ul
static uint32_t pad[28], ctl[28], oe = UINT32_MAX;
static uintptr_t rp1_at = RP1;
uintptr_t bm_rp1_base(void) { return rp1_at; }
static uint32_t *reg(uintptr_t a)
{
    a -= RP1;
    if (a >= 0xf0004u && a < 0xf0004u + 28 * 4) { assert(!(a & 3)); return &pad[(a - 0xf0004u) / 4]; }
    assert(a >= 0xd0004u && a < 0xd0004u + 28 * 8 && (a & 7) == 4);
    return &ctl[(a - 0xd0004u) / 8];
}
static uint32_t rd32le(uintptr_t a) { return a == RP1 + 0xe0008u ? levels : *reg(a); }
static void gpio_write(uintptr_t a, uint32_t v) { ++writes; if (a == RP1 + 0xe3004u) oe &= ~v; else *reg(a) = v; }
static void fresh(void) { for (int i = 0; i < 28; i++) { pad[i] = 0x16u | 1u << 2; ctl[i] = 0x3f09fu; } oe = UINT32_MAX; }
static int is_input(unsigned p)
{
    return ctl[p] == ((0x3f09fu & ~0x3f01fu) | 5u) && (pad[p] & 0xceu) == 0xcau && !(oe >> p & 1);
}
#else
static uint32_t regs[64];
static uint32_t rd32le(uintptr_t a) { return a == 0xf2200034u ? levels : regs[(a - 0xf2200000u) / 4]; }
static void gpio_write(uintptr_t a, uint32_t v) { ++writes; regs[(a - 0xf2200000u) / 4] = v; }
static void fresh(void) { for (int i = 0; i < 64; i++) regs[i] = UINT32_MAX; }
static int is_input(unsigned p)
{
    return !(regs[p / 10] >> (3 * (p % 10)) & 7) && (regs[0xe4 / 4 + p / 16] >> (2 * (p % 16)) & 3) == 1;
}
#endif
static uint16_t joy[2];
static int fire_state[2];
static void aga_virtual_joy_set(int port, uint16_t data, int fire) { joy[port] = data; fire_state[port] = fire; }
volatile int bm_gpio_joy_mode, bm_joy4;
volatile int bm_led_pin[4] = { 10, 11, -1, -1 };
#include "bm_gpio_joy.c"

static int same(struct bm_joy_pins p, int u, int d, int l, int r, int f)
{ return p.up == u && p.down == d && p.left == l && p.right == r && p.fire == f; }

int main(void)
{
    struct bm_joy_pins p[2];
    const char *bmc[] = { "", "bmc64", "BMC64" };
    for (int i = 0; i < 3; i++)
        assert(!bm_gpio_pins(bmc[i], 2, p) && same(p[0], 17, 18, 27, 22, 23) && same(p[1], 5, 6, 12, 13, 19));
    assert(!bm_gpio_pins("RetroPie", 2, p) && same(p[0], 4, 7, 8, 9, 10) && same(p[1], 15, 17, 18, 22, 23));
    assert(!bm_gpio_pins("2,3,4,26,27", 1, p) && same(p[0], 2, 3, 4, 26, 27));
    assert(!bm_gpio_pins(" 4, 7 ,8,9,10 / 15,17,18,22,23 ", 2, p) && same(p[0], 4, 7, 8, 9, 10) && same(p[1], 15, 17, 18, 22, 23));
    static const struct { const char *s; int n, want; } bad[] = {
        { "retro", 1, BM_JOYP_WORD }, { "bmc64x", 1, BM_JOYP_WORD }, { "4,7,8,9", 1, BM_JOYP_WORD }, { "4,7,8,9,", 1, BM_JOYP_WORD },
        { "4,7,8,9,10,11", 1, BM_JOYP_WORD }, { "4,7,8,9,10/", 1, BM_JOYP_WORD }, { "4,7,8,9,10/5", 2, BM_JOYP_WORD }, { "4/7,8,9,10", 1, BM_JOYP_WORD },
        { "4,7,8,9,10/15,17,18,22,23,24", 2, BM_JOYP_WORD }, { "4,7,8,9,10/15,17,18,22,23,", 2, BM_JOYP_WORD }, { "4,,8,9,10", 1, BM_JOYP_WORD }, { "-4,7,8,9,10", 1, BM_JOYP_WORD },
        { "4,7,8,9,28", 1, BM_JOYP_RANGE }, { "1,7,8,9,10", 1, BM_JOYP_RANGE }, { "4,7,8,9,999", 1, BM_JOYP_RANGE }, { "4,7,8,9,1000", 1, BM_JOYP_RANGE },
        { "4,7,8,9,4", 1, BM_JOYP_TWICE }, { "4,7,8,9,10/10,17,18,22,23", 2, BM_JOYP_TWICE }, { "4,7,8,9,10", 2, BM_JOYP_SECOND },
    };
    for (unsigned i = 0; i < sizeof bad / sizeof bad[0]; i++) assert(bm_gpio_pins(bad[i].s, bad[i].n, p) == bad[i].want);

    /* a mistake in the line: no pin is touched */
    fresh();
    strcpy(bm_gpio_joy_pins, "4,7,8,9,4"); bm_gpio_joy_req = 1;
    bm_gpio_joy_service();
    clock_ticks += 54000; bm_gpio_joy_service();
    assert(!writes && !bm_gpio_joy_mode && !nsticks);
    nsticks = -1;
#ifdef AGA_PI5
    rp1_at = 0; strcpy(bm_gpio_joy_pins, "retropie");    /* no RP1: nothing either */
    bm_gpio_joy_service();
    assert(!writes && !bm_gpio_joy_mode && !nsticks);
    nsticks = -1; rp1_at = RP1;
#endif

    strcpy(bm_gpio_joy_pins, "retropie"); bm_gpio_joy_req = 2;
    bm_gpio_joy_service();
    assert(bm_gpio_joy_mode == 2 && bm_led_pin[0] == -1 && bm_led_pin[1] == 11);
    const unsigned pin[10] = { 4, 7, 8, 9, 10, 15, 17, 18, 22, 23 };
    for (unsigned g = 2; g < 28; g++) {
        int ours = 0;
        for (int i = 0; i < 10; i++) ours |= pin[i] == g;
        assert(is_input(g) == ours);
    }
    const uint16_t one[5] = { 0x100, 0x001, 0x300, 0x003, 0 };
    for (int i = 0; i < 10; i++) {
        levels = ~(1u << pin[i]);
        clock_ticks += 54000; bm_gpio_joy_service();
        int port = i < 5;                                  /* stick 1 is port 2 (index 1) */
        assert(joy[port] == one[i % 5] && fire_state[port] == (i % 5 == 4) && !joy[!port] && !fire_state[!port]);
    }
    return 0;
}

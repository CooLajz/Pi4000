/* bm_gpio_joy.c - Pi4000 v1.57: one or two Atari/Commodore DB9 joysticks on
 * the GPIO pins of a Pi 4 / Pi 400, wired like BMC64's GPIO Config 1
 * (contributed by mcgurk, PR #33, docs/GPIO_ATARI.md).
 *
 * Off unless bm-amiga.ini says gpiojoy=1 (one stick: Amiga port 2) or
 * gpiojoy=2 (two sticks: port 2 and port 1, port 1 shared with the USB mouse,
 * bm_port1.h). Off, no pin is touched and nothing else changes. All state
 * belongs to core 2: one GPLEV0 read a millisecond, only changes published.
 * v2.08: other pins (gpiojoypins=, issue #113), and the Pi 500 and Pi 5, where
 * the same 40 pins hang on the RP1 chip.
 */
#include "bm_gpio_joy.h"
#ifndef BM_GPIO_JOY_HOST_TEST
#include <support.h>
#include "aga_glue.h"

static uint64_t ticks(void)
{
    uint64_t t;
    __asm__ volatile("mrs %0, cntvct_el0" : "=r"(t));
    return t;
}

static uint64_t timer_hz(void)
{
    uint64_t f;
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(f));
    return f;
}

static void gpio_write(uintptr_t reg, uint32_t value)
{
    wr32le(reg, value);
    __asm__ volatile("dsb sy" ::: "memory");
}
#endif

/* Emu68 /soc device mapping, same GPIO base as bm_bt.c. */
#define GPIO_BASE_VA 0xf2200000ul
#define GPFSEL(n) (GPIO_BASE_VA + 4u * (n))
#define GPLEV0    (GPIO_BASE_VA + 0x34)
#define PULL(n)   (GPIO_BASE_VA + 0xe4 + 4u * (n))

/* Up, down, left, right, fire. Amiga port index is 1 - connector index. */
static struct bm_joy_pins sticks[2];
char bm_gpio_joy_pins[64];             /* bm-amiga.ini gpiojoypins= (bm_cfg.c) */

volatile int bm_gpio_joy_req;          /* bm-amiga.ini gpiojoy= (bm_cfg.c): 0, 1, 2 */
extern volatile int bm_gpio_joy_mode;  /* aga_glue.c: what is running, set here once */
extern volatile int bm_led_pin[4];     /* bm_led.c */

static int nsticks = -1;               /* -1: not looked at yet */
static uint64_t period, deadline;
static struct bm_joy_state last[2];

#ifndef AGA_PI5
static void configure(uintptr_t reg, uint32_t mask, uint32_t bits)
{
    if (!mask) return;
    uint32_t old = rd32le(reg);
    uint32_t value = (old & ~mask) | bits;
    if (value != old) gpio_write(reg, value);
}
#endif

static int stick_pin(int n, int pin)
{
    for (int i = 0; i < n; ++i) {
        const struct bm_joy_pins p = sticks[i];
        if (pin == p.up || pin == p.down || pin == p.left || pin == p.right || pin == p.fire)
            return 1;
    }
    return 0;
}

#ifdef AGA_PI5
/* The RP1's first bank (GPIO 0-27), as in its data sheet and in Linux's
   pinctrl-rp1: a plain input (function 5) with pull-up; the level from RIO. */
extern uintptr_t bm_rp1_base(void);                       /* pi500_xhci.h; 0: not found */
static uintptr_t rp1;
#define GPIO_LEVELS (rp1 + 0xe0008u)
static int pins_up(uint32_t mask)
{
    rp1 = bm_rp1_base();
    if (!rp1) return -1;
    gpio_write(rp1 + 0xe3004u, mask);                     /* RIO: output off */
    for (unsigned p = 0; p < 28; ++p) {
        if (!(mask >> p & 1u)) continue;
        const uintptr_t pad = rp1 + 0xf0004u + 4u * p, ctl = rp1 + 0xd0004u + 8u * p;
        /* output driver off, input on, pull-up on, pull-down off, Schmitt trigger on */
        gpio_write(pad, (rd32le(pad) & ~(1u << 2)) | 1u << 7 | 1u << 6 | 1u << 3 | 1u << 1);
        gpio_write(ctl, (rd32le(ctl) & ~0x3f01fu) | 5u);   /* function RIO, no overrides */
    }
    return 0;
}
#else
#define GPIO_LEVELS GPLEV0
static int pins_up(uint32_t mask)
{
    uint32_t funcs[3] = {0}, pulls[2] = {0};
    for (unsigned pin = 0; pin < 28; ++pin) {
        if (!(mask >> pin & 1u)) continue;
        funcs[pin / 10] |= 7u << (3 * (pin % 10));
        pulls[pin / 16] |= 1u << (2 * (pin % 16));
    }
    for (unsigned i = 0; i < 3; ++i) configure(GPFSEL(i), funcs[i], 0);
    /* BCM2711: 01 selects pull-up in each two-bit field. */
    for (unsigned i = 0; i < 2; ++i)
        configure(PULL(i), pulls[i] | (pulls[i] << 1), pulls[i]);
    return 0;
}
#endif

void bm_gpio_joy_init(void)
{
    int n = bm_gpio_joy_req;
    if (n < 0 || n > 2) n = 0;
    nsticks = n;
    if (!n) return;
    int bad = bm_gpio_pins(bm_gpio_joy_pins, n, sticks);
    if (bad) {
        /* not BMC64's instead: on another adapter a pin may be tied to ground or 3.3 V */
        nsticks = 0;
#ifndef BM_GPIO_JOY_HOST_TEST
        static const char *const why[] = { "", "not bmc64, retropie or 5 numbers a stick (up,down,left,right,fire/...)",
            "only GPIO 2 to 27", "a pin is there twice", "gpiojoy=2 needs the second stick's 5 numbers after a /" };
        kprintf("[JOY] gpiojoypins=%s: %s - GPIO joysticks stay off\n", bm_gpio_joy_pins, why[bad]);
#endif
        return;
    }
    /* An LED on a joystick pin would drive the line the switch pulls to
       ground: that LED stays off. Runs before bm_led_service sets its pins. */
    static const char *const nm[4] = { "power", "drives", "WLAN", "floppy" };
    for (int i = 0; i < 4; ++i)
        if (bm_led_pin[i] >= 0 && stick_pin(n, bm_led_pin[i])) {
#ifndef BM_GPIO_JOY_HOST_TEST
            kprintf("[JOY] LED %s on GPIO %d is a joystick pin - LED left off\n", nm[i], bm_led_pin[i]);
#else
            (void)nm;
#endif
            bm_led_pin[i] = -1;
        }
    uint32_t mask = 0;
    for (int i = 0; i < n; ++i) {
        struct bm_joy_pins p = sticks[i];
        mask |= 1u << p.up | 1u << p.down | 1u << p.left | 1u << p.right | 1u << p.fire;
        last[i].joydat = 0;
        last[i].fire = -1;  /* publish even if the first sample is neutral */
    }
    if (pins_up(mask)) {
        nsticks = 0;
#ifndef BM_GPIO_JOY_HOST_TEST
        kprintf("[JOY] the RP1 was not found - no GPIO joysticks\n");
#endif
        return;
    }
    period = timer_hz() / 1000;
    deadline = ticks() + period;
    __atomic_store_n(&bm_gpio_joy_mode, n, __ATOMIC_RELEASE);
#ifndef BM_GPIO_JOY_HOST_TEST
    kprintf("[JOY] %d GPIO joystick%s: stick 1 -> port 2%s\n",
            n, n == 2 ? "s" : "", n == 2 ? ", stick 2 -> port 1 with the mouse" : "");
    for (int i = 0; i < n; ++i)
        kprintf("[JOY]   stick %d: up %d, down %d, left %d, right %d, fire %d\n", i + 1,
                sticks[i].up, sticks[i].down, sticks[i].left, sticks[i].right, sticks[i].fire);
#endif
}

void bm_gpio_joy_service(void)
{
    if (nsticks < 0) bm_gpio_joy_init();
    if (!nsticks) return;
    uint64_t now = ticks();
    if (now < deadline) return;
    deadline += period;
    if (now >= deadline) deadline = now + period;  /* skip missed polls after I/O */

    const uint32_t levels = rd32le(GPIO_LEVELS);
    for (int i = 0; i < nsticks; ++i) {
        struct bm_joy_state s = bm_gpio_decode(levels, sticks[i]);
        if (s.joydat == last[i].joydat && s.fire == last[i].fire) continue;
        aga_virtual_joy_set(1 - i, s.joydat, s.fire);
        last[i] = s;
    }
}

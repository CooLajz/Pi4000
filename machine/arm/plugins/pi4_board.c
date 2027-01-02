/* Run on core 2 after joystick and LED configuration. No pin changes.
 * SPDX-License-Identifier: MIT */
#include "pi4_board.h"
#include "pi4_i2c.h"
#include "bm_gpio_joy.h"

extern int frf_mbox_property(uint32_t *, uint32_t, int, uint32_t);
extern uintptr_t mmu_virt2phys(uintptr_t);
extern volatile int bm_led_pin[4], bm_gpio_joy_mode, bm_gpio_joy_req;
extern char bm_gpio_joy_pins[64];

static uint32_t le(uint32_t n)
{
#ifdef __AARCH64EB__
    return __builtin_bswap32(n);
#else
    return n;
#endif
}

int p4_pi4_sample(p4_sample *sample)
{
    /* A private buffer and the existing shared mailbox lock. Skip a busy
     * mailbox. Never wait for another core or use the menu's scratch space. */
    uint32_t b[] = {
        le(16 * 4), 0,
        le(0x10002), le(4), 0, 0,
        le(0x30006), le(8), 0, 0, 0,
        le(0x30046), le(4), 0, 0, 0
    };
    *sample = (p4_sample){0};
    if (frf_mbox_property(b, sizeof b, 0, 3) || le(b[1]) != 0x80000000u ||
        le(b[4]) != 0x80000004u || le(b[8]) != 0x80000008u ||
        le(b[13]) != 0x80000004u || b[9] || !b[10] || le(b[10]) > 120000) return 0;
    *sample = (p4_sample){le(b[5]), le(b[10]), le(b[14])};
    return 1;
}

int p4_pi4_inventory(p4_board *board, uint32_t revision)
{
    *board = (p4_board){0};
    if (!p4_pi4b(revision) || mmu_virt2phys(0xf2200000ul) != 0xfe200000ul ||
        mmu_virt2phys(0xf2804000ul) != 0xfe804000ul) return 0;
    uint32_t used = (1u << 14) | (1u << 15);
    for (unsigned i = 0; i < 4; ++i) {
        int pin = bm_led_pin[i];
        if (pin >= 2 && pin <= 27) used |= 1u << pin;
    }
    int count = __atomic_load_n(&bm_gpio_joy_mode, __ATOMIC_ACQUIRE);
    if (count < 0 || count > 2 || count != bm_gpio_joy_req) return 0;
    if (count) {
        struct bm_joy_pins sticks[2];
        if (bm_gpio_pins(bm_gpio_joy_pins, count, sticks) != BM_JOYP_OK) return 0;
        for (int i = 0; i < count; ++i) {
            struct bm_joy_pins p = sticks[i];
            used |= (1u << p.up) | (1u << p.down) | (1u << p.left) |
                    (1u << p.right) | (1u << p.fire);
        }
    }
    board->header = 0x0ffffffcu;
    board->occupied = used;
    board->bus[1].kind = P4_I2C;
    board->bus[1].pins = P4_SDA_SCL;
    return 1;
}

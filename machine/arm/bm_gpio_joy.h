#ifndef BM_GPIO_JOY_H
#define BM_GPIO_JOY_H
#include <stdint.h>

void bm_gpio_joy_init(void);
void bm_gpio_joy_service(void);

/* BCM numbers in Up, Down, Left, Right, Fire order. */
struct bm_joy_pins {
    uint8_t up, down, left, right, fire;
};

/* v2.08 (issue #113): gpiojoypins= in bm-amiga.ini: bmc64 (or nothing), retropie
   (db9_gpio_rpi's pins, e.g. the RaspberryPi400-GPIO-DB9 board), or the BCM
   numbers up,down,left,right,fire of stick 1, then after a / those of stick 2.
   0 and both sticks in p, or why not (p is BMC64's then). */
enum { BM_JOYP_OK, BM_JOYP_WORD, BM_JOYP_RANGE, BM_JOYP_TWICE, BM_JOYP_SECOND };
static inline int bm_gpio_word(const char *s, const char *w)
{
    for (; *w; s++, w++) if ((*s | 0x20) != *w && *s != *w) return 0;
    return !*s;
}
static inline int bm_gpio_pins(const char *s, int n, struct bm_joy_pins p[2])
{
    static const struct bm_joy_pins known[2][2] = {
        { {17, 18, 27, 22, 23}, {5, 6, 12, 13, 19} },     /* BMC64, GPIO Config 1 */
        { {4, 7, 8, 9, 10}, {15, 17, 18, 22, 23} },       /* RetroPie, db9_gpio_rpi */
    };
    p[0] = known[0][0]; p[1] = known[0][1];
    if (!*s || bm_gpio_word(s, "bmc64")) return BM_JOYP_OK;
    if (bm_gpio_word(s, "retropie")) { p[0] = known[1][0]; p[1] = known[1][1]; return BM_JOYP_OK; }
    uint8_t v[10];
    uint32_t seen = 0;
    int k = 0;
    for (;;) {                                            /* after a , or / a number has to follow */
        unsigned x = 0, digits = 0;
        while (*s == ' ') s++;
        while (*s >= '0' && *s <= '9' && digits < 3) { x = x * 10 + (unsigned)(*s++ - '0'); digits++; }
        while (*s == ' ') s++;
        if (!digits) return BM_JOYP_WORD;
        if (x < 2 || x > 27) return BM_JOYP_RANGE;        /* 0 and 1 belong to an add-on board's memory */
        if (seen >> x & 1) return BM_JOYP_TWICE;
        seen |= 1u << x;
        v[k++] = (uint8_t)x;
        if (!*s) break;
        if (*s != (k == 5 ? '/' : ',') || k == 10) return BM_JOYP_WORD;
        s++;
    }
    if (k != 5 && k != 10) return BM_JOYP_WORD;
    if (n == 2 && k == 5) return BM_JOYP_SECOND;
    p[0] = (struct bm_joy_pins){ v[0], v[1], v[2], v[3], v[4] };
    if (k == 10) p[1] = (struct bm_joy_pins){ v[5], v[6], v[7], v[8], v[9] };
    return BM_JOYP_OK;
}

struct bm_joy_state {
    uint16_t joydat;
    int fire;
};

static inline struct bm_joy_state bm_gpio_decode(uint32_t levels, struct bm_joy_pins pins)
{
    uint32_t pressed = ~levels;
    unsigned u = (pressed >> pins.up) & 1u, d = (pressed >> pins.down) & 1u;
    unsigned l = (pressed >> pins.left) & 1u, r = (pressed >> pins.right) & 1u;
    /* Inverse of joy1_with_keys() in aga_glue.c. */
    return (struct bm_joy_state){
        (uint16_t)((l << 9) | ((l ^ u) << 8) | (r << 1) | (r ^ d)),
        (int)((pressed >> pins.fire) & 1u)
    };
}
#endif

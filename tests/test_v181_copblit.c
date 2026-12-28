/* Pi4000 v1.81: how long a blit lasts (issue #58, Virtual Dreams - Absolute
 * Inebriation). The demo draws whole frames of lines and fills from its copper
 * list. A blit the copper starts ends on the beam, to the colour clock, whoever
 * runs the beam and however fast; one the 68k starts waits for the host's
 * clock. A line takes 4 colour clocks a pixel, 6 with the B channel.
 */
#include <stdio.h>
#include <string.h>
#include "aga/chipset.h"

static uint8_t chip[2u << 20];
static uint32_t at;
static int bad;
static void put(unsigned a, unsigned b) { chip[at] = a >> 8; chip[at + 1] = a; chip[at + 2] = b >> 8; chip[at + 3] = b; at += 4; }
static void check(const char *what, long got, long lo, long hi)
{
    int ok = got >= lo && got <= hi;
    printf("  %s %s: %ld, expected %ld", ok ? "ok    " : "FAILED", what, got, lo);
    if (hi != lo) printf(" to %ld", hi);
    printf("\n"); bad += !ok;
}
static aga_t *machine(void)
{
    aga_config_t cfg = { .ntsc = 0, .blit_immediate = 0, .collisions = 0, .render = 1 };
    aga_t *a = aga_create(chip, sizeof chip, &cfg);
    aga_set_ecs(a, 1); aga_reset(a);
    memset(chip, 0, 0x20000);
    aga_write(a, 0x96, 0x82C0, 2);                       /* DMA: copper and blitter */
    return a;
}
static int busy(aga_t *a) { return (aga_read(a, 0x02, 2) >> 14) & 1; }

/* a blit from the copper list: the colour clocks it is busy */
static long from_copper(unsigned con0, unsigned con1, unsigned size, int *host)
{
    aga_t *a = machine();
    at = 0x1000; put(0x4001, 0xFFFE);
    put(0x040, con0); put(0x042, con1); put(0x044, 0xFFFF); put(0x046, 0xFFFF);
    put(0x060, 40); put(0x066, 40); put(0x048, 1); put(0x04A, 0); put(0x054, 1); put(0x056, 0); put(0x058, size);
    put(0xFFFF, 0xFFFE);
    aga_write(a, 0x2E, 2, 2);                            /* COPCON: the copper may */
    aga_write(a, 0x80, 0, 2); aga_write(a, 0x82, 0x1000, 2); aga_write(a, 0x88, 0, 2);
    long n = 0; int seen = 0; *host = 0;
    for (long i = 0; i < 313L * 227 * 3; i++) {
        aga_run_cycles(a, 1);
        if (busy(a)) { seen = 1; n++; *host |= aga_blit_host_timed(a); }
        else if (seen) break;
    }
    aga_destroy(a);
    return n;
}
static uint32_t from_cpu(unsigned con0, unsigned con1, unsigned size, int *still, int *host)
{
    aga_t *a = machine();
    aga_write(a, 0x40, con0, 2); aga_write(a, 0x42, con1, 2); aga_write(a, 0x54, 1, 2); aga_write(a, 0x56, 0, 2);
    aga_write(a, 0x48, 1, 2); aga_write(a, 0x4A, 0, 2);
    aga_write(a, 0x58, size, 2);
    uint32_t d = aga_blit_duration(a);
    *host = aga_blit_host_timed(a);
    for (int i = 0; i < 313; i++) aga_run_line(a);       /* the beam alone does not end it ... */
    *still = busy(a);
    aga_blit_complete(a);                                /* ... the host does */
    *still = *still && !busy(a);
    aga_destroy(a);
    return d;
}
int main(void)
{
    int h, s;
    unsigned line = 100 << 6 | 2, block = 50 << 6 | 10;
    check("copper: a line of 100 pixels", from_copper(0x0B5A, 1, line, &h), 402, 406); check("... not for the host to time", h, 0, 0);
    check("copper: the same with a texture (B)", from_copper(0x0F5A, 1, line, &h), 602, 606);
    check("copper: clearing 10 x 50 words", from_copper(0x0100, 0, block, &h), 1002, 1006);
    check("copper: filling them (A, D)", from_copper(0x09F0, 0x12, block, &h), 1502, 1506);
    check("68k: a line of 100 pixels", from_cpu(0x0B5A, 1, line, &s, &h), 404, 404);
    check("... for the host to time", h, 1, 1); check("... which ends it", s, 1, 1);
    printf(bad ? "FAILED\n" : "PASSED\n");
    return bad != 0;
}

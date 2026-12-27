/* Pi4000 v1.81: when the copper's SKIP compares (issue #58, TEK - Rampage).
 *
 * The demo repeats a line of its copper list with COPJMP and leaves the loop
 * with a SKIP it reads at the end of a line. SKIP compares only while the next
 * instruction is fetched, and by then the beam is on the next line. Compared
 * at once, the loop ran a line too long, the WAIT after it never came true
 * and the demo stood still.
 */
#include <stdio.h>
#include <string.h>
#include "aga/chipset.h"

static uint8_t chip[2u << 20];
static uint32_t at;
static int bad;
static void put(unsigned a, unsigned b) { chip[at] = a >> 8; chip[at + 1] = a; chip[at + 2] = b >> 8; chip[at + 3] = b; at += 4; }

/* the line on which COLOR01 is written once the loop is left, -1: never */
static int leaves(int moves, unsigned skip, unsigned mask)
{
    aga_config_t cfg = { .ntsc = 0, .blit_immediate = 0, .collisions = 0, .render = 1 };
    aga_t *a = aga_create(chip, sizeof chip, &cfg);
    aga_set_ecs(a, 1); aga_reset(a);
    memset(chip, 0, 0x4000);
    at = 0x1000; put(0x8001, 0xFFFE); put(0x08A, 0);
    at = 0x2000; put(0x8033, 0x80FE);
    for (int i = 0; i < moves; i++) put(0x102, 0);
    put(skip, mask); put(0x08A, 0); put(0x182, 0x0F0); put(0xFFFF, 0xFFFE);
    aga_write(a, 0x80, 0, 2); aga_write(a, 0x82, 0x1000, 2);
    aga_write(a, 0x84, 0, 2); aga_write(a, 0x86, 0x2000, 2);
    aga_write(a, 0x182, 0, 2);
    aga_write(a, 0x96, 0x8280, 2); aga_write(a, 0x88, 0, 2);
    int line = -1;
    for (int i = 0; i < 700 && line < 0; i++) {
        int v = aga_get_vpos(a);
        aga_run_line(a);
        if (aga_peek_color(a, 1)) line = v;
    }
    aga_destroy(a);
    return line;
}
static void check(const char *what, int got, int want)
{
    printf("  %s %s: line %d, expected %d\n", got == want ? "ok    " : "FAILED", what, got, want);
    bad += got != want;
}
int main(void)
{
    /* 42 MOVEs from $36 on: SKIP is read at $DE and $E0, compared on the next line */
    check("SKIP at the end of a line, line $87", leaves(42, 0x8701, 0xFFFF), 0x87);
    check("... line $FF, the last a WAIT can name", leaves(42, 0xFF01, 0xFFFF), 0xFF);
    /* a short line: compared well inside its own line */
    check("SKIP inside a line", leaves(10, 0x8701, 0xFFFF), 0x87);
    /* and with a position it only passes at the end of the line before */
    check("position $E0 of line $87", leaves(42, 0x87E1, 0xFFFF), 0x88);
    printf(bad ? "FAILED\n" : "PASSED\n");
    return bad != 0;
}

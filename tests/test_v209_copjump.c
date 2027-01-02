/* Pi4000 v2.09: how long a COPJMP written by the copper takes (issue #116,
 * Virtual Dreams - Chaosland).
 *
 * The demo jumps twice on every line, loads 32 colours in between and has 5
 * bitplanes on: that uses every slot of the line. When a bitplane had the slot
 * right after a COPJMP our copper needed one slot too many, fell behind line
 * by line and the picture came apart. Here the same list for 200 lines: the
 * last colour of each line has to be written before the next line begins it.
 */
#include <stdio.h>
#include <string.h>
#include "aga/chipset.h"

static uint8_t chip[2u << 20];
static uint32_t at;
static int bad;
static void put(unsigned a, unsigned b) { chip[at] = a >> 8; chip[at + 1] = a; chip[at + 2] = b >> 8; chip[at + 3] = b; at += 4; }

enum { LINES = 200, FIRST = 0x2C, LIST = 0x10000, COLS = 0x20000, COLSZ = 0x90 };

/* `planes` bitplanes: how many of the lines end on their own colours */
static int lines_in_time(int planes, int aga_denise)
{
    aga_config_t cfg = { .ntsc = 0, .blit_immediate = 0, .collisions = 0, .render = 1 };
    aga_t *a = aga_create(chip, sizeof chip, &cfg);
    aga_set_ecs(a, !aga_denise); aga_reset(a);
    memset(chip, 0, 0x60000);
    for (int i = 0; i < LINES; i++) {
        uint32_t next = LIST + (i + 1) * 40, cols = COLS + i * COLSZ;
        at = LIST + i * 40;
        put((((FIRST + i - 1) & 0xFF) << 8) | 0xDD, 0xFFFE);           /* the end of the line before */
        for (int p = 0; p < 5; p++) put(0xE2 + p * 4, 0x0000);
        put(0x082, next & 0xFFFF); put(0x084, cols >> 16); put(0x086, cols & 0xFFFF);
        put(0x08A, 0);
        at = cols;
        for (int c = 0; c < 32; c++) put(0x180 + c * 2, c == 31 ? i + 1 : 0);
        put(0x088, 0);
    }
    at = LIST + LINES * 40; put(0xFFFF, 0xFFFE);
    aga_write(a, 0x08E, 0x1C71, 2); aga_write(a, 0x090, 0x3CE1, 2);
    aga_write(a, 0x092, 0x0028, 2); aga_write(a, 0x094, 0x00D0, 2);
    aga_write(a, 0x100, planes << 12 | 0x200, 2);
    for (int p = 0; p < 5; p++) aga_write(a, 0xE0 + p * 4, 5, 2);
    aga_write(a, 0x80, LIST >> 16, 2); aga_write(a, 0x82, LIST & 0xFFFF, 2);
    aga_write(a, 0x96, 0x83C0, 2);
    int good = 0;
    /* the list moves COP1LC along: started by hand, as the demo does every frame */
    aga_write(a, 0x88, 0, 2);
    while (aga_get_vpos(a) < FIRST) aga_run_line(a);
    for (int i = 0; i < LINES && i + FIRST < 0x100; i++) {
        /* up to $D8 of this line: all of its colours are in, and the next
           line's list has not begun */
        aga_run_cycles(a, 0xD8);
        uint32_t c = aga_peek_color(a, 31), w = (uint32_t)(i + 1);
        w = ((w >> 8 & 15) * 0x11) << 16 | ((w >> 4 & 15) * 0x11) << 8 | (w & 15) * 0x11;
        good += (c & 0xFFFFFF) == w;
        aga_run_line(a);
    }
    aga_destroy(a);
    return good;
}
static void check(const char *what, int got, int want)
{
    printf("  %s %s: %d lines, expected %d\n", got == want ? "ok    " : "FAILED", what, got, want);
    bad += got != want;
}
int main(void)
{
    check("two jumps a line, no bitplanes", lines_in_time(0, 0), LINES);
    check("... 4 bitplanes", lines_in_time(4, 0), LINES);
    check("... 5 bitplanes, every slot used (Chaosland)", lines_in_time(5, 0), LINES);
    check("... the same with AGA", lines_in_time(5, 1), LINES);
    printf(bad ? "FAILED\n" : "PASSED\n");
    return bad != 0;
}

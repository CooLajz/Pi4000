/* Pi4000 v1.82: what the display shows of memory a blit is writing (issue #57,
 * Toki). The data of a blit is in memory at once; the display must see it only
 * where a real blitter would have been by then. A blit that starts at the top
 * of a buffer while the beam is far below never catches the beam up: nothing
 * of it may show. One that starts ahead of the beam shows.
 */
#include <stdio.h>
#include <string.h>
#include "aga/chipset.h"

static uint8_t chip[2u << 20];
static int bad;
enum { BUF = 0x10000, ROW = 40, TOP = 0x40, LINES = 176 };

static aga_t *machine(void)
{
    aga_config_t cfg = { .ntsc = 0, .blit_immediate = 0, .collisions = 0, .render = 1 };
    aga_t *a = aga_create(chip, sizeof chip, &cfg);
    aga_set_ecs(a, 1); aga_reset(a);
    memset(chip, 0, 0x40000);
    aga_write(a, 0x8E, TOP << 8 | 0x81, 2); aga_write(a, 0x90, (TOP + LINES) << 8 | 0xC1, 2);
    aga_write(a, 0x92, 0x38, 2); aga_write(a, 0x94, 0xD0, 2);
    aga_write(a, 0x100, 0x1200, 2); aga_write(a, 0x102, 0, 2); aga_write(a, 0x108, 0, 2);
    aga_write(a, 0x180, 0, 2); aga_write(a, 0x182, 0xFFF, 2);
    aga_write(a, 0x96, 0x8340, 2);
    while (aga_get_vpos(a) != 20) aga_run_line(a);
    aga_write(a, 0xE0, BUF >> 16, 2); aga_write(a, 0xE2, BUF & 0xFFFF, 2);
    return a;
}
/* a blit setting the whole buffer to ones when the beam is on line `at`: the
   lines of this picture that show it, as first..last */
static void run(int at, int desc, int fast, int *first, int *last)
{
    aga_t *a = machine();
    while (aga_get_vpos(a) != at) aga_run_line(a);
    uint32_t to = desc ? BUF + ROW * LINES - 2 : BUF;
    aga_write(a, 0x40, 0x01FF, 2); aga_write(a, 0x42, desc ? 2 : 0, 2); aga_write(a, 0x66, 0, 2);
    aga_write(a, 0x54, to >> 16, 2); aga_write(a, 0x56, to & 0xFFFF, 2);
    aga_write(a, 0x58, LINES << 6 | ROW / 2, 2);
    if (chip[BUF] != 0xFF || chip[BUF + ROW * LINES - 1] != 0xFF) { printf("  FAILED the data is not in memory at once\n"); bad++; }
    if (fast) aga_blit_complete(a);                  /* the host may call it finished: the beam decides */
    int f = aga_frame_count(a);
    while (aga_frame_count(a) == f) aga_run_line(a);
    const uint32_t *fb = aga_framebuffer(a);
    *first = *last = -1;
    int top = -1;                                    /* the picture's first line: where the next, all white one begins */
    static uint32_t one[AGA_OUT_W * AGA_OUT_H]; memcpy(one, fb, sizeof one);
    aga_write(a, 0xE0, BUF >> 16, 2); aga_write(a, 0xE2, BUF & 0xFFFF, 2);
    f = aga_frame_count(a); while (aga_frame_count(a) == f) aga_run_line(a);
    fb = aga_framebuffer(a);
    for (int y = 0; y < AGA_OUT_H; y++) if (fb[y * AGA_OUT_W + AGA_OUT_W / 2] & 0xFFFFFF) { if (top < 0) top = y; }
    for (int y = 0; y < AGA_OUT_H; y++)
        if (one[y * AGA_OUT_W + AGA_OUT_W / 2] & 0xFFFFFF) { if (*first < 0) *first = y - top; *last = y - top; }
    aga_destroy(a);
}
static void check(const char *what, int f, int l, int f0, int f1, int l0)
{
    int ok = f >= f0 && f <= f1 && l == l0;
    printf("  %s %s: lines %d to %d\n", ok ? "ok    " : "FAILED", what, f, l); bad += !ok;
}
/* a picture of ones; one blit clears a column of it and the next, waited for or
   not, sets it again: no black may show (Absolute Inebriation's zoom) */
static void hole(int at, int waited)
{
    aga_t *a = machine();
    memset(chip + BUF, 0xFF, ROW * LINES);
    while (aga_get_vpos(a) != at) aga_run_line(a);
    for (int n = 0; n < 2; n++) {
        aga_write(a, 0x40, n ? 0x01FF : 0x0100, 2); aga_write(a, 0x42, 0, 2); aga_write(a, 0x66, ROW - 24, 2);
        aga_write(a, 0x54, BUF >> 16, 2); aga_write(a, 0x56, (BUF & 0xFFFF) + 8, 2);
        aga_write(a, 0x58, LINES << 6 | 12, 2);
        if (!n && waited) { aga_run_cycles(a, (int)aga_blit_duration(a)); aga_blit_complete(a); }
    }
    int f = aga_frame_count(a), black = 0, white = 0;
    while (aga_frame_count(a) == f) aga_run_line(a);
    const uint32_t *fb = aga_framebuffer(a);
    for (int y = 0; y < AGA_OUT_H; y++) {
        int side = 0, mid = 0;                       /* a line of the picture is white at its right edge */
        for (int x = 0; x < AGA_OUT_W; x++) if (fb[y * AGA_OUT_W + x] & 0xFFFFFF) { side = 1; break; }
        for (int x = AGA_OUT_W / 2 - 60; side && x < AGA_OUT_W / 2; x++) if (!(fb[y * AGA_OUT_W + x] & 0xFFFFFF)) mid = 1;
        black += mid; white += side;
    }
    printf("  %s a hole made and filled at line %d, %s: %d black lines of %d\n", black || white != LINES ? "FAILED" : "ok    ",
           at, waited ? "waiting" : "not waiting", black, white);
    bad += black || white != LINES;
    aga_destroy(a);
}
int main(void)
{
    int f, l;
    for (int at = TOP + 10; at < TOP + LINES; at += 50) hole(at, 0);
    hole(TOP + 160, 1);      /* waited for higher up, a real blitter overtakes the beam too, and the hole shows */
    /* 3520 words, 2 colour clocks each: 31 lines for 176, faster than the beam */
    run(TOP + 160, 0, 0, &f, &l); check("begun near the bottom: nothing of it shows", f, l, -1, -1, -1);
    run(TOP + 160, 0, 1, &f, &l); check("... nor when the host calls it done early", f, l, -1, -1, -1);
    run(TOP + 80, 0, 0, &f, &l);  check("begun in the middle: from where it overtakes the beam", f, l, 95, 100, LINES - 1);
    run(TOP + 160, 1, 0, &f, &l); check("upwards from the bottom: it meets the beam", f, l, 160, 164, LINES - 1);
    run(24, 0, 0, &f, &l);        check("begun before the picture: all of it", f, l, 0, 0, LINES - 1);
    printf(bad ? "FAILED\n" : "PASSED\n");
    return bad != 0;
}

/* Pi4000 v1.86: BPLCON0 takes planes away while a line is being fetched (issue
 * #58, Absolute Inebriation). Denise loads a block for the planes that are on
 * when the block begins to show: a block fetched with four planes but shown
 * after BPLCON0 went down to one shows only the first; blocks already loaded
 * run out as they were.
 */
#include <stdio.h>
#include <string.h>
#include "aga/chipset.h"

static uint8_t chip[2u << 20];
static int bad;
enum { PL = 0x10000, COP = 0x1000, V = 0x80 };

static void w16(uint32_t a, uint16_t v) { chip[a] = (uint8_t)(v >> 8); chip[a + 1] = (uint8_t)v; }

/* line V: 4 planes, then after a WAIT for `h` BPLCON0 = `con0`. Plane 1 all
   zeros, plane 3 all ones. In lores pixels: the coloured part of line V. */
static int run(int h, int con0, int con1, int *start)
{
    aga_config_t cfg = { .ntsc = 0, .blit_immediate = 0, .collisions = 0, .render = 1 };
    aga_t *a = aga_create(chip, sizeof chip, &cfg);
    aga_set_ecs(a, 1); aga_reset(a);
    memset(chip, 0, 0x60000);
    memset(chip + PL + 0x20000, 0xFF, 0x4000);
    uint32_t c = COP;
    for (int i = 0; i < 4; i++) {
        uint32_t p = PL + (uint32_t)i * 0x10000;
        w16(c, (uint16_t)(0xE0 + 4 * i)); w16(c + 2, (uint16_t)(p >> 16)); w16(c + 4, (uint16_t)(0xE2 + 4 * i)); w16(c + 6, (uint16_t)p); c += 8;
    }
    w16(c, 0x100); w16(c + 2, 0x4200); c += 4;
    w16(c, (uint16_t)(V << 8 | h | 1)); w16(c + 2, 0xFFFE); c += 4;
    w16(c, 0x100); w16(c + 2, (uint16_t)con0); c += 4;
    w16(c, (V + 1) << 8 | 7); w16(c + 2, 0xFFFE); c += 4;
    w16(c, 0x100); w16(c + 2, 0x0200); c += 4;
    w16(c, 0xFFFF); w16(c + 2, 0xFFFE);
    aga_write(a, 0x8E, 0x2C61, 2); aga_write(a, 0x90, 0x2CD1, 2);
    aga_write(a, 0x92, 0x30, 2); aga_write(a, 0x94, 0xC8, 2);
    aga_write(a, 0x102, (uint32_t)con1, 2); aga_write(a, 0x108, 0, 2); aga_write(a, 0x10A, 0, 2);
    aga_write(a, 0x180, 0, 2);
    for (int i = 1; i < 16; i++) aga_write(a, 0x180 + 2 * (uint32_t)i, 0xFFF, 2);
    aga_write(a, 0x80, 0, 2); aga_write(a, 0x82, COP, 2);
    aga_write(a, 0x96, 0x8380, 2);
    for (int n = 0; n < 2; n++) { int f = aga_frame_count(a); while (aga_frame_count(a) == f) aga_run_line(a); }
    const uint32_t *fb = aga_framebuffer(a);
    int last = -1, n = 0; *start = -1;
    for (int y = 0; y < AGA_OUT_H && last < 0; y++)      /* the picture begins at line $2C */
        if (fb[y * AGA_OUT_W + AGA_OUT_W / 2] & 0xFFFFFF) last = y + V - 0x2C;
    if (last < 0) return -1;
    for (int x = 0; x < AGA_OUT_W; x++) if (fb[last * AGA_OUT_W + x] & 0xFFFFFF) { if (*start < 0) *start = x; n++; }
    aga_destroy(a);
    return n / 2;
}
static void check(const char *what, int n, int want)
{
    int ok = n == want;
    printf("  %s %s: %d pixels in colour (%d)\n", ok ? "ok    " : "FAILED", what, n, want); bad += !ok;
}
int main(void)
{
    int s;
    printf("BPLCON0 takes planes away in the line\n");
    /* first block: slots $34-$3B. The MOVE after WAIT $xx lands some clocks later. */
    check("4 to 1 before the first block shows, scroll 15", run(0x34, 0x1200, 0xFF, &s), 0);
    check("4 to 1 while the first block shows", run(0x3C, 0x1200, 0x00, &s), 16);
    check("the same with scroll 15: not loaded yet", run(0x3C, 0x1200, 0xFF, &s), 0);
    check("4 to 3: plane 3 stays", run(0x3C, 0x3200, 0x00, &s) > 300, 1);
    int n = run(0x80, 0x1200, 0x00, &s);
    check("in the middle: whole blocks", n % 16, 0);
    check("in the middle: some, not all", n > 100 && n < 200, 1);
    printf("%s\n", bad ? "FAILED" : "PASSED");
    return bad != 0;
}

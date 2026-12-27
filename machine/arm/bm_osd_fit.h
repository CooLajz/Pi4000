/* SPDX-License-Identifier: GPL-2.0-only
 * Pi4000 v1.76: how large the menu is - the same on every display and over
 * every picture, the Amiga's own or a Picasso96 screen of any size. Plain C:
 * tests/test_v176_osdfit.c.
 *
 * Seven tenths of the display's height, and letters of the shape a PAL hires
 * pixel gives them, 0.52 as wide as high, on the glass (a monitor whose pixels
 * are not square counts, by its EDID). In eighths of a display pixel for one of
 * the menu: a letter is eight wide, so all of them come out alike. */
#ifndef BM_OSD_FIT_H
#define BM_OSD_FIT_H
#include <stdint.h>

#define OSD_VIEW_W 640           /* what the menu is laid out for, whatever the Amiga shows */
#define OSD_VIEW_H 256
#define OSD_MENU_W 540           /* about what it takes of that */
#define OSD_MENU_H 252

static inline void osd_fit(uint32_t disp_w, uint32_t disp_h, uint32_t phys_w, uint32_t phys_h, uint32_t bytes, int *sx8, int *sy8)
{
    /* down: 70 %, whole pixels where that is near enough (60 to 76 %) */
    uint32_t y = (disp_h * 56u / 10u + OSD_MENU_H / 2) / OSD_MENU_H, whole = (y + 4u) & ~7u;
    if (whole && whole * OSD_MENU_H * 100u >= disp_h * 8u * 60u && whole * OSD_MENU_H * 100u <= disp_h * 8u * 76u) y = whole;
    if (y < 8) y = 8;
    /* across: the shape; never less than a pixel, or letters would lose strokes */
    uint64_t a = 520, b = 1000;
    if (phys_w && phys_h) { a *= (uint64_t)phys_h * disp_w; b *= (uint64_t)phys_w * disp_h; }
    uint32_t x = (uint32_t)((y * a + b / 2) / b);
    if (x < 8) x = 8;
    while (x > 8 && OSD_MENU_W * x / 8u > disp_w * 9u / 10u) x--;
    while (y > 8 && x > 8 && (uint64_t)(OSD_MENU_W * x / 8u + 4u) * (OSD_MENU_H * y / 8u + 1u) * 4u > bytes) { y -= y / x ? y / x : 1; x--; }
    *sx8 = (int)x; *sy8 = (int)y;
}

/* `s` (w x h, pitch sp) drawn sx8/8 by sy8/8 as large into `d` (bw x bh, pitch dp):
   each display pixel the mix of what it covers, at most two either way */
static inline uint32_t osd_mix(uint32_t p, uint32_t q, uint32_t t)      /* q's share, in 1/256 */
{
    uint32_t rb = ((p & 0xff00ffu) * (256u - t) + (q & 0xff00ffu) * t) >> 8 & 0xff00ffu;
    uint32_t ag = ((p >> 8 & 0xff00ffu) * (256u - t) + (q >> 8 & 0xff00ffu) * t) & 0xff00ff00u;
    return rb | ag;
}
static inline void osd_grow(const uint32_t *s, int sp, int w, int h, uint32_t *d, int dp, int bw, int bh, int sx8, int sy8)
{
    for (int y = 0; y < bh; y++) {
        /* row y covers y*8/sy8 to (y+1)*8/sy8 of the menu's */
        int r0 = y * 8 / sy8, cut = (r0 + 1) * sy8 - y * 8;                 /* eighths of this row that r0 fills */
        int r1 = r0 + 1 < h ? r0 + 1 : h - 1;
        if (r0 >= h) r0 = h - 1;
        uint32_t ty = cut >= 8 ? 0 : (uint32_t)(8 - cut) * 32u;
        const uint32_t *a = s + (long)r0 * sp, *b = s + (long)r1 * sp;
        uint32_t *o = d + (long)y * dp;
        for (int x = 0; x < bw; x++) {
            int c0 = x * 8 / sx8, cx = (c0 + 1) * sx8 - x * 8, c1 = c0 + 1 < w ? c0 + 1 : w - 1;
            if (c0 >= w) c0 = w - 1;
            uint32_t v = a[c0], t = cx >= 8 ? 0 : (uint32_t)(8 - cx) * 32u;
            if (t && a[c1] != v) v = osd_mix(v, a[c1], t);
            if (ty) { uint32_t u = b[c0]; if (t && b[c1] != u) u = osd_mix(u, b[c1], t); if (u != v) v = osd_mix(v, u, ty); }
            o[x] = v;
        }
    }
}
#endif

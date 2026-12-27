/* SPDX-License-Identifier: GPL-2.0-only
 * Pi4000: how large the menu's own plane is drawn - whole display pixels per
 * menu pixel, sx across and sy down. Plain C: tests/test_v176_osdfit.c. */
#ifndef BM_OSD_FIT_H
#define BM_OSD_FIT_H
#include <stdint.h>

struct osd_fit {
    int lw, lh;                  /* the menu, in menu pixels */
    int aw, ah;                  /* the room, in display pixels */
    uint32_t disp_w, disp_h;     /* the HDMI signal */
    uint32_t phys_w, phys_h;     /* the screen in cm, 0 = square pixels */
    uint32_t shape;              /* a menu pixel's width on the glass, in 1/1000 of its height */
    uint32_t crop_w, dst_w;      /* the Amiga picture's width, there and on the display */
    uint32_t bytes;              /* the buffer */
};

/* v1.14: a pair, chosen for the menu's own shape. Rounding each axis alone
   gave 1:3 at 720p (picture 1.33 x 2.52) - a narrow, tall box. Among the pairs
   that fit: within 12 % of the right shape, the one nearest the picture's own
   size; else the best shape there is. Returns 0 for the first, 1 for the other. */
static inline int osd_fit_pick(const struct osd_fit *o, int *sx, int *sy)
{
    uint64_t best_t = ~0ull, best_s = ~0ull;
    /* v1.20: the shape on the screen itself. A display whose pixels are not
       square (EDID cm, as in fit()) counts. */
    int glass = o->phys_w && o->phys_h;
    uint64_t pw = glass ? (uint64_t)o->phys_w * o->disp_h : 1, ph = glass ? (uint64_t)o->phys_h * o->disp_w : 1;
    *sx = *sy = 1;
    for (int ty = 1; ty <= 8; ty++)
        for (int tx = 1; tx <= 8; tx++) {
            if (o->lw * tx > o->aw && tx > 1) continue;
            if (o->lh * ty > o->ah && ty > 1) continue;
            uint32_t pt = ((uint32_t)(o->lw * tx) + 3u) & ~3u;
            if ((uint64_t)pt * (uint32_t)(o->lh * ty) * 4u > o->bytes) continue;
            uint64_t a = (uint64_t)tx * pw * 1000, b = (uint64_t)ty * ph * o->shape;
            uint64_t err = a > b ? a * 1000 / b : b * 1000 / a;          /* shape, 1000 = exact */
            uint64_t c = (uint64_t)tx * o->crop_w, d = o->dst_w;
            uint64_t dev = c > d ? c * 1000 / d : d * 1000 / c;          /* size vs the picture */
            uint64_t tier = err <= 1120 ? 0 : 1, score = tier ? err : dev;
            if (tier < best_t || (tier == best_t && score < best_s)) { best_t = tier; best_s = score; *sx = tx; *sy = ty; }
        }
    return best_t != 0;
}
#endif

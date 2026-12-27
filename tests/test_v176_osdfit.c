/* v1.76: the menu's size over a Picasso96 screen (bm_osd_fit.h): letters of the
 * right shape on every usual display. SPDX-License-Identifier: GPL-2.0-only */
#include <stdio.h>
#include "bm_osd_fit.h"
int main(void)
{
    static const struct { const char *n; uint32_t w, h, pw, ph; } d[] = {
        { "720p, 5:4 (Dell P190S)", 1280, 720, 38, 30 }, { "720p, 4:3", 1280, 720, 40, 30 }, { "720p, 16:9", 1280, 720, 0, 0 },
        { "1080p, 5:4", 1920, 1080, 38, 30 }, { "1080p, 4:3", 1920, 1080, 40, 30 }, { "1080p, 16:9", 1920, 1080, 0, 0 },
        { "1024x768", 1024, 768, 0, 0 }, { "1280x1024", 1280, 1024, 0, 0 }, { "576p, 4:3", 720, 576, 40, 30 }, { "480p, 4:3", 720, 480, 40, 30 },
        { "800x600", 800, 600, 0, 0 } };
    /* the menu's height in menu pixels for a view of 256, 237, 227 and 200 lines (osd_preview, OSD_MEAS) */
    static const int view[4][2] = { { 256, 252 }, { 237, 233 }, { 227, 223 }, { 200, 196 } };
    int bad = 0;
    for (unsigned i = 0; i < sizeof d / sizeof d[0]; i++)
        for (int start = 0; start < 2; start++) {                 /* the Amiga in PAL, in NTSC */
            int sx = 0, sy = 0, tier = 1, k;
            for (k = start; k < 4 && tier; k++) {
                struct osd_fit o = { 532, view[k][1], (int)d[i].w, (int)d[i].h, d[i].w, d[i].h, d[i].pw, d[i].ph, 520, 640, d[i].w * 3 / 4, 0x300000 };
                tier = osd_fit_pick(&o, &sx, &sy);
            }
            double px = d[i].pw ? (double)d[i].pw / d[i].w * d[i].h / d[i].ph : 1, shape = sx * px / sy / .52;
            printf("%-24s %s: %d:%d, %d lines, letters %.2f as wide as they should be%s\n", d[i].n, start ? "NTSC" : "PAL ", sx, sy, view[k - 1][0], shape, tier ? "  <-" : "");
            int sd = d[i].h == 480;                                /* 480 lines: 1:2 is the best there is */
            if ((tier && !sd) || shape < (sd ? .84 : .88) || shape > 1.13 || view[k - 1][1] * sy > (int)d[i].h) bad = 1;
        }
    /* what it was: the Dell with an NTSC Amiga (237 lines), inside the Amiga's picture - 2:3 is 24 lines too high for it */
    struct osd_fit o = { 532, 233, 1280, 675, 1280, 720, 38, 30, 430, 800, 1280, 0x300000 };
    int sx, sy; osd_fit_pick(&o, &sx, &sy);
    printf("before: %d:%d, letters %.2f as wide as they should be\n", sx, sy, sx * .7125 / sy / .52);
    return bad || sx != 1 || sy != 2;
}

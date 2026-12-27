/* v1.76: the menu is about equally large on every display, its letters have
 * the right shape (bm_osd_fit.h). SPDX-License-Identifier: GPL-2.0-only */
#include <stdio.h>
#include <string.h>
#include "bm_osd_fit.h"
int main(void)
{
    static const struct { const char *n; uint32_t w, h, pw, ph; } d[] = {
        { "720p, 5:4 (Dell P190S)", 1280, 720, 38, 30 }, { "720p, 4:3", 1280, 720, 40, 30 }, { "720p, 16:9", 1280, 720, 0, 0 },
        { "1080p, 5:4", 1920, 1080, 38, 30 }, { "1080p, 4:3", 1920, 1080, 40, 30 }, { "1080p, 16:9", 1920, 1080, 0, 0 },
        { "1920x1200", 1920, 1200, 0, 0 }, { "1600x1200", 1600, 1200, 0, 0 }, { "1680x1050", 1680, 1050, 0, 0 },
        { "1280x1024, 5:4", 1280, 1024, 0, 0 }, { "1280x800", 1280, 800, 0, 0 }, { "1366x768", 1366, 768, 0, 0 },
        { "1024x768", 1024, 768, 0, 0 }, { "1024x600", 1024, 600, 0, 0 }, { "800x600", 800, 600, 0, 0 }, { "800x480", 800, 480, 0, 0 },
        { "576p, 16:9", 720, 576, 16, 9 }, { "576p, 4:3", 720, 576, 40, 30 }, { "480p, 4:3", 720, 480, 40, 30 }, { "640x480", 640, 480, 0, 0 },
        { "2560x1440", 2560, 1440, 0, 0 }, { "3840x2160", 3840, 2160, 0, 0 } };
    int bad = 0;
    for (unsigned i = 0; i < sizeof d / sizeof d[0]; i++) {
        int x, y;
        osd_fit(d[i].w, d[i].h, d[i].pw, d[i].ph, 0x300000, &x, &y);
        double px = d[i].pw ? (double)d[i].pw / d[i].w * d[i].h / d[i].ph : 1, shape = x * px / y / .52;
        double wd = OSD_MENU_W * x / 8. / d[i].w, hg = OSD_MENU_H * y / 8. / d[i].h;
        int big = d[i].w > 1920, small = x == 8;                   /* beyond the buffer; a pixel is the least */
        printf("%-23s %.3f x %.3f: %2.0f%% of the width, %2.0f%% of the height, letters %.2f as wide as they should be\n", d[i].n, x / 8., y / 8., wd * 100, hg * 100, shape);
        if (wd > .87 || hg > .77 || (hg < .58 && !big) || shape < .93 || shape > (small ? 1.7 : 1.08)) { puts("   ^ bad"); bad = 1; }
        if ((((OSD_MENU_W * x + 7) / 8 + 3) & ~3) * (long)((OSD_MENU_H * y + 7) / 8) * 4 > 0x300000) { puts("   ^ too large for the buffer"); bad = 1; }
    }
    if (bad) return 1;
    /* enlarging: whole steps copy exactly, every letter comes out alike, opaque stays opaque, nothing outside is touched */
    static uint32_t s[16 * 64], o[80 * 260];
    for (int i = 0; i < 16 * 64; i++) s[i] = (i % 64 % 8 < 3) ^ (i / 64 & 1) ? 0xffffffffu : 0xff0055aau;
    for (int x = 8; x <= 24; x++)
        for (int y = 8; y <= 32; y++) {
            int bw = (64 * x + 7) / 8, bh = (16 * y + 7) / 8;
            memset(o, 0x11, sizeof o);
            osd_grow(s, 64, 64, 16, o, 260, bw, bh, x, y);
            for (int j = 0; j < 80; j++) for (int i = 0; i < 260; i++) {
                uint32_t v = o[j * 260 + i];
                if (i >= bw || j >= bh) { if (v != 0x11111111u) bad = 1; continue; }
                if (v >> 24 != 0xff || (v & 0xff) < 0xa8) bad = 1;
                if (i + x < bw - 1 && v != o[j * 260 + i + x]) bad = 1;
                if (!(x & 7) && !(y & 7) && v != s[j / (y / 8) * 64 + i / (x / 8)]) bad = 1;
            }
            if (bad) { printf("enlarging %d/8 x %d/8\n", x, y); return 1; }
        }
    return bad;
}

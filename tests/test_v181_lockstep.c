/* v1.81 (issue #51): HDMI lockstep - the HDMI frame follows the Amiga's
 * (bm_lockstep.h). A simulated display whose frames get longer by the lines the
 * controller asks for: how many pictures are shown twice or lost, and how often
 * the timing changes, for a monitor may go black for a moment at each change.
 * SPDX-License-Identifier: MIT */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "bm_lockstep.h"
static int bad;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); puts(""); bad = 1; } } while (0)
struct res { int repeats, all, changes, kmax; int reach; };
static struct res run(int on, double disp, int h, int vt, double cck, uint32_t l0, uint32_t l1, double start, double jit, double secs, double settle)
{
    struct lockstep s; ls_reset(&s);
    struct res r = { 0 };
    double line = 1 / disp / vt, fr0 = 0, t = start / disp;           /* fr0: when the display's frame began */
    long fr = 0, last = -1; int k = 0, knew = 0; 
    srand(3);
    for (int n = 0; t < secs; n++) {
        t += (n & 1 ? l1 : l0) / cck;
        double at = t + jit * rand() / RAND_MAX;
        while (at >= fr0 + (vt + k) * line) { fr0 += (vt + k) * line; fr++; k = knew; }      /* a write is made while a picture is being shown, and counts from its end on */
        double pos = (at - fr0) / line; int ph = pos < h - 2 ? (int)pos : -1;
        if (last >= 0 && fr != last + 1) { r.all++; if (t > settle) r.repeats++; }
        last = fr;
        if (!on) continue;
        ls_len(&s, n & 1 ? l1 : l0, vt);
        int want = ls_step(&s, ph, h, vt, k);
        if (want != k) { ls_done(&s); knew = k = want; if (t > settle) r.changes++; if (k > r.kmax) r.kmax = k; }
    }
    r.reach = s.reach;
    return r;
}
int main(void)
{
    const double PAL = 3546895, NTSC = 3579545;
    static const struct { const char *n; double disp; int h, vt; double cck; uint32_t l0, l1; } m[] = {
        { "PAL on 1080p50", 50, 1080, 1125, PAL, 71051, 71051 }, { "PAL on 720p50", 50, 720, 750, PAL, 71051, 71051 },
        { "PAL on 576p50", 50, 576, 625, PAL, 71051, 71051 }, { "PAL on 1280x1024 at 50", 50, 1024, 1056, PAL, 71051, 71051 },
        { "NTSC on 1080p60", 60, 1080, 1125, NTSC, 59833, 59832 }, { "NTSC on 1080p59.94", 60 / 1.001, 1080, 1125, NTSC, 59833, 59832 }, { "NTSC on 720p60", 60, 720, 750, NTSC, 59833, 59832 },
    };
    for (unsigned i = 0; i < sizeof m / sizeof m[0]; i++) {
        int most = 0, slips = 0, in = 0;
        for (int s = 0; s < 20; s++) for (int j = 0; j < 2; j++) {
            struct res r = run(1, m[i].disp, m[i].h, m[i].vt, m[i].cck, m[i].l0, m[i].l1, s / 20.0, j ? .001 : 0, 660, 60);
            slips += r.repeats; if (r.changes > most) most = r.changes; if (r.all > in) in = r.all;
            CHECK(r.reach == 1, "%s: reach %d", m[i].n, r.reach);
            CHECK(r.repeats == 0, "%s start %d jitter %d: %d repeats", m[i].n, s, j, r.repeats);
            CHECK(r.kmax <= LS_KMAX, "k %d", r.kmax);
        }
        printf("%-24s ten minutes: %d repeats, at most %d on the way in, at most %d changes of the timing\n", m[i].n, slips, in, most);
    }
    {   /* one game after another, the menu open in between, pictures left out: the display goes on, and nothing is ever asked for that it cannot do */
        struct lockstep s; ls_reset(&s); srand(9);
        const double line = 1 / 50. / 1125; double fr0 = 0, t = 0; long fr = 0, last = -1; int k = 0, knew = 0, rep = 0, settled = 0;
        static const uint32_t len[6][2] = { { 71051, 71051 }, { 71278, 71278 }, { 71051, 71278 }, { 71051, 71051 }, { 71600, 71600 }, { 71051, 71051 } };
        for (int g = 0; g < 60; g++) for (int n = 0; n < 6000; n++) {
            uint32_t l = len[g % 6][n & 1]; t += l / PAL;
            if (n == 3000) t += 7.3 + g * .013;                      /* the menu, or a snapshot: seconds without a picture */
            int menu = n > 3000 && n < 3200, late = rand() % 400 == 0;
            double at = t + .0005 * rand() / RAND_MAX + (late ? .005 : 0);
            while (at >= fr0 + (1125 + k) * line) { fr0 += (1125 + k) * line; fr++; k = knew; }
            double pos = (at - fr0) / line;
            if (settled && n != 3000 && fr != last + 1) rep++;       /* 3000: the pause itself */
            last = fr; settled = n > 2400 && n < 3000 ? 1 : n > 5600 && n < 5999;
            if (menu) { ls_pause(&s); continue; }
            ls_len(&s, l, 1125);
            int want = ls_step(&s, pos < 1078 ? (int)pos : -1, 1080, 1125, k);
            if (want != k) { ls_done(&s); CHECK(want >= 0 && want <= LS_KMAX && abs(want - k) == 1, "k %d -> %d", k, want); knew = k = want; }
        }
        CHECK(rep == 0, "games in a row: %d repeats once settled", rep);
        printf("60 games in a row, with late pictures: %d repeats once settled\n", rep);
    }
    /* out of reach: no change of the timing at all */
    static const struct { const char *n; double disp; double cck; uint32_t l; } o[] = { { "PAL on 60 Hz", 60, 3546895, 71051 }, { "NTSC on 50 Hz", 50, 3579545, 59833 }, { "PAL 312 lines on 50 Hz", 50, 3546895, 70824 } };
    for (int i = 0; i < 3; i++) for (int s = 0; s < 20; s++) { struct res r = run(1, o[i].disp, 1080, 1125, o[i].cck, o[i].l, o[i].l, s / 20.0, .001, 300, 5); CHECK(r.reach == -1 && !r.kmax, "%s: reach %d, %d lines", o[i].n, r.reach, r.kmax); }
    struct res off = run(0, 50, 1080, 1125, PAL, 71051, 71051, .3, 0, 600, 0); CHECK(off.repeats > 45, "without it: %d", off.repeats);
    if (!bad) puts("HDMI lockstep: ok");
    return bad;
}

/* v1.75: the Amiga follows the display (bm_follow.h). A simulated display and
   a simulated Amiga; counts the display frames that got no new picture. */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "bm_follow.h"

static int bad;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); puts(""); bad = 1; } } while (0)

struct res { int repeats, repeats_all; double ppm, ppm_min, ppm_max, phase; };

/* lens: two picture lengths that take turns; jit: lateness in s, spike: one in n pictures 25 ms late */
static struct res run(int on, double disp, int h, int vtotal, double cck, uint32_t l0, uint32_t l1,
                      double start, double jit, double secs, double settle)
{
    struct follow f; follow_reset(&f);
    struct res r = { 0, 0, 0, 1e9, -1e9, 0 };
    double t = start / disp;
    long lastframe = -1;
    int32_t e = 0;
    double t0 = t;
    srand(1);
    for (int n = 0; t - t0 < secs; n++) {
        uint32_t len = n & 1 ? l1 : l0;
        t += len / (cck + 5.0 * e * cck / 3546895.0);
        double at = t + jit * rand() / RAND_MAX;
        long fr = (long)floor(at * disp);
        double pos = (at * disp - fr) * vtotal;
        int line = pos < h - 2 ? (int)pos : -1;
        if (lastframe >= 0 && fr != lastframe + 1) { r.repeats_all++; if (t - t0 > settle) r.repeats++; }
        lastframe = fr;
        if (on) { follow_len(&f, len, (uint32_t)cck); e = follow_e_hz(follow_step(&f, line, h)); }
        if (t - t0 > settle) { double p = e * 1e6 / FO_E_HZ; if (p < r.ppm_min) r.ppm_min = p; if (p > r.ppm_max) r.ppm_max = p; r.ppm = p; }
        r.phase = pos / vtotal;
    }
    return r;
}

int main(void)
{
    const double PAL = 3546895, NTSC = 3579545;
    static const struct { const char *n; double disp; int h, vt; double cck; uint32_t l0, l1; double want; int lim; } m[] = {
        { "PAL 313 on 1080p50",      50, 1080, 1125, PAL, 71051, 71051, 1603, 1 },
        { "PAL 313 on 720p50",       50,  720,  750, PAL, 71051, 71051, 1603, 1 },
        { "PAL 313 on 576p50",       50,  576,  625, PAL, 71051, 71051, 1603, 1 },
        { "PAL 312 on 1080p50",      50, 1080, 1125, PAL, 70824, 70824, -1597, 1 },
        { "PAL interlace on 1080p50",50, 1080, 1125, PAL, 71051, 70824, 3, 1 },
        { "NTSC 263 on 1080p60",     60, 1080, 1125, NTSC, 59833, 59832, 2909, 1 },
        { "NTSC 263 on 59.94",    60/1.001, 1080, 1125, NTSC, 59833, 59832, 1907, 1 },
        { "NTSC lace on 59.94",   60/1.001, 1080, 1125, NTSC, 59833, 59605, 0, 1 },
    };
    for (unsigned i = 0; i < sizeof m / sizeof m[0]; i++)
        for (int s = 0; s < 20; s++)
            for (int j = 0; j < 2; j++) {
                struct res r = run(1, m[i].disp, m[i].h, m[i].vt, m[i].cck, m[i].l0, m[i].l1, s / 20.0, j ? 0.002 : 0, 600, 40);
                CHECK(r.repeats == 0, "%s start %d jitter %d: %d repeats", m[i].n, s, j, r.repeats);
                CHECK(r.repeats_all <= 20, "%s start %d jitter %d: %d repeats on the way in", m[i].n, s, j, r.repeats_all);
                CHECK(fabs(r.ppm - m[i].want) < (j ? 120 : 12), "%s: %.0f ppm, want %.0f", m[i].n, r.ppm, m[i].want);
                CHECK(r.ppm_max - r.ppm_min < (j ? 260 : 60), "%s: swings %.0f..%.0f", m[i].n, r.ppm_min, r.ppm_max);
                if (!s) printf("%-26s jitter %d ms: %.0f ppm (%.0f..%.0f), place %.2f, repeats %d\n", m[i].n, j * 2, r.ppm, r.ppm_min, r.ppm_max, r.phase, r.repeats);
            }
    struct res off = run(0, 50, 1080, 1125, PAL, 71051, 71051, 0.3, 0, 600, 0);
    CHECK(off.repeats >= 46 && off.repeats <= 49, "without it: %d repeats in ten minutes", off.repeats);
    printf("without it: %d repeats in ten minutes, PAL on 50 Hz\n", off.repeats);
    /* another rate: the crystal's clock, no pull */
    for (int s = 0; s < 20; s++) {
        struct res a = run(1, 60, 1080, 1125, PAL, 71051, 71051, s / 20.0, 0.001, 120, 10);
        CHECK(a.ppm_min == 0 && a.ppm_max == 0, "PAL on 60 Hz: %.0f..%.0f ppm", a.ppm_min, a.ppm_max);
        struct res b = run(1, 50, 1080, 1125, NTSC, 59833, 59832, s / 20.0, 0.001, 120, 10);
        CHECK(b.ppm_min == 0 && b.ppm_max == 0, "NTSC on 50 Hz: %.0f..%.0f ppm", b.ppm_min, b.ppm_max);
    }
    /* never beyond what the header promises, whatever comes in */
    struct follow f; follow_reset(&f);
    srand(7);
    for (int i = 0; i < 1000000; i++) {
        follow_len(&f, i % 5000 < 10 ? (uint32_t)rand() % 200000 : 71051, 3546895);
        int32_t p = i % 97 == 0 ? follow_hold(&f) : follow_step(&f, rand() % 1200 - 50, 1080);
        CHECK(p >= -8800 && p <= 8800, "ppm %d", p);
        if (bad) break;
    }
    return bad;
}

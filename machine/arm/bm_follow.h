/* SPDX-License-Identifier: GPL-2.0-only
 * Pi4000 v1.75: smooth scrolling - the Amiga follows the display (issue #51).
 *
 * A PAL Amiga makes 49.92 pictures a second, HDMI shows 50: every 12 seconds
 * one is shown twice and a scroll hitches. bm_lockstep.h bends the HDMI timing to
 * the Amiga; some monitors go black at every such change. Here the HDMI signal
 * is never touched. The Amiga's clock runs a trace faster instead (PAL 0.16 %,
 * NTSC 0.3 %), held so that every picture arrives in the middle of a display
 * frame - far from both ends, so a late or early one still gets its own.
 *
 * One number says how much: E clock ticks a second more than the crystal
 * gives. The colour clock gets five times that, so chipset and CIAs keep their
 * exact 5:1 and a CIA timer set to the length of a frame stays on its line.
 *
 * Plain C, no hardware: tests/test_v175_follow.c drives it. */
#ifndef BM_FOLLOW_H
#define BM_FOLLOW_H
#include <stdint.h>

#define FO_E_HZ      709379          /* the PAL E clock, vectors.c FRF_CIA_ECLOCK_HZ */
#define FO_FF_MAX    5000            /* ppm: further from 50 or 60 pictures a second is not followed */
#define FO_I_MAX     (1300 << 16)    /* ppm, 16.16: what the display itself may be off (59.94 is 1000) */
#define FO_P_MAX     2500            /* ppm: the pull towards the middle, 4 cents at most */
#define FO_FAR       32              /* frames in a row that move too far: another rate (PAL on 60 Hz) */

struct follow {
    int32_t prev;                    /* the last picture's place in the display frame, 1/65536; -1 none */
    int32_t e;                       /* the distance from the target, smoothed; meaningful when run > 0 */
    int32_t i;                       /* learned: how far the display is off 50 or 60 Hz, ppm 16.16 */
    int32_t ff;                      /* what the picture's length asks for, ppm */
    int hz;                          /* 50 or 60, 0: this picture is not followed */
    int run;                         /* frames since the place was last lost */
    int far, near, lost;             /* frames in a row that moved too far, or little; 1: not this display's rate */
    uint32_t len_prev, pair;
    uint32_t slips;                  /* pictures shown twice or not at all since it was switched on */
    int32_t ppm;                     /* in force */
};

static inline void follow_reset(struct follow *f)
{
    f->prev = -1; f->e = 0; f->i = 0; f->ff = 0; f->hz = 0; f->run = 0; f->far = 0; f->near = 0; f->lost = 0;
    f->len_prev = 0; f->pair = 0; f->slips = 0; f->ppm = 0;
}

/* The menu is open, pictures are left out, another screen is up: keep the
   learned rate, forget the place. */
static inline int32_t follow_hold(struct follow *f)
{
    f->prev = -1; f->run = 0; f->far = 0;
    return f->ppm = f->hz && !f->lost ? f->ff + f->i / 65536 : 0;
}

/* The finished picture's length in colour clocks. By pairs: interlace's long
   and short fields and NTSC's lines alternate. */
static inline void follow_len(struct follow *f, uint32_t len, uint32_t cck_hz)
{
    if (!len) return;
    uint32_t pair = f->len_prev ? len + f->len_prev : 0;
    f->len_prev = len;
    if (!pair || pair == f->pair) return;
    f->pair = pair;
    int hz = 0;
    int64_t ff = 0;
    for (int k = 50; k <= 60 && !hz; k += 10) {
        ff = ((int64_t)k * pair * 1000000 / 2 - (int64_t)cck_hz * 1000000) / cck_hz;
        if (ff >= -FO_FF_MAX && ff <= FO_FF_MAX) hz = k;
    }
    if (hz != f->hz) { f->i = 0; f->lost = 0; }
    f->hz = hz;
    f->ff = hz ? (int32_t)ff : 0;
    f->prev = -1; f->run = 0; f->far = 0;
}

/* One picture shown while the display was at `line` of `h` (-1: in its blank,
   where the counter says nothing). Returns the ppm the Amiga's clock gets. */
static inline int32_t follow_step(struct follow *f, int line, int h)
{
    if (!f->hz) return follow_hold(f);
    if (line < 0 || line >= h || h < 200) { f->prev = -1; return f->ppm; }
    int32_t ph = (int32_t)(((int64_t)line << 16) / h), e = ph - 36044;      /* target 0.55 of the picture */
    if (f->prev >= 0) {
        int32_t d = ph - f->prev, ad = d < 0 ? -d : d;
        if (ad > 32768) { f->slips++; f->run = 0; }
        else if (ad > 9175) {                         /* 0.14; PAL on 60 Hz moves a sixth */
            f->near = 0;
            if (++f->far >= FO_FAR) f->lost = 1;
        } else {
            f->far = 0;
            if (f->lost && ++f->near >= FO_FAR) { f->lost = 0; f->run = 0; }    /* the display changed */
        }
    }
    f->prev = ph;
    if (f->lost) return f->ppm = 0;
    if (!f->run++) f->e = e;
    else f->e += (e - f->e) / 16;
    /* the pull: half a frame away 2000 ppm; the learned part so that it
       settles without swinging */
    int32_t p = (int32_t)(((int64_t)f->e * 4000) >> 16);
    if (p > FO_P_MAX) p = FO_P_MAX;
    if (p < -FO_P_MAX) p = -FO_P_MAX;
    f->i += f->e * 4;
    if (f->i > FO_I_MAX) f->i = FO_I_MAX;
    if (f->i < -FO_I_MAX) f->i = -FO_I_MAX;
    return f->ppm = f->ff + f->i / 65536 + p;
}

/* ppm as E clock ticks a second, rounded */
static inline int32_t follow_e_hz(int32_t ppm)
{
    int64_t v = (int64_t)ppm * FO_E_HZ;
    return (int32_t)((v + (v < 0 ? -500000 : 500000)) / 1000000);
}

/* F11 -> Display -> Smooth scrolling, bm-amiga.ini smoothscroll=: 0 off, 1 the
   Amiga follows the display, 2 (v1.81) HDMI follows the Amiga (bm_lockstep.h) */
extern volatile int bm_follow_on;
extern volatile int32_t bm_follow_e;     /* in force: E clock ticks a second more; 0 = the crystal's rate */
#endif

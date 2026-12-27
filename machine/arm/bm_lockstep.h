/* bm_lockstep.h - Pi4000 v1.81: HDMI lockstep, the HDMI frame follows the
 * Amiga's (issue #51; F11 -> Display -> Smooth scrolling -> HDMI lockstep).
 *
 * The Amiga keeps its exact clock, and each HDMI frame is made a few invisible
 * lines longer, in the vertical front porch: PAL on 1080p50 needs 1.8. Only
 * whole lines can be had, so two whole numbers take turns. Some monitors go
 * black for a moment at each change, so there should be few.
 *
 * What a frame needs is the slope of a line laid through all places where the
 * pictures arrived in the display's frame (with the lines already added taken
 * back out): a picture a millisecond late hardly moves it. Then the place may
 * wander through the middle half of the picture, slowly, and at its edge the
 * other number of lines takes it back to the other edge. One line at a time,
 * at most one change a second.
 *
 * This replaces aga_sync.h (v1.13 to v1.23), which measured from one place to
 * another: on 720p and 576p it never settled.
 * Plain C, no hardware: tests/test_v181_lockstep.c. SPDX-License-Identifier: MIT */
#ifndef BM_LOCKSTEP_H
#define BM_LOCKSTEP_H
#include <stdint.h>

#define LS_KMAX  16              /* lines more than the mode has, at most */
#define LS_HOLD  50              /* frames between two changes */

struct lockstep {
    int prev, gap;               /* the last place (-1 none), and frames since without one */
    int32_t n, y;                /* the measure under way: frames, and how far it moved with no line added */
    int32_t cnt;                 /* ... its samples */
    int64_t sx, sy, sxx, sxy;
    int32_t need16; int32_t trust;   /* lines a frame needs, 16.16, and from how many frames (0: not known) */
    int32_t ph16;                /* the place, smoothed */
    int k, hold, back;           /* lines asked for; back: on the way to the other edge (-1 up, 1 down) */
    int reach;                   /* 1 in step, 0 finding out, -1 not possible with this picture */
    uint32_t slips, len_prev, pair;
};

static inline void ls_measure(struct lockstep *s) { s->prev = -1; s->gap = 0; s->n = s->y = s->cnt = 0; s->sx = s->sy = s->sxx = s->sxy = 0; }
static inline void ls_reset(struct lockstep *s)
{
    ls_measure(s);
    s->need16 = s->trust = 0; s->ph16 = -1; s->k = s->hold = s->back = s->reach = 0; s->slips = s->len_prev = s->pair = 0;
}
/* the menu is open, pictures are left out: nothing is learned, nothing changes */
static inline void ls_pause(struct lockstep *s) { ls_measure(s); s->ph16 = -1; }

/* The Amiga's picture is that long (colour clocks; taken by pairs, interlace
   and NTSC alternate). vtotal: the lines of the display's own frame. */
static inline void ls_len(struct lockstep *s, uint32_t len, int vtotal)
{
    if (!len) return;
    uint32_t pair = s->len_prev ? len + s->len_prev : 0;
    s->len_prev = len;
    if (!pair || pair == s->pair) return;
    if (s->pair && s->trust) {                                       /* what it needs now follows from what it needed */
        int64_t full = ((int64_t)vtotal << 16) + s->need16;
        int64_t v = full * pair / s->pair - ((int64_t)vtotal << 16);
        s->need16 = v > (1000 << 16) ? 1000 << 16 : v < -(1000 << 16) ? -(1000 << 16) : (int32_t)v;
        s->trust = 64;
    }
    s->pair = pair;
    ls_measure(s); s->ph16 = -1; s->back = 0;
}

static inline int ls_floor(int32_t v) { return (int)(v >> 16); }
static inline int ls_ceil(int32_t v) { return (int)((v + 65535) >> 16); }

/* One picture shown while the display was at `line` of its `h` visible ones
   (-1: in the blank). k_now: the lines in force. Returns those wanted. */
static inline int ls_step(struct lockstep *s, int line, int h, int vtotal, int k_now)
{
    if (s->hold) s->hold--;
    if (h < 200 || vtotal <= h) return s->k = k_now;
    s->n++; s->y += k_now; s->gap++;
    if (line >= 0 && line < h) {
        if (s->prev >= 0) {
            int d = line - s->prev, t = vtotal + k_now;
            if (d > t / 2) { d -= t; s->slips++; } else if (d < -t / 2) { d += t; s->slips++; }
            s->y += d;
        } else { s->n = s->y = 0; }                                  /* the first one: here it begins */
        s->prev = line; s->gap = 0;
        s->cnt++; s->sx += s->n; s->sy += s->y; s->sxx += (int64_t)s->n * s->n; s->sxy += (int64_t)s->n * s->y;
        int32_t p = line << 16;
        s->ph16 = s->ph16 < 0 || p - s->ph16 > (h << 15) || s->ph16 - p > (h << 15) ? p : s->ph16 + (p - s->ph16) / 8;
    } else if (s->gap > 8) {                                         /* it stays in the blank: that is far too late */
        s->ph16 = h << 16;
        if (s->gap > 200) ls_measure(s);
    }

    if (s->n >= 64 && s->cnt >= 48 && !(s->n & 15)) {
        int64_t den = s->cnt * s->sxx - s->sx * s->sx, num = s->cnt * s->sxy - s->sx * s->sy;
        if (den > 0 && (s->n >= s->trust || s->n >= 512)) {
            s->need16 = (int32_t)(num / (den >> 16 ? den >> 16 : 1)); s->trust = s->n;
        }
        if (s->n >= 2048) ls_measure(s);
    }
    if (!s->trust) return s->k = k_now;
    int32_t need = s->need16;
    /* A little below what the mode has, and nothing can be done: the frame can
       only be made longer. Close to it, first be sure. */
    if (need < 0 && s->trust < 512 && need > -(1 << 15)) return s->k = k_now;
    if (need < 0 || need > (LS_KMAX << 16) - (1 << 15)) { s->reach = -1; s->back = 0; }
    else s->reach = 1;
    int k = k_now;
    if (s->reach < 0) k = 0;
    else {
        int mid = h * 9 / 20, band = h / 4,       /* a picture may be late, never early: 6 ms to the end at worst */
            err = s->ph16 < 0 ? 0 : (s->ph16 >> 16) - mid;
        const int32_t slow = 3277, fast = 1 << 15;                   /* 0.05 and 0.5 lines a frame */
        int far = err > h * 7 / 20 || err < -h * 7 / 20;
        if (err > band) s->back = 1;
        else if (err < -band) s->back = -1;
        /* nearly a whole number (576p50: 1.002): with that it stays in the
           middle for long, better than from edge to edge */
        int32_t r = need - (int32_t)(((need + (1 << 15)) >> 16) << 16);
        if (r < 6554 && r > -6554 && ((s->back > 0 && err <= 0) || (s->back < 0 && err >= 0))) s->back = 0;
        if (s->back > 0) k = ls_ceil(need + (far ? fast : slow));
        else if (s->back < 0) k = ls_floor(need - (far ? fast : slow));
        else k = (int)((need + (1 << 15)) >> 16);                    /* on the way in: what moves least */
        if (k < 0) k = 0;
        if (k > LS_KMAX) k = LS_KMAX;
        /* already going the right way: leave it */
        if (!far && s->back > 0 && (k_now << 16) > need + slow && k_now <= ls_ceil(need + slow)) k = k_now;
        if (!far && s->back < 0 && (k_now << 16) < need - slow && k_now >= ls_floor(need - slow)) k = k_now;
    }
    if (k > k_now + 1) k = k_now + 1;
    if (k < k_now - 1) k = k_now - 1;
    if (k != k_now && s->hold) k = k_now;
    return s->k = k;
}
/* the change was really made (the display was at a line where that is safe) */
static inline void ls_done(struct lockstep *s) { s->hold = LS_HOLD; }
#endif

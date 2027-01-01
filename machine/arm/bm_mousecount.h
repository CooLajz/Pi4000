/* bm_mousecount.h - Pi4000 v2.08 (issue #112): the Amiga's mouse counter.
 *
 * JOY0DAT counts each axis in 8 bits, and the Amiga reads it once a picture and
 * takes the difference: 127 steps either way. An Amiga mouse never made that
 * many. A USB mouse with 1000 steps an inch does, when it is moved fast: the
 * counter went round, and the pointer jumped back or stood still.
 *
 * So no more than BM_MC_STEP go in between two looks at it. What is over waits
 * for the next look, but not more than BM_MC_KEEP: the pointer must not run on
 * after the hand has stopped. As long as a mouse stays below that, each step
 * goes in at once, as before.
 *
 * Plain C, the caller locks: tests/test_v208_mousecount.c. SPDX-License-Identifier: MIT */
#ifndef BM_MOUSECOUNT_H
#define BM_MOUSECOUNT_H
#include <stdint.h>
#define BM_MC_STEP 120
#define BM_MC_KEEP 240
#define BM_MC_LOOK_US 2000u          /* two byte reads, or a loop waiting for the mouse, are one look */
struct bm_mousecount {
    uint8_t at[2];                   /* what the Amiga sees: x, y */
    int in[2], keep[2];              /* gone in since the last look; waiting */
    uint64_t looked;                 /* us */
    uint16_t shown;                  /* what it saw then: the same for the second byte */
    uint32_t held, lost;             /* for log.txt: reports that were too fast; steps left out */
};
static inline void bm_mc_axis(struct bm_mousecount *m, int a)
{
    int d = m->keep[a];
    if (m->in[a] + d > BM_MC_STEP) d = BM_MC_STEP - m->in[a];
    if (m->in[a] + d < -BM_MC_STEP) d = -BM_MC_STEP - m->in[a];
    m->at[a] = (uint8_t)(m->at[a] + d);
    m->in[a] += d; m->keep[a] -= d;
}
static inline void bm_mc_move(struct bm_mousecount *m, int dx, int dy)
{
    const int d[2] = { dx, dy };
    int over = 0;
    for (int a = 0; a < 2; a++) {
        if ((d[a] < 0 && m->keep[a] > 0) || (d[a] > 0 && m->keep[a] < 0)) m->keep[a] = 0;      /* the hand turned round */
        m->keep[a] += d[a];
        bm_mc_axis(m, a);
        if (m->keep[a]) over = 1;
        while (m->keep[a] > BM_MC_KEEP || m->keep[a] < -BM_MC_KEEP) {
            const int k = m->keep[a] > 0 ? m->keep[a] - BM_MC_KEEP : m->keep[a] + BM_MC_KEEP;
            m->lost += (uint32_t)(k < 0 ? -k : k); m->keep[a] -= k;
        }
    }
    m->held += (uint32_t)over;
}
/* the Amiga reads the counter: what it gets; then there is room for more */
static inline uint16_t bm_mc_look(struct bm_mousecount *m, uint64_t us)
{
    if (us - m->looked >= BM_MC_LOOK_US) {
        m->looked = us;
        m->shown = (uint16_t)(m->at[1] << 8 | m->at[0]);
        for (int a = 0; a < 2; a++) { m->in[a] = 0; bm_mc_axis(m, a); }
    }
    return m->shown;
}
#endif

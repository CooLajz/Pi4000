/* bm_rtgrate.h - v2.08: one picture rate for the whole Amiga while a Picasso96
 * screen is up (bm_cfg.c, aga_glue.c, tests/test_v208_rtgrate.c).
 *
 * With every new view of a graphics card's screen, Picasso96's own vertical
 * blank routine puts 0 into BEAMCON0: NTSC. On a PAL machine the chipset
 * behind the Workbench then ran at 59 pictures, and a program that takes the
 * machine over from there and waits for a line beyond 262 waited for ever
 * (probably issue #114). The machine's setting counts now: PAL is 50 Hz in
 * every resolution. The one exception is the user's own choice: a mode made
 * with Picasso96Mode for about 60 Hz runs everything at 60, HDMI too. The
 * modes uaegfx.card brings along say 50.
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef BM_RTGRATE_H
#define BM_RTGRATE_H
#include <stdint.h>

/* the rate the mode asks for (0: not known) -> 50 or 60 */
static inline int rtgrate_of(uint32_t hz) { return hz >= 55u ? 60 : 50; }

/* rtg.library 40.3945 (Picasso96 2.0): move.w d4,$1dc(a0), the rest is never
   at home there. Programs that want NTSC write BEAMCON0 their own way. */
#define RTGRATE_P96_WRITE 0x314401dcu

/* The CPU's PC is that of the translated block, the write comes a few
   instructions later. p: the code there, n: how many bytes may be read */
static inline uint32_t rtgrate_find(const uint8_t *p, uint32_t n)
{
    for (uint32_t i = 0; i + 4u <= n; i += 2u)
        if (p[i] == 0x31 && p[i + 1] == 0x44 && p[i + 2] == 0x01 && p[i + 3] == 0xdc) return RTGRATE_P96_WRITE;
    return 0;
}

/* BEAMCON0 as it should be written. pal: the machine's setting; on: a
   Picasso96 screen is up; op: the instruction that writes */
static inline uint16_t rtgrate_beamcon0(uint16_t v, int pal, int on, uint32_t hz, uint32_t op)
{
    return pal && on && op == RTGRATE_P96_WRITE && rtgrate_of(hz) == 50 ? (uint16_t)(v | 0x20u) : v;
}

/* What has to change, asked again and again. A state counts once it has stood
   for 100 ms: screens are often changed several times in a row. */
struct rtgrate { int seen, now, hdmi; uint64_t since; };   /* 0: no Picasso96 screen, 50, 60; hdmi: 1 = we made it 60 */
#define RTGRATE_BEAM50 1
#define RTGRATE_BEAM60 2
#define RTGRATE_HDMI60 4
#define RTGRATE_HDMI50 8
static inline int rtgrate_step(struct rtgrate *s, int pal, int on, uint32_t hz, uint64_t t, uint64_t tick_hz)
{
    if (!pal) { s->seen = s->now = s->hdmi = 0; return 0; }   /* NTSC: 60 as it is */
    int want = on ? rtgrate_of(hz) : 0;
    if (want != s->seen) { s->seen = want; s->since = t; return 0; }
    if (want == s->now || t - s->since < tick_hz / 10u) return 0;
    s->now = want;
    return (want == 50 ? RTGRATE_BEAM50 : want == 60 ? RTGRATE_BEAM60 : 0)   /* without one the Amiga's own screen sets it */
           | (want == 60 && !s->hdmi ? RTGRATE_HDMI60 : want != 60 && s->hdmi ? RTGRATE_HDMI50 : 0);
}
#endif

#include <assert.h>
#include "bm_rtgrate.h"

/* v2.08: the picture rate while a Picasso96 screen is up */
static struct rtgrate s;
static uint64_t t;
static int run(int pal, int on, uint32_t hz, int ms)      /* what was asked for in that time */
{
    int r = 0;
    while (ms--) { int k = rtgrate_step(&s, pal, on, hz, t, 1000); assert(!(r & k)); r |= k; if (k & RTGRATE_HDMI60) s.hdmi = 1; if (k & RTGRATE_HDMI50) s.hdmi = 0; t++; }
    return r;
}
int main(void)
{
    const uint32_t p96 = RTGRATE_P96_WRITE, other = 0x3b7c0000u;
    assert(rtgrate_beamcon0(0, 1, 1, 50, p96) == 0x20 && rtgrate_beamcon0(0, 1, 1, 0, p96) == 0x20);
    assert(rtgrate_beamcon0(0, 1, 1, 60, p96) == 0 && rtgrate_beamcon0(0, 1, 1, 72, p96) == 0);   /* chosen */
    assert(rtgrate_beamcon0(0, 0, 1, 50, p96) == 0);                                              /* an NTSC machine */
    assert(rtgrate_beamcon0(0, 1, 0, 50, p96) == 0);                                              /* an NTSC: screen of the Amiga */
    assert(rtgrate_beamcon0(0, 1, 1, 50, other) == 0);                                            /* a program's own NTSC */

    /* rtg.library 40.3945 from 0xb338: btst #4,$1c7(a1) / beq / move.w d4,$1dc(a0) / bclr */
    const uint8_t code[] = { 0x08,0x29,0x00,0x04,0x01,0xc7, 0x67,0x0a, 0x31,0x44,0x01,0xdc, 0x08,0xa9 };
    assert(rtgrate_find(code, sizeof code) == p96 && rtgrate_find(code + 8, 4) == p96);
    assert(!rtgrate_find(code, 11) && !rtgrate_find(code + 10, 4) && !rtgrate_find(code, 0));

    assert(run(1, 0, 0, 500) == 0);                             /* no Picasso96: nothing */
    assert(run(1, 1, 50, 99) == 0 && run(1, 1, 50, 300) == RTGRATE_BEAM50);
    assert(run(1, 0, 50, 300) == 0);                            /* the Amiga's own screen, HDMI was never changed */
    assert(run(1, 1, 60, 300) == (RTGRATE_BEAM60 | RTGRATE_HDMI60));
    assert(run(1, 1, 72, 300) == 0);
    assert(run(1, 0, 60, 300) == RTGRATE_HDMI50);
    assert(run(1, 1, 60, 300) == (RTGRATE_BEAM60 | RTGRATE_HDMI60));
    assert(run(1, 1, 50, 300) == (RTGRATE_BEAM50 | RTGRATE_HDMI50));
    for (int i = 0; i < 20; i++) assert(run(1, i & 1, 60, 50) == 0);   /* back and forth: HDMI stays */
    assert(run(1, 1, 60, 300) == (RTGRATE_BEAM60 | RTGRATE_HDMI60));
    assert(run(0, 1, 60, 300) == 0 && s.hdmi == 0);             /* NTSC chosen in the menu: HDMI is its business */
    assert(run(0, 0, 50, 300) == 0);
    return 0;
}

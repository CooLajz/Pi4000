/* One-shot M1 experiment, core 2 only. Never linked by normal builds.
 * SPDX-License-Identifier: MIT */
#include "vm.h"
#include "bm_fat.h"
#include "bm_update.h"
extern int bm_osd_sd_ok(void), bm_osd_off_state(void);
extern void kprintf(const char *, ...);
extern uint32_t m1_native(uint32_t);
static inline uint64_t ticks(void)
{
    uint64_t t;
    __asm__ volatile("isb; mrs %0,cntvct_el0" : "=r"(t) :: "memory");
    return t;
}

static m1_program programs[2];
static int read_program(unsigned i)
{
    static const char *names[] = {"amiga/config/m1disk.wasm","amiga/config/m1flip.wasm"};
    uint8_t bytes[M1_MAX];
    bm_file_t f;
    uint64_t t = ticks();
    if (bm_fat_find(names[i],&f) || f.is_dir || !f.size || f.size > M1_MAX ||
        bm_fat_read(&f,bytes,(uint32_t)f.size) != (int)f.size) return 0;
    uint64_t t1 = ticks();
    if (m1_load(&programs[i],bytes,(size_t)f.size)) return 0;
    uint64_t t2 = ticks();
    kprintf("[M1] module=%u bytes=%u read=%u validate=%u\n",i,(unsigned)f.size,
            (unsigned)(t1-t),(unsigned)(t2-t1));
    return 1;
}

void m1_service(void)
{
    static uint64_t hz, next;
    static unsigned loaded, samples, errors, totals[3], worst[3], sums[3];
    static int done;
    if (done) return;
    if (!hz) {
        __asm__ volatile("mrs %0,cntfrq_el0" : "=r"(hz));
        next = ticks() + hz * 10;
    }
    uint64_t now = ticks();
    if (now < next || !bm_osd_sd_ok() || bm_upd_busy() || bm_osd_off_state()) return;
    if (loaded < 2) {
        if (!read_program(loaded)) {
            kprintf("[M1] load failure %u\n",loaded);
            done = 1;
            return;
        }
        loaded++;
        next = now + hz;
        return;
    }
    next = now + hz/50;
    /* Synthetic 0..3 activity mask, 16 calls per sample. No GPIO access. */
    for (unsigned j=0; j<3; ++j) {
        uint32_t sum=0;
        uint64_t start=ticks();
        for (unsigned k=0; k<16; k++) {
            uint32_t arg=(samples+k)&3, y=0;
            if (j==2) y=m1_native(arg);
            else if (m1_run(&programs[j],arg,&y)) errors++;
            if (y != (j==0 ? (arg&1) : (arg^3))) errors++;
            sum+=y;
        }
        unsigned duration=(unsigned)(ticks()-start);
        totals[j]+=duration;
        if (duration>worst[j]) worst[j]=duration;
        sums[j]+=sum;
    }
    if (++samples % 500 == 0) {
        kprintf("[M1] hz=%u calls=%u errors=%u ticks=%u/%u/%u max16=%u/%u/%u sums=%u/%u/%u\n",
                (unsigned)hz,samples*16,errors,totals[0],totals[1],totals[2],
                worst[0],worst[1],worst[2],sums[0],sums[1],sums[2]);
    }
    if (samples==1500) done=1;
}

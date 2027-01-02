/* Disposable board harness. Keep this out of normal kernel builds.
 * SPDX-License-Identifier: MIT */
#include "bm_update.h"
#include "dispatch.h"

extern int bm_osd_sd_ok(void), bm_osd_off_state(void);
extern void kprintf(const char *, ...);
extern int scheduling_checks(void), argon_checks(void);

static uint64_t counter(void)
{
    uint64_t t;
    __asm__ volatile("isb; mrs %0,cntvct_el0" : "=r"(t) :: "memory");
    return t;
}

void scheduling_service(void)
{
    static int done;
    static uint64_t due, hz;
    if (done) return;
    if (!hz) {
        __asm__ volatile("mrs %0,cntfrq_el0" : "=r"(hz));
        due = counter() + 10 * hz;
    }
    if (counter() < due || !bm_osd_sd_ok() || bm_upd_busy() || bm_osd_off_state()) return;
    done = 1;
    uint64_t start = counter();
    int queues = scheduling_checks();
    uint64_t middle = counter();
    int fan = argon_checks();
    uint64_t end = counter();
    kprintf("[M2Q] queues=%d fan=%d owner=%u hz=%u queue_ticks=%u fan_ticks=%u\n",
            queues, fan, (unsigned)sizeof(p4_dispatch), (unsigned)hz,
            (unsigned)(middle - start), (unsigned)(end - middle));
}

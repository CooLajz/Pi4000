/* One-shot, opt-in test only. The regular kernel does not link this file.
 * SPDX-License-Identifier: MIT */
#include "host.h"
#include <string.h>

/* Exact outputs of preview.py new org.example.{drive,motor} --source ...
 * One synthetic input each. Never approve arbitrary files from the web share. */
static const p4_approval approved[] = {
    {{
        0x71,0x49,0xa6,0x08,0x73,0xb5,0xc4,0x51,
        0x1e,0x86,0x28,0x82,0xb2,0x4f,0x91,0xd8,
        0xfc,0x8e,0xb1,0x10,0xa7,0xa9,0x78,0xbc,
        0x85,0xd4,0x9a,0xed,0xc0,0xc5,0x7d,0xa1
    }, 1},
    {{
        0x6a,0x5d,0x15,0x28,0x22,0x81,0x94,0xea,
        0xe0,0x91,0xaa,0xdb,0x11,0x7b,0x70,0xe5,
        0xa6,0xb7,0x29,0x3d,0x40,0xe6,0xd5,0x86,
        0xc7,0x4e,0xd5,0xf8,0x96,0xa6,0x55,0xba
    }, 1}
};

static m2_host host;
static unsigned drive, motor, samples, errors, peak_scan, peak_tick;
static uint64_t next, recheck;
static enum { WAIT, LOAD, RUN, STOP, CHECK_FLAG, DONE } phase;

#ifdef BM_FAT_HOST_TEST
#include <stdio.h>
#define kprintf printf
static uint64_t ticks(void) { return 0; }
#else
#include "bm_update.h"
extern int bm_osd_sd_ok(void), bm_osd_off_state(void);
extern void kprintf(const char *, ...);
static uint64_t ticks(void)
{
    uint64_t t;
    __asm__ volatile("isb; mrs %0,cntvct_el0" : "=r"(t) :: "memory");
    return t;
}
#endif

static int enable_examples(void)
{
    if (host.count != 2) return 0;
    for (unsigned i = 0; i < 2; ++i) {
        if (host.slots[i].status != P4_REVIEW || host.slots[i].tick.running) return 0;
        if (!memcmp(host.slots[i].tick.digest, approved[0].package, 32)) drive = i;
        else if (!memcmp(host.slots[i].tick.digest, approved[1].package, 32)) motor = i;
        else return 0;
    }
    return drive != motor && m2_control(&host, drive, &approved[0]) == P4_OK &&
           m2_control(&host, motor, &approved[1]) == P4_OK;
}

static void trial(uint64_t ms)
{
    if (phase == DONE || ms < next) return;
    if (phase == WAIT || phase == STOP) {
        m2_begin(&host, "amiga/config/p4m2");
        phase = phase == WAIT ? LOAD : CHECK_FLAG;
    }
    if (phase == LOAD || phase == CHECK_FLAG) {
        next = ms + 20;
        uint64_t start = ticks();
        p4_status rc = m2_discover(&host);
        unsigned elapsed = (unsigned)(ticks() - start);
        if (elapsed > peak_scan) peak_scan = elapsed;
        if (rc == P4_PENDING) return;
        if (phase == CHECK_FLAG) {
            kprintf("[M2] emergency=%u published=%u\n", (unsigned)(rc == P4_DISABLED), host.count);
            phase = DONE;
        } else if (rc != P4_OK || !enable_examples()) {
            kprintf("[M2] blocked status=%u count=%u\n", (unsigned)rc, host.count);
            phase = DONE;
        } else {
            kprintf("[M2] active=2 bytes=%u scan_max_ticks=%u\n", (unsigned)sizeof host, peak_scan);
            recheck = ms + 90000;
            phase = RUN;
        }
        return;
    }
    if (samples == 500 && m2_control(&host, motor, NULL) != P4_DISABLED) ++errors;
    if (samples == 600 && m2_control(&host, motor, &approved[1]) != P4_OK) ++errors;
    uint32_t mask = samples & 3;
    uint64_t start = ticks();
    m2_timer(&host, ms, mask, 3);
    unsigned elapsed = (unsigned)(ticks() - start);
    if (elapsed > peak_tick) peak_tick = elapsed;
    unsigned expected = samples >= 500 && samples < 600 ? 0 : (mask & 2);
    if (host.slots[drive].output != (mask & 1) || host.slots[motor].output != expected) ++errors;
    next = ms + M2_INTERVAL_MS;
    if (++samples == 1500) {
        m2_control(&host, drive, NULL);
        m2_control(&host, motor, NULL);
        kprintf("[M2] drive=%u motor=%u errors=%u tick_max_ticks=%u\n",
                host.slots[drive].calls, host.slots[motor].calls, errors, peak_tick);
        next = recheck;
        phase = STOP;
    }
}

#ifndef BM_FAT_HOST_TEST
void m2_service(void)
{
    static uint64_t hz, origin;
    if (phase == DONE) return;
    if (!hz) {
        __asm__ volatile("mrs %0,cntfrq_el0" : "=r"(hz));
        origin = ticks();
        next = 10000;
        kprintf("[M2] hz=%u\n", (unsigned)hz);
    }
    uint64_t ms = (ticks() - origin) * 1000 / hz;
    if (ms < next || !bm_osd_sd_ok() || bm_upd_busy() || bm_osd_off_state()) return;
    trial(ms);
}
#endif

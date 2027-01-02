/* Disposable Pi 4 recovery test. No grants, outputs or card writes.
 * The host runs this same controller with a simulated clock.
 * SPDX-License-Identifier: MIT */
#include "host.h"

#ifdef BM_FAT_HOST_TEST
#include <stdio.h>
#define kprintf printf
#else
#include "bm_update.h"
extern int bm_osd_sd_ok(void), bm_osd_off_state(void);
extern void kprintf(const char *, ...);
#endif

/* Count only the scanner's calls, independently of other card users.
 * This translation unit takes the place of scan.c in the test build. */
static unsigned dir_calls, file_reads;
static int count_dir(const bm_file_t *d, int (*cb)(const bm_file_t *, void *), void *ctx)
{
    ++dir_calls;
    return bm_fat_list_dir(d, cb, ctx);
}

static int count_read(const bm_file_t *f, uint64_t off, void *buf, uint32_t len)
{
    ++file_reads;
    return bm_fat_read_at(f, off, buf, len);
}

#define bm_fat_list_dir count_dir
#define bm_fat_read_at count_read
#include "scan.c"
#undef bm_fat_read_at
#undef bm_fat_list_dir

enum recovery_state { START_SCAN, SCANNING, PAUSED, BLOCKED, REVIEW, FAILED };
static struct {
    m2_host h;
    uint64_t due;
    unsigned attempts, steps;
    enum recovery_state state;
} recovery;

static int quiet(const m2_host *h)
{
    for (unsigned i = 0; i < P4_PACKAGES; ++i) {
        const m2_slot *s = &h->slots[i];
        if (s->tick.running || s->tick.inputs || s->calls || s->output) return 0;
    }
    return 1;
}

static void recovery_step(uint64_t ms)
{
    m2_host *h = &recovery.h;
    if (recovery.state == PAUSED || recovery.state == REVIEW ||
        recovery.state == FAILED || ms < recovery.due) return;
    if (recovery.state == START_SCAN || recovery.state == BLOCKED) {
        m2_begin(h, "amiga/config/p4m2");
        dir_calls = file_reads = recovery.steps = 0;
        recovery.state = SCANNING;
        ++recovery.attempts;
    }
    recovery.due = ms + M2_INTERVAL_MS;
    ++recovery.steps;
    p4_status rc = m2_discover(h);
    if (!quiet(h) || recovery.steps > 20) goto fail;
    if (rc == P4_PENDING) {
        if (h->count) goto fail;
        /* Deliberately stop between packages, with one validated program
         * still staged in RAM. Only an external restart can leave PAUSED. */
        if (recovery.attempts == 1 && h->scan.index == 1) {
            if (h->scan.count != 2 || h->scan.items[0].status != P4_OK ||
                !h->slots[0].tick.program.size || file_reads != 2) goto fail;
            recovery.state = PAUSED;
            kprintf("[M2R] paused staged=1 published=%u reads=%u steps=%u\n",
                    h->count, file_reads, recovery.steps);
        }
        return;
    }
    if (rc == P4_DISABLED) {
        if (h->count || file_reads || dir_calls != 1 || recovery.steps != 2) goto fail;
        recovery.state = BLOCKED;
        kprintf("[M2R] disabled scan=%u published=%u reads=%u steps=%u\n",
                recovery.attempts, h->count, file_reads, recovery.steps);
        /* Test-only, finite retries to observe removal of the marker. */
        recovery.due = recovery.attempts < 12 ? ms + 15000 : UINT64_MAX;
        return;
    }
    if (rc != P4_OK || recovery.attempts == 1 || h->count != 2 || file_reads != 4)
        goto fail;
    for (unsigned i = 0; i < h->count; ++i)
        if (h->slots[i].status != P4_REVIEW || !h->slots[i].tick.program.size) goto fail;
    m2_timer(h, ms, 3, 3);
    if (!quiet(h)) goto fail;
    recovery.state = REVIEW;
    kprintf("[M2R] review=%u reads=%u running=0 calls=0 steps=%u\n",
            h->count, file_reads, recovery.steps);
    return;
fail:
    recovery.state = FAILED;
    kprintf("[M2R] failed status=%u steps=%u reads=%u published=%u\n",
            (unsigned)rc, recovery.steps, file_reads, h->count);
}

#ifndef BM_FAT_HOST_TEST
void m2_recovery_service(void)
{
    static uint64_t hz, origin;
    uint64_t now;
    if (recovery.state == PAUSED || recovery.state == REVIEW || recovery.state == FAILED) return;
    __asm__ volatile("mrs %0,cntvct_el0" : "=r"(now));
    if (!hz) {
        __asm__ volatile("mrs %0,cntfrq_el0" : "=r"(hz));
        origin = now;
        recovery.due = 10000;
    }
    uint64_t ms = (now - origin) * 1000 / hz;
    if (ms < recovery.due || !bm_osd_sd_ok() || bm_upd_busy() || bm_osd_off_state()) return;
    recovery_step(ms);
}
#endif

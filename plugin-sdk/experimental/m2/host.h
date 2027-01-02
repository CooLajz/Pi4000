/* The host and the test build share this controller. One service owner.
 * SPDX-License-Identifier: MIT */
#ifndef PI4000_M2_HOST_H
#define PI4000_M2_HOST_H

#include "scan.h"
#include "tick.h"

enum { M2_INTERVAL_MS = 20 };

typedef struct {
    m2_tick tick;
    p4_status status;
    uint32_t calls, output;
} m2_slot;

typedef struct {
    p4_scan scan;
    uint8_t code[M1_MAX];
    m2_slot slots[P4_PACKAGES];
    unsigned count;
    uint64_t next_ms;
} m2_host;

/* Begin also stops all previous instances. The host owns no hardware.
 * Pass "amiga" for the data partition or an isolated parent in tests. */
void m2_begin(m2_host *h, const char *parent);
p4_status m2_discover(m2_host *h);
/* NULL revokes a grant. No automatic reactivation after a rescan. */
p4_status m2_control(m2_host *h, unsigned i, const p4_approval *approval);
/* One synthetic snapshot at most per period. No filesystem operations. */
void m2_timer(m2_host *h, uint64_t now_ms, uint32_t state, uint32_t valid);

#endif

/* Cooperative, single-owner service prototype. No I/O inside this module.
 * SPDX-License-Identifier: MIT */
#ifndef PI4000_PLUGIN_DISPATCH_H
#define PI4000_PLUGIN_DISPATCH_H

#include "access.h"
#include "reserve.h"

enum { P4_DEPTH = 4, P4_MAX_WAIT_MS = 5000, P4_STOP_MS = 250 };
typedef enum { P4_OFF, P4_STARTING, P4_LIVE, P4_STOPPING, P4_HELD } p4_phase;
typedef enum { P4_IDLE, P4_BEGIN_IO, P4_CANCEL_IO, P4_CLEANUP } p4_action;
typedef enum { P4_QUEUED, P4_REPLACED, P4_FULL, P4_DENIED } p4_submission;
typedef enum { P4_ORDERED, P4_LATEST } p4_policy;

/* The owner keeps this snapshot alive until cleanup. Resolve settings and
 * routes together. A routing change must invalidate the selected target. */
typedef struct {
    p4_binding binding;
    m2_selection settings;
    uint8_t digest[32];
} p4_live;

typedef struct {
    uint64_t deadline;
    uint32_t value;
    uint8_t service, latest;
} p4_request;
typedef struct {
    uint64_t session, ticket;
    p4_request request;
    p4_resource resource;
} p4_job;
typedef struct {
    const p4_live *live;
    m2_access access;
    uint64_t session, stopping_at;
    p4_request queue[P4_DEPTH];
    p4_job active;
    unsigned count, peak, full, replaced, cancelled, expired;
    p4_phase phase;
    int abort_sent, cleanup_sent;
} p4_client;
typedef struct {
    p4_board board;
    m2_sessions sessions;
    uint64_t last_ticket;
    p4_claims held[P4_PACKAGES];
    p4_client clients[P4_PACKAGES];
    unsigned cursor, bus_cursor[P4_BUSES];
    int shutdown;
} p4_dispatch;

/* Zero-initialize once, off the kernel stack. Install the trusted inventory
 * before activation. Open only after explicit package and resource review.
 * Initialize the reserved devices, then call ready or stop on failure. */
uint64_t p4_open(p4_dispatch *d, unsigned slot, const p4_live *live,
                 const p4_claims *claims, uint32_t approved, p4_conflict *why);
int p4_ready(p4_dispatch *d, uint64_t session, uint64_t now);
p4_submission p4_submit(p4_dispatch *d, uint64_t session, unsigned service,
                        p4_policy policy, uint32_t value, uint64_t now, unsigned wait_ms);

/* Supply monotonic milliseconds. Start at most one nonblocking action per
 * pass. The adapter reports completion even for cancelled jobs. A false
 * return from complete means the result must never reach plugin code. */
p4_action p4_poll(p4_dispatch *d, uint64_t now, p4_job *job);
int p4_complete(p4_dispatch *d, uint64_t session, uint64_t ticket, uint64_t now);
void p4_stop(p4_dispatch *d, uint64_t session, uint64_t now);
void p4_stop_all(p4_dispatch *d, uint64_t now);
/* True only after global stop and every cleanup confirmation. */
int p4_stopped(const p4_dispatch *d);
/* Confirm only after the owner has removed timers, closed handles and
 * restored safe outputs. Failed or missing confirmation retains all claims. */
int p4_closed(p4_dispatch *d, uint64_t session, int safe);
#endif

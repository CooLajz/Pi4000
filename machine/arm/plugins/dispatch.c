/* Bounded queues and asynchronous teardown on the service core.
 * SPDX-License-Identifier: MIT */
#include "dispatch.h"
#include <string.h>

static p4_client *lookup(p4_dispatch *d, uint64_t session)
{
    if (session)
        for (unsigned i = 0; i < P4_PACKAGES; ++i)
            if (d->clients[i].session == session) return &d->clients[i];
    return NULL;
}

uint64_t p4_open(p4_dispatch *d, unsigned slot, const p4_live *live,
                 const p4_claims *claims, uint32_t approved, p4_conflict *why)
{
    *why = (p4_conflict){P4_SERVICE_MAX, P4_NO_OWNER};
    if (d->shutdown || slot >= P4_PACKAGES || d->clients[slot].phase != P4_OFF)
        return 0;
    p4_client *c = &d->clients[slot];
    if (m2_allow(&c->access, &live->binding, live->digest, approved,
                 &live->settings, &d->sessions) != P4_OK) return 0;
    if (!p4_reserve(&d->board, d->held, slot, claims, c->access.package.allowed, why)) {
        m2_revoke(&c->access);
        return 0;
    }
    c->live = live;
    c->phase = P4_STARTING;
    return c->session = c->access.session;
}

static void stop(p4_client *c, uint64_t now)
{
    if (c->phase != P4_LIVE && c->phase != P4_STARTING) return;
    c->phase = P4_STOPPING;
    c->stopping_at = now;
    m2_revoke(&c->access);
    c->cancelled += c->count;
    c->count = 0;
    memset(c->queue, 0, sizeof c->queue);
}

void p4_stop(p4_dispatch *d, uint64_t session, uint64_t now)
{
    p4_client *c = lookup(d, session);
    if (c) stop(c, now);
}

void p4_stop_all(p4_dispatch *d, uint64_t now)
{
    d->shutdown = 1;
    for (unsigned i = 0; i < P4_PACKAGES; ++i) stop(&d->clients[i], now);
}

int p4_stopped(const p4_dispatch *d)
{
    if (!d->shutdown) return 0;
    for (unsigned i = 0; i < P4_PACKAGES; ++i)
        if (d->clients[i].phase != P4_OFF) return 0;
    return 1;
}

static uint32_t check(p4_client *c, uint64_t now)
{
    if (c->phase != P4_STARTING && c->phase != P4_LIVE) return 0;
    const p4_live *live = c->live;
    uint32_t allowed;
    if (m2_check(&c->access, &live->binding, live->digest, &live->settings,
                 c->session, &allowed) != P4_OK) stop(c, now);
    return allowed;
}

int p4_ready(p4_dispatch *d, uint64_t session, uint64_t now)
{
    p4_client *c = lookup(d, session);
    if (!c || c->phase != P4_STARTING) return 0;
    check(c, now);
    if (c->phase != P4_STARTING) return 0;
    c->phase = P4_LIVE;
    return 1;
}

static void update(p4_client *c, uint64_t now)
{
    if (c->phase == P4_OFF) return;
    uint32_t allowed = check(c, now);
    if (c->active.ticket && c->phase == P4_LIVE && now >= c->active.request.deadline) {
        ++c->expired;
        stop(c, now);
    }
    if (c->phase == P4_STOPPING && now - c->stopping_at >= P4_STOP_MS)
        c->phase = P4_HELD;
    unsigned kept = 0;
    for (unsigned i = 0; i < c->count; ++i) {
        p4_request r = c->queue[i];
        if (now >= r.deadline) ++c->expired;
        else if (!(allowed & (1u << r.service))) ++c->cancelled;
        else c->queue[kept++] = r;
    }
    c->count = kept;
}

p4_submission p4_submit(p4_dispatch *d, uint64_t session, unsigned service,
                        p4_policy policy, uint32_t value, uint64_t now, unsigned wait_ms)
{
    p4_client *c = lookup(d, session);
    if (!c || c->phase != P4_LIVE || service >= P4_SERVICE_MAX ||
        (policy != P4_ORDERED && policy != P4_LATEST) || !wait_ms ||
        wait_ms > P4_MAX_WAIT_MS || now > UINT64_MAX - wait_ms) return P4_DENIED;
    update(c, now);
    if (!(c->access.package.allowed & (1u << service))) return P4_DENIED;
    p4_request r = {now + wait_ms, value, (uint8_t)service, policy == P4_LATEST};
    /* Only the adjacent state update can be superseded. Never cross an
     * ordered command or overwrite a request already handed to a driver. */
    if (r.latest && c->count) {
        p4_request *last = &c->queue[c->count - 1];
        if (last->latest && last->service == service) {
            *last = r;
            ++c->replaced;
            return P4_REPLACED;
        }
    }
    if (c->count == P4_DEPTH) { ++c->full; return P4_FULL; }
    c->queue[c->count++] = r;
    if (c->count > c->peak) c->peak = c->count;
    return P4_QUEUED;
}

/* Rotate contenders independently of unrelated work on other buses. */
static int bus_turn(const p4_dispatch *d, unsigned slot, p4_resource r)
{
    unsigned first = P4_PACKAGES;
    for (unsigned n = 0; n < P4_PACKAGES; ++n) {
        unsigned i = (d->bus_cursor[r.bus] + n) % P4_PACKAGES;
        const p4_client *c = &d->clients[i];
        if (c->active.ticket) {
            if (p4_same_bus(r, c->active.resource)) return 0;
        } else if (first == P4_PACKAGES && c->phase == P4_LIVE && c->count &&
                   p4_same_bus(r, d->held[i].service[c->queue[0].service])) {
            first = i;
        }
    }
    return first == slot;
}

p4_action p4_poll(p4_dispatch *d, uint64_t now, p4_job *job)
{
    *job = (p4_job){0};
    for (unsigned i = 0; i < P4_PACKAGES; ++i) update(&d->clients[i], now);
    for (unsigned offset = 0; offset < P4_PACKAGES; ++offset) {
        unsigned i = (d->cursor + offset) % P4_PACKAGES;
        p4_client *c = &d->clients[i];
        p4_action action;
        if (c->active.ticket) {
            unsigned service = c->active.request.service;
            if (c->abort_sent || (c->access.package.allowed & (1u << service))) continue;
            c->abort_sent = 1;
            ++c->cancelled;
            *job = c->active;
            action = P4_CANCEL_IO;
        } else if (c->phase == P4_STOPPING || c->phase == P4_HELD) {
            if (c->cleanup_sent) continue;
            c->cleanup_sent = 1;
            job->session = c->session;
            action = P4_CLEANUP;
        } else {
            if (c->phase != P4_LIVE || !c->count) continue;
            p4_request r = c->queue[0];
            p4_resource resource = d->held[i].service[r.service];
            if (resource.kind == P4_I2C || resource.kind == P4_SPI) {
                if (!bus_turn(d, i, resource)) continue;
                d->bus_cursor[resource.bus] = (i + 1) % P4_PACKAGES;
            }
            if (d->last_ticket == UINT64_MAX) { p4_stop_all(d, now); return P4_IDLE; }
            --c->count;
            memmove(c->queue, c->queue + 1, c->count * sizeof r);
            c->active = (p4_job){c->session, ++d->last_ticket, r, resource};
            *job = c->active;
            action = P4_BEGIN_IO;
        }
        d->cursor = (i + 1) % P4_PACKAGES;
        return action;
    }
    return P4_IDLE;
}

int p4_complete(p4_dispatch *d, uint64_t session, uint64_t ticket, uint64_t now)
{
    p4_client *c = lookup(d, session);
    if (!c || !ticket || ticket != c->active.ticket) return 0;
    update(c, now);
    int deliver = !c->abort_sent && c->phase == P4_LIVE &&
                  (c->access.package.allowed & (1u << c->active.request.service));
    c->active = (p4_job){0};
    c->abort_sent = 0;
    return deliver;
}

int p4_closed(p4_dispatch *d, uint64_t session, int safe)
{
    p4_client *c = lookup(d, session);
    if (!c || !c->cleanup_sent || c->active.ticket) return 0;
    if (!safe) { c->phase = P4_HELD; return 0; }
    d->held[c - d->clients] = (p4_claims){0};
    memset(c, 0, sizeof *c);
    return 1;
}

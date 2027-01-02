/* M2 has no persistent settings, output drivers or shared plugin state.
 * SPDX-License-Identifier: MIT */
#include "host.h"
#include <string.h>

void m2_begin(m2_host *h, const char *parent)
{
    memset(h, 0, sizeof *h);
    p4_scan_begin(&h->scan, parent, h->code, sizeof h->code);
}

static p4_status inspect(void *ctx, unsigned i, const char *folder,
                         const uint8_t *ini, size_t ini_len,
                         const uint8_t *code, size_t code_len)
{
    m2_host *h = ctx;
    m2_tick *t = &h->slots[i].tick;
    m2_package p = {folder, ini, code, ini_len, code_len, 0};
    if (code) return m2_load(t, &p);
    p4_status rc = m2_prepare(t, &p, &m2_preview, 1);
    /* There is no settings reader in M2. Never assume a clean install. */
    if (rc == P4_OK && t->manifest.config) return P4_UPGRADE_CONFIG;
    return rc;
}

p4_status m2_discover(m2_host *h)
{
    if (h->scan.result != P4_PENDING) return h->scan.result;
    p4_status rc = p4_scan_step(&h->scan, inspect, h);
    if (rc == P4_OK) {
        h->count = h->scan.count;
        for (unsigned i = 0; i < h->count; ++i) {
            p4_status status = h->scan.items[i].status;
            h->slots[i].status = status == P4_OK ? P4_REVIEW : status;
        }
    } else if (rc != P4_PENDING) {
        /* Discard even valid programs when the final directory check fails. */
        memset(h->slots, 0, sizeof h->slots);
    }
    return rc;
}

p4_status m2_control(m2_host *h, unsigned i, const p4_approval *approval)
{
    if (i >= h->count) return P4_DISABLED;
    if (h->scan.items[i].status != P4_OK) return h->scan.items[i].status;
    m2_slot *slot = &h->slots[i];
    slot->output = 0;
    if (!approval) {
        slot->tick.running = 0;
        slot->tick.inputs = 0;
        return slot->status = P4_DISABLED;
    }
    return slot->status = m2_start(&slot->tick, approval);
}

void m2_timer(m2_host *h, uint64_t now_ms, uint32_t state, uint32_t valid)
{
    if (!h->count || now_ms < h->next_ms) return;
    h->next_ms = now_ms + M2_INTERVAL_MS;
    for (unsigned i = 0; i < h->count; ++i) {
        m2_slot *slot = &h->slots[i];
        if (!slot->tick.running) continue;
        slot->status = m2_step(&slot->tick, state, valid, &slot->output);
        ++slot->calls;
    }
}

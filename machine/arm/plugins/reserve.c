/* Single-owner reservations, including the pins a bus multiplexes.
 * SPDX-License-Identifier: MIT */
#include "reserve.h"

static uint32_t pin(unsigned n) { return n < 32 ? 1u << n : 0; }

int p4_same_bus(p4_resource a, p4_resource b)
{
    return (a.kind == P4_I2C || a.kind == P4_SPI) && a.kind == b.kind && a.bus == b.bus;
}

static int valid(const p4_board *board, p4_resource r)
{
    if (r.kind == P4_LISTENER) return !r.bus && r.number;
    if (r.kind == P4_INPUT || r.kind == P4_OUTPUT)
        return !r.bus && (pin(r.number) & board->header);
    if (r.kind != P4_I2C && r.kind != P4_SPI) return 0;
    if (r.bus >= P4_BUSES || board->bus[r.bus].kind != r.kind) return 0;
    uint32_t lines = board->bus[r.bus].pins;
    if (!lines || (lines & ~board->header)) return 0;
    if (r.kind == P4_I2C) return r.number >= 8 && r.number <= 0x77;
    return (pin(r.number) & board->header & ~lines) != 0;
}

static uint32_t pins(const p4_board *board, p4_resource r)
{
    if (r.kind == P4_INPUT || r.kind == P4_OUTPUT) return pin(r.number);
    if (r.kind == P4_SPI) return board->bus[r.bus].pins | pin(r.number);
    if (r.kind == P4_I2C) return board->bus[r.bus].pins;
    return 0;
}

static int overlaps(const p4_board *b, p4_resource a, p4_resource other)
{
    if (!other.kind) return 0;
    if (!valid(b, other)) return 1;
    if (p4_same_bus(a, other) || (a.kind == P4_LISTENER && other.kind == P4_LISTENER))
        return a.number == other.number;
    return (pins(b, a) & pins(b, other)) != 0;
}

int p4_reserve(const p4_board *b, p4_claims held[P4_PACKAGES], unsigned slot,
               const p4_claims *requested, uint32_t granted, p4_conflict *why)
{
    *why = (p4_conflict){P4_SERVICE_MAX, P4_NO_OWNER};
    if (slot >= P4_PACKAGES) return 0;
    for (unsigned i = 0; i < P4_SERVICE_MAX; ++i) {
        if (!held[slot].service[i].kind) continue;
        *why = (p4_conflict){i, slot};
        return 0;
    }
    p4_claims staged = {0};
    for (unsigned i = 0; i < P4_SERVICE_MAX; ++i) {
        p4_resource r = requested->service[i];
        if (!(granted & (1u << i)) || !r.kind) continue;
        why->service = i;
        if (!valid(b, r)) return 0;
        if (pins(b, r) & b->occupied) { why->owner = P4_KERNEL; return 0; }
        for (unsigned owner = 0; owner <= P4_KERNEL; ++owner) {
            const p4_claims *set = owner == P4_KERNEL ? &b->kernel :
                                   owner == slot ? &staged : &held[owner];
            for (unsigned j = 0; j < P4_SERVICE_MAX; ++j) {
                if (!overlaps(b, r, set->service[j])) continue;
                why->owner = owner;
                return 0;
            }
        }
        staged.service[i] = r;
    }
    held[slot] = staged;
    why->service = P4_SERVICE_MAX;
    return 1;
}

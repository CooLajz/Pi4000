/* First adapter. All knowledge of the tick input bits lives here.
 * SPDX-License-Identifier: MIT */
#include "tick.h"
#include <string.h>

/* The positions are fixed for the full lifetime of wasm.tick.v1. */
enum { DRIVE = 0, MOTOR = 1, VALID_SHIFT = 4 };
static const p4_offer signals[] = {
    [DRIVE] = {"drives.activity", {1,0}},
    [MOTOR] = {"floppy.motor", {1,0}}
};
const p4_adapter m2_preview = {
    "wasm.tick.v1", {1,0}, signals, sizeof signals / sizeof signals[0]
};

static uint32_t input_bit(const p4_requirement *r)
{
    for (unsigned i = 0; i < m2_preview.count; ++i)
        if (!strcmp(signals[i].key, r->key) && signals[i].version.major == r->version.major)
            return 1u << i;
    return 0;
}

p4_status m2_prepare(m2_tick *t, const m2_package *pkg, const p4_adapter *catalog, size_t count)
{
    memset(t, 0, sizeof *t);
    p4_status rc = p4_parse(&t->manifest, pkg->directory, pkg->ini, pkg->ini_len, &t->line);
    if (rc != P4_OK) return rc;
    if (strcmp(t->manifest.profile, m2_preview.profile)) return P4_PROFILE;
    if (t->manifest.api.major != m2_preview.api.major) return P4_API;
    p4_binding binding;
    rc = p4_resolve(&t->manifest, catalog, count, pkg->config, &binding, &t->line);
    if (rc != P4_OK) return rc;
    /* A larger catalog cannot create new inputs in this fixed profile. */
    for (unsigned i = 0; i < t->manifest.count; i++) {
        const p4_requirement *r = &t->manifest.services[i];
        if (input_bit(r)) continue;
        if (!r->optional) {
            t->line = r->line;
            return P4_SERVICE;
        }
        binding.available &= ~(1u << i);
    }
    t->binding = binding;
    return P4_OK;
}

p4_status m2_load(m2_tick *t, const m2_package *pkg)
{
    if (!t->binding.adapter || t->program.size) return P4_PROGRAM;
    if (m1_load(&t->program, pkg->wasm, pkg->wasm_len) != M1_OK) return P4_PROGRAM;
    p4_digest(pkg->ini, pkg->ini_len, pkg->wasm, pkg->wasm_len, t->digest);
    return P4_OK;
}

p4_status m2_inspect(m2_tick *t, int disabled, const m2_package *pkg,
                     const p4_adapter *catalog, size_t count)
{
    if (disabled) {
        memset(t, 0, sizeof *t);
        return P4_DISABLED;
    }
    p4_status rc = m2_prepare(t, pkg, catalog, count);
    return rc == P4_OK ? m2_load(t, pkg) : rc;
}

p4_status m2_start(m2_tick *t, const p4_approval *approval)
{
    t->running = 0;
    t->inputs = 0;
    if (!t->program.size) return P4_REVIEW;
    uint32_t granted;
    p4_status rc = p4_authorize(&t->binding, t->digest, approval, &granted);
    if (rc != P4_OK) return rc;

    /* Grant indices are manifest-local. Input bits are part of the ABI
     * and must never depend on manifest order or host discovery order. */
    for (unsigned i = 0; i < t->manifest.count; i++)
        if (granted & (1u << i)) t->inputs |= input_bit(&t->manifest.services[i]);
    t->running = 1;
    return P4_OK;
}

p4_status m2_step(m2_tick *t, uint32_t state, uint32_t valid, uint32_t *output)
{
    *output = 0;
    if (!t->running) return P4_DISABLED;
    valid &= t->inputs;
    int rc = m1_run(&t->program, (state & valid) | (valid << VALID_SHIFT), output);
    if (rc == M1_OK) return P4_OK;
    t->running = 0;
    return rc == M1_LIMIT ? P4_BUDGET : P4_PROGRAM;
}

/* A host experiment only. Do not expose this structure to a plugin.
 * SPDX-License-Identifier: MIT */
#ifndef PI4000_M2_TICK_H
#define PI4000_M2_TICK_H
#include "compat.h"
#include "vm.h"

typedef struct {
    p4_manifest manifest;
    p4_binding binding;
    m1_program program;
    uint8_t digest[32];
    unsigned line;
    uint32_t inputs;
    int running;
} m2_tick;

/* One read-only snapshot. config is the existing schema, zero if absent. */
typedef struct {
    const char *directory;
    const uint8_t *ini, *wasm;
    size_t ini_len, wasm_len;
    uint16_t config;
} m2_package;

extern const p4_adapter m2_preview;
p4_status m2_prepare(m2_tick *t, const m2_package *pkg, const p4_adapter *catalog, size_t count);
p4_status m2_load(m2_tick *t, const m2_package *pkg);
p4_status m2_inspect(m2_tick *t, int disabled, const m2_package *pkg,
                     const p4_adapter *catalog, size_t count);
p4_status m2_start(m2_tick *t, const p4_approval *approval);
p4_status m2_step(m2_tick *t, uint32_t state, uint32_t valid, uint32_t *output);
#endif

/* Pi4000 plugins: internal host-side compatibility decisions.
 * SPDX-License-Identifier: MIT */
#ifndef PI4000_PLUGIN_COMPAT_H
#define PI4000_PLUGIN_COMPAT_H
#include "manifest.h"

typedef struct {
    const char *key;
    p4_version version;
} p4_offer;

/* One adapter per (profile, API major). Only advertise versions
 * with the same behaviour for all supported earlier minors. */
typedef struct {
    const char *profile;
    p4_version api;
    const p4_offer *services;
    size_t count;
} p4_adapter;

/* Bits refer to the exact manifest's service order, never the host table.
 * These are in-memory values. Do not write C structs to the card. */
typedef struct {
    const p4_adapter *adapter;
    uint32_t available, required;
} p4_binding;

typedef struct {
    uint8_t package[32];
    uint32_t allowed;
} p4_approval;

/* Use a successfully parsed manifest and a trusted catalog of adapters.
 * saved_schema = 0 means no saved configuration (not a failed read).
 * On P4_SERVICE, line identifies the unmet requirement. */
p4_status p4_resolve(const p4_manifest *m, const p4_adapter *catalog, size_t count,
                     uint16_t saved_schema, p4_binding *binding, unsigned *line);

/* Digest for the two-file draft package. Not an origin signature. */
void p4_digest(const uint8_t *ini, size_t ini_len, const uint8_t *wasm,
               size_t wasm_len, uint8_t digest[32]);

/* Record an explicit choice after validation, limited to current offers. */
p4_approval p4_approve(const p4_binding *binding, const uint8_t digest[32],
                       uint32_t selected);

/* A missing approval never enables a plugin. */
p4_status p4_authorize(const p4_binding *binding, const uint8_t digest[32],
                       const p4_approval *approval, uint32_t *granted);
#endif

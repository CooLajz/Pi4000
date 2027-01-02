/* SPDX-License-Identifier: MIT */
#include "compat.h"
#include "bm_crypto.h"
#include <string.h>

static int supports(p4_version offered, p4_version requested)
{
    return offered.major == requested.major && offered.minor >= requested.minor;
}

static int available(const p4_adapter *adapter, const p4_requirement *r)
{
    for (size_t i = 0; i < adapter->count; ++i) {
        const p4_offer *s = &adapter->services[i];
        if (!strcmp(r->key, s->key) && supports(s->version, r->version)) return 1;
    }
    return 0;
}

p4_status p4_resolve(const p4_manifest *m, const p4_adapter *catalog, size_t count,
                     uint16_t saved_schema, p4_binding *binding, unsigned *line)
{
    *line = 0;
    *binding = (p4_binding){0};
    const p4_adapter *adapter = NULL;
    p4_status missing = P4_PROFILE;
    for (size_t i = 0; i < count; ++i) {
        if (strcmp(catalog[i].profile, m->profile)) continue;
        missing = P4_API;
        if (supports(catalog[i].api, m->api)) {
            adapter = &catalog[i];
            break;
        }
    }
    if (!adapter) return missing;
    if (saved_schema > m->config) return P4_NEWER_CONFIG;
    if (saved_schema && saved_schema < m->config) return P4_UPGRADE_CONFIG;

    uint32_t found = 0, required = 0;
    for (unsigned i = 0; i < m->count; ++i) {
        const p4_requirement *r = &m->services[i];
        if (available(adapter, r)) found |= 1u << i;
        else if (!r->optional) {
            *line = r->line;
            return P4_SERVICE;
        }
        if (!r->optional) required |= 1u << i;
    }
    *binding = (p4_binding){adapter, found, required};
    return P4_OK;
}

void p4_digest(const uint8_t *ini, size_t ini_len, const uint8_t *wasm,
               size_t wasm_len, uint8_t digest[32])
{
    /* A valid manifest cannot contain NUL. The boundary is unambiguous. */
    bm_sha256_t sha;
    bm_sha256_init(&sha);
    bm_sha256_update(&sha, "Pi4000/package/1", sizeof "Pi4000/package/1");
    bm_sha256_update(&sha, ini, ini_len);
    bm_sha256_update(&sha, "", 1);
    bm_sha256_update(&sha, wasm, wasm_len);
    bm_sha256_final(&sha, digest);
}

p4_approval p4_approve(const p4_binding *binding, const uint8_t digest[32],
                       uint32_t selected)
{
    p4_approval result = {.allowed = selected & binding->available};
    memcpy(result.package, digest, sizeof result.package);
    return result;
}

p4_status p4_authorize(const p4_binding *binding, const uint8_t digest[32],
                       const p4_approval *approval, uint32_t *granted)
{
    *granted = 0;
    if (!binding->adapter || !approval || memcmp(digest, approval->package, 32))
        return P4_REVIEW;
    uint32_t mask = binding->available & approval->allowed;
    if ((mask & binding->required) != binding->required) return P4_REVIEW;
    *granted = mask;
    return P4_OK;
}

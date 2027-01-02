/* Resource-specific approval experiment. SPDX-License-Identifier: MIT */
#include "access.h"
#include <string.h>

void m2_revoke(m2_access *a)
{
    memset(a, 0, sizeof *a);
}

p4_status m2_check(m2_access *a, const p4_binding *binding, const uint8_t digest[32],
                   const m2_selection *current, uint64_t session, uint32_t *granted)
{
    *granted = 0;
    if (!session || a->session != session) return P4_REVIEW;
    a->package.allowed &= binding->available;
    for (unsigned i = 0; i < P4_SERVICE_MAX; ++i) {
        uint32_t bit = 1u << i;
        if (!(a->package.allowed & bit)) continue;
        m2_target was = a->approved.by_service[i], now = current->by_service[i];
        if (!now.object || !now.generation ||
            now.object != was.object || now.generation != was.generation)
            a->package.allowed &= ~bit;
    }
    p4_status rc = p4_authorize(binding, digest, &a->package, granted);
    if (rc != P4_OK) m2_revoke(a);
    return rc;
}

p4_status m2_allow(m2_access *a, const p4_binding *binding, const uint8_t digest[32],
                   uint32_t selected, const m2_selection *current, m2_sessions *sessions)
{
    if (sessions->last == UINT64_MAX) {
        m2_revoke(a);
        return P4_LIMIT;
    }
    a->package = p4_approve(binding, digest, selected);
    a->approved = *current;
    a->session = ++sessions->last;
    uint32_t granted;
    return m2_check(a, binding, digest, current, a->session, &granted);
}

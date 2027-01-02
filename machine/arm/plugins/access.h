/* Host experiment. In-memory selections only, never persisted or passed
 * to a plugin. SPDX-License-Identifier: MIT */
#ifndef PI4000_M2_ACCESS_H
#define PI4000_M2_ACCESS_H

#include "compat.h"

/* The resource owner resolves a setting into a nonzero object and a
 * generation. A different mount or reused object needs a new generation.
 * The owner checks access and uses the object in the same service pass. */
typedef struct { uint64_t object, generation; } m2_target;
typedef struct { m2_target by_service[P4_SERVICE_MAX]; } m2_selection;
typedef struct {
    p4_approval package;
    m2_selection approved;
    uint64_t session;
} m2_access;

/* One zero-initialized issuer for the lifetime of the service owner.
 * Drain all requests before destroying the owner. */
typedef struct { uint64_t last; } m2_sessions;

/* One selected target per service, in manifest order. The binding must
 * come from a successful resolution of the package being inspected. */
p4_status m2_allow(m2_access *a, const p4_binding *binding, const uint8_t digest[32],
                   uint32_t selected, const m2_selection *current, m2_sessions *sessions);

/* Recheck before each operation, including every chunk of a transfer.
 * A changed target loses its grant until the next explicit approval.
 * Requests retain the original session. Never relabel queued work when
 * granting a new session. The mask is valid only for this operation. */
p4_status m2_check(m2_access *a, const p4_binding *binding, const uint8_t digest[32],
                   const m2_selection *current, uint64_t session, uint32_t *granted);
void m2_revoke(m2_access *a);
#endif

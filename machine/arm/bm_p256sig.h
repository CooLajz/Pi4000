/* bm_p256sig.h - Pi4000: is an ECDSA P-256 signature right (FIPS 186-4, 6.4)?
 * No hardware in here: tests/test_p256sig.c. SPDX-License-Identifier: MIT */
#ifndef BM_P256SIG_H
#define BM_P256SIG_H
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "bm_lecrypt.h"
#pragma GCC diagnostic pop

static const uint64_t sg_n[4] = { 0xf3b9cac2fc632551ull, 0xbce6faada7179e84ull, 0xffffffffffffffffull, 0xffffffff00000000ull };
/* a + b, a * b, 1 / a modulo the order; public numbers only, so time does not matter */
static void sg_add(uint64_t r[4], const uint64_t a[4], const uint64_t b[4]) { uint64_t c = lc_addn(r, a, b); if (c || lc_ge(r, sg_n)) lc_subn(r, r, sg_n); }
static void sg_mul(uint64_t r[4], const uint64_t a[4], const uint64_t b[4])
{
    uint64_t t[4] = { 0 };
    for (int i = 255; i >= 0; i--) { sg_add(t, t, t); if (b[i / 64] >> (i % 64) & 1) sg_add(t, t, a); }
    memcpy(r, t, sizeof t);
}
static void sg_inv(uint64_t r[4], const uint64_t a[4])
{
    uint64_t e[4], t[4] = { 1, 0, 0, 0 };
    memcpy(e, sg_n, sizeof e); e[0] -= 2;
    for (int i = 255; i >= 0; i--) { sg_mul(t, t, t); if (e[i / 64] >> (i % 64) & 1) sg_mul(t, t, a); }
    memcpy(r, t, sizeof t);
}
static void sg_out(const uint64_t a[4], uint8_t b[32]) { for (int i = 0; i < 32; i++) b[i] = (uint8_t)(a[3 - i / 8] >> (56 - 8 * (i % 8))); }
static int sg_null(const uint64_t a[4]) { return !(a[0] | a[1] | a[2] | a[3]); }

/* key: x, y; 1 = the signature is right */
static int sg_verify(const uint8_t hash[32], const uint8_t rb[32], const uint8_t sb[32], const uint8_t key[64])
{
    static const uint8_t o1[32] = { [31] = 1 };
    lc_fe r = lc_raw(rb), s = lc_raw(sb), h = lc_raw(hash);
    uint64_t w[4], u1[4], u2[4], v[4];
    uint8_t k[32], x1[32], y1[32], x2[32], y2[32], xo[32];
    if (sg_null(r.v) || sg_null(s.v) || lc_ge(r.v, sg_n) || lc_ge(s.v, sg_n)) return 0;
    if (lc_ge(h.v, sg_n)) lc_subn(h.v, h.v, sg_n);
    sg_inv(w, s.v);
    sg_mul(u1, h.v, w);
    sg_mul(u2, r.v, w);
    sg_out(u2, k);
    if (!lc_times(k, key, key + 32, x2, y2)) return 0;
    lc_pt q = { lc_in(x2), lc_in(y2), lc_in(o1) };
    if (!sg_null(u1)) {
        sg_out(u1, k);
        if (!lc_public(k, x1, y1)) return 0;
        lc_pt p = { lc_in(x1), lc_in(y1), lc_in(o1) };
        q = lc_plus(p, q);
    }
    if (lc_zero(q.z)) return 0;
    lc_fe zi = lc_inv(q.z);
    lc_out(lc_mul(q.x, lc_mul(zi, zi)), xo);
    lc_fe x = lc_raw(xo);
    memcpy(v, x.v, sizeof v);
    if (lc_ge(v, sg_n)) lc_subn(v, v, sg_n);
    return !memcmp(v, r.v, sizeof v);
}
#endif

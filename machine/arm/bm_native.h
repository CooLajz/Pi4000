/* bm_native.h - Pi4000: signed modules of the Pi's own instructions, called by
 * a 68k program. SPDX-License-Identifier: MIT */
#ifndef BM_NATIVE_H
#define BM_NATIVE_H
#include <stdint.h>

#define BM_NAT_OPCODE  0xFFD4u          /* line F, coprocessor 7: free on every 68k */
#define BM_NAT_ABI     0x4E415401u      /* "NAT", 1; also in the shared page (bmhd_shared.native) */
#define BM_NAT_BASE    0xE8000000u      /* where a module is linked to and seen */
#define BM_NAT_MAX     (4u << 20)       /* file, and code + data + bss */
#define BM_NAT_STACK   (256u << 10)
#define BM_NAT_STACK2  (64u << 10)      /* core 1's */
#define BM_NAT_HELPER  0x48454C50u      /* D1 of the calls on core 1 */

/* D0 on entry; D0 is the result */
enum { BM_NAT_QUERY = 0,                /* -> BM_NAT_ABI */
       BM_NAT_LOAD = 1,                 /* A0 = file, D1 = bytes -> 1, or BM_NAT_E* */
       BM_NAT_CALL = 2,                 /* D1, A0 -> the module's function(D1, A0) */
       BM_NAT_UNLOAD = 3,
       BM_NAT_TIME = 4,                 /* -> microseconds, 32 bits */
       BM_NAT_HELP = 5 };               /* D1 = 1: from now on core 1 calls the module's function(BM_NAT_HELPER, A0) whenever
                                           it has time; it returns soon (0.3 ms at most), 0 if there was nothing to do.
                                           D1 = 0: no longer -> 1, or BM_NAT_ENONE */
enum { BM_NAT_EFORM = -1, BM_NAT_ESIGN = -2, BM_NAT_EMEM = -3, BM_NAT_ENONE = -4 };

struct bm_nat_head {                    /* 96 bytes, big-endian */
    uint32_t magic, base, size, bss;    /* magic BM_NAT_ABI; size: what follows the head */
    uint32_t entry, id, version, zero;  /* entry: offset from base */
    uint8_t  r[32], s[32];              /* ECDSA P-256 over SHA-256(the 32 bytes above, what follows) */
};

void bm_native_tramp(void);             /* called by translated code: keeps every register but D0 */
uintptr_t bm_native_take(uintptr_t base, uintptr_t size);   /* start.c, once: room for the modules */
void bm_native_idle(uint32_t us);       /* core 1: waits, and helps the module meanwhile */
void bm_native_reset(void);             /* the Amiga restarts: no module */
int  bm_native_verify(const uint8_t hash[32], const uint8_t r[32], const uint8_t s[32], const uint8_t key[64]);
#endif

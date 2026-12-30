/* bm_native.c - Pi4000: signed modules of the Pi's own instructions.
 *
 * Runs on core 0 in the place of the translated 68k code: the 68k waits, the
 * chipset (core 3) goes on. A module is copied into the kernel's memory
 * first and then checked, so nobody can change it afterwards; the Amiga
 * (EL0 mappings) does not see it. Amiga RAM has the same addresses and the
 * same byte order for both.
 * A module may have core 1 help (BM_NAT_HELP): it is called there between two
 * looks at USB, on a stack of its own.
 * SPDX-License-Identifier: MIT */
#include <stdint.h>
#include <string.h>
#include <mmu.h>
#include <tlsf.h>
#include <support.h>
#include "bm_native.h"
#include "bm_p256sig.h"

extern void *tlsf;
extern void arm_flush_cache(uintptr_t addr, uint32_t len);
extern void arm_icache_invalidate(uintptr_t addr, uint32_t len);

static const uint8_t nat_key[64] = {
    0xfa, 0x2b, 0x4b, 0x49, 0x88, 0xdc, 0xc1, 0x3b, 0xf3, 0x83, 0x0c, 0xa6,
    0xa3, 0xa0, 0x0e, 0x76, 0x05, 0x4f, 0x02, 0xa2, 0x0d, 0x18, 0x2a, 0x9a,
    0x24, 0x1c, 0x99, 0x9c, 0x62, 0x7e, 0xf8, 0x17, 0x47, 0x74, 0x90, 0xb3,
    0x3f, 0x65, 0x8d, 0xcb, 0x82, 0x7a, 0x1f, 0x77, 0xf0, 0x60, 0x32, 0x9f,
    0x6f, 0x49, 0x15, 0xfc, 0x35, 0xfc, 0x99, 0x59, 0xe4, 0xcf, 0x1c, 0x37,
    0x04, 0x38, 0xb6, 0xac,
};
static uint8_t *nat_mem;                /* kept from one module to the next */
/* 4 MB of their own from the end of the Pi's first block of RAM, taken before
 * the Amiga is given the rest (start.c). In the kernel's memory a module that
 * was a few KB bigger than the last one found no room until the next power-on. */
#define NAT_OWN (4u << 20)
#ifndef NAT_VIEW
#define NAT_VIEW(phys) ((uint8_t *)(0xffffff9000000000ull + (phys)))   /* the kernel's own cached map of all RAM */
#endif
static uintptr_t nat_phys;              /* 0: none, modules are in the kernel's memory as before */
static uint32_t nat_room, nat_entry, nat_top;
static uint32_t nat_help, nat_helping;  /* core 1 is to help; is in the module right now */
static uint32_t nat_help_arg;

struct nat_frame { uint64_t x[32]; };   /* bm_native_tramp */

int bm_native_verify(const uint8_t hash[32], const uint8_t r[32], const uint8_t s[32], const uint8_t key[64])
{ return sg_verify(hash, r, s, key); }

/* afterwards core 1 is out of the module and does not enter it again */
static void nat_help_stop(void)
{
    __atomic_store_n(&nat_help, 0, __ATOMIC_SEQ_CST);
    while (__atomic_load_n(&nat_helping, __ATOMIC_SEQ_CST)) __asm__ volatile("yield");
}

void bm_native_reset(void) { nat_help_stop(); nat_entry = 0; }

/* the end of a block of RAM; returns what is left of the block */
uintptr_t bm_native_take(uintptr_t base, uintptr_t size)
{
    uintptr_t end = (base + size) & ~(uintptr_t)0x1fffff;
    if (nat_phys || size < (64u << 20)) return size;
    nat_phys = end - NAT_OWN;
    return nat_phys - base;
}

static int nat_load(uint32_t at, uint32_t len)
{
    struct bm_nat_head h;
    nat_help_stop();
    nat_entry = 0;
    if (len <= sizeof h || len > BM_NAT_MAX || (at & 3) || at < 0x1000 || at >= BM_NAT_BASE - BM_NAT_MAX) return BM_NAT_EFORM;
    const uint8_t *f = (const uint8_t *)(uintptr_t)at;
    memcpy(&h, f, sizeof h);
    if (h.magic != BM_NAT_ABI || h.base != BM_NAT_BASE || h.size != len - sizeof h || h.bss > BM_NAT_MAX
        || h.size + h.bss > BM_NAT_MAX || h.entry >= h.size || (h.entry & 3)) return BM_NAT_EFORM;
    uint32_t code = (h.size + h.bss + 4095u) & ~4095u, room = code + BM_NAT_STACK;
    if (nat_phys && room + BM_NAT_STACK2 <= NAT_OWN) {
        if (nat_room != NAT_OWN) {
            nat_mem = NAT_VIEW(nat_phys); nat_room = NAT_OWN;
            mmu_map(nat_phys, BM_NAT_BASE, NAT_OWN, MMU_ACCESS | MMU_ISHARE | MMU_ATTR_CACHED, 0);
            __asm__ volatile("dsb ish; isb" ::: "memory");
        }
    } else if (nat_phys) return BM_NAT_EMEM;
    else if (room > nat_room) {
        if (nat_mem) { tlsf_free(tlsf, nat_mem); nat_mem = NULL; nat_room = 0; }
        nat_mem = tlsf_malloc_aligned(tlsf, room, 4096);
        if (!nat_mem) return BM_NAT_EMEM;
        nat_room = room;
        mmu_map(mmu_virt2phys((uintptr_t)nat_mem), BM_NAT_BASE, room, MMU_ACCESS | MMU_ISHARE | MMU_ATTR_CACHED, 0);
        __asm__ volatile("dsb ish; isb" ::: "memory");
    }
    memcpy(nat_mem, f + sizeof h, h.size);
    memset(nat_mem + h.size, 0, code - h.size);
    uint8_t hash[32];
    bm_sha256_t c;
    bm_sha256_init(&c);
    bm_sha256_update(&c, &h, 32);
    bm_sha256_update(&c, nat_mem, h.size);
    bm_sha256_final(&c, hash);
    if (!bm_native_verify(hash, h.r, h.s, nat_key)) {
        memset(nat_mem, 0, code);
        kprintf("[NAT] module refused\n");
        return BM_NAT_ESIGN;
    }
    arm_flush_cache((uintptr_t)nat_mem, code);
    arm_icache_invalidate((uintptr_t)BM_NAT_BASE, code);
    nat_top = BM_NAT_BASE + room;
    nat_entry = BM_NAT_BASE + h.entry;
    kprintf("[NAT] module %08x version %d, %d bytes\n", h.id, h.version, h.size);
    return 1;
}

/* function(d1, a0) on a stack of the module's own: its pointers have 32 bits */
static uint32_t nat_go(uint32_t d1, uint32_t a0, uint32_t top)
{
    register uint64_t x0 __asm__("x0") = d1, x1 __asm__("x1") = a0;
    register uint64_t fn __asm__("x9") = nat_entry, sp __asm__("x10") = top;
    __asm__ volatile(
        "   mov  x11, sp            \n"
        "   mov  sp, x10            \n"
        "   stp  x11, x30, [sp, #-16]! \n"
        "   blr  x9                 \n"
        "   ldp  x11, x30, [sp], #16   \n"
        "   mov  sp, x11            \n"
        : "+r"(x0), "+r"(x1), "+r"(fn), "+r"(sp)
        :: "x2", "x3", "x4", "x5", "x6", "x7", "x8", "x11", "x12", "x13", "x14", "x15", "x16", "x17", "x18", "x30",
           "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7", "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23",
           "v24", "v25", "v26", "v27", "v28", "v29", "v30", "v31", "cc", "memory");
    return (uint32_t)x0;
}

/* core 1, instead of waiting: us microseconds, in short calls into the module */
void bm_native_idle(uint32_t us)
{
    uint64_t t, q, e;
    __asm__ volatile("isb; mrs %0, cntpct_el0; mrs %1, cntfrq_el0" : "=r"(t), "=r"(q));
    e = t + q * us / 1000000u + 1;
    do {
        uint32_t did = 0;
        if (__atomic_load_n(&nat_help, __ATOMIC_RELAXED)) {
            __atomic_store_n(&nat_helping, 1, __ATOMIC_SEQ_CST);
            if (__atomic_load_n(&nat_help, __ATOMIC_SEQ_CST)) {
                __asm__ volatile("isb" ::: "memory");            /* the code may be new */
                did = nat_go(BM_NAT_HELPER, nat_help_arg, BM_NAT_BASE + NAT_OWN);
            }
            __atomic_store_n(&nat_helping, 0, __ATOMIC_SEQ_CST);
        }
        if (!did) __asm__ volatile("yield");
        __asm__ volatile("isb; mrs %0, cntpct_el0" : "=r"(t));
    } while (t < e);
}

static uint32_t nat_help_set(uint32_t on, uint32_t a0)
{
    nat_help_stop();
    if (!on) return 1;
    if (!nat_entry || nat_mem != NAT_VIEW(nat_phys) || !nat_phys) return (uint32_t)BM_NAT_ENONE;
    nat_help_arg = a0;
    __atomic_store_n(&nat_help, 1, __ATOMIC_SEQ_CST);
    return 1;
}

__attribute__((used)) void bm_native_main(struct nat_frame *f)
{
    uint32_t d0 = (uint32_t)f->x[19], d1 = (uint32_t)f->x[20], a0 = (uint32_t)f->x[13], r = 0;
    uint64_t t, q;
    switch (d0) {
    case BM_NAT_QUERY:  r = BM_NAT_ABI; break;
    case BM_NAT_LOAD:   r = (uint32_t)nat_load(a0, d1); break;
    case BM_NAT_CALL:   r = nat_entry ? nat_go(d1, a0, nat_top) : (uint32_t)BM_NAT_ENONE; break;
    case BM_NAT_UNLOAD: nat_help_stop(); nat_entry = 0; r = 1; break;
    case BM_NAT_HELP:   r = nat_help_set(d1, a0); break;
    case BM_NAT_TIME:
        __asm__ volatile("isb; mrs %0, cntpct_el0; mrs %1, cntfrq_el0" : "=r"(t), "=r"(q));
        r = (uint32_t)(t / (q / 1000000u)); break;
    default:            r = (uint32_t)BM_NAT_EFORM;
    }
    f->x[19] = r;
}

/* Translated code keeps values in any register, the FPU's and the flags too */
__asm__(
"   .text                               \n"
"   .align 4                            \n"
"   .globl bm_native_tramp              \n"
"bm_native_tramp:                       \n"
"   sub  sp, sp, #(256 + 512 + 32)      \n"
"   stp  x0,  x1,  [sp, #0]             \n"
"   stp  x2,  x3,  [sp, #16]            \n"
"   stp  x4,  x5,  [sp, #32]            \n"
"   stp  x6,  x7,  [sp, #48]            \n"
"   stp  x8,  x9,  [sp, #64]            \n"
"   stp  x10, x11, [sp, #80]            \n"
"   stp  x12, x13, [sp, #96]            \n"
"   stp  x14, x15, [sp, #112]           \n"
"   stp  x16, x17, [sp, #128]           \n"
"   stp  x18, x19, [sp, #144]           \n"
"   stp  x20, x21, [sp, #160]           \n"
"   stp  x22, x23, [sp, #176]           \n"
"   stp  x24, x25, [sp, #192]           \n"
"   stp  x26, x27, [sp, #208]           \n"
"   stp  x28, x29, [sp, #224]           \n"
"   str  x30,      [sp, #240]           \n"
"   mrs  x0, nzcv                       \n"
"   mrs  x1, fpcr                       \n"
"   mrs  x2, fpsr                       \n"
"   str  x0, [sp, #768]                 \n"
"   str  x1, [sp, #776]                 \n"
"   str  x2,     [sp, #784]             \n"
"   add  x3, sp, #256                   \n"
"   st1  {v0.2d,  v1.2d,  v2.2d,  v3.2d},  [x3], #64 \n"
"   st1  {v4.2d,  v5.2d,  v6.2d,  v7.2d},  [x3], #64 \n"
"   st1  {v8.2d,  v9.2d,  v10.2d, v11.2d}, [x3], #64 \n"
"   st1  {v12.2d, v13.2d, v14.2d, v15.2d}, [x3], #64 \n"
"   st1  {v16.2d, v17.2d, v18.2d, v19.2d}, [x3], #64 \n"
"   st1  {v20.2d, v21.2d, v22.2d, v23.2d}, [x3], #64 \n"
"   st1  {v24.2d, v25.2d, v26.2d, v27.2d}, [x3], #64 \n"
"   st1  {v28.2d, v29.2d, v30.2d, v31.2d}, [x3], #64 \n"
"   msr  fpcr, xzr                      \n"
"   mov  x0, sp                         \n"
"   bl   bm_native_main                 \n"
"   add  x3, sp, #256                   \n"
"   ld1  {v0.2d,  v1.2d,  v2.2d,  v3.2d},  [x3], #64 \n"
"   ld1  {v4.2d,  v5.2d,  v6.2d,  v7.2d},  [x3], #64 \n"
"   ld1  {v8.2d,  v9.2d,  v10.2d, v11.2d}, [x3], #64 \n"
"   ld1  {v12.2d, v13.2d, v14.2d, v15.2d}, [x3], #64 \n"
"   ld1  {v16.2d, v17.2d, v18.2d, v19.2d}, [x3], #64 \n"
"   ld1  {v20.2d, v21.2d, v22.2d, v23.2d}, [x3], #64 \n"
"   ld1  {v24.2d, v25.2d, v26.2d, v27.2d}, [x3], #64 \n"
"   ld1  {v28.2d, v29.2d, v30.2d, v31.2d}, [x3], #64 \n"
"   ldr  x0, [sp, #768]                 \n"
"   ldr  x1, [sp, #776]                 \n"
"   ldr  x2,     [sp, #784]             \n"
"   msr  nzcv, x0                       \n"
"   msr  fpcr, x1                       \n"
"   msr  fpsr, x2                       \n"
"   ldp  x0,  x1,  [sp, #0]             \n"
"   ldp  x2,  x3,  [sp, #16]            \n"
"   ldp  x4,  x5,  [sp, #32]            \n"
"   ldp  x6,  x7,  [sp, #48]            \n"
"   ldp  x8,  x9,  [sp, #64]            \n"
"   ldp  x10, x11, [sp, #80]            \n"
"   ldp  x12, x13, [sp, #96]            \n"
"   ldp  x14, x15, [sp, #112]           \n"
"   ldp  x16, x17, [sp, #128]           \n"
"   ldp  x18, x19, [sp, #144]           \n"
"   ldp  x20, x21, [sp, #160]           \n"
"   ldp  x22, x23, [sp, #176]           \n"
"   ldp  x24, x25, [sp, #192]           \n"
"   ldp  x26, x27, [sp, #208]           \n"
"   ldp  x28, x29, [sp, #224]           \n"
"   ldr  x30,      [sp, #240]           \n"
"   add  sp, sp, #(256 + 512 + 32)      \n"
"   ret                                 \n"
"   .ltorg                              \n"
);

/* Pi4000 v1.74: everything the JIT's dispatcher (ExecutionLoop.c) has to look
   at between two translated blocks, side by side in one cache line. All of it
   is zero (reval: unchanged) nearly always; the dispatcher then goes straight
   on to the next block. Written by the other cores, rarely. */
#ifndef FRF_JIT_ATT_H
#define FRF_JIT_ATT_H
#include <stdint.h>
struct frf_jit_att {
    volatile uint32_t guest_reset;      /* vectors.c:  guest restart wanted */
    volatile uint32_t osd_pause;        /* vectors.c:  menu open */
    volatile uint32_t snap_request;     /* aga_glue.c: snapshot wanted */
    volatile uint32_t snap_retry;       /* aga_glue.c: ... once more a little later */
    volatile uint32_t reval;            /* aga_glue.c: counts pictures: check the blocks again */
} __attribute__((aligned(64)));
extern struct frf_jit_att frf_jit_att;
#endif

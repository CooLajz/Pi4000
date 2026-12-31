/* bm_chd.h - Pi4000 v2.05: CD images as .chd (MAME's compressed format), for
 * bm_cd.c. libchdr (ext/libchdr) unpacks them.
 * SPDX-License-Identifier: MIT
 */
#ifndef BM_CHD_H
#define BM_CHD_H
#include <stdint.h>

#define BM_CHD_FRAME 2448u                 /* bytes a sector in there: 2352 and the subcode */

struct bm_chd;
struct bm_chd_track {
    uint32_t lba;                          /* INDEX 01 on the disc */
    uint32_t first, start, end;            /* its frames in the file: the gap before it (if stored), INDEX 01, behind it */
    uint32_t ss, doff;                     /* as in bm_cd.c: bytes a sector, user data inside it */
    uint8_t  ctl;                          /* 4 data, 0 audio */
};
/* bytes off .. off+n-1 of the file; 0 = done */
typedef int (*bm_chd_read_t)(void *ctx, uint64_t off, uint32_t n, void *dst);

/* 0 and the disc, or < 0. trk: room for max tracks */
int  bm_chd_open(struct bm_chd **out, bm_chd_read_t rd, void *ctx, uint64_t size,
                 struct bm_chd_track *trk, int max, int *ntrk, uint32_t *leadout);
void bm_chd_close(struct bm_chd *c);
/* one frame, BM_CHD_FRAME bytes; good until the next call. NULL: not readable */
const uint8_t *bm_chd_frame(struct bm_chd *c, uint32_t frame);
#endif

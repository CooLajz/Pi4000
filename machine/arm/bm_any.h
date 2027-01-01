/* bm_any.h - Pi4000 v2.05: a file on the card ("amiga/hdf/x.hdf") or on the
 * USB stick ("usb:amiga/hdf/x.hdf", "usb:x.hdf"). For bm_hd.c, bm_cd.c, bm_cfg.c.
 * SPDX-License-Identifier: MIT
 */
#ifndef BM_ANY_H
#define BM_ANY_H
#include "bm_fat.h"
#include "bm_fat_usb.h"
#include "bm_sd.h"
#include "bm_usb.h"

/* the path on the stick, or NULL: one on the card */
static inline const char *any_usb(const char *p)
{
    return p && (p[0] | 32) == 'u' && (p[1] | 32) == 's' && (p[2] | 32) == 'b' && p[3] == ':' ? p + 4 : (const char *)0;
}
static inline int any_find(const char *p, bm_file_t *f)
{
    const char *u = any_usb(p);
    return !u ? bm_fat_find(p, f) : bm_usb_fs() ? -1 : ufat_find(u, f);
}
static inline int any_list(const char *d, int (*cb)(const bm_file_t *, void *), void *c)
{
    const char *u = any_usb(d);
    return !u ? bm_fat_list(d, cb, c) : bm_usb_fs() ? -1 : ufat_list(u, cb, c);
}
static inline int any_file(int usb, const bm_file_t *f, void *b, uint32_t max) { return usb ? ufat_read(f, b, max) : bm_fat_read(f, b, max); }
static inline int any_read_at(int usb, const bm_file_t *f, uint64_t o, void *b, uint32_t n) { return usb ? ufat_read_at(f, o, b, n) : bm_fat_read_at(f, o, b, n); }
static inline int any_runs(int usb, const bm_file_t *f, uint32_t *s, uint32_t *c, int max) { return usb ? ufat_runs(f, s, c, max) : bm_fat_runs(f, s, c, max); }
#endif

/* bm_usb.h - Pi4000 v1.57: the USB stick, between the USB driver (core 1),
 * the Amiga's drive USB0: (bm_hd.c, core 2) and the F11 menu.
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef BM_USB_H
#define BM_USB_H

#include <stdint.h>

enum { BM_USB_NONE = 0,       /* no stick */
       BM_USB_PROBING,        /* plugged in, being asked what it is */
       BM_USB_READY,          /* sectors can be read */
       BM_USB_BADSECTOR,      /* not 512-byte sectors */
       BM_USB_FAILED };       /* did not answer / never ready */

struct bm_usb_stick {
    uint32_t state;           /* BM_USB_* */
    uint32_t gen;             /* counts every change: plugged in, ready, pulled */
    uint32_t blocks;          /* 512-byte sectors */
    char     name[40];        /* vendor and product, as the stick says */
};
extern volatile struct bm_usb_stick bm_usb;

/* n sectors at lba, from any core but core 1. 0 = ok. op: BM_USB_RD, or
   BM_USB_WR into a hard disk image (v2.05), BM_USB_SYNC: what the stick still
   has in its own memory. gen: only for the stick that was there then
   (bm_usb.gen), so that nothing meant for one goes to the next; 0 = any. */
enum { BM_USB_RD = 0, BM_USB_WR = 1, BM_USB_SYNC = 2 };
int bm_usb_io(uint32_t gen, uint32_t lba, uint32_t n, void *buf, int op);
extern volatile int bm_usb_host;          /* 1: this kernel can read USB sticks */
/* before the Amiga runs (core 0): starts USB if it does not run yet and waits
   for a stick, at most some seconds. 1 = there is one */
int  bm_usb_boot_wait(void);
void bm_usb_last_sync(void);              /* before the Pi goes, from any core */

/* v2.05: files on the stick, named "usb:amiga/hdf/x.hdf" (bm_fat_usb.c) */
int      bm_usb_fs(void);                 /* its file system, mounted once for each stick. 0 = ok */
uint32_t bm_usb_id(void);                 /* tells one stick from another: made of its first sectors */

/* ---- the drive USB0: (bm_hd.c) -------------------------------------------- */

/* what the menu shows and does */
enum { BM_USBD_NONE = 0,      /* no stick */
       BM_USBD_IN,            /* a stick, not mounted */
       BM_USBD_MOUNTED,       /* mounted: USB0: on the Amiga */
       BM_USBD_NOFS,          /* a stick without FAT32 / exFAT */
       BM_USBD_BUSY };        /* v2.05: mounted, and a hard disk or the CD is on it: not to be ejected */
int  bm_usbd_state(void);
const char *bm_usbd_label(void);          /* the volume's name once mounted, else the stick's */
uint32_t bm_usbd_mb(void);                /* its size in MB */
void bm_usbd_mount(void);                 /* the menu: mount (done on core 2) */
void bm_usbd_eject(void);                 /* the menu: eject */
extern volatile int bm_usb_auto;          /* bm-amiga.ini usbauto=on: mount when plugged in */

#endif

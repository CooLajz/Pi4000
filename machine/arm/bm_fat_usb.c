/* bm_fat_usb.c - Pi4000 v1.57: a second, separate FAT32 / exFAT for the USB
 * stick. The very code of bm_fat.c, compiled once more with its own sector
 * cache, its own state and its own lock - and the stick's sectors instead of
 * the card's. Nothing on the card's side changes.
 *
 * SPDX-License-Identifier: MIT
 */
#include <stdint.h>
#include "bm_usb.h"

#define bm_sd_read          ufat_dev_read
#define bm_sd_write         ufat_dev_write
#define bm_fat_mount        ufat_mount
#define bm_fat_is_exfat     ufat_is_exfat
#define bm_fat_find         ufat_find
#define bm_fat_list         ufat_list
#define bm_fat_list_all     ufat_list_all
#define bm_fat_list_dir     ufat_list_dir
#define bm_fat_read         ufat_read
#define bm_fat_rewrite      ufat_rewrite
#define bm_fat_runs         ufat_runs
#define bm_fat_invalidate   ufat_invalidate
#define bm_fat_create       ufat_create
#define bm_fat_write_at     ufat_write_at
#define bm_fat_read_at      ufat_read_at
#define bm_fat_truncate     ufat_truncate
#define bm_fat_alloc_run    ufat_alloc_run
#define bm_fat_delete       ufat_delete
#define bm_fat_mend         ufat_mend
#define bm_fat_rename       ufat_rename
#define bm_fat_space        ufat_space
#define bm_fat_label        ufat_label

#include "bm_fat.c"

/* a kernel without the driver for sticks (Pi 3), and the tests on the PC */
__attribute__((weak)) volatile struct bm_usb_stick bm_usb;
__attribute__((weak)) volatile int bm_usb_host;                    /* bm_xhci.c: 1 */
__attribute__((weak)) int bm_usb_io(uint32_t g, uint32_t lba, uint32_t n, void *buf, int op) { (void)g; (void)lba; (void)n; (void)buf; (void)op; return -1; }
__attribute__((weak)) int bm_usb_boot_wait(void) { return bm_usb.state == BM_USB_READY; }

int ufat_dev_read(uint32_t lba, uint32_t count, void *buf) { return bm_usb_io(0, lba, count, buf, BM_USB_RD); }
/* the stick's file system itself is never written: only sectors inside a hard
   disk image are (bm_hd.c), and those do not come this way */
int ufat_dev_write(uint32_t lba, uint32_t count, const void *buf)
{
#ifdef BM_FAT_HOST_TEST
    return bm_usb_io(0, lba, count, (void *)buf, BM_USB_WR);        /* the tests make their sticks */
#else
    (void)lba; (void)count; (void)buf;
    return -1;
#endif
}

/* v2.05: for all who want files of the stick: mounted once for each stick */
static uint32_t fs_gen, fs_id;
static int fs_rc = -1;
static uint32_t id_of(uint32_t h, uint32_t lba)
{
    const uint8_t *s = load(lba);
    for (int i = 0; s && i < 512; i++) {
        if (lba == f_part && f_exfat && (i == 106 || i == 107 || i == 112)) continue;   /* "in use" and "how full", which a PC changes */
        if (lba == f_part && !f_exfat && i == 65) continue;
        h = (h ^ s[i]) * 16777619u;
    }
    return h;
}
int bm_usb_fs(void)
{
    fat_lock();
    uint32_t g = __atomic_load_n(&bm_usb.gen, __ATOMIC_ACQUIRE);
    if (bm_usb.state != BM_USB_READY) { fat_unlock(); return -1; }
    if (g != fs_gen || fs_rc) {
        fat_invalidate_nl();
        fs_rc = fat_mount_nl(0);
        fs_id = 0;
        if (!fs_rc) {
            fs_id = id_of(2166136261u ^ bm_usb.blocks, 0);
            if (f_part) fs_id = id_of(fs_id, f_part);
        }
        fs_gen = g;
    }
    int r = fs_rc;
    fat_unlock();
    return r;
}
uint32_t bm_usb_id(void) { return fs_id; }

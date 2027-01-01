/* for tests that take bm_cfg.c, bm_hd.c or bm_cd.c in without a USB stick. Weak: a test's own come first */
#include "../../../machine/arm/bm_fat.h"
#include "../../../machine/arm/bm_fat_usb.h"
#include "../../../machine/arm/bm_usb.h"
#define W __attribute__((weak))
W volatile struct bm_usb_stick bm_usb;
W volatile int bm_usb_host;
W int bm_usb_io(uint32_t g, uint32_t l, uint32_t n, void *b, int op) { (void)g; (void)l; (void)n; (void)b; (void)op; return -1; }
W int bm_usb_boot_wait(void) { return 0; }
W int bm_usb_fs(void) { return -1; }
W uint32_t bm_usb_id(void) { return 0; }
W int ufat_mount(int n) { (void)n; return -1; }
W int ufat_is_exfat(void) { return 0; }
W int ufat_find(const char *p, bm_file_t *o) { (void)p; (void)o; return -1; }
W int ufat_list(const char *d, int (*cb)(const bm_file_t *, void *), void *c) { (void)d; (void)cb; (void)c; return -1; }
W int ufat_list_dir(const bm_file_t *d, int (*cb)(const bm_file_t *, void *), void *c) { (void)d; (void)cb; (void)c; return -1; }
W int ufat_read(const bm_file_t *f, void *b, uint32_t m) { (void)f; (void)b; (void)m; return -1; }
W int ufat_read_at(const bm_file_t *f, uint64_t o, void *b, uint32_t n) { (void)f; (void)o; (void)b; (void)n; return -1; }
W int ufat_runs(const bm_file_t *f, uint32_t *s, uint32_t *c, int m) { (void)f; (void)s; (void)c; (void)m; return -1; }
W void ufat_invalidate(void) { }
W int ufat_space(uint64_t *t, uint64_t *f) { (void)t; (void)f; return -1; }
W int ufat_label(char *o, int m) { if (m > 0) o[0] = 0; return -1; }
W int ufat_dev_read(uint32_t l, uint32_t n, void *b) { (void)l; (void)n; (void)b; return -1; }
W const char *bm_cd_path(int next) { (void)next; return 0; }                /* no disc either */

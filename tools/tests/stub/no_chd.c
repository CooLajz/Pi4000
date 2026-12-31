/* for tests that take bm_cd.c in but put no .chd into the drive */
#include "../../../machine/arm/bm_chd.h"
int bm_chd_open(struct bm_chd **o, bm_chd_read_t r, void *c, uint64_t s, struct bm_chd_track *t, int m, int *n, uint32_t *l)
{ (void)o; (void)r; (void)c; (void)s; (void)t; (void)m; (void)n; (void)l; return -1; }
void bm_chd_close(struct bm_chd *c) { (void)c; }
const uint8_t *bm_chd_frame(struct bm_chd *c, uint32_t f) { (void)c; (void)f; return 0; }

/* bm_lan.h — Pi4000: the Pi's own network socket (bm_lan.c), v2.05 (issue #98).
 * SPDX-License-Identifier: MIT
 */
#ifndef BM_LAN_H
#define BM_LAN_H

#include <stdint.h>

/* NONE: this Pi has no socket, or there is no driver for it */
enum { BM_LAN_NONE, BM_LAN_OFF, BM_LAN_STARTING, BM_LAN_NOCABLE, BM_LAN_UP, BM_LAN_FAILED };

#ifdef BM_LAN_GENET
void bm_lan_service(int on);          /* core 2, every round: on = the setting */
int  bm_lan_state(void);              /* any core */
int  bm_lan_speed(void);              /* 10, 100, 1000 - while the state is UP */
const uint8_t *bm_lan_mac(void);      /* 0 = not known yet */
int  bm_lan_tx(const uint8_t *eth, uint32_t len);      /* 0 = taken */
void bm_lan_set_rx(void (*cb)(const uint8_t *, uint32_t));
void bm_lan_stats(uint32_t *rx, uint32_t *tx, uint32_t *errs);
#else
static inline void bm_lan_service(int on) { (void)on; }
static inline int  bm_lan_state(void) { return BM_LAN_NONE; }
static inline int  bm_lan_speed(void) { return 0; }
static inline const uint8_t *bm_lan_mac(void) { return 0; }
static inline int  bm_lan_tx(const uint8_t *eth, uint32_t len) { (void)eth; (void)len; return -1; }
static inline void bm_lan_set_rx(void (*cb)(const uint8_t *, uint32_t)) { (void)cb; }
static inline void bm_lan_stats(uint32_t *rx, uint32_t *tx, uint32_t *errs) { *rx = *tx = 0; if (errs) *errs = 0; }
#endif

#endif

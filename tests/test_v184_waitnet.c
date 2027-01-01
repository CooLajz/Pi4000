/* v1.84 (issue #59): C:WaitNet waits for the Amiga's own address too, not only
 * for the Pi's. The real bm_anet.c. SPDX-License-Identifier: MIT */
#include "bm_anet_host.c"
#include "bm_wlan.h"
static int wst, won, card = 1;
int bm_wlan_state(void) { return wst; }
int bm_wlan_turning_on(void) { return won; }
int bm_osd_sd_ok(void) { return card; }
#include "../machine/arm/bm_lan.h"                 /* no socket */
#include "undecided.h"                             /* from bm_net.c, as it is */
#include <assert.h>
static struct netif wlan; static int up; static uint32_t ms = 5000;
struct netif *bm_net_nif(void) { return up ? &wlan : 0; }
uint32_t bm_wlan_ms(void) { return ms; }
uint32_t bm_board_serial(void) { return 0x10a1b2c3u; }
const uint8_t *bm_net_mac(void) { static const uint8_t m[6] = { 0xdc, 0xa6, 0x32, 1, 2, 3 }; return m; }
const ip_addr_t *dns_getserver(int i) { static ip4_addr_t a; return &a; }
int bm_net_tx(const uint8_t *e, uint32_t n) { return 0; }
struct pbuf *pbuf_alloc(int l, u16_t n, int t) { return 0; }
void pbuf_take(struct pbuf *p, const void *d, u16_t n) { }
void pbuf_free(struct pbuf *p) { }
void anet_irq(void) { }
uint32_t anet_us(void) { return ms * 1000; }
static struct bmhd_net N;
static const uint32_t ME = 0xC0A80132, IP = 0xC0A8014D;
static void send_(const uint8_t *e, uint32_t n) { uint32_t h = N.tx_head; N.tx[h % BMHD_NET_TX].len = n; memcpy((void *)N.tx[h % BMHD_NET_TX].d, e, n); N.tx_head = h + 1; bm_anet_poll(); }
static void start(int lan) { bm_anet_lan = lan; up = 0; bm_anet_attach(&N); bm_anet_poll(); }
static uint32_t dhcp_(uint8_t *e, int type, int answer)
{
    memset(e, 0, 400); memset(e, 0xff, 6); memcpy(e + 6, guest_mac, 6); wr16(e + 12, 0x0800);
    uint8_t *ip = e + 14, *u = ip + 20, *d = u + 8;
    ip[0] = 0x45; wr16(ip + 2, 20 + 8 + 260); ip[9] = 17; wr32(ip + 16, 0xffffffffu); if (answer) wr32(ip + 12, 0xC0A80101);
    wr16(u, answer ? 67 : 68); wr16(u + 2, answer ? 68 : 67); wr16(u + 4, 268);
    memcpy(d + 28, guest_mac, 6); if (answer) { wr32(d + 16, IP); e[6] = 2; }
    d[240] = 53; d[241] = 1; d[242] = (uint8_t)type; d[243] = 255;
    return 14 + 20 + 8 + 260;
}
static void arp_(uint32_t spa) { uint8_t e[42] = { 0 }; memset(e, 0xff, 6); memcpy(e + 6, guest_mac, 6); wr16(e + 12, 0x0806); wr16(e + 14, 1); wr16(e + 16, 0x0800); wr32(e + 28, spa); wr32(e + 38, 0xC0A80101); send_(e, 42); }
/* like WaitNet: every half second; how long until it goes on */
static uint32_t waitnet(uint32_t max) { uint32_t t0 = ms; while (!bm_anet_ready()) { ms += 500; bm_anet_poll(); if (ms - t0 > max) return max; } return ms - t0; }
#define SETTLED() do { uint32_t w = waitnet(60000); assert(w >= 1000 && w <= 1500); } while (0)     /* it looks every half second */
#define CAPPED()  do { uint32_t w = waitnet(60000); assert(w >= 15000 && w <= 15500); } while (0)

int main(void)
{
    uint8_t e[1514]; uint32_t n;
    wlan.ip.addr = htonl(ME);
    /* behind the Pi: at once, as before */
    start(0); n = dhcp_(e, 1, 0); send_(e, n); up = 1; assert(waitnet(60000) == 0);
    /* own address, no TCP/IP stack started yet (WaitNet stands before the network block): at once, as before */
    start(1); up = 1; assert(waitnet(60000) == 0);
    /* issue #59: asking since before the WLAN was up; the router answers 9 s after that */
    start(1); n = dhcp_(e, 1, 0); send_(e, n); up = 1;
    for (int i = 0; i < 18; i++) { assert(!bm_anet_ready()); ms += 500; }
    n = dhcp_(e, 2, 1); bm_anet_from_wlan(e, n); assert(!bm_anet_ready());      /* only an offer */
    n = dhcp_(e, 5, 1); bm_anet_from_wlan(e, n); assert(bm_anet_lan_ip() == IP && !bm_anet_ready());
    SETTLED();                                             /* and a second for route and name server */
    assert(waitnet(60000) == 0);                                                /* the next one: at once */
    /* the Amiga is reset: it has to ask anew, though the address is known here */
    start(1); up = 1; n = dhcp_(e, 3, 0); send_(e, n); assert(!bm_anet_ready());
    n = dhcp_(e, 5, 1); bm_anet_from_wlan(e, n); SETTLED();
    /* refused: not there */
    n = dhcp_(e, 6, 1); bm_anet_from_wlan(e, n); assert(!bm_anet_lan_ip()); CAPPED();
    /* a fixed address, told once before the WLAN was up: no waiting */
    start(1); arp_(IP); ms += 8000; up = 1; assert(waitnet(60000) == 0);
    /* no router answers, the stack makes one up (169.254...): not for ever */
    start(1); up = 1; n = dhcp_(e, 1, 0); send_(e, n); arp_(0xA9FE1234); CAPPED();
    /* broken off with Ctrl-C and started again much later: the full time again */
    start(1); up = 1; n = dhcp_(e, 1, 0); send_(e, n); assert(!bm_anet_ready()); ms += 60000; CAPPED();
    /* the clock wraps */
    ms = 0xfffffff0u; start(1); up = 1; n = dhcp_(e, 1, 0); send_(e, n); assert(!bm_anet_ready());
    n = dhcp_(e, 5, 1); bm_anet_from_wlan(e, n); SETTLED();
    /* the WLAN is switched on 9 s after the start: until then it is not "off" (WaitNet gave up at once) */
    ms = 2000; wst = BM_WLAN_OFF; assert(bm_net_undecided());                   /* before the first round */
    net_t0 = 2000; ms = 8000; assert(bm_net_undecided());
    ms = 20000; assert(bm_net_undecided());                                     /* the card is busy for longer */
    net_booted = 1; won = 1; assert(bm_net_undecided());                        /* asked for, begins in this round */
    won = 0; assert(!bm_net_undecided());                                       /* switched off in F11 */
    net_booted = 0; card = 0; assert(!bm_net_undecided()); ms = 9000; assert(bm_net_undecided());   /* no card: not for ever */
    puts("WaitNet and the Amiga's own address: ok");
    return 0;
}

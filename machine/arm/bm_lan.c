/* bm_lan.c — Pi4000 v2.05 (issue #98): the network socket of the Pi 4 and
 * Pi 400: the MAC "GENET" v5 inside the BCM2711 and the chip at the socket
 * (BCM54213PE, over RGMII).
 *
 * Runs on core 2 and is asked every round (bm_net.c), without interrupts. One
 * queue each way (the chip's default queue 16), 256 descriptors - those are
 * registers of the chip, not memory. The frames' buffers are ordinary kernel
 * memory; the chip does not see the caches, so they are written back before it
 * reads and thrown away before we do.
 *
 * Register names and the order of the start as in FreeBSD's if_genet.c /
 * if_genetreg.h (BSD-2-Clause, (c) 2016, 2020 Jared McNeill, (c) 2020 Michael
 * J Karels; see THIRD_PARTY_NOTICES.md).
 *
 * SPDX-License-Identifier: MIT
 */
#include <stdint.h>
#include <string.h>
#include <support.h>
#include <tlsf.h>
#include <mmu.h>
#include "devicetree.h"
#include "bm_lan.h"

extern void kprintf(const char *fmt, ...);
extern uint32_t bm_wlan_ms(void);
extern uint32_t bm_board_serial(void);
extern void *tlsf;

/* ---- registers -------------------------------------------------------- */

#define SYS_REV_CTRL       0x000
#define SYS_PORT_CTRL      0x004
#define SYS_RBUF_FLUSH     0x008
#define EXT_RGMII_OOB      0x08c
#define  OOB_ID_MODE_DIS   (1u << 16)
#define  OOB_RGMII_MODE_EN (1u << 6)
#define  OOB_DISABLE       (1u << 5)
#define  OOB_RGMII_LINK    (1u << 4)
#define INTRL2_MASK_SET    0x210
#define RBUF_CTRL          0x300
#define  RBUF_ALIGN_2B     (1u << 1)
#define RBUF_TBUF_SIZE     0x3b4
#define UMAC_CMD           0x808
#define  CMD_TX_EN         (1u << 0)
#define  CMD_RX_EN         (1u << 1)
#define  CMD_SPEED         (3u << 2)
#define  CMD_PROMISC       (1u << 4)
#define  CMD_HD_EN         (1u << 10)
#define  CMD_SW_RESET      (1u << 13)
#define  CMD_LCL_LOOP      (1u << 15)
#define UMAC_MAC0          0x80c
#define UMAC_MAC1          0x810
#define UMAC_MAX_FRAME     0x814
#define UMAC_TX_FLUSH      0xb34
#define UMAC_MIB_CTRL      0xd80
#define MDIO_CMD           0xe14
#define  MDIO_BUSY         (1u << 29)
#define  MDIO_FAILED       (1u << 28)
#define  MDIO_READ         (1u << 27)
#define  MDIO_WRITE        (1u << 26)
#define UMAC_MDF_CTRL      0xe50

#define Q        16u                          /* the default queue */
#define DESCS    256u
#define RX_BASE  0x2000u
#define TX_BASE  0x4000u
#define RING(b)  ((b) + 0xc00u + 0x40u * Q)
/* in a ring: the chip's own index comes first, ours second when receiving */
#define R_PTR0   0x00u                        /* RX: write pointer, TX: read pointer */
#define R_IDX0   0x08u                        /* RX: produced (chip), TX: consumed (chip) */
#define R_IDX1   0x0cu                        /* RX: consumed (us), TX: produced (us) */
#define R_SIZE   0x10u
#define R_START  0x14u
#define R_END    0x1cu
#define R_THRES  0x24u                        /* TX: a "done" for every frame */
#define R_FLOW   0x28u                        /* RX: XON/XOFF, TX: flow period */
#define R_PTR1   0x2cu
#define DMA_RING_CFG(b) ((b) + 0x1040u)
#define DMA_CTRL(b)     ((b) + 0x1044u)
#define DMA_BURST(b)    ((b) + 0x104cu)
#define DMA_EN   (1u | 1u << (Q + 1))

#define D_EOP    (1u << 14)
#define D_SOP    (1u << 13)
#define D_TX_QTAG (0x3fu << 7)
#define D_TX_CRC (1u << 6)
#define D_RX_ERR 0x1fu                        /* too long, odd, receiver error, CRC, overflow */

#define BUF      2048u
#define TXBUFS   64u

/* ---- helpers ---------------------------------------------------------- */

static uintptr_t base;
static inline uint32_t rd(uint32_t r) { uint32_t v = *(volatile uint32_t *)(base + r); __asm__ volatile("dmb oshld" ::: "memory"); return __builtin_bswap32(v); }
static inline void wr(uint32_t r, uint32_t v) { __asm__ volatile("dmb oshst" ::: "memory"); *(volatile uint32_t *)(base + r) = __builtin_bswap32(v); }

static uint64_t ticks(void) { uint64_t t; __asm__ volatile("mrs %0, cntvct_el0" : "=r"(t)); return t; }
static uint64_t hz(void) { uint64_t f; __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(f)); return f; }
static void udelay(uint32_t us) { uint64_t e = ticks() + hz() * us / 1000000u + 1; while (ticks() < e) __asm__ volatile("yield"); }

static void dc_clean(const void *p, uint32_t n)
{
    for (uintptr_t a = (uintptr_t)p & ~63ull; a < (uintptr_t)p + n; a += 64) __asm__ volatile("dc cvac, %0" :: "r"(a));
    __asm__ volatile("dsb sy" ::: "memory");
}
/* whole lines only: the buffers are aligned to 2048 */
static void dc_inval(void *p, uint32_t n)
{
    for (uintptr_t a = (uintptr_t)p; a < (uintptr_t)p + n; a += 64) __asm__ volatile("dc ivac, %0" :: "r"(a));
    __asm__ volatile("dsb sy" ::: "memory");
}

/* the chip's registers: /scb's ranges, whose parent cell start_rpi64.c has
   replaced with the virtual address (as in bm_xhci.c) */
static uintptr_t find_scb(uint32_t want)
{
#ifdef PI500_QEMU                                       /* scripts/test-lan-qemu.sh: that kernel maps what it needs itself */
    if (want) return 0xf5580000ul;                      /* pi500.c */
#endif
    of_node_t *scb = dt_find_node("/scb");
    of_property_t *r = scb ? dt_find_property(scb, "ranges") : 0;
    if (!r) return 0;
    int ab = (int)dt_get_property_value_u32(scb, "#address-cells", 1, 1);
    int ac = (int)dt_get_property_value_u32(scb->on_parent, "#address-cells", 1, 0);
    int sb = (int)dt_get_property_value_u32(scb, "#size-cells", 1, 1);
    const uint32_t *v = (const uint32_t *)r->op_value;
    int n = r->op_length / 4, st = ab + ac + sb;
    for (int i = 0; i + st <= n; i += st) {
        uint32_t bus = v[i + ab - 1], cpu = v[i + ab + ac - 1], len = v[i + st - 1];
        if (bus == cpu) continue;                       /* identity ranges were not mapped */
        if (want >= bus && want - bus < len) return (uintptr_t)cpu + (want - bus);
    }
    return 0;
}

/* ---- the chip at the socket ------------------------------------------- */

static int phy = 1;
static int mdio(uint32_t cmd)
{
    wr(MDIO_CMD, cmd);
    wr(MDIO_CMD, rd(MDIO_CMD) | MDIO_BUSY);
    for (int i = 0; i < 200; i++) {
        uint32_t v = rd(MDIO_CMD);
        if (!(v & MDIO_BUSY)) return (v & MDIO_FAILED) ? -1 : (int)(v & 0xffffu);
        udelay(5);
    }
    return -1;
}
static int  phy_rd(uint32_t r) { int v = mdio(MDIO_READ | (uint32_t)phy << 21 | r << 16); return v == 0xffff ? -1 : v; }
static void phy_wr(uint32_t r, uint32_t v) { mdio(MDIO_WRITE | (uint32_t)phy << 21 | r << 16 | (v & 0xffffu)); }

static uint32_t phy_id(void)
{
    int a = phy_rd(2), b = phy_rd(3);
    return a <= 0 || b < 0 ? 0 : (uint32_t)a << 16 | (uint32_t)b;
}

static void phy_start(uint32_t id)
{
    if ((id & 0xfffffff0u) == 0x600d84a0u) {            /* BCM54213PE, wired as "rgmii-rxid": it delays the receive clock, the MAC the other */
        phy_wr(0x18, 0x0007u | 0x0007u << 12);
        int v = phy_rd(0x18);
        if (v >= 0) phy_wr(0x18, 0x8000u | 0x0007u | ((uint32_t)v & 0x7ff8u) | 0x0200u);
        phy_wr(0x1c, 0x03u << 10);
        v = phy_rd(0x1c);
        if (v >= 0) phy_wr(0x1c, 0x8000u | 0x03u << 10 | ((uint32_t)v & 0x3ffu & ~0x0200u));
    }
    /* offer everything; start afresh only when it does not do so already (the
       firmware's link stays up, and the address is there seconds sooner) */
    int bmcr = phy_rd(0), ana = phy_rd(4), gig = phy_rd(9);
    uint32_t want = 0x01e1u, wgig = 0x0200u;            /* 10/100 half and full; 1000 full */
    if (bmcr < 0) return;
    if ((ana & 0x01ff) != (int)want || gig < 0 || !(gig & (int)wgig) || (bmcr & 0x5c00) != 0x1000) {
        phy_wr(4, ((uint32_t)(ana < 0 ? 0 : ana) & ~0x0fffu) | want);
        phy_wr(9, ((uint32_t)(gig < 0 ? 0 : gig) & ~0x0300u) | wgig);
        phy_wr(0, 0x1200u);                             /* negotiate, now */
    }
}

/* 0 = no cable (or not agreed yet), else the speed; *half */
static int phy_link(int *half)
{
    *half = 0;
    phy_rd(1);                                          /* "link down" is kept until read */
    int s = phy_rd(1);
    if (s < 0 || !(s & 0x0004) || !(s & 0x0020)) return 0;
    int g = phy_rd(9), gs = phy_rd(10);
    if (g >= 0 && gs >= 0 && (g & 0x0200) && (gs & 0x0800)) return 1000;
    int a = phy_rd(4), p = phy_rd(5);
    if (a < 0 || p < 0) return 0;
    a &= p;
    if (a & 0x0100) return 100;
    if (a & 0x0080) { *half = 1; return 100; }
    if (a & 0x0040) return 10;
    *half = 1;
    return 10;                                          /* also a partner that does not negotiate */
}

/* ---- start ------------------------------------------------------------ */

static volatile int state = BM_LAN_NONE;
static volatile int speed;
static int tried, half;
static uint8_t mac[6];
static int have_mac;
static uint8_t *rxb, *txb;                              /* DESCS and TXBUFS buffers */
static uint16_t rx_c, tx_p;
static uint32_t n_rx, n_tx, n_err, look_ms, start_ms;
static void (*rx_cb)(const uint8_t *, uint32_t);

static void find_mac(of_node_t *n)
{
    static const char *const name[] = { "local-mac-address", "mac-address", "address" };
    for (int i = 0; i < 3 && n && !have_mac; i++) {
        of_property_t *p = dt_find_property(n, name[i]);
        if (!p || p->op_length != 6) continue;
        const uint8_t *v = (const uint8_t *)p->op_value;
        if ((v[0] & 1) || !(v[0] | v[1] | v[2] | v[3] | v[4] | v[5])) continue;
        memcpy(mac, v, 6);
        have_mac = 1;
    }
    if (have_mac) return;
    uint32_t a = rd(UMAC_MAC0), b = rd(UMAC_MAC1) & 0xffffu;     /* left there by the firmware? */
    if ((a | b) && !(a >> 24 & 1)) {
        mac[0] = (uint8_t)(a >> 24); mac[1] = (uint8_t)(a >> 16); mac[2] = (uint8_t)(a >> 8);
        mac[3] = (uint8_t)a; mac[4] = (uint8_t)(b >> 8); mac[5] = (uint8_t)b;
    } else {                                            /* our own, the same at every start; not the Amiga's (02:50) */
        uint32_t s = bm_board_serial();
        mac[0] = 0x02; mac[1] = 0x51; mac[2] = (uint8_t)(s >> 24); mac[3] = (uint8_t)(s >> 16); mac[4] = (uint8_t)(s >> 8); mac[5] = (uint8_t)s;
    }
    have_mac = 1;
}

static void dma_off(void)
{
    wr(DMA_CTRL(TX_BASE), rd(DMA_CTRL(TX_BASE)) & ~DMA_EN);
    wr(DMA_CTRL(RX_BASE), rd(DMA_CTRL(RX_BASE)) & ~DMA_EN);
    udelay(100);
    wr(UMAC_TX_FLUSH, 1); udelay(10); wr(UMAC_TX_FLUSH, 0);
}

static void rx_give(uint32_t i) { dc_inval(rxb + i * BUF, BUF); }

static void ring_start(uint32_t b, uint32_t flow)
{
    uint32_t r = RING(b);
    wr(DMA_BURST(b), 8);
    wr(r + R_PTR0, 0); wr(r + R_PTR0 + 4, 0);
    wr(r + R_IDX0, 0); wr(r + R_IDX1, 0);
    wr(r + R_SIZE, DESCS << 16 | BUF);
    wr(r + R_START, 0); wr(r + R_START + 4, 0);
    wr(r + R_END, DESCS * 3u - 1); wr(r + R_END + 4, 0);
    if (b == TX_BASE) wr(r + R_THRES, 1);
    wr(r + R_FLOW, flow);
    wr(r + R_PTR1, 0); wr(r + R_PTR1 + 4, 0);
}

static int start(void)
{
    uint32_t rev = rd(SYS_REV_CTRL);
    if ((rev >> 24 & 15) != 6) { kprintf("[LAN] no GENET v5 (%08x)\n", rev); return -1; }
    if (!rxb) {
        uint8_t *m = tlsf_malloc(tlsf, (DESCS + TXBUFS + 1) * BUF);
        if (!m) { kprintf("[LAN] no memory\n"); return -1; }
        rxb = (uint8_t *)(((uintptr_t)m + BUF - 1) & ~(uintptr_t)(BUF - 1));
        txb = rxb + DESCS * BUF;
        memset(rxb, 0, (DESCS + TXBUFS) * BUF);
        for (uint32_t i = 0; i < DESCS + TXBUFS; i++) dc_clean(rxb + i * BUF, BUF);   /* no dirty line may fall onto a frame later */
    }
    find_mac(dt_find_node("/scb/ethernet@7d580000"));
    dma_off();
    uint32_t v = rd(SYS_RBUF_FLUSH) | 2u;
    wr(SYS_RBUF_FLUSH, v); udelay(10);
    wr(SYS_RBUF_FLUSH, v & ~2u); udelay(10);
    wr(SYS_RBUF_FLUSH, 0); udelay(10);
    wr(UMAC_CMD, 0);
    wr(UMAC_CMD, CMD_LCL_LOOP | CMD_SW_RESET); udelay(10);
    wr(UMAC_CMD, 0);
    wr(UMAC_MIB_CTRL, 7); wr(UMAC_MIB_CTRL, 0);
    wr(INTRL2_MASK_SET, 0xffffffffu);                   /* asked, not interrupted */
    wr(SYS_PORT_CTRL, 3);                               /* the chip outside, over RGMII */
    wr(UMAC_MAC0, (uint32_t)mac[0] << 24 | (uint32_t)mac[1] << 16 | (uint32_t)mac[2] << 8 | mac[3]);
    wr(UMAC_MAC1, (uint32_t)mac[4] << 8 | mac[5]);
    wr(UMAC_MAX_FRAME, 1536);
    wr(RBUF_CTRL, rd(RBUF_CTRL) | RBUF_ALIGN_2B);
    wr(RBUF_TBUF_SIZE, 1);
    /* all frames come in: multicasts for the names and the Amiga, and eth_in
       drops what is for others. A switch does not send those here anyway. */
    wr(UMAC_CMD, CMD_PROMISC);
    wr(UMAC_MDF_CTRL, 0);

    ring_start(TX_BASE, 0);
    ring_start(RX_BASE, 5u << 16 | DESCS >> 4);
    for (uint32_t i = 0; i < DESCS; i++) {
        uint64_t p = mmu_virt2phys((uintptr_t)(rxb + i * BUF));
        rx_give(i);
        wr(RX_BASE + i * 12 + 4, (uint32_t)p);
        wr(RX_BASE + i * 12 + 8, (uint32_t)(p >> 32));
    }
    /* the chip's own two counters may not take the 0: ours follow them */
    rx_c = (uint16_t)rd(RING(RX_BASE) + R_IDX0);
    wr(RING(RX_BASE) + R_IDX1, rx_c);
    tx_p = (uint16_t)rd(RING(TX_BASE) + R_IDX0);
    wr(RING(TX_BASE) + R_IDX1, tx_p);
    wr(DMA_RING_CFG(TX_BASE), 1u << Q);
    wr(DMA_RING_CFG(RX_BASE), 1u << Q);
    wr(DMA_CTRL(TX_BASE), rd(DMA_CTRL(TX_BASE)) | DMA_EN);
    wr(DMA_CTRL(RX_BASE), rd(DMA_CTRL(RX_BASE)) | DMA_EN);

    uint32_t id = 0;
    for (int i = 0; i < 32 && !id; i++) { phy = (1 + i) & 31; id = phy_id(); }   /* it is number 1 */
    if (!id) { kprintf("[LAN] the chip at the socket does not answer\n"); dma_off(); return -1; }
    kprintf("[LAN] GENET %08x, socket chip %08x at %d, address %02x:%02x:%02x:%02x:%02x:%02x\n",
            rev, id, phy, mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    if (rx_c | tx_p) kprintf("[LAN] counters were at %u/%u\n", rx_c, tx_p);
    phy_start(id);
    return 0;
}

static void stop(void)
{
    wr(UMAC_CMD, rd(UMAC_CMD) & ~(CMD_RX_EN | CMD_TX_EN));
    dma_off();
    speed = 0;
}

static void link_look(void)
{
    int h, s = phy_link(&h);
    if (s == speed && h == half) return;
    if (!s) {
        kprintf("[LAN] no cable\n");
        wr(UMAC_CMD, rd(UMAC_CMD) & ~(CMD_RX_EN | CMD_TX_EN));
        speed = 0; state = BM_LAN_NOCABLE;
        return;
    }
    wr(EXT_RGMII_OOB, (rd(EXT_RGMII_OOB) & ~(OOB_DISABLE | OOB_ID_MODE_DIS)) | OOB_RGMII_LINK | OOB_RGMII_MODE_EN);
    wr(UMAC_CMD, (rd(UMAC_CMD) & ~(CMD_SPEED | CMD_HD_EN)) | (s == 1000 ? 2u : s == 100 ? 1u : 0u) << 2 | (h ? CMD_HD_EN : 0) |
                 CMD_RX_EN | CMD_TX_EN);
    speed = s; half = h; state = BM_LAN_UP;
    kprintf("[LAN] cable: %d Mbit/s%s\n", s, h ? ", half duplex" : "");
}

/* ---- frames ----------------------------------------------------------- */

static void rx_poll(void)
{
    uint16_t p = (uint16_t)rd(RING(RX_BASE) + R_IDX0);
    for (int k = 0; k < 32 && rx_c != p; k++) {          /* a few a round: core 2 has other work too */
        uint32_t i = rx_c & (DESCS - 1), st = rd(RX_BASE + i * 12), len = st >> 16 & 0xfffu;
        uint8_t *b = rxb + i * BUF;
        if ((st & (D_SOP | D_EOP | D_RX_ERR)) == (D_SOP | D_EOP) && len >= 2 + 14 && len <= 2 + 1522) {
            dc_inval(b, (len + 63u) & ~63u);
            const uint8_t *e = b + 2;                   /* RBUF_ALIGN_2B */
            n_rx++;
            if (rx_cb && ((e[0] & 1) || !memcmp(e, mac, 6))) rx_cb(e, len - 2);
        } else n_err++;
        rx_give(i);
        rx_c++;
        wr(RING(RX_BASE) + R_IDX1, rx_c);
    }
}

int bm_lan_tx(const uint8_t *e, uint32_t len)
{
    if (state != BM_LAN_UP || len < 14 || len > 1522) return -1;
    if ((uint16_t)(tx_p - (uint16_t)rd(RING(TX_BASE) + R_IDX0)) >= TXBUFS) { n_err++; return -1; }
    uint8_t *b = txb + (tx_p & (TXBUFS - 1)) * BUF;
    memcpy(b, e, len);
    if (len < 60) { memset(b + len, 0, 60 - len); len = 60; }
    dc_clean(b, len);
    uint64_t pa = mmu_virt2phys((uintptr_t)b);
    uint32_t d = TX_BASE + (tx_p & (DESCS - 1)) * 12;
    wr(d + 4, (uint32_t)pa);
    wr(d + 8, (uint32_t)(pa >> 32));
    wr(d, len << 16 | D_SOP | D_EOP | D_TX_CRC | D_TX_QTAG);
    tx_p++;
    wr(RING(TX_BASE) + R_IDX1, tx_p);
    n_tx++;
    return 0;
}

/* ---- every round ------------------------------------------------------- */

void bm_lan_service(int on)
{
    if (!tried) {
        tried = 1;
        base = find_scb(0x7d580000u);
        of_node_t *n = dt_find_node("/scb/ethernet@7d580000");
        state = base && n ? BM_LAN_OFF : BM_LAN_NONE;     /* a CM4 without the socket has none there either */
        if (!base) kprintf("[LAN] no network socket in the device tree\n");
    }
    if (state == BM_LAN_NONE || (state == BM_LAN_FAILED && on)) return;
    if (!on) {
        if (state > BM_LAN_OFF && state != BM_LAN_FAILED) { stop(); kprintf("[LAN] off\n"); }
        state = BM_LAN_OFF;
        return;
    }
    if (state == BM_LAN_OFF) {
        if (start()) { state = BM_LAN_FAILED; return; }
        speed = half = 0;
        state = BM_LAN_STARTING;
        start_ms = bm_wlan_ms();
        look_ms = start_ms - 1000u;
    }
    uint32_t t = bm_wlan_ms();
    if (t - look_ms >= 250u) { look_ms = t; link_look(); }
    if (state == BM_LAN_STARTING && t - start_ms > 5000u) {   /* negotiating takes 2 to 4 s: then there is no cable */
        state = BM_LAN_NOCABLE;
        kprintf("[LAN] no cable\n");
    }
    if (state == BM_LAN_UP) rx_poll();
}

int bm_lan_state(void) { return state; }
int bm_lan_speed(void) { return speed; }
const uint8_t *bm_lan_mac(void) { return have_mac ? mac : 0; }
void bm_lan_set_rx(void (*cb)(const uint8_t *, uint32_t)) { rx_cb = cb; }
void bm_lan_stats(uint32_t *rx, uint32_t *tx, uint32_t *errs) { *rx = n_rx; *tx = n_tx; if (errs) *errs = n_err; }

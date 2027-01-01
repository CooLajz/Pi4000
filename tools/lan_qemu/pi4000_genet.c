/* Pi4000: the BCM2711's network controller (GENET v5) for QEMU's raspi4b, as
 * far as machine/arm/bm_lan.c uses it: queue 16 both ways, MDIO with a
 * BCM54213PE at address 1. Strict where the real chip would fail silently:
 * it says so on stderr. Not part of the image, only for
 * scripts/test-lan-qemu.sh.   SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/sysbus.h"
#include "net/net.h"
#include "net/eth.h"
#include "qemu/module.h"
#include "qapi/error.h"
#include "qom/object.h"
#include "hw/qdev-properties.h"
#include "exec/address-spaces.h"

#define TYPE_G "pi4000-genet"
OBJECT_DECLARE_SIMPLE_TYPE(GState, G)
struct GState {
    SysBusDevice parent;
    MemoryRegion io;
    NICState *nic;
    NICConf conf;
    uint32_t r[0x10000 / 4];
    uint16_t phy[32], sh18, sh1c, rxi, txi;
    bool reset_done, anlatch;
    uint32_t said;
};
#define R(a) s->r[(a) / 4]
#define RXR (0x2000 + 0xc00 + 0x400)
#define TXR (0x4000 + 0xc00 + 0x400)
#define SAY(n, ...) do { if (!(s->said & (1u << (n)))) { s->said |= 1u << (n); fprintf(stderr, "GENET: " __VA_ARGS__); } } while (0)

static bool link_up(GState *s) { return !qemu_get_queue(s->nic)->link_down; }
static uint16_t phy_rd(GState *s, int n)
{
    switch (n) {
    case 0: return s->phy[0] & ~0x8200;
    case 1: { uint16_t v = 0x7949 | (link_up(s) ? 0x24 : 0); return v; }
    case 2: return 0x600d;
    case 3: return 0x84a2;
    case 5: return link_up(s) ? 0xc5e1 : 0;
    case 10: return link_up(s) ? 0x3c00 : 0;
    case 0x18: return s->sh18;
    case 0x1c: return s->sh1c;
    default: return s->phy[n];
    }
}
static void phy_wr(GState *s, int n, uint16_t v)
{
    fprintf(stderr, "GENET: phy %02x = %04x\n", n, v);
    if (n == 0x18 && !(v & 0x8000)) { s->sh18 = 0x0087; return; }
    if (n == 0x1c && !(v & 0x8000)) { s->sh1c = 0x0e00; return; }
    s->phy[n] = v;
}
static void tx_run(GState *s)
{
    if (!(R(0x5044) & 1) || !(R(0x5044) & (1u << 17)) || R(0x5040) != (1u << 16)) { SAY(0, "TX: dma is off\n"); return; }
    while (s->txi != (uint16_t)R(TXR + 0xc)) {
        uint32_t d = 0x4000 + (s->txi & 255) * 12, st = R(d), n = st >> 16 & 0xfff;
        uint64_t a = R(d + 4) | (uint64_t)R(d + 8) << 32;
        uint8_t b[4096];
        if ((st & 0x6000) != 0x6000 || !(st & 0x40)) SAY(1, "TX: descriptor %08x\n", st);
        if (n < 60) SAY(2, "TX: short frame %u\n", n);
        cpu_physical_memory_read(a, b, n);
        if (!(R(0x808) & 1)) SAY(3, "TX: transmitter off\n");
        else if (link_up(s)) qemu_send_packet(qemu_get_queue(s->nic), b, n);
        s->txi++;
    }
}
static uint64_t g_rd(void *o, hwaddr a, unsigned z)
{
    GState *s = o;
    switch (a) {
    case 0x000: return 0x06000000;
    case RXR + 8: return s->rxi;
    case TXR + 8: return s->txi;
    }
    return R(a);
}
static void g_wr(void *o, hwaddr a, uint64_t v, unsigned z)
{
    GState *s = o;
    if (a == RXR + 8 || a == TXR + 8) return;                /* the chip's own: not writable (the worst case) */
    if (a == 0x808 && (v & (1u << 13))) s->reset_done = true;
    if (a == 0xe14 && (v & (1u << 29))) {
        int p = v >> 21 & 31, n = v >> 16 & 31;
        if (p != 1) { R(a) = (v & ~(1u << 29)) | (1u << 28) | 0xffff; return; }
        if (v & (1u << 27)) v = (v & 0xffff0000u) | phy_rd(s, n); else if (v & (1u << 26)) phy_wr(s, n, v);
        R(a) = v & ~((1u << 29) | (1u << 28));
        return;
    }
    R(a) = v;
    if (a == TXR + 0xc) tx_run(s);
    if (a == RXR + 0xc || a == 0x808 || a == 0x3044) qemu_flush_queued_packets(qemu_get_queue(s->nic));
}
static const MemoryRegionOps g_ops = { .read = g_rd, .write = g_wr, .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 } };

static bool g_can(NetClientState *nc)
{
    GState *s = qemu_get_nic_opaque(nc);
    return (R(0x3044) & 1) && (R(0x3044) & (1u << 17)) && (R(0x808) & 2) && (uint16_t)(s->rxi - R(RXR + 0xc)) < 256;
}
static ssize_t g_recv(NetClientState *nc, const uint8_t *b, size_t n)
{
    GState *s = qemu_get_nic_opaque(nc);
    uint8_t m[2048] = { 0 };
    if (!g_can(nc)) return 0;
    uint32_t d = 0x2000 + (s->rxi & 255) * 12;
    uint64_t a = R(d + 4) | (uint64_t)R(d + 8) << 32;
    int off = R(0x300) & 2 ? 2 : 0;
    if (!s->reset_done || R(0x004) != 3 || R(0x814) != 1536 || (R(0x08c) & 0x10070) != 0x50) SAY(4, "RX: not set up as it should be: port %x max %x oob %x\n", R(4), R(0x814), R(0x8c));
    if ((R(RXR + 0x10) & 0xffff) < 1536 + 2 || R(RXR + 0x1c) != 767) SAY(5, "RX: ring\n");
    if (!a || (a & 2047)) SAY(6, "RX: buffer %lx\n", (unsigned long)a);
    if (n + off > sizeof m) return n;
    memcpy(m + off, b, n);
    if (n < 60) n = 60;
    cpu_physical_memory_write(a, m, n + off);
    R(d) = (uint32_t)(n + off) << 16 | 0x6000;
    s->rxi++;
    return n;
}
static void g_link(NetClientState *nc) { fprintf(stderr, "GENET: link %s\n", nc->link_down ? "down" : "up"); }
static NetClientInfo g_net = { .type = NET_CLIENT_DRIVER_NIC, .size = sizeof(NICState), .can_receive = g_can, .receive = g_recv, .link_status_changed = g_link };

static void g_realize(DeviceState *dev, Error **errp)
{
    GState *s = G(dev);
    memory_region_init_io(&s->io, OBJECT(s), &g_ops, s, TYPE_G, 0x10000);
    sysbus_init_mmio(SYS_BUS_DEVICE(s), &s->io);
    qemu_macaddr_default_if_unset(&s->conf.macaddr);
    s->nic = qemu_new_nic(&g_net, &s->conf, TYPE_G, dev->id, &dev->mem_reentrancy_guard, s);
    s->phy[0] = 0x1140; s->phy[4] = 0x01e1; s->phy[9] = 0x0300;
    s->rxi = 7; s->txi = 250;                                /* as after the firmware used it */
}
static Property g_props[] = { DEFINE_NIC_PROPERTIES(GState, conf), DEFINE_PROP_END_OF_LIST() };
static void g_class(ObjectClass *k, void *d) { DeviceClass *dc = DEVICE_CLASS(k); dc->realize = g_realize; device_class_set_props(dc, g_props); }
static const TypeInfo g_type = { .name = TYPE_G, .parent = TYPE_SYS_BUS_DEVICE, .instance_size = sizeof(GState), .class_init = g_class };
static void g_reg(void) { type_register_static(&g_type); }
type_init(g_reg)

/* SPDX-License-Identifier: GPL-2.0-only
 * Pi 4 USB controllers. Core 1 owns the state.
 * The Controller menu reads the number of active controllers.
 */
#include "../Emu68/src/frf_usb/tinyusb/frf_r19_hid_descriptor.h"

#include "bm_pad_proto.h"
#include "bm_joy4.h"

enum pad_kind { PAD_RECEIVER = 3, PAD_WIRED, PAD_HID, PAD_XBOX, PAD_GIP, PAD_PS3, PAD_SWITCH,      /* v1.72: the last four */
                KBD_ONLY };                                          /* no controller: an interface beside a boot mouse, looked at for keys only (#82) */

extern volatile int bm_pad_port1, bm_gpio_joy_mode, bm_joy4;
extern uint32_t bm_pad_map(uint32_t, int, int *, int *);
extern uint32_t bm_pad_setup(uint32_t key, int kind, int first, uint32_t raw, uint16_t *joy);   /* v1.70 */
extern void aga_virtual_joy_set(int, uint16_t, int);
extern void aga_virtual_pad_auto(int, int);
extern void aga_virtual_pad_buttons(int, uint32_t);

struct usb_pad {
    struct frf_hid_map map;
    enum pad_kind kind;
    int slot, port, present;
    int led_pending;
    const struct frf_hid_map *use;   /* PAD_HID: its map, or twin_map */
    int twin;                    /* 1: the second socket of the adapter in the other place */
    int split;                   /* v1.72: directions and buttons under report IDs of their own */
    int named;                   /* v1.72: buttons in the order of bm_pad_proto.h */
    struct pp_script talk;       /* v1.72: what it still has to hear */
    uint32_t id;                 /* vendor << 16 | product (bm_xhci.c) */
    uint32_t buttons;
    uint16_t joy;
};
#define PADS 4                               /* v2.09: 3 and 4 only with the 4 player adapter on */
static struct usb_pad pads[PADS];
/* v1.70: adapters with two sockets give both controllers in one interface,
   told apart by the report ID. The second one takes the other place here
   (and with it the other Amiga port) at its first button or direction: an
   empty socket sends too, and must not keep a real controller out. */
static struct frf_hid_map twin_map;
static struct usb_pad *twin_pad;             /* the adapter, NULL: none */
static uint8_t twin_id;
static unsigned pad_count;

#define PAD_BUF 64u                          /* a report at the most */

/* Existing weak F11 hook. */
uint32_t frf_tinyusb_gamepad_count(void)
{
    return __atomic_load_n(&pad_count, __ATOMIC_ACQUIRE);
}

/* Reserve storage without claiming the slot until probe succeeds. */
static struct usb_pad *pad_reserve(int slot, int two)
{
    struct usb_pad *p = 0;
    for (int i = 0; i < (bm_joy4 ? PADS : 2) && !p; i++) if (!pads[i].slot) p = &pads[i];
    if (!p) return 0;
    /* one device, one place - except an adapter with a HID interface for each socket (v1.72) */
    for (int i = 0; i < PADS; i++) if (pads[i].slot == slot && !(two && pads[i].kind == PAD_HID)) return 0;
    memset(p, 0, sizeof(*p));
    p->port = -1;
    return p;
}

/* Official Xbox 360 receivers have separate channels. Start with
   interface zero only, leaving headset and other player interfaces alone. */
static int pad_receiver(unsigned vid, unsigned pid, const uint8_t *itf)
{
    return vid == 0x045e && (pid == 0x0719 || pid == 0x0291 || pid == 0x02a9) &&
           itf[2] == 0 && itf[3] == 0 && itf[5] == 255 &&
           itf[6] == 0x5d && itf[7] == 0x81;
}

/* Which driver an interface gets. boot: the device is a keyboard or mouse
   too - those keep their original control transfer sequence, their other HID
   interfaces are left alone. v1.72: Xbox 360 style of any maker, not only
   Microsoft's own number; the first Xbox, One and Series; PlayStation 3 to 5,
   Switch Pro; HID gamepads that have other interfaces beside them. */
static int pad_candidate(unsigned vid, unsigned pid, const uint8_t *itf, int boot)
{
    if (pad_receiver(vid, pid, itf)) return PAD_RECEIVER;
    if (itf[3]) return 0;
    if (pp_itf_xinput(itf)) return PAD_WIRED;
    if (pp_itf_gip(itf) && !itf[2]) return PAD_GIP;
    if (pp_itf_xbox(itf)) return PAD_XBOX;
    if (itf[5] == 3 && !boot) return pp_is_ps3(vid, pid) ? PAD_PS3 : pp_is_switch(vid, pid) ? PAD_SWITCH : PAD_HID;
    return 0;
}

static void pad_release(struct usb_pad *p);
static void pad_presence(struct usb_pad *p, int present)
{
    if (p->present == present) return;
    if (!present) pad_release(p);
    p->present = present;
    p->led_pending = present && p->kind == PAD_RECEIVER;
    if (present) __atomic_add_fetch(&pad_count, 1, __ATOMIC_RELEASE);
    else __atomic_sub_fetch(&pad_count, 1, __ATOMIC_RELEASE);
}

/* A receiver has one OUT buffer per channel. Only fill it when idle.
   Mode 6 selects steady player one, independent of Amiga port routing. */
enum receiver_command { RX_IDLE, RX_QUERY, RX_LED1, RX_TALK };
static enum receiver_command receiver_next(struct usb_pad *p, int busy, int query,
                                           uint8_t buf[12])
{
    if (busy || p->kind != PAD_RECEIVER) return RX_IDLE;
    if (query) {
        static const uint8_t presence[12] = {8, 0, 15, 192};
        memcpy(buf, presence, sizeof presence);
        return RX_QUERY;
    }
    if (!p->present || !p->led_pending) return RX_IDLE;
    static const uint8_t player_one[12] = {0, 0, 8, 0x46};
    memcpy(buf, player_one, sizeof player_one);
    p->led_pending = 0;
    return RX_LED1;
}

static struct usb_pad *pad_probe(int slot, enum pad_kind kind, unsigned mps,
                                 const uint8_t *desc, unsigned len)
{
    if (!mps || mps > 64) return 0;
    if ((kind == PAD_WIRED && mps < 20) || (kind == PAD_RECEIVER && mps < 24)) return 0;
    if ((kind == PAD_GIP && mps < 18) || ((kind == PAD_PS3 || kind == PAD_SWITCH) && mps < 49)) return 0;
    struct usb_pad *p = pad_reserve(slot, kind == PAD_HID);
    if (!p) return 0;
    if (kind == PAD_HID) {
        /* v1.72: a report may be longer than one packet (old low-speed ones
           with 8 bytes a packet), up to the buffer's 64 bytes */
        if (!frf_hid_gamepad_parse(&p->map, desc, len)) return 0;
        p->use = &p->map;
        if (p->map.has_ids) {        /* v1.70: fine when one ID holds the whole controller */
            static struct frf_hid_map all;
            uint8_t id[2];
            all = p->map;
            unsigned n = frf_hid_gamepad_full_ids(&all, id);
            if (!n) {                /* v1.72: directions and buttons under IDs of their own */
                unsigned c = 0;
                for (unsigned r = 1; r < FRF_HID_REPORTS; r++)
                    if (all.report_bits[r] && all.report_bits[r] + 8u <= PAD_BUF * 8u) c |= frf_hid_gamepad_report_capabilities(&all, (uint8_t)r);
                if (c != 3u) return 0;
                p->split = 1;
            } else {
                if (all.report_bits[id[0]] + 8u > PAD_BUF * 8u) return 0;
                frf_hid_gamepad_only(&p->map, &all, id[0]);
                if (n == 2 && !twin_pad && all.report_bits[id[1]] + 8u <= PAD_BUF * 8u) {
                    frf_hid_gamepad_only(&twin_map, &all, id[1]);
                    twin_id = id[1];
                    twin_pad = p;
                }
            }
        } else if (p->map.report_bits[0] > PAD_BUF * 8u) return 0;
    }
    p->slot = slot;
    p->kind = kind;
    return p;
}

static void pad_mounted(struct usb_pad *p)
{
    if (p->kind != PAD_RECEIVER) pad_presence(p, 1);
}
/* v1.72: how many bytes to ask for at once: a whole report, in one or more packets */
static unsigned pad_xfer(const struct usb_pad *p, unsigned mps)
{
    unsigned n = 0;
    if (p->kind != PAD_HID) return mps;
    for (unsigned r = 0; r < FRF_HID_REPORTS; r++) if (p->map.report_bits[r] > n) n = p->map.report_bits[r];
    if (p == twin_pad && twin_map.report_bits[twin_id] > n) n = twin_map.report_bits[twin_id];
    n = (n + 7u) / 8u + (p->map.has_ids ? 1u : 0u);
    n = (n + mps - 1u) / mps * mps;                                  /* whole packets: a longer one must not overrun */
    return n < mps ? mps : n > PAD_BUF ? PAD_BUF : n;
}
/* what its id says: the talk it needs and the order of its buttons */
static void pad_identify(struct usb_pad *p, unsigned vid, unsigned pid)
{
    p->id = (uint32_t)vid << 16 | pid;
    p->named = p->kind >= PAD_XBOX || (p->kind == PAD_HID && pp_is_ps4(vid, pid));
    pp_start(&p->talk, p->kind == PAD_WIRED ? PP_X360 : p->kind == PAD_GIP ? PP_GIP : p->kind == PAD_SWITCH ? PP_SWITCH : PP_NONE, vid, pid);
}

static void pad_output(int port, uint16_t joy, uint32_t buttons, int autof)
{
    int gpio = __atomic_load_n(&bm_gpio_joy_mode, __ATOMIC_ACQUIRE);
    if (port < 0) return;
    if (gpio && port < 2 && (port == 1 || gpio == 2)) return;
    aga_virtual_joy_set(port, joy, buttons & 1u);
    aga_virtual_pad_auto(port, autof);
    aga_virtual_pad_buttons(port, buttons);
}

static void pad_publish(struct usb_pad *p, int port)
{
    int jump, autof;
    uint16_t joy = p->joy;
    uint32_t raw = bm_pad_setup(p->id, p->named ? 2 : p->kind != PAD_HID, p == pads, p->buttons, &joy);   /* BM_PADKIND_NAMED, _X360, _NUMBERS */
    uint32_t buttons = bm_pad_map(raw, p == pads, &jump, &autof);
    /* JOYDAT encodes up/down XOR left/right. Force up and cancel down. */
    if (jump) joy = (joy & 0x202u) | (((joy >> 1) ^ 0x100u) & 0x101u);
    p->port = port;
    pad_output(port, joy, buttons, autof);
}

static int pad_swap, pad_four;
static int pad_port(const struct usb_pad *p)
{
    int i = (int)(p - pads);
    if (pad_four) return joy4_port(i, pad_swap, __atomic_load_n(&bm_gpio_joy_mode, __ATOMIC_ACQUIRE));
    return i < 2 ? 1 ^ i ^ pad_swap : -1;
}
/* the places that are taken, for Bluetooth (bm_bt.c) */
unsigned bm_usb_pad_mask(void)
{
    unsigned m = 0;
    for (int i = 0; i < PADS; i++) if (pads[i].slot && pads[i].present) m |= 1u << i;
    return m;
}
static void pad_route(void)
{
    int swap = !!bm_pad_port1, four = !!bm_joy4;
    if (swap == pad_swap && four == pad_four) return;
    pad_swap = swap; pad_four = four;
    for (int i = 0; i < PADS; i++)
        if (pads[i].slot && (pads[i].joy || pads[i].buttons) && pads[i].port >= 0) pad_output(pads[i].port, 0, 0, 0);
    for (int i = 0; i < PADS; i++)
        if (pads[i].slot && (pads[i].joy || pads[i].buttons) && pads[i].port >= 0) pad_publish(&pads[i], pad_port(&pads[i]));
}

/* Same input signature, byte order and dead zone as Pi 3's
   frf_tinyusb_xpad_vendor.c. Keep individual buttons for F11 mapping. */
static int pad_receiver_input(struct usb_pad *p, const uint8_t *d, unsigned len)
{
    if (len < 2) return 0;
    if (d[0] & 8) {
        pad_presence(p, !!(d[1] & 0x80));
        return 0;
    }
    /* A fresh controller identification can follow a radio restart
       even when we missed the intermediate presence transition. */
    if (len >= 4 && d[0] == 0 && d[1] == 15 && d[2] == 0 && d[3] == 0xf0) {
        if (p->present) p->led_pending = 1;
        return 0;
    }
    /* Only controller input, never battery or headset messages. */
    if (d[0] != 0 || d[1] != 1 || len < 24 || d[4] != 0) return 0;
    pad_presence(p, 1);
    return 1;
}

static void pad_x360_decode(struct usb_pad *p, const uint8_t *d)
{
    int x = (int16_t)(d[6] | (d[7] << 8));
    int y = (int16_t)(d[8] | (d[9] << 8));
    int l = (d[2] & 4) || x < -10000, r = (d[2] & 8) || x > 10000;
    int u = (d[2] & 1) || y > 10000, down = (d[2] & 2) || y < -10000;
    if (l && r) l = r = 0;
    if (u && down) u = down = 0;
    p->joy = (l << 9) | ((l ^ u) << 8) | (r << 1) | (r ^ down);
    /* A B X Y, LB RB, Back Start, L3 R3, Guide, LT RT */
    p->buttons = (d[3] >> 4) | ((d[3] & 3u) << 4) |
        ((d[2] & 32u) << 1) | ((d[2] & 16u) << 3) |
        ((d[2] & 192u) << 2) | ((d[3] & 4u) << 8) |
        ((d[4] >= 128) << 11) | ((d[5] >= 128) << 12);
}

/* a report of the adapter's second socket: whose it is, NULL while nobody is there */
static struct usb_pad *twin_second(struct usb_pad *p, const uint8_t *d, unsigned len)
{
    struct usb_pad *q = &pads[(p - pads) ^ 1];
    if (q->twin) return q;
    uint16_t joy; int fire; uint32_t b = 0, mask = 0;
    if (!frf_hid_gamepad_decode(&twin_map, d, len, &joy, &fire)) return 0;
    frf_hid_gamepad_decode_buttons(&twin_map, d, len, &b, &mask);
    if (q->slot || !(joy | (b & mask))) return 0;
    memset(q, 0, sizeof *q);
    q->port = -1;
    q->slot = p->slot;
    q->kind = PAD_HID;
    q->use = &twin_map;
    q->twin = 1;
    q->id = p->id;
    pad_presence(q, 1);
    return q;
}

static void pad_report(struct usb_pad *p, const uint8_t *d, unsigned len)
{
    if (p == twin_pad && len && d[0] == twin_id && !(p = twin_second(p, d, len))) return;
    uint32_t old_buttons = p->buttons;
    uint16_t old_joy = p->joy;
    if (p->kind == PAD_HID) {
        int fire;
        uint32_t buttons, mask;
        if (p->split) {              /* only what this ID holds */
            if (!len) return;
            unsigned c = frf_hid_gamepad_report_capabilities(p->use, d[0]);
            uint16_t j = p->joy;
            if (!c || !frf_hid_gamepad_decode(p->use, d, len, &j, &fire)) return;
            if (c & 1u) p->joy = j;
            if ((c & 2u) && frf_hid_gamepad_decode_buttons(p->use, d, len, &buttons, &mask)) p->buttons = (p->buttons & ~mask) | (buttons & mask);
            goto have;
        }
        if (!frf_hid_gamepad_decode(p->use, d, len, &p->joy, &fire)) return;
        if (frf_hid_gamepad_decode_buttons(p->use, d, len, &buttons, &mask))
            p->buttons = buttons & mask;
        else p->buttons = fire ? 1u : 0u;
        if (p->named) p->buttons = pp_ps4_buttons(p->buttons);
    } else if (p->kind >= PAD_XBOX) {
        pp_heard(&p->talk, d, len);
        if (!(p->kind == PAD_XBOX ? pp_xbox(d, len, &p->joy, &p->buttons) : p->kind == PAD_GIP ? pp_gip(d, len, &p->joy, &p->buttons) :
              p->kind == PAD_PS3 ? pp_ps3(d, len, &p->joy, &p->buttons) : pp_switch(d, len, &p->joy, &p->buttons))) return;
    } else {
        if (p->kind == PAD_RECEIVER) {
            if (!pad_receiver_input(p, d, len)) return;
            d += 4;
        } else if (len < 20 || d[0] != 0 || d[1] != 20) return;
        pad_x360_decode(p, d);
    }
have:
    /* Repeated idle packets must not overwrite mouse or Bluetooth input. */
    if (!(old_joy | old_buttons | p->joy | p->buttons)) return;
    pad_route();
    pad_publish(p, pad_port(p));
}

static void pad_release(struct usb_pad *p)
{
    if (p->port >= 0 && (p->buttons || p->joy)) {
        p->buttons = p->joy = 0;
        pad_publish(p, p->port);
    }
}

static void pad_remove(struct usb_pad *p)
{
    if (p == twin_pad) {                     /* both sockets go with the adapter */
        struct usb_pad *q = &pads[(p - pads) ^ 1];
        twin_pad = 0;
        if (q->twin) { pad_presence(q, 0); q->twin = 0; q->slot = 0; }
        frf_hid_gamepad_forget(&twin_map);
    }
    pad_presence(p, 0);
    if (p->kind == PAD_HID) frf_hid_gamepad_forget(&p->map);
    p->slot = 0;
}

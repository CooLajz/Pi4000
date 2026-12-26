/* bm_pad_proto.h - Pi4000 v1.72: USB controllers that are no plain HID
 * gamepads, or need a word from the host first. No hardware access: what a
 * controller is (by its descriptors), what to send it and when, and its
 * reports as directions and buttons in the order of bm_bt.c / bm_padmap.h
 * (south east west north L1 R1 L2 R2 select start L3 R3 home).
 *
 * Written from the devices' published USB protocols. Tested on the PC with
 * reports made up from them (tests/test_v172_pads.c).
 * SPDX-License-Identifier: GPL-2.0-only
 */
#ifndef BM_PAD_PROTO_H
#define BM_PAD_PROTO_H
#include <stdint.h>
#include <string.h>

enum { PB_S = 1, PB_E = 2, PB_W = 4, PB_N = 8, PB_L1 = 16, PB_R1 = 32, PB_L2 = 64, PB_R2 = 128, PB_SEL = 256, PB_START = 512,
       PB_L3 = 1024, PB_R3 = 2048, PB_HOME = 4096 };

static inline int pp_le16(const uint8_t *d) { return (int16_t)(uint16_t)(d[0] | d[1] << 8); }
/* directions to JOYDAT; opposite ones cancel */
static inline uint16_t pp_joy(int l, int r, int u, int d)
{
    l = !!l; r = !!r; u = !!u; d = !!d;
    if (l && r) l = r = 0;
    if (u && d) u = d = 0;
    return (uint16_t)(l << 9 | (l ^ u) << 8 | r << 1 | (r ^ d));
}

/* ---- which one is it ---------------------------------------------------- */
static inline int pp_is_ps3(unsigned v, unsigned p) { return v == 0x054c && p == 0x0268; }
static inline int pp_is_switch(unsigned v, unsigned p) { return v == 0x057e && p == 0x2009; }
/* DualShock 4 (two models, wireless adapter), DualSense (two models) */
static inline int pp_is_ps4(unsigned v, unsigned p)
{ return v == 0x054c && (p == 0x05c4 || p == 0x09cc || p == 0x0ba0 || p == 0x0ce6 || p == 0x0df2); }
/* interface descriptors x[0..8] */
static inline int pp_itf_xinput(const uint8_t *x) { return x[5] == 0xff && x[6] == 0x5d && x[7] == 0x01; }
static inline int pp_itf_gip(const uint8_t *x) { return x[5] == 0xff && x[6] == 0x47 && x[7] == 0xd0; }
static inline int pp_itf_xbox(const uint8_t *x) { return x[5] == 0x58 && x[6] == 0x42; }
/* a report descriptor with a joystick or gamepad in it */
static inline int pp_hid_is_pad(const uint8_t *d, unsigned n)
{
    for (unsigned i = 0; i + 6 <= n; i++)
        if (d[i] == 5 && d[i + 1] == 1 && d[i + 2] == 9 && (d[i + 3] == 4 || d[i + 3] == 5) && d[i + 4] == 0xa1 && d[i + 5] == 1) return 1;
    return 0;
}

/* ---- what they send ----------------------------------------------------- */

/* the first Xbox: a hub with the controller in it. Its buttons are analogue */
static inline int pp_xbox(const uint8_t *d, unsigned n, uint16_t *joy, uint32_t *b)
{
    if (n < 20 || d[0] || d[1] != 20) return 0;
    int x = pp_le16(d + 12), y = pp_le16(d + 14);
    *joy = pp_joy((d[2] & 4) || x < -10000, (d[2] & 8) || x > 10000, (d[2] & 1) || y > 10000, (d[2] & 2) || y < -10000);
    static const uint16_t an[8] = { PB_S, PB_E, PB_W, PB_N, PB_R1, PB_L1, PB_L2, PB_R2 };      /* A B X Y black white, triggers */
    uint32_t v = 0;
    for (int i = 0; i < 8; i++) if (d[4 + i] > 48) v |= an[i];
    *b = v | (d[2] & 16 ? PB_START : 0) | (d[2] & 32 ? PB_SEL : 0) | (d[2] & 64 ? PB_L3 : 0) | (d[2] & 128 ? PB_R3 : 0);
    return 1;
}

/* Xbox One and Series: 0x20 the buttons, 0x07 the Xbox button on its own */
static inline int pp_gip(const uint8_t *d, unsigned n, uint16_t *joy, uint32_t *b)
{
    if (n >= 5 && d[0] == 0x07) { *b = (*b & ~(uint32_t)PB_HOME) | (d[4] & 3 ? PB_HOME : 0); return 1; }
    if (n < 18 || d[0] != 0x20) return 0;
    int x = pp_le16(d + 10), y = pp_le16(d + 12), lt = d[6] | d[7] << 8, rt = d[8] | d[9] << 8;
    *joy = pp_joy((d[5] & 4) || x < -10000, (d[5] & 8) || x > 10000, (d[5] & 1) || y > 10000, (d[5] & 2) || y < -10000);
    *b = (*b & PB_HOME) | (uint32_t)(d[4] >> 4) | (d[5] & 16 ? PB_L1 : 0) | (d[5] & 32 ? PB_R1 : 0) | (lt >= 512 ? PB_L2 : 0) | (rt >= 512 ? PB_R2 : 0)
       | (d[4] & 8 ? PB_SEL : 0) | (d[4] & 4 ? PB_START : 0) | (d[5] & 64 ? PB_L3 : 0) | (d[5] & 128 ? PB_R3 : 0);
    return 1;
}

/* Sixaxis / DualShock 3 */
static inline int pp_ps3(const uint8_t *d, unsigned n, uint16_t *joy, uint32_t *b)
{
    if (n < 10 || d[0] != 1) return 0;
    *joy = pp_joy((d[2] & 128) || d[6] < 64, (d[2] & 32) || d[6] > 192, (d[2] & 16) || d[7] < 64, (d[2] & 64) || d[7] > 192);
    *b = (d[3] & 64 ? PB_S : 0) | (d[3] & 32 ? PB_E : 0) | (d[3] & 128 ? PB_W : 0) | (d[3] & 16 ? PB_N : 0) | (d[3] & 4 ? PB_L1 : 0) | (d[3] & 8 ? PB_R1 : 0)
       | (d[3] & 1 ? PB_L2 : 0) | (d[3] & 2 ? PB_R2 : 0) | (d[2] & 1 ? PB_SEL : 0) | (d[2] & 8 ? PB_START : 0) | (d[2] & 2 ? PB_L3 : 0) | (d[2] & 4 ? PB_R3 : 0)
       | (d[4] & 1 ? PB_HOME : 0);
    return 1;
}

/* Switch Pro, in its full mode (0x30; 0x21 is the same with an answer behind it) */
static inline int pp_switch(const uint8_t *d, unsigned n, uint16_t *joy, uint32_t *b)
{
    if (n < 12 || (d[0] != 0x30 && d[0] != 0x21)) return 0;
    int x = (d[6] | (d[7] & 15) << 8) - 2048, y = (d[7] >> 4 | d[8] << 4) - 2048;
    if (!d[6] && !d[7] && !d[8]) x = y = 0;                          /* no stick yet */
    *joy = pp_joy((d[5] & 8) || x < -700, (d[5] & 4) || x > 700, (d[5] & 2) || y > 700, (d[5] & 1) || y < -700);
    *b = (d[3] & 4 ? PB_S : 0) | (d[3] & 8 ? PB_E : 0) | (d[3] & 1 ? PB_W : 0) | (d[3] & 2 ? PB_N : 0) | (d[5] & 64 ? PB_L1 : 0) | (d[3] & 64 ? PB_R1 : 0)
       | (d[5] & 128 ? PB_L2 : 0) | (d[3] & 128 ? PB_R2 : 0) | (d[4] & 1 ? PB_SEL : 0) | (d[4] & 2 ? PB_START : 0) | (d[4] & 8 ? PB_L3 : 0) | (d[4] & 4 ? PB_R3 : 0)
       | (d[4] & 16 ? PB_HOME : 0);
    return 1;
}

/* a DualShock 4's / DualSense's HID buttons: square cross circle triangle, the rest in order */
static inline uint32_t pp_ps4_buttons(uint32_t h) { return (h & 0x1ff0u) | (h >> 1 & 1u) | (h >> 1 & 2u) | (h << 2 & 4u) | (h & 8u); }

/* ---- what they want to hear --------------------------------------------- */

/* the packets one after the other on the interrupt OUT endpoint. Each goes
   out when the one before is through - or, on a Switch Pro, answered, half a
   second at the most. seq is GIP's packet counter. */
enum pp_talk { PP_NONE, PP_X360, PP_GIP, PP_SWITCH };
struct pp_script { uint8_t talk, step, seq, wait, ack, ack_seq; uint16_t vid, pid; uint64_t due; };

static inline void pp_start(struct pp_script *s, enum pp_talk talk, unsigned vid, unsigned pid)
{
    memset(s, 0, sizeof *s);
    s->talk = (uint8_t)talk; s->vid = (uint16_t)vid; s->pid = (uint16_t)pid;
}
/* the next packet into o[64]; its length, 0: nothing now. t in ms */
static inline unsigned pp_next(struct pp_script *s, uint8_t *o, uint64_t t)
{
    if (s->talk == PP_X360) {
        static const uint8_t led[3] = { 1, 3, 6 };                   /* player one's light, steady */
        if (s->step) return 0;
        s->step = 1; memcpy(o, led, 3);
        return 3;
    }
    if (s->talk == PP_GIP) {
        /* length, vendor and product (0: all), bytes; [2] becomes the counter */
        static const struct { uint8_t n; uint16_t v, p; uint8_t b[13]; } k[] = {
            { 13, 0x0e6f, 0x0165, { 0x01, 0x20, 0, 0x09, 0, 0x04, 0x20, 0x3a, 0, 0, 0, 0x80, 0 } },
            { 13, 0x0f0d, 0x0067, { 0x01, 0x20, 0, 0x09, 0, 0x04, 0x20, 0x3a, 0, 0, 0, 0x80, 0 } },
            { 5, 0, 0, { 0x05, 0x20, 0, 0x01, 0 } },                 /* on */
            { 5, 0x045e, 0x02ea, { 0x05, 0x20, 0, 0x0f, 0x06 } },    /* One S, Elite 2 */
            { 5, 0x045e, 0x0b00, { 0x05, 0x20, 0, 0x0f, 0x06 } },
            { 6, 0x045e, 0x0b00, { 0x4d, 0x10, 0, 0x02, 0x07, 0 } },
            { 7, 0, 0, { 0x0a, 0x20, 0, 0x03, 0, 0x01, 0x14 } },     /* the light */
            { 6, 0, 0, { 0x06, 0x20, 0, 0x02, 0x01, 0 } },
        };
        if (s->ack) {                                                /* the Xbox button wants an answer, or it repeats for ever */
            static const uint8_t a[13] = { 0x01, 0x20, 0, 0x09, 0, 0x07, 0x20, 0x02, 0, 0, 0, 0, 0 };
            s->ack = 0; memcpy(o, a, 13); o[2] = s->ack_seq;
            return 13;
        }
        while (s->step < sizeof k / sizeof k[0]) {
            unsigned i = s->step++;
            if (k[i].v && (k[i].v != s->vid || k[i].p != s->pid)) continue;
            memcpy(o, k[i].b, k[i].n);
            if (!++s->seq) s->seq = 1;
            o[2] = s->seq;
            return k[i].n;
        }
        return 0;
    }
    if (s->talk == PP_SWITCH) {
        static const uint8_t cmd[4] = { 2, 3, 2, 4 };                /* hello, fast, hello, stay on USB */
        if (s->wait && t < s->due) return 0;
        s->wait = 0;
        if (s->step >= 6) return 0;
        memset(o, 0, 64);
        s->due = t + 500;
        if (s->step < 4) {
            o[0] = 0x80; o[1] = cmd[s->step];
            s->wait = o[1];
            if (s->step == 3) s->due = t + 100;                      /* no answer to this one */
            s->step++;
            return 64;
        }
        static const uint8_t still[8] = { 0, 1, 0x40, 0x40, 0, 1, 0x40, 0x40 };
        o[0] = 1; o[1] = (uint8_t)(s->seq++ & 15);
        memcpy(o + 2, still, 8);
        if (s->step == 4) { o[10] = 3; o[11] = 0x30; }               /* the full reports */
        else { o[10] = 0x30; o[11] = 1; }                            /* player one's light */
        s->wait = 0xff; s->due = t + 60;
        s->step++;
        return 64;
    }
    return 0;
}
/* a report has come: answers and wishes in it */
static inline void pp_heard(struct pp_script *s, const uint8_t *d, unsigned n)
{
    if (s->talk == PP_SWITCH && n >= 2 && d[0] == 0x81 && s->wait && d[1] == s->wait) { s->wait = 0; }
    if (s->talk == PP_GIP && n >= 3 && d[0] == 0x07 && d[1] == 0x30) { s->ack = 1; s->ack_seq = d[2]; }
    if (s->talk == PP_GIP && n >= 1 && d[0] == 0x02 && s->step) s->step = 0;          /* it has (re)started: from the beginning */
}
#endif

/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "../machine/arm/bm_usb_pad.h"

volatile int bm_pad_port1, bm_gpio_joy_mode, bm_joy4;
static unsigned joy[4], buttons[4], fire[4], automatic[4], learned;
uint32_t bm_pad_map(uint32_t raw, int first, int *jump, int *autof)
{
    if (first) learned = raw;
    *jump = raw & 4;
    *autof = !!(raw & 8);
    return raw & 3;
}
uint32_t bm_pad_setup(uint32_t key, int kind, int first, uint32_t raw, uint16_t *j)
{ (void)key; (void)kind; (void)first; (void)j; return raw; }
void aga_virtual_joy_set(int p, uint16_t j, int f) { joy[p] = j; fire[p] = f; }
void aga_virtual_pad_auto(int p, int a) { automatic[p] = a; }
void aga_virtual_pad_buttons(int p, uint32_t b) { buttons[p] = b; }

#define SEND(p, ...) pad_report(p, (uint8_t[]){__VA_ARGS__}, sizeof((uint8_t[]){__VA_ARGS__}))
int main(void)
{
    struct usb_pad *a;
    uint8_t wired[] = {9,4,0,0,2,255,93,1,0};
    uint8_t hid[] = {9,4,0,0,1,3,0,0,0};
    assert(pad_candidate(0x045e,0x028e,wired,0) == PAD_WIRED);
    wired[7] = 3;
    assert(!pad_candidate(0x045e,0x028e,wired,0));
    assert(pad_candidate(0x2341,0x8036,hid,0) == PAD_HID);
    assert(!pad_candidate(0x046d,0xc52b,hid,1));      /* a keyboard's or mouse's other interface */
    assert(!pad_probe(4, PAD_WIRED, 19, NULL, 0));
    a = pad_probe(4, PAD_WIRED, 32, NULL, 0);
    assert(a);
    pad_mounted(a);
    uint8_t x[20] = {0,20,9,16};
    pad_report(a,x,20);
    assert(joy[1] == 0x103 && fire[1] && learned == 1);
    x[2] = x[3] = 0;
    pad_report(a,x,19);
    assert(fire[1]);
    x[1] = 19;
    pad_report(a,x,20);
    assert(fire[1]);
    x[1] = 20;
    pad_report(a,x,20);
    assert(!fire[1] && !joy[1]);
    pad_remove(a);
    assert(!frf_tinyusb_gamepad_count());
    /* 2341:8036. Eight button bits, then signed X/Y in -1..1. */
    static const uint8_t three_state[] = {
        5,1,9,4,0xa1,1,0xa1,0,5,9,0x19,1,0x29,8,0x15,0,
        0x25,1,0x95,8,0x75,1,0x81,2,5,1,9,1,0xa1,0,9,0x30,
        9,0x31,0x15,0xff,0x25,1,0x95,2,0x75,8,0x81,2,0xc0,0xc0,0xc0
    };
    static const unsigned expected[3][3] = {
        {0x200,0x100,0x103}, {0x300,0,3}, {0x301,1,2}
    };
    struct usb_pad *digital_xy = pad_probe(3, PAD_HID, 64, three_state, sizeof three_state);
    assert(digital_xy);
    pad_mounted(digital_xy);
    assert(frf_tinyusb_gamepad_count() == 1);
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++) {
            SEND(digital_xy, 1, x, y);
            assert(joy[1] == expected[y+1][x+1] && fire[1]);
            SEND(digital_xy, 0, 0, 0);
            assert(!joy[1] && !fire[1]);
        }
    pad_remove(digital_xy);
    assert(!frf_tinyusb_gamepad_count());
    /* v1.72: a report in two packets of an old low-speed device */
    digital_xy = pad_probe(3, PAD_HID, 2, three_state, sizeof three_state);
    assert(digital_xy && pad_xfer(digital_xy, 2) == 4 && pad_xfer(digital_xy, 8) == 8);
    pad_remove(digital_xy);
    /* Official receiver, first player only. Synthetic radio traffic. */
    uint8_t itf[] = {9,4,0,0,2,255,93,129,0};
    assert(pad_candidate(0x045e,0x0719,itf,0) == PAD_RECEIVER);
    assert(pad_receiver(0x045e,0x0291,itf));
    assert(!pad_receiver(0x045e,0x028e,itf));
    assert(!pad_receiver(0x1234,0x0719,itf));
    itf[7] = 1; assert(!pad_receiver(0x045e,0x0719,itf));
    itf[7] = 129;
    assert(!pad_probe(4, PAD_RECEIVER, 23, NULL, 0) && !pad_probe(4, PAD_RECEIVER, 65, NULL, 0));
    itf[2] = 2; assert(!pad_receiver(0x045e,0x0719,itf));
    a = pad_probe(4, PAD_RECEIVER, 32, NULL, 0); assert(a);
    uint8_t out[12];
    const uint8_t query[12] = {8,0,15,192};
    const uint8_t led[12] = {0,0,8,0x46};
    pad_mounted(a);
    assert(frf_tinyusb_gamepad_count() == 0);
    assert(receiver_next(a, RX_IDLE, 1, out) == RX_QUERY);
    SEND(a,8,0); assert(!frf_tinyusb_gamepad_count());
    SEND(a,8,128);
    assert(receiver_next(a, RX_QUERY, 0, out) == RX_IDLE);
    assert(!memcmp(out,query,12)); /* query DMA still in use */
    assert(receiver_next(a, RX_IDLE, 0, out) == RX_LED1);
    assert(!memcmp(out,led,12));
    SEND(a,8,128); SEND(a,8,128); assert(frf_tinyusb_gamepad_count() == 1);
    assert(receiver_next(a, RX_IDLE, 0, out) == RX_IDLE);
    SEND(a,0,15,0,0xf0);
    assert(receiver_next(a, RX_IDLE, 0, out) == RX_LED1);
    assert(!memcmp(out,led,12));
    uint8_t radio[29] = {0,1,0,0xf0,0,0x13,9,16};
    pad_report(a,radio,23); assert(!fire[1]);
    pad_report(a,radio,29); assert(fire[1] && joy[1] == 0x103);
    assert(receiver_next(a, RX_IDLE, 0, out) == RX_IDLE);
    SEND(a,0,2,0,0); assert(fire[1]); /* unrelated status */
    SEND(a,8,0); assert(!joy[1] && !fire[1] && !learned);
    assert(!frf_tinyusb_gamepad_count());
    assert(receiver_next(a, RX_IDLE, 0, out) == RX_IDLE);
    SEND(a,8,128); SEND(a,8,0); /* pending light cancelled */
    assert(receiver_next(a, RX_IDLE, 0, out) == RX_IDLE);
    pad_report(a,radio,29); /* data after reconnect without presence */
    assert(receiver_next(a, RX_IDLE, 0, out) == RX_LED1);
    assert(!memcmp(out,led,12));
    assert(frf_tinyusb_gamepad_count() == 1 && fire[1]);
    /* Signed stick limits, opposite directions and trigger thresholds. */
    radio[6] = 0;
    radio[7] = 0;
    radio[8] = 127;
    radio[9] = 128;
    radio[11] = 0x80;
    radio[13] = 0x7f;
    pad_report(a,radio,sizeof radio);
    assert(joy[1] == 0x200 && learned == (1u << 12));
    radio[6] = 10;
    pad_report(a,radio,sizeof radio);
    assert(!joy[1]);
    radio[6] = 0;
    radio[7] = 16;
    pad_report(a,radio,sizeof radio);
    bm_pad_port1 = 1;
    pad_route();
    assert(!joy[1] && !fire[1] && joy[0] == 0x200 && fire[0]);
    pad_remove(a);
    assert(!frf_tinyusb_gamepad_count() && !fire[0] && !joy[0]);
    bm_pad_port1 = 0;
    pad_route();
    /* Identification can arrive while the initial query owns OUT. */
    a = pad_probe(4, PAD_RECEIVER, 32, NULL, 0);
    SEND(a,8,128);
    SEND(a,0,15,0,0xf0);
    assert(receiver_next(a, RX_QUERY, 0, out) == RX_IDLE);
    assert(receiver_next(a, RX_IDLE, 0, out) == RX_LED1);
    assert(receiver_next(a, RX_IDLE, 0, out) == RX_IDLE);
    SEND(a,8,0);
    pad_remove(a); assert(!frf_tinyusb_gamepad_count());
    /* A wired controller and a HID stick can occupy both Amiga ports. */
    a = pad_probe(4, PAD_WIRED, 32, NULL, 0);
    digital_xy = pad_probe(3, PAD_HID, 64, three_state, sizeof three_state);
    assert(a && digital_xy && !pad_probe(6, PAD_RECEIVER, 32, NULL, 0));
    pad_mounted(a);
    pad_mounted(digital_xy);
    assert(frf_tinyusb_gamepad_count() == 2);
    assert(receiver_next(a, 0, 1, out) == RX_IDLE);
    assert(receiver_next(digital_xy, 0, 1, out) == RX_IDLE);
    x[2] = 2;
    pad_report(a,x,20);
    SEND(digital_xy, 1, 0xff, 0);
    assert(joy[1] == 1 && joy[0] == 0x300 && fire[0]);
    pad_remove(digital_xy);
    assert(joy[1] == 1 && !joy[0] && !fire[0]);
    pad_remove(a);
    assert(!frf_tinyusb_gamepad_count() && !joy[1]);
    pad_remove(a); pad_remove(digital_xy);
    assert(!frf_tinyusb_gamepad_count());

    /* v1.70: an adapter for two PlayStation controllers (as 0810:0001, "Twin
       USB Joystick"): ID, Z, Rz, X, Y, cross + 4 buttons, 8 buttons, vendor */
    static uint8_t half[101] = {
        5,1,9,4,0xa1,1,0xa1,2,0x85,1,0x15,0,0x26,0xff,0,0x35,0,0x46,0xff,0,0x75,8,0x95,4,9,0x32,9,0x35,9,0x30,9,0x31,0x81,2,
        0x25,7,0x46,0x3b,1,0x75,4,0x95,1,0x65,0x14,9,0x39,0x81,0x42,0x65,0,0x25,1,0x45,1,0x75,1,0x95,12,5,9,0x19,1,0x29,12,0x81,2,
        6,0,0xff,0x75,1,0x95,8,0x25,1,0x45,1,9,1,0x81,2,0xc0,0xa1,2,0x75,8,0x95,4,0x26,0xff,0,0x46,0xff,0,9,2,0x91,2,0xc0,0xc0 };
    uint8_t twin[202];
    memcpy(twin, half, 101); memcpy(twin + 101, half, 101); twin[101 + 9] = 2;
    a = pad_probe(5, PAD_HID, 8, twin, sizeof twin);
    assert(a == pads);
    a->id = 0x08100001;
    pad_mounted(a);
    joy[0] = joy[1] = fire[0] = fire[1] = 0;
    for (int i = 0; i < 5; i++) { SEND(a,1,128,128,128,128,15,0,0); SEND(a,2,128,128,128,128,15,0,0); }
    assert(frf_tinyusb_gamepad_count() == 1 && !pads[1].slot);     /* the empty socket is nobody */
    SEND(a,1,128,128,0,128,0x1f,0,0);
    assert(joy[1] == 0x300 && fire[1] && learned == 1);
    SEND(a,2,128,128,128,128,15,0,0);                              /* it takes nothing away */
    assert(joy[1] == 0x300 && fire[1] && !fire[0]);
    SEND(a,1,0,255,128,128,0x0f,0xc0,0);                           /* right stick: no direction; buttons 11, 12 */
    assert(!joy[1] && !fire[1] && learned == 0xc00);
    SEND(a,1,128,128,128,128,2,0,0);                               /* the cross as a hat */
    assert(joy[1] == 3);
    SEND(a,2,128,128,128,255,0x2f,0,0);                            /* the second player */
    assert(frf_tinyusb_gamepad_count() == 2 && joy[0] == 1 && buttons[0] == 2 && joy[1] == 3 && pads[1].id == 0x08100001);
    assert(!pad_probe(6, PAD_WIRED, 32, NULL, 0));
    SEND(a,3,1,2,3,4,5,6,7); SEND(a,1,0);                          /* other IDs, short reports: nothing */
    assert(joy[0] == 1 && joy[1] == 3);
    pad_remove(a);
    assert(!frf_tinyusb_gamepad_count() && !joy[0] && !joy[1] && !buttons[0] && !pads[1].slot);
    /* one controller with a report ID; the ID's buttons and directions apart are still not taken */
    memcpy(twin, half, 101);
    a = pad_probe(5, PAD_HID, 8, twin, 101); assert(a && !twin_pad); pad_mounted(a);
    SEND(a,1,128,128,128,128,15,0,0); SEND(a,1,128,128,255,128,0x2f,0,0);
    assert(joy[1] == 3 && learned == 2);
    pad_remove(a);
    a = pad_probe(5, PAD_HID, 7, twin, 101); assert(a && pad_xfer(a, 7) == 14); pad_remove(a);
    assert(!pads[0].slot);
    /* v2.09 (issue #121): the 4 player adapter. Off: a third one gets no place, as ever */
    struct usb_pad *q[5];
#define PRESS(p, b) do { uint8_t r[20] = { 0, 20, 8, (b) }; pad_report(p, r, 20); } while (0)
    for (int i = 0; i < 2; i++) { q[i] = pad_probe(20 + i, PAD_WIRED, 32, NULL, 0); assert(q[i]); pad_mounted(q[i]); }
    assert(!pad_probe(22, PAD_WIRED, 32, NULL, 0));
    bm_joy4 = 1;
    for (int i = 2; i < 4; i++) { q[i] = pad_probe(20 + i, PAD_WIRED, 32, NULL, 0); assert(q[i]); pad_mounted(q[i]); }
    assert(!pad_probe(24, PAD_WIRED, 32, NULL, 0) && bm_usb_pad_mask() == 15 && frf_tinyusb_gamepad_count() == 4);
    static const int want[4] = { 1, 0, 2, 3 };
    for (int i = 0; i < 4; i++) {
        PRESS(q[i], 16);
        for (int k = 0; k < 4; k++) assert(fire[want[k]] == (unsigned)(k <= i) && joy[want[k]] == (k <= i ? 3u : 0u));
    }
    /* switched off while all hold: the adapter's two let go, the others go on */
    bm_joy4 = 0; PRESS(q[0], 16); assert(fire[1] && fire[0] && !fire[2] && !fire[3]);
    bm_joy4 = 1; for (int i = 0; i < 4; i++) PRESS(q[i], 16); assert(fire[0] && fire[1] && fire[2] && fire[3]);
    /* one goes, and its place is free; the others stay where they are */
    pad_remove(q[1]); assert(!fire[0] && fire[1] && fire[2] && fire[3] && bm_usb_pad_mask() == 13);
    q[1] = pad_probe(25, PAD_WIRED, 32, NULL, 0); assert(q[1]); pad_mounted(q[1]); PRESS(q[1], 16); assert(fire[0]);
    /* two GPIO joysticks have the two ports: the first two controllers are players 3 and 4 */
    for (int i = 0; i < 4; i++) pad_remove(q[i]);
    bm_gpio_joy_mode = 2; joy[0] = joy[1] = 0x55;
    for (int i = 0; i < 2; i++) { q[i] = pad_probe(20 + i, PAD_WIRED, 32, NULL, 0); pad_mounted(q[i]); PRESS(q[i], 16); }
    assert(fire[2] && fire[3] && joy[0] == 0x55 && joy[1] == 0x55);
    pad_remove(q[0]); pad_remove(q[1]); assert(!fire[2] && !fire[3]);
    bm_gpio_joy_mode = 0; bm_joy4 = 0;
    return 0;
}

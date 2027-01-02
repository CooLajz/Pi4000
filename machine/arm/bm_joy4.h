/* bm_joy4.h - Pi4000 v2.09 (issue #121): two more joysticks by way of the
 * parallel port, as the "4 player adapter" gives them to Dynablaster & co.
 *
 * The adapter is only wires: joystick 3 on D0-D3 (up, down, left, right) and
 * SEL, joystick 4 on D4-D7 and BUSY, all low when closed. A program reads the
 * directions in CIA-A's port B ($BFE101) and the fire buttons in CIA-B's port A
 * ($BFD000, bit 2 and bit 0).
 *
 * Off by default (F11 -> Controller -> 4 players, bm-amiga.ini joy4=on), and
 * then nothing here does anything. On, the controllers are players in this
 * order: GPIO joysticks keep their ports, then the USB controllers, then those
 * over Bluetooth - each of them a player of its own, which they are not
 * otherwise. No hardware in here: tests/test_v209_joy4.c.
 * SPDX-License-Identifier: MIT */
#ifndef BM_JOY4_H
#define BM_JOY4_H
#include <stdint.h>

/* the n-th controller (0...) without a fixed port: 1 = port 2, 0 = port 1, 2 and 3 on the
   adapter, -1 no place left. port1: the first one goes to port 1; gpio: joysticks there
   (1: port 2, 2: both) */
static inline int joy4_port(int n, int port1, int gpio)
{
    int f[4], k = 0, a = port1 ? 0 : 1;
    for (int i = 0; i < 2; i++, a ^= 1) if (!(gpio && (a == 1 || gpio == 2))) f[k++] = a;
    f[k++] = 2; f[k++] = 3;
    return n >= 0 && n < k ? f[n] : -1;
}
/* the k-th place (0...) that no USB controller has; taken: a bit for each that one has */
static inline int joy4_free(unsigned taken, int k)
{
    for (int i = 0; i < 4; i++) if (!(taken >> i & 1u) && !k--) return i;
    return -1;
}
/* JOYxDAT as directions: 1 up, 2 down, 4 left, 8 right - the order of D0-D3 */
static inline unsigned joy4_dirs(uint16_t j)
{
    unsigned l = j >> 9 & 1u, r = j >> 1 & 1u, u = l ^ (j >> 8 & 1u), d = r ^ (j & 1u);
    return u | d << 1 | l << 2 | r << 3;
}
/* the pins: data port and (bits 0-2) BUSY, POUT, SEL */
static inline uint8_t joy4_data(unsigned d3, unsigned d4) { return (uint8_t)~((d3 & 15u) | (d4 & 15u) << 4); }
static inline uint8_t joy4_ctrl(int f3, int f4) { return (uint8_t)(7u & ~((f4 ? 1u : 0u) | (f3 ? 4u : 0u))); }
#endif

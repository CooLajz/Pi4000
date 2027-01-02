/* BCM2711 ARM Peripherals, sections 3 and 5. BSC1, GPIO 2/3 ALT0.
 * No scans, interrupt handlers, clock changes or polling loops.
 * SPDX-License-Identifier: MIT */
#include "pi4_i2c.h"

enum {
    FSEL = 0x200000, LEVEL = 0x200034, C = 0x804000, S = C + 4,
    DLEN = C + 8, ADDR = C + 12, FIFO = C + 16, DIVIDER = C + 20,
    DELAY = C + 24, STRETCH = C + 28,
    MUX = (7u << 6) | (7u << 9), ALT0 = (4u << 6) | (4u << 9),
    ENABLE = 1u << 15, START = 1u << 7, CLEAR = 1u << 4,
    ACTIVE = 1, DONE = 2, RXD = 1u << 5, EMPTY = 1u << 6,
    ERROR = 1u << 8, CLKT = 1u << 9, FLAGS = DONE | ERROR | CLKT
};

#ifdef P4_I2C_TEST
extern uint32_t p4_test_read(unsigned offset);
extern void p4_test_write(unsigned offset, uint32_t value);
#define read_reg p4_test_read
#define write_reg p4_test_write
#else
#include <support.h>
/* Emu68's /soc virtual mapping, shared with bm_gpio_joy.c. */
static uint32_t read_reg(unsigned offset)
{
    uint32_t value = rd32le(0xf2000000ul + offset);
    __asm__ volatile("dsb sy" ::: "memory");
    return value;
}
static void write_reg(unsigned offset, uint32_t value)
{
    wr32le(0xf2000000ul + offset, value);
    __asm__ volatile("dsb sy" ::: "memory");
}
#endif

int p4_pi4b(uint32_t revision)
{
    return (revision & (1u << 23)) && ((revision >> 12) & 15u) == 3 &&
           ((revision >> 4) & 255u) == 0x11;
}

p4_bus_result p4_i2c1_check(const p4_board *board)
{
    if (board->bus[1].kind != P4_I2C || board->bus[1].pins != P4_SDA_SCL ||
        (board->header & P4_SDA_SCL) != P4_SDA_SCL) return P4_BUS_BOARD;
    if (board->occupied & P4_SDA_SCL) return P4_BUS_CLAIM;
    if (read_reg(FSEL) & MUX) return P4_BUS_MUX;
    if ((read_reg(LEVEL) & P4_SDA_SCL) != P4_SDA_SCL) return P4_BUS_LOW;
    if (read_reg(C) || (read_reg(S) & (ACTIVE | FLAGS | RXD | EMPTY)) != EMPTY)
        return P4_BUS_BUSY;
    return P4_BUS_READY;
}

p4_bus_result p4_i2c1_begin(p4_i2c1 *bus, const p4_board *board,
                           const p4_job *job, uint64_t now)
{
    if (bus->active) return P4_BUS_BUSY;
    p4_resource r = job->resource;
    if (!job->session || !job->ticket || r.kind != P4_I2C || r.bus != 1 ||
        r.number < 8 || r.number > 0x77 || job->request.value > 255) return P4_BUS_CLAIM;
    if (now >= job->request.deadline) return P4_BUS_TIMEOUT;
    p4_bus_result rc = p4_i2c1_check(board);
    if (rc != P4_BUS_READY) return rc;
    bus->length = read_reg(DLEN);
    bus->address = read_reg(ADDR);
    bus->divider = read_reg(DIVIDER);
    bus->delay = read_reg(DELAY);
    bus->stretch = read_reg(STRETCH);
    bus->until = job->request.deadline;
    bus->abort = P4_BUS_READY;
    bus->active = 1;
    /* Slow divider for the short test transfer. The core clock is
     * variable. Both edge delays stay below half the divisor. */
    write_reg(DIVIDER, 8000);
    write_reg(DELAY, (500u << 16) | 2000u);
    write_reg(STRETCH, 128);
    write_reg(ADDR, r.number);
    write_reg(DLEN, 1);
    write_reg(FSEL, (read_reg(FSEL) & ~MUX) | ALT0);
    write_reg(C, ENABLE | CLEAR);
    write_reg(FIFO, job->request.value);
    write_reg(C, ENABLE | START);
    return P4_BUS_PENDING;
}

p4_bus_result p4_i2c1_step(p4_i2c1 *bus, uint64_t now, int cancel)
{
    if (!bus->active) return P4_BUS_INCOMPLETE;
    uint32_t status = read_reg(S);
    if (!bus->abort) {
        if (cancel) bus->abort = P4_BUS_CANCEL;
        else if (status & CLKT) bus->abort = P4_BUS_STRETCH;
        else if (status & ERROR) bus->abort = P4_BUS_NACK;
        else if (now >= bus->until) bus->abort = P4_BUS_TIMEOUT;
        else if (!(status & DONE) || (status & ACTIVE)) return P4_BUS_PENDING;
        else if (!(status & EMPTY) || read_reg(DLEN)) bus->abort = P4_BUS_INCOMPLETE;
        if (bus->abort && (status & ACTIVE)) {
            write_reg(C, ENABLE | CLEAR);
            return P4_BUS_PENDING;
        }
    }
    if (status & ACTIVE) return now >= bus->until ? P4_BUS_HELD : P4_BUS_PENDING;
    write_reg(C, CLEAR);
    write_reg(C, 0);
    write_reg(S, FLAGS);
    write_reg(DLEN, bus->length);
    write_reg(ADDR, bus->address);
    write_reg(DIVIDER, bus->divider);
    write_reg(DELAY, bus->delay);
    write_reg(STRETCH, bus->stretch);
    /* Keep unrelated pin changes intact. Never overwrite another mode. */
    uint32_t pins = read_reg(FSEL);
    if ((pins & MUX) != ALT0) return P4_BUS_HELD;
    write_reg(FSEL, pins & ~MUX);
    if (read_reg(FSEL) & MUX || read_reg(C) || (read_reg(S) & (ACTIVE | FLAGS)))
        return P4_BUS_HELD;
    bus->active = 0;
    return bus->abort ? bus->abort : P4_BUS_ACK;
}

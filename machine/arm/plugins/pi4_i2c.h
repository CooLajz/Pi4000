/* Private single-byte BSC1 adapter for an explicitly selected Pi 4B.
 * The service owner must hold the controller for the entire transfer.
 * SPDX-License-Identifier: MIT */
#ifndef PI4000_PLUGIN_PI4_I2C_H
#define PI4000_PLUGIN_PI4_I2C_H
#include "dispatch.h"

enum { P4_SDA_SCL = (1u << 2) | (1u << 3) };
typedef enum {
    P4_BUS_READY, P4_BUS_PENDING, P4_BUS_ACK, P4_BUS_BOARD, P4_BUS_CLAIM,
    P4_BUS_MUX, P4_BUS_LOW, P4_BUS_BUSY, P4_BUS_NACK, P4_BUS_STRETCH,
    P4_BUS_TIMEOUT, P4_BUS_CANCEL, P4_BUS_INCOMPLETE, P4_BUS_HELD
} p4_bus_result;
typedef struct {
    uint64_t until;
    uint32_t length, address, divider, delay, stretch;
    p4_bus_result abort;
    int active;
} p4_i2c1;

/* The observation checks pin modes and controller state without probing
 * the bus. Prepare board.bus[1] only after checking the board revision. */
int p4_pi4b(uint32_t revision);
p4_bus_result p4_i2c1_check(const p4_board *board);
/* Start only for a job returned by p4_poll. PENDING and HELD both retain
 * the bus. A HELD controller needs recovery before its slot can close. */
p4_bus_result p4_i2c1_begin(p4_i2c1 *bus, const p4_board *board,
                           const p4_job *job, uint64_t now);
p4_bus_result p4_i2c1_step(p4_i2c1 *bus, uint64_t now, int cancel);
#endif

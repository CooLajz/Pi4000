/* Private service-owner inventory. No register access or package ABI.
 * SPDX-License-Identifier: MIT */
#ifndef PI4000_PLUGIN_RESERVE_H
#define PI4000_PLUGIN_RESERVE_H

#include "manifest.h"

enum { P4_BUSES = 4, P4_KERNEL = P4_PACKAGES, P4_NO_OWNER };
enum { P4_NONE, P4_INPUT, P4_OUTPUT, P4_I2C, P4_SPI, P4_LISTENER };

/* The trusted board adapter supplies one canonical route per controller.
 * number is a GPIO, a seven-bit address, a chip-select GPIO or a TCP port.
 * The controller index is local to this inventory. */
typedef struct { uint8_t kind, bus; uint16_t number; } p4_resource;
typedef struct { p4_resource service[P4_SERVICE_MAX]; } p4_claims;
typedef struct {
    uint32_t header, occupied;
    struct { uint32_t pins; uint8_t kind; } bus[P4_BUSES];
    p4_claims kernel;
} p4_board;
typedef struct { unsigned service, owner; } p4_conflict;

/* Validate the whole group before committing any selection. Include only
 * granted services. A failed reservation leaves every slot unchanged. */
int p4_reserve(const p4_board *board, p4_claims held[P4_PACKAGES], unsigned slot,
               const p4_claims *requested, uint32_t granted, p4_conflict *why);
int p4_same_bus(p4_resource a, p4_resource b);
#endif

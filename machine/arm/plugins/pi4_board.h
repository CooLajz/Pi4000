/* Read-only board inventory for the Pi 4B experiment. SPDX-License-Identifier: MIT */
#ifndef PI4000_PLUGIN_PI4_BOARD_H
#define PI4000_PLUGIN_PI4_BOARD_H
#include "reserve.h"

typedef struct { uint32_t revision, milli_c, throttled; } p4_sample;
int p4_pi4_sample(p4_sample *sample);
int p4_pi4_inventory(p4_board *board, uint32_t revision);
#endif

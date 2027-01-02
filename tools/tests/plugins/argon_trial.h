/* Only link this harness in a disposable, explicitly armed test build.
 * SPDX-License-Identifier: MIT */
#ifndef PI4000_ARGON_TRIAL_H
#define PI4000_ARGON_TRIAL_H
#include "pi4_board.h"
#include "pi4_i2c.h"

enum { FAN_IDLE, FAN_READY, FAN_RUN, FAN_DONE, FAN_FAULT };
typedef struct {
    p4_dispatch owner;
    p4_live live;
    p4_i2c1 bus;
    p4_job job;
    p4_sample sample;
    p4_bus_result result;
    uint64_t session, started, due;
    unsigned state, samples, policy_calls, writes, last, cool, finish, failed;
} fan_trial;

/* Zero-initialize once per boot. Inspect is read-only. Only start arms
 * the fixed sequence. There is no address, payload or speed parameter. */
int fan_inspect(fan_trial *t);
int fan_start(fan_trial *t, uint64_t now);
void fan_step(fan_trial *t, uint64_t now, int stopping);
#endif

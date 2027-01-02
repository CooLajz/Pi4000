/* Private opt-in Pi 4B experiment. Keep device details outside the kernel.
 * SPDX-License-Identifier: MIT */
#include "argon_trial.h"
#include "argon_fixture.h"
#include "vm.h"
#include <string.h>

enum { DUTY, SENSOR, BOOST = 64, CASE = 0x1a };
static const p4_offer services[] = {{"fan.duty", {1,0}}, {"temperature.read", {1,0}}};
static const p4_adapter trial = {"trial.fan.v1", {1,0}, services, 2};
static m1_program program;

static int prepare(p4_live *live)
{
    static p4_manifest m;
    unsigned line;
    if (p4_parse(&m, "org.example.argon-one-v2", argon_ini, sizeof argon_ini, &line) ||
        p4_resolve(&m, &trial, 1, 0, &live->binding, &line) || m.count != 2 ||
        live->binding.required != 3 || strcmp(m.services[DUTY].key, services[DUTY].key) ||
        strcmp(m.services[SENSOR].key, services[SENSOR].key) ||
        m1_load(&program, argon_wasm, sizeof argon_wasm) != M1_OK) return 0;
    p4_digest(argon_ini, sizeof argon_ini, argon_wasm, sizeof argon_wasm, live->digest);
    live->settings.by_service[DUTY] = (m2_target){(1u << 8) | CASE, 1};
    live->settings.by_service[SENSOR] = (m2_target){0x30006, 1};
    return 1;
}

int fan_inspect(fan_trial *t)
{
    if (t->state != FAN_IDLE && t->state != FAN_READY) return 0;
    t->state = FAN_IDLE;
    t->result = P4_BUS_BOARD;
    if (!prepare(&t->live) || !p4_pi4_sample(&t->sample) ||
        !p4_pi4_inventory(&t->owner.board, t->sample.revision)) return 0;
    t->result = p4_i2c1_check(&t->owner.board);
    if (t->result != P4_BUS_READY || (t->sample.throttled & 15u)) return 0;
    t->state = FAN_READY;
    return 1;
}

int fan_start(fan_trial *t, uint64_t now)
{
    /* A fresh read protects against pin changes after inspection. */
    if (t->state != FAN_READY || !fan_inspect(t)) return 0;
    p4_claims claims = {0};
    p4_conflict why;
    claims.service[DUTY] = (p4_resource){P4_I2C, 1, CASE};
    t->session = p4_open(&t->owner, 0, &t->live, &claims, 3, &why);
    if (!t->session) return 0;
    if (!p4_ready(&t->owner, t->session, now)) {
        p4_stop_all(&t->owner, now);
        t->state = FAN_FAULT;
        return 0;
    }
    t->started = t->due = now;
    t->state = FAN_RUN;
    return 1;
}

static void close_trial(fan_trial *t, uint64_t now, int safe)
{
    p4_stop_all(&t->owner, now);
    p4_job cleanup;
    t->state = FAN_FAULT;
    if (p4_poll(&t->owner, now, &cleanup) == P4_CLEANUP &&
        p4_closed(&t->owner, cleanup.session, safe) && p4_stopped(&t->owner) &&
        !t->failed) t->state = FAN_DONE;
}

static int submit(fan_trial *t, unsigned service, unsigned value, uint64_t now)
{
    if (p4_submit(&t->owner, t->session, service, P4_LATEST, value, now, 50) != P4_QUEUED)
        return 0;
    return p4_poll(&t->owner, now, &t->job) == P4_BEGIN_IO &&
           t->job.session == t->session && t->job.request.service == service;
}

static int read_sensor(fan_trial *t, uint64_t now)
{
    if (!submit(t, SENSOR, 0, now)) return 0;
    int ok = p4_pi4_sample(&t->sample);
    if (!p4_complete(&t->owner, t->session, t->job.ticket, now)) return 0;
    ++t->samples;
    if (!ok || !p4_pi4b(t->sample.revision) || (t->sample.throttled & 15u)) return 0;
    return 1;
}

static unsigned target(fan_trial *t, uint64_t now)
{
    uint64_t elapsed = now - t->started;
    if (!read_sensor(t, now)) {
        t->failed = t->finish = 1;
        return 100;
    }
    uint32_t mc = t->sample.milli_c;
    t->cool = mc < 55000 ? t->cool + 1 : 0;
    /* Audible commissioning pattern. The hardware guard overrides any
     * lower request when hot. Run the package after the pattern. */
    if (elapsed < 10000) return 100;
    if (elapsed < 22000) return mc < 55000 ? 40 : 100;
    if (elapsed < 32000) return 100;
    if (elapsed >= 62000) {
        t->finish = 1;
        /* This specific bench started with the fan reported stationary.
         * Never switch it off after a hot or invalid final reading. */
        return t->cool >= 3 ? 0 : 100;
    }
    unsigned degrees = mc / 1000;
    uint32_t input = (degrees > 63 ? 63 : degrees) | (t->last == 100 ? BOOST : 0);
    uint32_t result;
    ++t->policy_calls;
    if (m1_run(&program, input, &result) != M1_OK || (result != 0 && result != BOOST)) {
        t->failed = t->finish = 1;
        return 100;
    }
    return mc >= 60000 || result == BOOST ? 100 : 40;
}

void fan_step(fan_trial *t, uint64_t now, int stopping)
{
    if (t->state != FAN_RUN) return;
    if (t->bus.active) {
        t->result = p4_i2c1_step(&t->bus, now, stopping);
        if (t->result == P4_BUS_PENDING) return;
        if (t->result == P4_BUS_HELD) {
            /* The peripheral has not stopped. Do not acknowledge completion. */
            p4_stop_all(&t->owner, now);
            t->state = FAN_FAULT;
            return;
        }
        int deliver = p4_complete(&t->owner, t->session, t->job.ticket, now);
        if (!deliver || t->result != P4_BUS_ACK) { close_trial(t, now, 0); return; }
        ++t->writes;
        t->last = t->job.request.value;
        if (t->finish) close_trial(t, now, 1);
        return;
    }
    if (stopping) { close_trial(t, now, 0); return; }
    if (now < t->due) return;
    t->due = now + 2000;
    unsigned duty = target(t, now);
    if (t->writes && duty == t->last) {
        if (t->finish) close_trial(t, now, 1);
        return;
    }
    if (!submit(t, DUTY, duty, now)) { close_trial(t, now, 0); return; }
    p4_resource r = t->job.resource;
    unsigned value = t->job.request.value;
    if (r.kind != P4_I2C || r.bus != 1 || r.number != CASE ||
        !(value == 100 || value == 40 || (!value && t->finish && t->cool >= 3)))
        t->result = P4_BUS_CLAIM;
    else t->result = p4_i2c1_begin(&t->bus, &t->owner.board, &t->job, now);
    if (t->result != P4_BUS_PENDING) {
        p4_complete(&t->owner, t->session, t->job.ticket, now);
        close_trial(t, now, 0);
    }
}

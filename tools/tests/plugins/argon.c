/* sim.fan.v1 is exclusive to this test. All sensor values, transfer
 * results and cleanup confirmations are synthetic. No hardware I/O.
 * SPDX-License-Identifier: MIT */
#include "dispatch.h"
#include "tick.h"
#include "argon_fixture.h"
#include <string.h>

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
enum { BOOST = 64, PERIOD_MS = 1000, WAIT_MS = 100 };
static const p4_offer offers[] = {{"temperature.read", {1, 0}}, {"fan.duty", {1, 0}}};
static const p4_adapter sim = {"sim.fan.v1", {1, 0}, offers, 2};
static const m2_package pkg = {
    "org.example.argon-one-v2", argon_ini, argon_wasm, sizeof argon_ini, sizeof argon_wasm, 0
};
static p4_dispatch owner;
static p4_live live;
static m2_tick image;

/* The module selects a level. The fixture accepts only two results and
 * maps them to synthetic percentages. The module cannot send bus bytes. */
static int level(uint32_t result, unsigned *percent)
{
    if (result != 0 && result != BOOST) return 0;
    *percent = result ? 100 : 30;
    return 1;
}

int argon_checks(void)
{
    memset(&owner, 0, sizeof owner);
    CHECK(m2_inspect(&image, 0, &pkg, &m2_preview, 1) == P4_PROFILE);
    CHECK(p4_parse(&image.manifest, pkg.directory, pkg.ini, pkg.ini_len, &image.line) == P4_OK);
    CHECK(p4_resolve(&image.manifest, &sim, 1, 0, &live.binding, &image.line) == P4_OK);
    CHECK(live.binding.required == 3 && image.manifest.count == 2);
    unsigned fan = !strcmp(image.manifest.services[0].key, "fan.duty") ? 0 : 1;
    unsigned sensor = 1 - fan;
    CHECK(m1_load(&image.program, pkg.wasm, pkg.wasm_len) == M1_OK);
    p4_digest(pkg.ini, pkg.ini_len, pkg.wasm, pkg.wasm_len, live.digest);
    for (unsigned input = 0; input < 128; ++input) {
        uint32_t output;
        CHECK(m1_run(&image.program, input, &output) == M1_OK);
        unsigned limit = (input & BOOST) ? 55 : 60;
        CHECK(output == ((input & 63) >= limit ? BOOST : 0));
    }
    unsigned percent = 0;
    CHECK(!level(1, &percent) && !level(101, &percent) && !level(UINT32_MAX, &percent));

    p4_conflict why;
    p4_claims claims = {0};
    claims.service[fan] = (p4_resource){P4_I2C, 1, 0x1a};
    live.settings.by_service[fan] = (m2_target){1, 1};
    live.settings.by_service[sensor] = (m2_target){2, 1};
    owner.board.header = (1u << 2) | (1u << 3);
    owner.board.bus[1].pins = owner.board.header;
    owner.board.bus[1].kind = P4_I2C;
    CHECK(!p4_open(&owner, 0, &live, &claims, 1u << sensor, &why));
    owner.board.kernel = claims;
    CHECK(!p4_open(&owner, 0, &live, &claims, 3, &why));
    CHECK(why.owner == P4_KERNEL && why.service == fan);
    owner.board.kernel = (p4_claims){0};
    uint64_t session = p4_open(&owner, 0, &live, &claims, 3, &why);
    CHECK(session && p4_ready(&owner, session, 0));

    /* Each valid measurement is a separate authorized operation. Use
     * the last acknowledged level for hysteresis. A missing measurement
     * selects full cooling in the fixture. Retry one failed transfer. */
    static const struct { int degrees; unsigned expected, failures; } series[] = {
        {59, 30, 0}, {60, 100, 1}, {59, 100, 0}, {55, 100, 0}, {54, 30, 0},
        {-1, 100, 0}, {57, 100, 0}, {52, 30, 0}, {80, 100, 0}, {54, 30, 2}
    };
    uint32_t previous = 0;
    p4_job job;
    uint64_t now = 0;
    for (unsigned i = 0; i < sizeof series / sizeof *series; ++i) {
        now = i * PERIOD_MS;
        CHECK(p4_submit(&owner, session, sensor, P4_ORDERED, 0, now, WAIT_MS) == P4_QUEUED);
        CHECK(p4_poll(&owner, now, &job) == P4_BEGIN_IO && job.request.service == sensor);
        CHECK(p4_complete(&owner, session, job.ticket, now));
        int t = series[i].degrees;
        uint32_t result = BOOST;
        if (t >= 0) {
            unsigned sample = t > 63 ? 63 : (unsigned)t;
            CHECK(m1_run(&image.program, sample | previous, &result) == M1_OK);
        }
        CHECK(level(result, &percent) && percent == series[i].expected);
        for (unsigned attempt = 0; attempt < 2; ++attempt) {
            CHECK(p4_submit(&owner, session, fan, P4_LATEST, percent, now, WAIT_MS) == P4_QUEUED);
            CHECK(p4_poll(&owner, now, &job) == P4_BEGIN_IO && job.request.service == fan);
            CHECK(job.resource.kind == P4_I2C && job.resource.bus == 1 && job.resource.number == 0x1a);
            CHECK(job.request.value == percent && percent <= 100);
            CHECK(p4_complete(&owner, session, job.ticket, ++now));
            if (attempt >= series[i].failures) { previous = result; break; }
            if (attempt == 1) p4_stop(&owner, session, now);
        }
    }
    CHECK(previous == BOOST && p4_poll(&owner, now, &job) == P4_CLEANUP);
    CHECK(!p4_closed(&owner, session, 0) && owner.held[0].service[fan].kind == P4_I2C);
    CHECK(p4_closed(&owner, session, 1));
    return 0;
}

#ifdef BM_FAT_HOST_TEST
#include <stdio.h>
int main(void)
{
    int rc = argon_checks();
    if (rc) fprintf(stderr, "Fan simulation failed on line %d\n", rc);
    else puts("OK: Argon ONE V2 simulation, 128 inputs, 10 samples, retry, failed cleanup");
    return rc != 0;
}
#endif

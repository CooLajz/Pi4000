/* Host-only permission exercise for the four reference packages. The
 * endpoints and device identities are synthetic. No network or GPIO I/O.
 * SPDX-License-Identifier: MIT */
#include "dispatch.h"
#include "card.h"
#include "scan.h"
#include "tick.h"
#include "v1.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { LED, DISPLAY, FAN, DAV, EXAMPLES };
/* Indices in test.dav's manifest, independent of the order of offers. */
enum { LISTEN, LIST, READ, DAV_REQUIRED = (1u << LISTEN) | (1u << LIST) | (1u << READ) };
static const struct { const char *id, *services; } examples[] = {
    {"test.led", "gpio.output=1.0\n"},
    {"test.display", "udp.send=1.0\n[optional]\nfloppy.motor=1.0\n"},
    {"test.fan", "i2c.write=1.0\nsensor.read=1.0\n"},
    {"test.dav", "http.listen=1.0\nfolder.list=1.0\nfolder.read=1.0\n"}
};
/* Deliberately different from manifest order. */
static const p4_offer offers[] = {
    {"folder.read",{1,0}}, {"i2c.write",{1,0}}, {"gpio.output",{1,0}},
    {"folder.list",{1,0}}, {"sensor.read",{1,0}}, {"udp.send",{1,0}},
    {"floppy.motor",{1,0}}, {"http.listen",{1,0}}
};
static const p4_adapter sim = {"test.resources", {1,0}, offers, sizeof offers / sizeof *offers};
typedef struct {
    p4_binding binding;
    m2_selection settings;
    m2_access access;
    uint8_t digest[32];
    m1_program echo;
    unsigned calls;
} instance;
static instance slots[EXAMPLES];
static m2_sessions sessions;

static bm_file_t put(const char *parent, const char *name, const void *data, size_t n)
{
    bm_file_t f;
    assert(!bm_fat_create(parent, name, !data, &f));
    if (data) assert(!bm_fat_rewrite(&f, data, (uint32_t)n));
    return f;
}

static p4_status inspect(void *ctx, unsigned slot, const char *folder,
                         const uint8_t *ini, size_t n, const uint8_t *code, size_t size)
{
    (void)ctx;
    assert(slot < EXAMPLES);
    unsigned i = 0;
    while (i < EXAMPLES && strcmp(folder, examples[i].id)) ++i;
    assert(i < EXAMPLES);
    instance *s = &slots[i];
    if (!code) {
        p4_manifest m;
        unsigned line;
        assert(p4_parse(&m, folder, ini, n, &line) == P4_OK);
        assert(p4_resolve(&m, &m2_preview, 1, 0, &s->binding, &line) == P4_PROFILE);
        return p4_resolve(&m, &sim, 1, 0, &s->binding, &line);
    }
    assert(m1_load(&s->echo, code, size) == M1_OK);
    p4_digest(ini, n, code, size, s->digest);
    return P4_OK;
}

static void packages(void)
{
    memset(slots, 0, sizeof slots);
    put("", "amiga", NULL, 0);
    put("amiga", "plugins", NULL, 0);
    for (unsigned i = EXAMPLES; i-- > 0;) {
        char path[80], ini[512];
        snprintf(path, sizeof path, "amiga/plugins/%s", examples[i].id);
        int n = snprintf(ini, sizeof ini, "[plugin]\nformat=1\nid=%s\nname=Test\n"
            "version=0.1.0\nprofile=test.resources\napi=1.0\n[requires]\n%s",
            examples[i].id, examples[i].services);
        assert(n > 0 && (size_t)n < sizeof ini);
        put("amiga/plugins", examples[i].id, NULL, 0);
        put(path, "plugin.ini", ini, (size_t)n);
        put(path, "plugin.wasm", original.wasm, original.wasm_len);
    }
    p4_scan scan;
    uint8_t code[M1_MAX];
    p4_scan_begin(&scan, "amiga", code, sizeof code);
    for (unsigned step = 0; scan.result == P4_PENDING; ++step) {
        assert(step < 64);
        p4_scan_step(&scan, inspect, NULL);
    }
    assert(scan.result == P4_OK && scan.count == EXAMPLES);
    for (unsigned i = 0; i < EXAMPLES; ++i) {
        assert(scan.items[i].status == P4_OK && slots[i].echo.size && !slots[i].access.session);
        for (unsigned j = 0; j < P4_SERVICE_MAX; ++j)
            if (slots[i].binding.available & (1u << j))
                slots[i].settings.by_service[j] = (m2_target){1 + 16 * i + j, 1};
    }
}

static p4_status approve(instance *s, uint32_t mask)
{
    return m2_allow(&s->access, &s->binding, s->digest, mask, &s->settings, &sessions);
}

/* The unchanged echo fixture makes it possible to observe exactly what
 * reaches a program. No real tick ABI or server behavior is implied. */
static uint32_t dispatch(instance *s, uint64_t session)
{
    uint32_t mask = UINT32_MAX, received;
    if (m2_check(&s->access, &s->binding, s->digest, &s->settings, session, &mask) != P4_OK) {
        assert(!mask);
        return 0;
    }
    assert(m1_run(&s->echo, mask, &received) == M1_OK);
    ++s->calls;
    return received;
}

enum { CHUNK = 512, CHUNKS = 128 };
typedef struct { bm_file_t file; uint64_t session; } request;

static void sample(unsigned salt)
{
    static uint8_t bytes[CHUNKS * CHUNK];
    for (unsigned i = 0; i < sizeof bytes; ++i) bytes[i] = (uint8_t)(salt + i / CHUNK + i);
    put("amiga", "sample.bin", bytes, sizeof bytes);
}

static request open_sample(void)
{
    request r = {.session = slots[DAV].access.session};
    assert(dispatch(&slots[DAV], r.session) == DAV_REQUIRED);
    assert(!bm_fat_find("amiga/sample.bin", &r.file));
    return r;
}

static int chunk(const request *r, unsigned page, unsigned salt)
{
    uint8_t buf[CHUNK];
    if (dispatch(&slots[DAV], r->session) != DAV_REQUIRED) return 0;
    assert(bm_fat_read_at(&r->file, page * CHUNK, buf, sizeof buf) == sizeof buf);
    for (unsigned j = 0; j < sizeof buf; ++j) assert(buf[j] == (uint8_t)(salt + page + j));
    return 1;
}

/* Use the four discovered packages and real FAT reads. Hold the first
 * response for delivery and leave another read waiting during replacement. */
static void scheduled_swap(int ex)
{
    card_format(ex);
    packages();
    sample(0);
    p4_dispatch owner = {0};
    owner.board.header = (1u << 2) | (1u << 3) | (1u << 5);
    owner.board.bus[1].pins = (1u << 2) | (1u << 3);
    owner.board.bus[1].kind = P4_I2C;
    p4_claims claims[EXAMPLES] = {0};
    claims[LED].service[0] = (p4_resource){P4_OUTPUT, 0, 5};
    claims[FAN].service[0] = (p4_resource){P4_I2C, 1, 0x1a};
    claims[DAV].service[LISTEN] = (p4_resource){P4_LISTENER, 0, 8443};
    p4_live live[EXAMPLES];
    uint64_t sessions[EXAMPLES];
    p4_conflict why;
    for (unsigned i = 0; i < EXAMPLES; ++i) {
        live[i].binding = slots[i].binding;
        live[i].settings = slots[i].settings;
        memcpy(live[i].digest, slots[i].digest, sizeof live[i].digest);
        sessions[i] = p4_open(&owner, i, &live[i], &claims[i], UINT32_MAX, &why);
        assert(p4_ready(&owner, sessions[i], 0));
    }
    for (unsigned i = 0; i < 2; ++i)
        assert(p4_submit(&owner, sessions[DAV], READ, P4_ORDERED, i, 0, 100) == P4_QUEUED);
    p4_job response, job;
    assert(p4_poll(&owner, 1, &response) == P4_BEGIN_IO && response.session == sessions[DAV]);
    assert(response.request.service == READ && response.request.value == 0);
    bm_file_t file;
    uint8_t bytes[CHUNK];
    assert(!bm_fat_find("amiga/sample.bin", &file));
    assert(bm_fat_read_at(&file, 0, bytes, sizeof bytes) == sizeof bytes && bytes[0] == 0);

    card_format(ex);
    put("", "amiga", NULL, 0);
    sample(87);
    bm_fat_invalidate();
    unsigned reads = card_reads, writes = card_writes;
    live[DAV].settings.by_service[READ].generation++;
    live[DAV].settings.by_service[LIST].generation++;
    assert(p4_poll(&owner, 2, &job) == P4_CANCEL_IO && job.ticket == response.ticket);
    assert(!owner.clients[DAV].count && owner.clients[DAV].cancelled == 2);
    assert(!p4_open(&owner, EXAMPLES, &live[DAV], &claims[DAV], DAV_REQUIRED, &why));
    assert(why.owner == DAV && why.service == LISTEN);
    for (unsigned i = 0; i < DAV; ++i) {
        assert(p4_submit(&owner, sessions[i], 0, P4_LATEST, 1, 3, 10) == P4_QUEUED);
        assert(p4_poll(&owner, 3, &job) == P4_BEGIN_IO && job.session == sessions[i]);
        assert(p4_complete(&owner, job.session, job.ticket, 3));
    }
    assert(!p4_complete(&owner, response.session, response.ticket, 4));
    assert(p4_poll(&owner, 4, &job) == P4_CLEANUP && job.session == sessions[DAV]);
    assert(p4_closed(&owner, job.session, 1));
    assert(p4_poll(&owner, 5, &job) == P4_IDLE && !p4_stopped(&owner));
    p4_stop_all(&owner, 5);
    for (unsigned i = 0; i < DAV; ++i) {
        assert(p4_poll(&owner, 5, &job) == P4_CLEANUP);
        assert(p4_closed(&owner, job.session, 1));
    }
    assert(p4_stopped(&owner) && card_reads == reads && card_writes == writes);
    printf("OK: %s volume change cancelled active and queued reads, peers completed and stopped\n",
           ex ? "exFAT" : "FAT32");
}

static void exercise(int ex)
{
    card_format(ex);
    packages();
    instance *dav = &slots[DAV], *led = &slots[LED], *fan = &slots[FAN], *display = &slots[DISPLAY];
    sample(0);
    unsigned writes = card_writes;
    assert(approve(dav, DAV_REQUIRED & ~(1u << READ)) == P4_REVIEW);
    for (unsigned i = 0; i < EXAMPLES; ++i) assert(approve(&slots[i], UINT32_MAX) == P4_OK);
    request old = open_sample();
    for (unsigned i = 0; i < CHUNKS; ++i) {
        assert(dispatch(led, led->access.session) == 1);
        assert(dispatch(display, display->access.session) == 3);
        assert(dispatch(fan, fan->access.session) == 3);
        assert(chunk(&old, i, 0));
    }
    assert(led->calls == CHUNKS && display->calls == CHUNKS && fan->calls == CHUNKS);
    assert(chunk(&old, 0, 0) && card_writes == writes);
    /* Replace the RAM volume mid-transfer. The same path now has new bytes. */
    card_format(ex);
    put("", "amiga", NULL, 0);
    sample(87);
    writes = card_writes;
    bm_fat_invalidate();
    unsigned reads = card_reads;
    dav->settings.by_service[LIST].generation++;
    dav->settings.by_service[READ].generation++;
    assert(!chunk(&old, 1, 0) && !dav->access.session);
    assert(approve(dav, DAV_REQUIRED) == P4_OK);
    assert(!chunk(&old, 1, 0) && dav->access.session);
    assert(card_reads == reads);
    request fresh = open_sample();
    assert(fresh.session != old.session && chunk(&fresh, 1, 87));
    for (unsigned i = LISTEN; i <= READ; ++i) {
        /* Rebinding the endpoint, listing root or file root needs review. */
        dav->settings.by_service[i].object++;
        assert(!dispatch(dav, dav->access.session));
        assert(approve(dav, DAV_REQUIRED) == P4_OK);
    }
    fresh = open_sample();
    m2_revoke(&dav->access);
    assert(!chunk(&fresh, 0, 87));
    assert(approve(dav, DAV_REQUIRED) == P4_OK && !chunk(&fresh, 0, 87));
    assert(!dispatch(dav, led->access.session));
    m2_revoke(&dav->access);
    assert(dispatch(led, led->access.session) == 1);
    assert(dispatch(display, display->access.session) == 3);
    assert(dispatch(fan, fan->access.session) == 3);
    led->settings.by_service[0].object++;
    assert(!dispatch(led, led->access.session));
    fan->settings.by_service[0].generation = 0;
    assert(!dispatch(fan, fan->access.session) && approve(fan, 3) == P4_REVIEW);
    display->settings.by_service[1].object++;
    assert(dispatch(display, display->access.session) == 1);
    display->settings.by_service[1].object--;
    assert(dispatch(display, display->access.session) == 1);
    assert(approve(display, 3) == P4_OK);
    display->binding.available = 1;
    assert(dispatch(display, display->access.session) == 1);
    display->binding.available = 3;
    assert(dispatch(display, display->access.session) == 1);
    display->digest[0] ^= 1;
    assert(!dispatch(display, display->access.session));
    m2_sessions exhausted = {UINT64_MAX};
    assert(m2_allow(&led->access, &led->binding, led->digest, 1, &led->settings,
                    &exhausted) == P4_LIMIT && !led->access.session);
    assert(card_writes == writes);
    printf("OK: %s four selections, 128 chunks, replaced volume and stale requests\n",
           ex ? "exFAT" : "FAT32");
}

int main(void)
{
    exercise(0);
    exercise(1);
    scheduled_swap(0);
    scheduled_swap(1);
    return 0;
}

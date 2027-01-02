/* Host regression tests for unchanged packages. SPDX-License-Identifier: MIT */
#include "tick.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "v1.h"

#define META "[plugin]\nformat=1\nid=org.example.lights\nname=Lights\n" \
             "version=9.8.7\nprofile=wasm.tick.v1\n"
#define BASE META "api=1.0\n"
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

static const p4_offer next_services[] = {
    {"new.sensor", {1,0}}, {"drives.activity", {2,0}},
    {"floppy.motor", {1,2}}, {"drives.activity", {1,10}}
};
static const p4_adapter next[] = {
    {"wasm.tick.v1", {2,0}, NULL, 0},
    {"wasm.tick.v1", {1,10}, next_services, COUNT(next_services)}
};

static p4_status inspect(m2_tick *t, const char *ini, uint16_t config)
{
    m2_package p = original;
    p.ini = (const uint8_t *)ini;
    p.ini_len = strlen(ini);
    p.config = config;
    return m2_inspect(t, 0, &p, next, COUNT(next));
}

static void manifest(void)
{
    m2_tick t;
    assert(inspect(&t, "\xef\xbb\xbf# test\r\n" BASE "\t; comment\r\n", 0) == P4_OK);
    assert(inspect(&t, "", 0) == P4_MISSING);
    assert(inspect(&t, "id=a.b", 0) == P4_SYNTAX);
    assert(inspect(&t, "[plugin]\nformat=2", 0) == P4_FORMAT && t.line == 2);
    assert(inspect(&t, "[plugin]\nid=../plugin", 0) == P4_ID);
    assert(inspect(&t, "[plugin]\nid=disabled.flag", 0) == P4_ID);
    assert(inspect(&t, "[plugin]\nid=org..test", 0) == P4_ID);
    assert(inspect(&t, "[plugin]\nid=Org.example", 0) == P4_ID);
    assert(inspect(&t, "[plugin]\nid=org.test-", 0) == P4_ID);
    assert(inspect(&t, BASE "name=duplicate", 0) == P4_DUPLICATE);
    assert(inspect(&t, BASE "[plugin]", 0) == P4_DUPLICATE);
    assert(inspect(&t, BASE "[optional]\na=1.0\n[requires]\na=1.0", 0) == P4_DUPLICATE);
    assert(inspect(&t, BASE "future=true", 0) == P4_SYNTAX);
    assert(inspect(&t, BASE "[future]", 0) == P4_SYNTAX);
    assert(inspect(&t, BASE "config=0", 0) == P4_SYNTAX);
    assert(inspect(&t, META "api=0.1", 0) == P4_SYNTAX);
    assert(inspect(&t, META "api=1.01", 0) == P4_SYNTAX);
    assert(inspect(&t, META "api=1.65536", 0) == P4_SYNTAX);
    assert(inspect(&t, META "api=1.1.1", 0) == P4_SYNTAX);
    assert(inspect(&t, META "api=1.1\r", 0) == P4_SYNTAX);
    assert(inspect(&t, BASE "[requires]\na=1", 0) == P4_SYNTAX);
    assert(inspect(&t, BASE "[optional]\nnew.sensor = 1.0", 0) == P4_OK);
    assert(!t.binding.available);
    assert(inspect(&t, BASE "[requires]\nnew.sensor=1.0", 0) == P4_SERVICE);

    m2_package p = original;
    p.directory = "ORG.EXAMPLE.LIGHTS";
    assert(m2_inspect(&t, 0, &p, &m2_preview, 1) == P4_OK);
    p.directory = "org.example.other";
    assert(m2_inspect(&t, 0, &p, &m2_preview, 1) == P4_ID);
    p.ini_len = P4_INI_MAX + 1;
    assert(m2_inspect(&t, 0, &p, &m2_preview, 1) == P4_LIMIT);
    char buf[P4_INI_MAX + 1] = BASE "[optional]\n";
    for (unsigned i = 0; i < P4_SERVICE_MAX; ++i)
        snprintf(buf + strlen(buf), sizeof buf - strlen(buf), "s%u=1.0\n", i);
    assert(inspect(&t, buf, 0) == P4_OK && t.manifest.count == P4_SERVICE_MAX);
    assert(inspect(&t, strcat(buf, "extra=1.0"), 0) == P4_LIMIT);
    memset(buf, 'x', sizeof buf);
    buf[0] = '#';
    buf[P4_LINE_MAX + 1] = 0;
    assert(inspect(&t, buf, 0) == P4_LIMIT);
    buf[P4_LINE_MAX] = 0;
    assert(inspect(&t, buf, 0) == P4_MISSING);
}

static void upgrade(void)
{
    m2_tick t;
    uint32_t out;
    /* Old host, skipped minors plus parallel major, then a rollback. */
    for (int i = 0; i < 3; ++i) {
        const p4_adapter *catalog = i == 1 ? next : &m2_preview;
        size_t n = i == 1 ? COUNT(next) : 1;
        assert(m2_inspect(&t, 0, &original, catalog, n) == P4_OK);
        assert(t.binding.adapter == catalog + n - 1);
        assert(!t.running && t.binding.available == 3 && t.binding.required == 2);
        assert(m2_start(&t, NULL) == P4_REVIEW);
        assert(m2_start(&t, &original_approval) == P4_OK);
        for (unsigned v = 0; v < 4; ++v)
            for (unsigned s = 0; s < 4; ++s) {
                assert(m2_step(&t, s | 0xff00, v | 0xff00, &out) == P4_OK);
                assert(out == (s & v) + 16 * v);
            }
        /* With only one service granted, swapped ports become observable. */
        p4_approval drive_only = original_approval;
        drive_only.allowed = 2;
        assert(m2_start(&t, &drive_only) == P4_OK);
        assert(m2_step(&t, 1, 3, &out) == P4_OK && out == 0x11);
        assert(m2_step(&t, 2, 3, &out) == P4_OK && out == 0x10);
    }
    assert(m2_inspect(&t, 0, &original, next, 1) == P4_API);
    assert(m2_start(&t, &original_approval) == P4_REVIEW);
    assert(m2_step(&t, 3, 3, &out) == P4_DISABLED && !out);
    assert(m2_inspect(&t, 0, &original, NULL, 0) == P4_PROFILE);
    assert(inspect(&t, META "api=1.9", 0) == P4_OK);
    assert(inspect(&t, META "api=1.11", 0) == P4_API);
    assert(inspect(&t, META "api=2.0", 0) == P4_API);
    assert(inspect(&t, BASE "[requires]\ndrives.activity=1.10", 0) == P4_OK);
    assert(inspect(&t, BASE "[requires]\ndrives.activity=1.11", 0) == P4_SERVICE);
    assert(inspect(&t, BASE "[requires]\ndrives.activity=2.0", 0) == P4_SERVICE);
    assert(inspect(&t, BASE "config=2", 0) == P4_OK);
    assert(inspect(&t, BASE "config=2", 2) == P4_OK);
    assert(inspect(&t, BASE "config=2", 1) == P4_UPGRADE_CONFIG);
    assert(inspect(&t, BASE "config=2", 3) == P4_NEWER_CONFIG);
    assert(inspect(&t, BASE, 1) == P4_NEWER_CONFIG);
}

static void permissions(void)
{
    m2_tick t;
    uint32_t out;
    p4_offer services[] = {{"drives.activity", {1,0}}, {"floppy.motor", {2,0}}};
    p4_adapter host = {"wasm.tick.v1", {1,0}, services, 0};
    assert(m2_inspect(&t, 0, &original, &host, 1) == P4_SERVICE && t.line == 11);
    for (host.count = 1; host.count <= 2; ++host.count) {
        assert(m2_inspect(&t, 0, &original, &host, 1) == P4_OK);
        assert(t.binding.available == 2);
        assert(m2_start(&t, &original_approval) == P4_OK);
        assert(m2_step(&t, 3, 3, &out) == P4_OK && out == 0x11);
    }
    p4_approval old = p4_approve(&t.binding, t.digest, UINT32_MAX);
    assert(old.allowed == 2);
    assert(m2_inspect(&t, 0, &original, &m2_preview, 1) == P4_OK);
    assert(m2_start(&t, &old) == P4_OK);
    assert(m2_step(&t, 3, 3, &out) == P4_OK && out == 0x11);
    old.allowed = 1;
    assert(m2_start(&t, &old) == P4_REVIEW && !t.running);

    /* A replacement after inspection cannot change the approved program. */
    uint8_t code[sizeof original_wasm];
    memcpy(code, original_wasm, sizeof code);
    m2_package p = original;
    p.wasm = code;
    assert(m2_inspect(&t, 0, &p, &m2_preview, 1) == P4_OK);
    code[sizeof code - 3] = 0x41; /* i32.const 0 */
    assert(m2_start(&t, &original_approval) == P4_OK);
    assert(m2_step(&t, 3, 3, &out) == P4_OK && out == 0x33);
    assert(m2_inspect(&t, 0, &p, &m2_preview, 1) == P4_OK);
    assert(m2_start(&t, &original_approval) == P4_REVIEW);
    p.wasm_len--;
    assert(m2_inspect(&t, 0, &p, &m2_preview, 1) == P4_PROGRAM);
    assert(m2_start(&t, &original_approval) == P4_REVIEW);
}

static void isolation(void)
{
    m2_tick a, b;
    uint32_t out;
    assert(m2_inspect(&a, 0, &original, &m2_preview, 1) == P4_OK);
    assert(m2_start(&a, &original_approval) == P4_OK);
    const uint8_t loop[] = {11,1,9,0,3,64,12,0,11,32,0,11};
    uint8_t code[31 + sizeof loop];
    memcpy(code, original_wasm, 31);
    memcpy(code + 31, loop, sizeof loop);
    m2_package broken = original;
    broken.wasm = code;
    broken.wasm_len = sizeof code;
    assert(m2_inspect(&b, 0, &broken, &m2_preview, 1) == P4_OK);
    p4_approval once = p4_approve(&b.binding, b.digest, b.binding.available);
    assert(m2_start(&b, &once) == P4_OK);
    assert(m2_step(&b, 3, 3, &out) == P4_BUDGET && !out);
    assert(m2_step(&b, 3, 3, &out) == P4_DISABLED);
    assert(m2_step(&a, 3, 3, &out) == P4_OK && out == 0x33);
    assert(m2_inspect(&a, 1, NULL, NULL, 0) == P4_DISABLED && !a.running);
    assert(m2_start(&a, &original_approval) == P4_REVIEW);
}

static void damaged(void)
{
    m2_tick t;
    uint8_t copy[sizeof original_ini];
    memcpy(copy, original_ini, sizeof copy);
    m2_package p = original;
    p.ini = copy;
    for (size_t i = 0; i < original.ini_len; ++i) {
        p.ini_len = i;
        m2_inspect(&t, 0, &p, &m2_preview, 1);
        assert(m2_start(&t, &original_approval) == P4_REVIEW);
        p.ini_len = original.ini_len;
        for (unsigned c = 0; c <= 255; ++c) {
            if (c == original_ini[i]) continue;
            copy[i] = (uint8_t)c;
            m2_inspect(&t, 0, &p, &m2_preview, 1);
            assert(m2_start(&t, &original_approval) == P4_REVIEW);
        }
        copy[i] = original_ini[i];
    }
    printf("OK: upgrade, rollback, access, limits, isolation, %zu damaged manifests\n",
           original.ini_len * 256);
}

int main(void)
{
    manifest();
    upgrade();
    permissions();
    isolation();
    damaged();
    return 0;
}

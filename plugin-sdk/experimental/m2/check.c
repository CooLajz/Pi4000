/* Host CLI. A check never calls code. Simulations grant access only to
 * synthetic inputs and keep no state between processes. SPDX-License-Identifier: MIT */
#include "tick.h"
#include <stdio.h>
#include <string.h>

static const char *reason(p4_status code)
{
    switch (code) {
    case P4_LIMIT: return "file, line, field or service count exceeds the limit";
    case P4_SYNTAX: return "invalid field, syntax or version";
    case P4_DUPLICATE: return "duplicate section, field or service";
    case P4_MISSING: return "missing required manifest field";
    case P4_FORMAT: return "unsupported package format";
    case P4_ID: return "invalid ID or folder name does not match ID";
    case P4_PROFILE: return "runtime profile unavailable";
    case P4_API: return "API version unavailable";
    case P4_SERVICE: return "required service or service version unavailable";
    case P4_PROGRAM: return "invalid or unsupported Wasm program";
    case P4_DISABLED: return "disabled";
    case P4_REVIEW: return "approval required";
    case P4_BUDGET: return "instruction budget exceeded";
    case P4_UPGRADE_CONFIG: return "older settings require explicit migration";
    case P4_NEWER_CONFIG: return "settings are newer than this plugin";
    default: return "unknown error";
    }
}

static int report(p4_status rc, unsigned line)
{
    if (line) fprintf(stderr, "plugin.ini(%u) ", line);
    fprintf(stderr, "%s\n", reason(rc));
    return 1;
}

int main(int argc, char **argv)
{
    if (argc != 3 || (strcmp(argv[1],"check") && strcmp(argv[1],"simulate"))) return 2;
    uint8_t ini[P4_INI_MAX + 1], wasm[M1_MAX + 1];
    FILE *f = fopen("plugin.ini", "rb");
    if (!f) { perror("plugin.ini"); return 1; }
    size_t n = fread(ini, 1, sizeof ini, f);
    int failed = ferror(f);
    fclose(f);
    if (failed || n > P4_INI_MAX) return report(P4_LIMIT, 0);
    f = fopen("plugin.wasm", "rb");
    if (!f) { perror("plugin.wasm"); return 1; }
    size_t w = fread(wasm, 1, sizeof wasm, f);
    failed = ferror(f);
    fclose(f);
    if (failed || w > M1_MAX) return report(P4_PROGRAM, 0);

    m2_package pkg = {argv[2], ini, wasm, n, w, 0};
    m2_tick t;
    p4_status rc = m2_inspect(&t, 0, &pkg, &m2_preview, 1);
    const p4_manifest *m = &t.manifest;
    if (rc == P4_SERVICE) {
        for (unsigned i = 0; i < m->count; ++i) {
            const p4_requirement *s = &m->services[i];
            if (s->line == t.line)
                fprintf(stderr, "%s %u.%u ", s->key, s->version.major, s->version.minor);
        }
    }
    if (rc != P4_OK) return report(rc, t.line);
    printf("%s %u.%u.%u (%s) API %u.%u %s\n", m->id, m->release[0], m->release[1],
           m->release[2], m->name, m->api.major, m->api.minor, m->profile);
    for (unsigned i = 0; i < m->count; ++i) {
        const p4_requirement *s = &m->services[i];
        printf("  %s %s %u.%u %s\n", s->optional ? "optional" : "required", s->key,
               s->version.major, s->version.minor,
               t.binding.available & (1u << i) ? "available" : "unavailable");
    }
    if (!strcmp(argv[1], "check")) return 0;
    p4_approval once = p4_approve(&t.binding, t.digest, t.binding.available);
    rc = m2_start(&t, &once);
    if (rc != P4_OK) return report(rc, 0);
    for (unsigned state = 0; state < 4; ++state) {
        uint32_t result;
        rc = m2_step(&t, state, 3, &result);
        if (rc != P4_OK) return report(rc, 0);
        printf("drive=%u motor=%u -> %u\n", state & 1, state >> 1, (unsigned)result);
    }
    return 0;
}

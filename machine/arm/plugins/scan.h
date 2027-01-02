/* Cooperative, read-only discovery. Keep the scanner off the kernel stack.
 * SPDX-License-Identifier: MIT */
#ifndef PI4000_PLUGIN_SCAN_H
#define PI4000_PLUGIN_SCAN_H

#include "bm_fat.h"
#include "manifest.h"

enum { P4_PACKAGES = 8, P4_DIRECTORY_MAX = 256 };

typedef struct {
    bm_file_t folder;
    p4_status status;
} p4_candidate;

typedef struct {
    const char *parent;
    uint8_t *code;
    size_t capacity;
    bm_file_t root, ini, program;
    p4_candidate items[P4_PACKAGES];
    unsigned count, index, phase, seen;
    uint32_t offset;
    p4_status result;
    uint8_t bytes[P4_INI_MAX];
} p4_scan;

/* The caller owns parent and code for the entire scan. Inspect is called
 * first with code == NULL to check the manifest, then with both files.
 * It must copy retained data and must never run plugin code.
 * Publish the candidates only after the entire scan returns P4_OK. */
typedef p4_status (*p4_inspector)(void *ctx, unsigned slot, const char *folder,
                                  const uint8_t *ini, size_t ini_len,
                                  const uint8_t *code, size_t code_len);

void p4_scan_begin(p4_scan *s, const char *parent, uint8_t *code, size_t capacity);
p4_status p4_scan_step(p4_scan *s, p4_inspector inspect, void *ctx);
#endif

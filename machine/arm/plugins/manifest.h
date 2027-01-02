/* Pi4000 plugins: internal, never a binary ABI or a file layout.
 * SPDX-License-Identifier: MIT */
#ifndef PI4000_PLUGIN_MANIFEST_H
#define PI4000_PLUGIN_MANIFEST_H

#include <stddef.h>
#include <stdint.h>

enum { P4_PACKAGES = 8, P4_INI_MAX = 2048, P4_LINE_MAX = 127, P4_ID_MAX = 63, P4_KEY_MAX = 31,
       P4_SERVICE_MAX = 16 };

typedef struct { uint16_t major, minor; } p4_version;
typedef struct {
    char key[P4_KEY_MAX + 1];
    p4_version version;
    uint16_t line;
    uint8_t optional;
} p4_requirement;

typedef struct {
    char id[P4_ID_MAX + 1], name[64], profile[P4_KEY_MAX + 1];
    uint16_t release[3], config;
    p4_version api;
    unsigned count;
    p4_requirement services[P4_SERVICE_MAX];
} p4_manifest;

typedef enum {
    P4_OK, P4_LIMIT, P4_SYNTAX, P4_DUPLICATE, P4_MISSING, P4_FORMAT, P4_ID,
    P4_PROFILE, P4_API, P4_SERVICE, P4_UPGRADE_CONFIG, P4_NEWER_CONFIG,
    P4_DISABLED, P4_REVIEW, P4_PROGRAM, P4_BUDGET, P4_IO, P4_PENDING
} p4_status;

/* ASCII case folding for directory and package names on FAT. */
int p4_same_name(const char *a, const char *b);
int p4_folder_id(const char *name);

/* Directory is a single component from the parent listing, not a path.
 * Only use the output on P4_OK. A zero line indicates a file-level error. */
p4_status p4_parse(p4_manifest *out, const char *directory, const uint8_t *ini,
                   size_t length, unsigned *line);

#endif

/* Exercise the complete test build state machine on the host first.
 * SPDX-License-Identifier: MIT */
#include "card.h"
#include "../../../plugin-sdk/experimental/m2/pi4.c"
#include <assert.h>
#include <stdio.h>

#define PARENT "amiga/config/p4m2"
#define ROOT PARENT "/plugins"

static void create(const char *parent, const char *name)
{
    bm_file_t f;
    assert(!bm_fat_create(parent, name, 1, &f));
}

static void copy_file(const char *id, const char *name)
{
    char path[96];
    snprintf(path, sizeof path, "%s/%s", id, name);
    FILE *src = fopen(path, "rb");
    assert(src);
    uint8_t bytes[2048];
    size_t n = fread(bytes, 1, sizeof bytes, src);
    assert(feof(src) && n > 0);
    fclose(src);
    snprintf(path, sizeof path, ROOT "/%s", id);
    bm_file_t f;
    assert(!bm_fat_create(path, name, 0, &f));
    assert(!bm_fat_rewrite(&f, bytes, (uint32_t)n));
}

int main(int argc, char **argv)
{
    card_format(1);
    create("", "amiga");
    create("amiga", "config");
    create("amiga/config", "p4m2");
    create(PARENT, "plugins");
    const char *ids[] = {"org.example.motor", "org.example.drive"};
    for (unsigned i = 0; i < 2; ++i) {
        create(ROOT, ids[i]);
        copy_file(ids[i], "plugin.ini");
        copy_file(ids[i], "plugin.wasm");
    }
    bm_file_t f;
    if (argc == 2 && !strcmp(argv[1], "cold")) {
        assert(!bm_fat_create(ROOT, "disabled.flag", 0, &f));
        assert(!bm_fat_mount(0));
        for (unsigned ms = 0; ms < 120000; ++ms) trial(ms);
        assert(phase == DONE && host.scan.result == P4_DISABLED && !host.count && !samples);
        puts("OK: simulated cold start with disabled.flag");
        return 0;
    }
    for (unsigned ms = 0; ms < 40000; ++ms) trial(ms);
    assert(phase == STOP && !errors && host.slots[drive].calls == 1500 && host.slots[motor].calls == 1400);
    assert(!bm_fat_create(ROOT, "disabled.flag", 0, &f));
    for (unsigned ms = 40000; ms < 95000; ++ms) trial(ms);
    assert(phase == DONE && host.scan.result == P4_DISABLED && !host.count);
    return 0;
}

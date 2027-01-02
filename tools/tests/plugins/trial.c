/* Exercise the complete test build state machine on the host first.
 * SPDX-License-Identifier: MIT */
#include "card.h"
#include "../../../plugin-sdk/experimental/m2/pi4.c"
#include "recovery.c"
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

static void recovery_test(void)
{
    unsigned writes = card_writes;
    for (unsigned ms = 0; ms <= 1000; ++ms) recovery_step(ms);
    assert(recovery.state == PAUSED && quiet(&recovery.h) && !recovery.h.count);
    assert(recovery.steps == 7 && file_reads == 2 && card_writes == writes);
    bm_file_t f;
    assert(!bm_fat_create(ROOT, "disabled.flag", 0, &f));
    unsigned reads = card_reads;
    recovery_step(200000);
    assert(recovery.state == PAUSED && card_reads == reads);

    /* Reboot with a staged program discarded and the same volume. */
    memset(&recovery, 0, sizeof recovery);
    assert(!bm_fat_mount(0));
    writes = card_writes;
    for (unsigned ms = 0; ms <= 16000; ++ms) recovery_step(ms);
    assert(recovery.state == BLOCKED && recovery.attempts == 2 && !file_reads);
    assert(!recovery.h.count && quiet(&recovery.h) && card_writes == writes);
    assert(!bm_fat_delete(ROOT "/disabled.flag"));
    writes = card_writes;
    for (unsigned ms = 16001; ms <= 32000; ++ms) recovery_step(ms);
    assert(recovery.state == REVIEW && recovery.steps == 14 && file_reads == 4);
    assert(recovery.h.count == 2 && quiet(&recovery.h) && card_writes == writes);
    assert(recovery.h.slots[0].status == P4_REVIEW && recovery.h.slots[1].status == P4_REVIEW);
}

int main(int argc, char **argv)
{
    int recover = argc == 3 && !strcmp(argv[1], "recovery");
    card_format(!recover || !strcmp(argv[2], "exfat"));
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
    if (recover) {
        recovery_test();
        return 0;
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

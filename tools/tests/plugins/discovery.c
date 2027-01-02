/* Test the same FAT implementation and M2 controller as the test kernel.
 * SPDX-License-Identifier: MIT */
#include "host.h"
#include "card.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "v1.h"

#define ROOT "amiga/plugins"
#define LIGHTS ROOT "/org.example.lights"
static m2_host h;

static bm_file_t create(const char *parent, const char *name, int dir)
{
    bm_file_t f;
    assert(!bm_fat_create(parent, name, dir, &f));
    return f;
}

static bm_file_t put(const char *parent, const char *name, const void *b, uint32_t len)
{
    bm_file_t f = create(parent, name, 0);
    assert(!bm_fat_rewrite(&f, b, len));
    return f;
}

static void setup(int ex)
{
    card_format(ex);
    create("", "amiga", 1);
    create("amiga", "Plugins", 1);
}

static bm_file_t lights(void)
{
    bm_file_t dir = create(ROOT, original.directory, 1);
    put(LIGHTS, "PLUGIN.INI", original.ini, original.ini_len);
    put(LIGHTS, "Plugin.Wasm", original.wasm, original.wasm_len);
    return dir;
}

static bm_file_t example(const char *id)
{
    char path[96], ini[256];
    snprintf(path, sizeof path, ROOT "/%s", id);
    snprintf(ini, sizeof ini, "[plugin]\nformat=1\nid=%s\nname=Activity\nversion=1.0.0\n"
             "profile=wasm.tick.v1\napi=1.0\n[requires]\nfloppy.motor=1.0\n", id);
    bm_file_t dir = create(ROOT, id, 1);
    put(path, "plugin.ini", ini, (uint32_t)strlen(ini));
    put(path, "plugin.wasm", original.wasm, original.wasm_len);
    return dir;
}

static unsigned slot(const char *id)
{
    for (unsigned i = 0; i < h.count; ++i)
        if (p4_same_name(h.scan.items[i].folder.name, id)) return i;
    assert(0);
    return 0;
}

static p4_status finish(void)
{
    unsigned writes = card_writes;
    for (unsigned i = 0; i < 100; ++i) {
        p4_status rc = m2_discover(&h);
        assert(card_writes == writes);
        if (rc != P4_PENDING) {
            unsigned reads = card_reads;
            assert(m2_discover(&h) == rc && reads == card_reads);
            return rc;
        }
        assert(!h.count && m2_control(&h, 0, &original_approval) == P4_DISABLED);
        for (unsigned j = 0; j < P4_PACKAGES; ++j) assert(!h.slots[j].tick.running);
    }
    assert(0);
    return P4_LIMIT;
}

static p4_status scan(void)
{
    bm_fat_invalidate();
    m2_begin(&h, "amiga");
    return finish();
}

static void mixed(int ex)
{
    card_format(ex);
    create("", "amiga", 1);
    assert(scan() == P4_OK && !h.count);
    create("amiga", "plugins", 1);
    assert(scan() == P4_OK && !h.count);
    lights();
    example("org.example.motor");
    create(ROOT, "org.missing", 1);
    create(ROOT, "org.invalid", 1);
    put(ROOT "/org.invalid", "plugin.ini", "x", 1);
    bm_file_t wasm = put(ROOT "/org.invalid", "plugin.wasm", original.wasm, original.wasm_len);
    card_watch_lba = card_cluster_lba(wasm.clus);
    create(ROOT, "org.badcode", 1);
    const char ini[] = "[plugin]\nformat=1\nid=org.badcode\nname=Broken\nversion=1.0.0\n"
                       "profile=wasm.tick.v1\napi=1.0\n";
    put(ROOT "/org.badcode", "plugin.ini", ini, sizeof ini - 1);
    put(ROOT "/org.badcode", "plugin.wasm", "?", 1);
    create(ROOT, "no-id", 1);
    create(ROOT, ".ignored", 1);
    create(ROOT, "readme.txt", 0);
    card_hits = 0;
    assert(scan() == P4_OK && h.count == 6 && !card_hits);
    assert(h.slots[slot("org.missing")].status == P4_MISSING);
    assert(h.slots[slot("org.invalid")].status == P4_SYNTAX);
    assert(h.slots[slot("org.badcode")].status == P4_PROGRAM);
    assert(h.slots[slot("no-id")].status == P4_ID);
    unsigned a = slot(original.directory), b = slot("org.example.motor");
    assert(h.slots[a].status == P4_REVIEW && h.slots[b].status == P4_REVIEW);
    unsigned reads = card_reads;
    assert(m2_control(&h, a, &original_approval) == P4_OK);
    assert(m2_control(&h, b, &original_approval) == P4_REVIEW);
    m2_tick *t = &h.slots[b].tick;
    p4_approval motor = p4_approve(&t->binding, t->digest, UINT32_MAX);
    assert(m2_control(&h, b, &motor) == P4_OK);
    m2_timer(&h, 0, 3, 3);
    m2_timer(&h, 19, 0, 3);
    assert(h.slots[a].output == 0x33 && h.slots[b].output == 0x22);
    assert(m2_control(&h, b, NULL) == P4_DISABLED);
    m2_timer(&h, 7000, 1, 3);
    assert(h.slots[a].calls == 2 && h.slots[a].output == 0x31);
    assert(h.slots[b].calls == 1 && !h.slots[b].output && card_reads == reads);
    assert(scan() == P4_OK && h.slots[a].status == P4_REVIEW);
}

static void emergency(int ex)
{
    setup(ex);
    bm_file_t dir = lights();
    create(ROOT, "DISABLED.flag", 0);
    card_watch_lba = card_cluster_lba(dir.clus);
    assert(scan() == P4_DISABLED && !h.count && !card_hits);
    assert(!bm_fat_delete(ROOT "/disabled.flag"));
    m2_begin(&h, "amiga");
    for (unsigned i = 0; i < 20 && !h.scan.index; ++i) assert(m2_discover(&h) == P4_PENDING);
    assert(h.scan.index == 1 && h.slots[0].tick.program.size);
    create(ROOT, "disabled.flag", 0);
    assert(finish() == P4_DISABLED && !h.count && !h.slots[0].tick.program.size);
    assert(!bm_fat_delete(ROOT "/disabled.flag"));

    /* A failed directory link before the flag must disable discovery too. */
    for (unsigned i = 0; i < 50; ++i) {
        char name[32];
        snprintf(name, sizeof name, "filler-%u", i);
        create(ROOT, name, 0);
    }
    create(ROOT, "disabled.flag", 0);
    bm_file_t root;
    assert(!bm_fat_find(ROOT, &root));
    card_fail_lba = card_fat_lba + root.clus / 128u;
    card_hits = 0;
    assert(scan() == P4_IO && !h.count && !card_hits);
    card_fail_lba = UINT32_MAX;
    assert(scan() == P4_DISABLED && !h.count && !card_hits);
}

static void failures(int ex)
{
    setup(ex);
    bm_file_t dir = lights();
    example("org.example.motor");
    bm_file_t ini, wasm;
    assert(!bm_fat_find(LIGHTS "/plugin.ini", &ini));
    assert(!bm_fat_find(LIGHTS "/plugin.wasm", &wasm));
    uint32_t clus[] = {dir.clus, ini.clus, wasm.clus};
    for (unsigned i = 0; i < 3; ++i) {
        card_fail_lba = card_cluster_lba(clus[i]);
        assert(scan() == P4_OK);
        assert(h.slots[slot(original.directory)].status == P4_IO);
        assert(h.slots[slot("org.example.motor")].status == P4_REVIEW);
    }
    card_fail_lba = UINT32_MAX;
    uint8_t large[P4_INI_MAX + 1];
    memset(large, '\n', sizeof large);
    memcpy(large, original.ini, original.ini_len);
    assert(!bm_fat_rewrite(&ini, large, P4_INI_MAX));
    assert(scan() == P4_OK && h.slots[slot(original.directory)].status == P4_REVIEW);
    assert(!bm_fat_rewrite(&ini, large, sizeof large));
    card_hits = 0;
    card_watch_lba = card_cluster_lba(ini.clus);
    assert(scan() == P4_OK && h.slots[slot(original.directory)].status == P4_LIMIT && !card_hits);
    if (!ex) {
        /* The entry promises 1024 bytes but the chain ends at byte 512. */
        assert(!bm_fat_rewrite(&ini, large, 1024));
        memset(&card[card_fat_lba + ini.clus / 128][(ini.clus % 128) * 4], 0xff, 4);
        assert(scan() == P4_OK && h.slots[slot(original.directory)].status == P4_IO);
    }
}

static void collisions(int ex)
{
    setup(ex);
    bm_file_t a = example("a.example");
    bm_file_t b = example("b.example");
    lights();
    /* Manufacture a case-only collision which the normal writer forbids. */
    uint8_t *entry = card[b.dirent_lba] + b.dirent_off;
    uint8_t *initial = ex ? entry + 66 : entry - 31;
    assert(*initial == 'b' && a.clus != b.clus);
    *initial = 'A';
    card_watch_lba = card_cluster_lba(a.clus);
    assert(scan() == P4_OK && h.count == 3 && !card_hits);
    assert(h.slots[0].status == P4_DUPLICATE && h.slots[1].status == P4_DUPLICATE);
    assert(h.slots[slot(original.directory)].status == P4_REVIEW);
    for (unsigned i = 3; i <= P4_PACKAGES; ++i) {
        char id[32];
        snprintf(id, sizeof id, "org.example.p%u", i);
        create(ROOT, id, 1);
    }
    assert(scan() == P4_LIMIT && !h.count);
}

static void interrupted(int ex)
{
    setup(ex);
    bm_file_t dir = lights();
    example("org.example.motor");
    /* Discard the controller between each possible pair of scan steps.
     * The same card must be usable without repair or an inherited grant. */
    m2_begin(&h, "amiga");
    unsigned steps = 0;
    while (m2_discover(&h) == P4_PENDING) {
        ++steps;
        assert(steps < 100);
    }
    assert(h.count == 2 && steps > 2);
    for (unsigned cut = 0; cut <= steps; ++cut) {
        m2_begin(&h, "amiga");
        for (unsigned i = 0; i < cut; ++i) assert(m2_discover(&h) == P4_PENDING);
        assert(!h.count);
        create(ROOT, "disabled.flag", 0);
        assert(!bm_fat_mount(0));
        card_watch_lba = card_cluster_lba(dir.clus);
        card_hits = 0;
        assert(scan() == P4_DISABLED && !h.count && !card_hits);
        assert(!bm_fat_delete(ROOT "/disabled.flag"));
        assert(!bm_fat_mount(0));
        assert(scan() == P4_OK && h.count == 2);
        unsigned i = slot(original.directory);
        assert(h.slots[i].status == P4_REVIEW && !h.slots[i].tick.running);
        assert(m2_control(&h, i, &original_approval) == P4_OK);
    }
    printf("OK: %u interrupted scans with remount and recovery\n", steps + 1);
}

int main(void)
{
    for (int ex = 0; ex <= 1; ++ex) {
        mixed(ex);
        emergency(ex);
        failures(ex);
        collisions(ex);
        interrupted(ex);
    }
    printf("OK: FAT32/exFAT discovery, stop, collisions, partial reads, timer, host=%zu B\n", sizeof h);
    return 0;
}

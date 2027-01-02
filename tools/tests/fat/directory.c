/* A missing directory link must not turn a failed lookup into a new file.
 * SPDX-License-Identifier: MIT */
#include "card.h"
#include "bm_fat.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const char name[] = "example-49", payload[] = "HELLO";
struct counts { int entries, matches; };

static int seen(const bm_file_t *f, void *ctx)
{
    struct counts *c = ctx;
    ++c->entries;
    if (!strcmp(f->name, name)) ++c->matches;
    return 0;
}

static int check_directory(const bm_file_t *dir, const char *format)
{
    struct counts healthy = {0};
    assert(bm_fat_list_dir(dir, seen, &healthy) == 50);
    assert(healthy.entries == 50 && healthy.matches == 1);
    /* Leave the fault active. Even a partial list must report failure. */
    bm_fat_invalidate();
    unsigned writes = card_writes;
    card_fail_lba = card_fat_lba + dir->clus / 128u;
    struct counts c = {0};
    int rc = bm_fat_list_dir(dir, seen, &c);
    printf("%s list: %d of 50 entries, result %d\n", format, c.entries, rc);
    assert(c.entries > 0 && c.entries < 50 && !c.matches);
    int failed = rc >= 0;
    if (!failed) {
        bm_file_t f;
        assert(bm_fat_create("test", "new", 0, &f) == BM_FAT_E_IO);
    }
    assert(card_writes == writes);
    card_fail_lba = UINT32_MAX;
    c = (struct counts){0};
    assert(bm_fat_list("test", seen, &c) == 50 && c.entries == 50 && c.matches == 1);
    assert(card_writes == writes);
    return failed;
}

static int check_duplicate(const bm_file_t *dir, const char *format)
{
    bm_file_t f;
    assert(bm_fat_create("test", name, 0, &f) == BM_FAT_E_EXISTS);
    /* Fail exactly one FAT read during the name lookup. Further reads and
       writes can succeed, so an incorrect "not found" can create a duplicate. */
    bm_fat_invalidate();
    unsigned before = card_writes;
    card_fail_lba = card_fat_lba + dir->clus / 128u;
    card_fail_once = 1;
    int rc = bm_fat_create("test", name, 0, &f);
    assert(!card_fail_once);
    unsigned writes = card_writes - before;

    /* Count actual directory entries after dropping caches. A find alone
       would still return the first match if another one had been added. */
    bm_fat_invalidate();
    struct counts c = {0};
    int total = bm_fat_list("test", seen, &c);
    printf("%s create: result %d, writes %u, entries %d, matches %d\n",
           format, rc, writes, total, c.matches);
    if (rc != BM_FAT_E_IO || writes || total != 50 || c.entries != 50 || c.matches != 1)
        return 1;
    assert(bm_fat_create("test", name, 0, &f) == BM_FAT_E_EXISTS);
    assert(!bm_fat_find("test/example-49", &f));
    char data[sizeof payload - 1];
    assert(f.size == sizeof data && bm_fat_read(&f, data, sizeof data) == (int)sizeof data);
    assert(!memcmp(data, payload, sizeof data));
    return 0;
}

int main(void)
{
    int failures = 0;
    for (int ex = 0; ex <= 1; ++ex) {
        const char *format = ex ? "exFAT" : "FAT32";
        card_format(ex);
        bm_file_t dir, f;
        assert(!bm_fat_create("", "test", 1, &dir));
        for (int i = 0; i < 50; ++i) {
            char file[32];
            snprintf(file, sizeof file, "example-%02d", i);
            assert(!bm_fat_create("test", file, 0, &f));
        }
        assert(!bm_fat_rewrite(&f, payload, sizeof payload - 1));
        assert(!bm_fat_find("test", &dir));
        failures += check_directory(&dir, format);
        failures += check_duplicate(&dir, format);
        assert(!bm_fat_create("test", "new", 0, &f));
        assert(!bm_fat_rename("test/new", "test", "moved"));
        assert(!bm_fat_delete("test/moved"));
    }
    return failures != 0;
}

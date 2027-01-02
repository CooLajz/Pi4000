/* An unreadable link must not look like the end of a directory.
 * SPDX-License-Identifier: MIT */
#include "card.h"
#include "bm_fat.h"
#include <assert.h>
#include <stdio.h>

static int seen(const bm_file_t *f, void *ctx)
{
    (void)f;
    ++*(int *)ctx;
    return 0;
}

int main(void)
{
    int failures = 0;
    for (int ex = 0; ex <= 1; ++ex) {
        card_format(ex);
        bm_file_t dir, f;
        assert(!bm_fat_create("", "test", 1, &dir));
        for (int i = 0; i < 50; ++i) {
            char name[32];
            snprintf(name, sizeof name, "example-%02d", i);
            assert(!bm_fat_create("test", name, 0, &f));
        }
        assert(!bm_fat_find("test", &dir));
        int n = 0;
        assert(bm_fat_list_dir(&dir, seen, &n) == 50 && n == 50);
        unsigned writes = card_writes;
        bm_fat_invalidate();
        card_fail_lba = card_fat_lba + dir.clus / 128u;
        n = 0;
        int rc = bm_fat_list_dir(&dir, seen, &n);
        printf("%s: failed FAT link, %d of 50 entries, result %d\n", ex ? "exFAT" : "FAT32", n, rc);
        assert(n > 0 && n < 50);
        if (rc >= 0) ++failures;
        assert(bm_fat_create("test", "new", 0, &f) == BM_FAT_E_IO);
        assert(card_writes == writes);
        card_fail_lba = UINT32_MAX;
        n = 0;
        assert(bm_fat_list("test", seen, &n) == 50 && n == 50);
        assert(card_writes == writes);
        assert(!bm_fat_create("test", "new", 0, &f));
        assert(!bm_fat_rename("test/new", "test", "moved"));
        assert(!bm_fat_delete("test/moved"));
    }
    return failures != 0;
}

/* Pi4000: file systems for plain hard disk images (machine/arm/bm_hdfs.h), put
 * together again the way bmhd.device does it.
 * cc -std=c11 -Wall -Wextra -Werror tests/test_v207_hdfs.c -o /tmp/t && /tmp/t
 * SPDX-License-Identifier: MIT */
#include <stdio.h>
#include <stdlib.h>
#include "../machine/arm/bm_hdfs.h"
#define CHECK(x) do { if (!(x)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)
static uint8_t file[HDFS_LSEG * 3 + 700], back[HDFS_LSEG * 8], b[512];
static int roundtrip(uint32_t size)
{
    const uint32_t at = 0xfff00000u;
    uint32_t next, got = 0, n = 0;
    CHECK(hdfs_block(file, size, 0x50465303u, at, 0, b) == 1 && !memcmp(b, "FSHD", 4));
    CHECK(hdfs_be(b + 16) == 0xffffffffu && hdfs_be(b + 32) == 0x50465303u && (hdfs_be(b + 40) & 0x180u) == 0x180u);
    for (next = hdfs_be(b + 72); next != 0xffffffffu; next = hdfs_be(b + 16)) {
        CHECK(n++ < 8 && next > at && hdfs_block(file, size, 0, at, next - at, b) == 1 && !memcmp(b, "LSEG", 4));
        memcpy(back + got, b + 20, HDFS_LSEG); got += HDFS_LSEG;
    }
    CHECK(got >= size && got < size + HDFS_LSEG && !memcmp(back, file, size));
    for (uint32_t i = size; i < got; i++) CHECK(!back[i]);
    CHECK(!hdfs_block(file, size, 0, at, n + 1, b) && !hdfs_block(file, size, 0, at, 0xfffffu, b));
    return 0;
}
int main(void)
{
    for (unsigned i = 0; i < sizeof file; i++) file[i] = (uint8_t)(i * 31 + (i >> 8));
    CHECK(!roundtrip(64) && !roundtrip(HDFS_LSEG) && !roundtrip(HDFS_LSEG + 1) && !roundtrip(HDFS_LSEG * 3) && !roundtrip(sizeof file));
    CHECK(!hdfs_block(0, 100, 0, 0, 0, b) && !hdfs_block(file, 0, 0, 0, 0, b));
    CHECK(hdfs_kind(0x50465301u) == HDFS_PFS && hdfs_kind(0x50445303u) == HDFS_PFS && hdfs_kind(0x53465300u) == HDFS_SFS);
    CHECK(!hdfs_kind(0x444f5303u) && !hdfs_kind(0) && !hdfs_kind(0x5244534bu) && !hdfs_kind(0xffffffffu));
    CHECK(hdfs_kind_of_file("pfs3aio") == HDFS_PFS && hdfs_kind_of_file("PFS3AIO-largefile") == HDFS_PFS && hdfs_kind_of_file("SmartFilesystem") == HDFS_SFS
          && hdfs_kind_of_file("sfs-handler") == HDFS_SFS);
    CHECK(!hdfs_kind_of_file("pfs3aio.info") && !hdfs_kind_of_file("pfs3aio.readme") && !hdfs_kind_of_file("pfs3aio.lha") && !hdfs_kind_of_file("_info.txt") && !hdfs_kind_of_file(""));
    CHECK(hdfs_dostype(0x50465301u, HDFS_PFS) == 0x50465303u && hdfs_dostype(0x50445303u, HDFS_PFS) == 0x50445303u
          && hdfs_dostype(0, HDFS_PFS) == 0x50465303u && hdfs_dostype(0, HDFS_SFS) == 0x53465300u && hdfs_dostype(0x53465302u, HDFS_SFS) == 0x53465302u);
    static const char v[] = "xx$VER: pfs3.handler 19.1 (7.12.2026)xxxxxxxxxx", w[] = "no version here, really";
    CHECK(hdfs_version((const uint8_t *)v, sizeof v) == (19u << 16 | 1u) && hdfs_version((const uint8_t *)w, sizeof w) == 1);
    puts("file systems for plain images: ok");
    return 0;
}

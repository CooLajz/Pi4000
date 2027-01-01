/* bm_hdfs.h - Pi4000 v2.07 (issue #106): the file system of a hard disk image
 * without a partition table (a "plain" .hdf) that is not FFS.
 *
 * An image with an RDB carries its file system along. A plain one does not, so
 * the driver comes from the card: amiga/fs/pfs3aio, amiga/fs/SmartFilesystem ...
 * The kernel shows it to bmhd.device just as an RDB would: one FSHD block and
 * its chain of LSEG blocks, at sectors no image has (BMHD_FSV_LBA on).
 *
 * Which one: what the image's first sector says (PFS\1, SFS\0 ...). An image that
 * is still empty says nothing; then the file named in the drive's line counts,
 * in the place where WinUAE has it:
 *   hardfile2=rw,DH1:amiga/hdf/work.hdf,32,1,2,512,0,pfs3aio,uae1
 * Plain C: tests/test_v207_hdfs.c. SPDX-License-Identifier: MIT */
#ifndef BM_HDFS_H
#define BM_HDFS_H
#include <stdint.h>
#include <string.h>

enum { HDFS_NONE = 0, HDFS_PFS, HDFS_SFS };
#define HDFS_LSEG 492u                       /* bytes of the file in one LSEG block */
#define HDFS_MAX  (1024u * 1024u)            /* no file system is larger */

static inline uint32_t hdfs_be(const uint8_t *b) { return (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3]; }
static inline void hdfs_put(uint8_t *b, uint32_t v) { b[0] = (uint8_t)(v >> 24); b[1] = (uint8_t)(v >> 16); b[2] = (uint8_t)(v >> 8); b[3] = (uint8_t)v; }

/* the first long of an image: whose is it? */
static inline int hdfs_kind(uint32_t id)
{
    switch (id >> 8) {
    case 0x504653u: case 0x504453u: case 0x6d7550u: return HDFS_PFS;     /* PFS, PDS, muP(FS) */
    case 0x534653u: return HDFS_SFS;                                     /* SFS */
    }
    return HDFS_NONE;
}
/* a file of amiga/fs, by its name: pfs3aio, pfs3ds, SmartFilesystem, sfs ... */
static inline int hdfs_kind_of_file(const char *n)
{
    char c[5] = { 0 };
    for (int i = 0; i < 5 && n[i]; i++) c[i] = (char)(n[i] >= 'A' && n[i] <= 'Z' ? n[i] + 32 : n[i]);
    for (const char *p = n; *p; p++)                     /* pfs3aio.info, pfs3aio.readme */
        if (*p == '.' && ((p[1] | 32) == 'i' || (p[1] | 32) == 't' || (p[1] | 32) == 'r' || (p[1] | 32) == 'l')) return HDFS_NONE;
    if (!memcmp(c, "pfs", 3)) return HDFS_PFS;
    if (!memcmp(c, "sfs", 3) || !memcmp(c, "smart", 5)) return HDFS_SFS;
    return HDFS_NONE;
}
/* the DosType it is mounted with: what the image says, else the usual one */
static inline uint32_t hdfs_dostype(uint32_t id, int kind)
{
    if (hdfs_kind(id) == HDFS_SFS) return id;
    if (kind == HDFS_PFS) return (id >> 8) == 0x504453u || (id >> 8) == 0x6d7550u ? id : 0x50465303u;      /* PFS\1 on the disk is PFS\3 to DOS */
    return 0x53465300u;
}
/* "$VER: name 3.1" -> 3 << 16 | 1 */
static inline uint32_t hdfs_version(const uint8_t *f, uint32_t n)
{
    for (uint32_t i = 0; i + 8 < n; i++) {
        if (memcmp(f + i, "$VER:", 5)) continue;
        uint32_t k = i + 5, v[2] = { 0, 0 };
        while (k < n && f[k] == ' ') k++;
        while (k < n && f[k] > ' ') k++;                 /* the name */
        while (k < n && f[k] == ' ') k++;
        for (int j = 0; j < 2; j++) {
            while (k < n && f[k] >= '0' && f[k] <= '9') v[j] = v[j] * 10 + f[k++] - '0';
            if (k >= n || f[k] != '.') break;
            k++;
        }
        if (v[0] && v[0] < 0x8000u && v[1] < 0x10000u) return v[0] << 16 | v[1];
        break;
    }
    return 1;
}
/* block i as an RDB would have it: 0 the FSHD, then the LSEGs; at: where block 0 is. 0: there is none */
static inline int hdfs_block(const uint8_t *file, uint32_t size, uint32_t dostype, uint32_t at, uint32_t i, uint8_t out[512])
{
    const uint32_t parts = (size + HDFS_LSEG - 1u) / HDFS_LSEG;
    if (!file || !size || i > parts) return 0;
    memset(out, 0, 512);
    if (!i) {
        memcpy(out, "FSHD", 4);
        hdfs_put(out + 4, 64); hdfs_put(out + 12, 7);
        hdfs_put(out + 16, 0xffffffffu);                 /* the only one */
        hdfs_put(out + 32, dostype); hdfs_put(out + 36, hdfs_version(file, size));
        hdfs_put(out + 40, 0x190u);                      /* stack, seglist, global vector */
        hdfs_put(out + 60, 4096u);                       /* its stack */
        hdfs_put(out + 72, at + 1u);                     /* the first LSEG */
        hdfs_put(out + 76, 0xffffffffu);
        return 1;
    }
    const uint32_t o = (i - 1u) * HDFS_LSEG, k = size - o < HDFS_LSEG ? size - o : HDFS_LSEG;
    memcpy(out, "LSEG", 4);
    hdfs_put(out + 4, 128); hdfs_put(out + 12, 7);
    hdfs_put(out + 16, i == parts ? 0xffffffffu : at + i + 1u);
    memcpy(out + 20, file + o, k);
    return 1;
}
#endif

/* Only the block device is simulated. No disk images or root privileges.
 * SPDX-License-Identifier: MIT */
#include "card.h"
#include "bm_sd.h"
#include "bm_mkfs.h"
#include "bm_fat.h"
#include <assert.h>
#include <string.h>

enum { SECTORS = 66560 };
static uint8_t card[SECTORS][512];
unsigned card_writes;
uint32_t card_fail_lba, card_fat_lba;
int card_fail_once;

int bm_osd_lang_en(void) { return 1; }
uint32_t bm_rtc_dos(void) { return 0; }
void frf_boot_task(const char *text, unsigned pct) { (void)text; (void)pct; }
uint32_t bm_sd_sectors(void) { return SECTORS; }

int bm_sd_read(uint32_t lba, uint32_t n, void *out)
{
    if (lba >= SECTORS || n > SECTORS - lba) return -1;
    if (lba <= card_fail_lba && card_fail_lba - lba < n) {
        if (card_fail_once) {
            card_fail_lba = UINT32_MAX;
            card_fail_once = 0;
        }
        return -1;
    }
    memcpy(out, card[lba], n * 512u);
    return 0;
}

int bm_sd_write(uint32_t lba, uint32_t n, const void *in)
{
    ++card_writes;
    if (lba >= SECTORS || n > SECTORS - lba) return -1;
    memcpy(card[lba], in, n * 512u);
    return 0;
}

static void put32(uint8_t *p, uint32_t n)
{
    for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(n >> (8 * i));
}

static uint32_t get32(const uint8_t *p)
{
    return p[0] | p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

void card_format(int exfat)
{
    memset(card, 0, sizeof card);
    card_fail_lba = UINT32_MAX;
    card_fail_once = 0;
    uint8_t *b = card[0];
    if (exfat) {
        assert(!bm_mkfs_exfat(0, SECTORS, "TEST", 1));
        card_fat_lba = get32(b + 80);
    } else {
        /* Minimal FAT32 BPB, one FAT, root at cluster 2. */
        card_fat_lba = 32;
        b[12] = 2; b[13] = 1; b[14] = 32; b[16] = 1;
        put32(b + 32, SECTORS);
        put32(b + 36, 520);
        put32(b + 44, 2);
        memcpy(b + 82, "FAT32   ", 8);
        b[510] = 0x55; b[511] = 0xaa;
        put32(card[card_fat_lba], 0x0ffffff8u);
        put32(card[card_fat_lba] + 4, 0x0fffffffu);
        put32(card[card_fat_lba] + 8, 0x0fffffffu);
    }
    assert(!bm_fat_mount(0) && bm_fat_is_exfat() == exfat);
    card_writes = 0;
}

/* RAM-backed card for host tests of the real directory walker.
 * SPDX-License-Identifier: MIT */
#ifndef FAT_TEST_CARD_H
#define FAT_TEST_CARD_H

#include <stdint.h>

void card_format(int exfat);
uint32_t card_cluster_lba(uint32_t cluster);
extern unsigned card_reads, card_writes;
extern uint32_t card_watch_lba;
extern unsigned card_hits;
extern uint32_t card_fail_lba, card_fat_lba;
extern int card_fail_once;
extern uint8_t card[][512];

#endif

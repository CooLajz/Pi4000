/* RAM-backed card for host tests of the real directory walker.
 * SPDX-License-Identifier: MIT */
#ifndef FAT_TEST_CARD_H
#define FAT_TEST_CARD_H

#include <stdint.h>

void card_format(int exfat);
extern unsigned card_writes;
extern uint32_t card_fail_lba, card_fat_lba;
extern int card_fail_once;

#endif

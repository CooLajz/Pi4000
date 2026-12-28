#!/bin/sh
# Pi4000 v1.85: Bluetooth LE controllers, the real bm_bt.c against Google's
# Bumble. Needs gcc, python3 and "pip install bumble". -v shows our log.
set -e
here=$(cd "$(dirname "$0")" && pwd); top=$here/../../..
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
sed 's/__asm__ volatile(/ASMSTUB(/g; s/^static uint64_t now_ms(void)$/static uint64_t now_ms_real(void)/; s/^static int tx(const uint8_t \*b, int n)$/static int tx_real(const uint8_t *b, int n)/' "$top/machine/arm/bm_bt.c" > "$w/bm_bt_host.c"
gcc -std=gnu11 -O1 -g -w ${SAN:+-fsanitize=$SAN} '-DASMSTUB(...)=((void)0)' -DBM_FAT_HOST_TEST -I"$top/tools/tests/stub" -I"$top/machine/arm" -I"$w" \
    -ffunction-sections -fdata-sections -Wl,--gc-sections "$here/host.c" "$top/machine/arm/bm_crypto.c" -o "$w/host"
env -u LD_PRELOAD python3 "$here/bench.py" "$w/host" "$@"

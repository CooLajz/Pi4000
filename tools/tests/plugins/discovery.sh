#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
cd "$(dirname "$0")/../../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
m1=plugin-sdk/experimental/m1
m2=plugin-sdk/experimental/m2
for source in drive motor; do
    python3 plugin-sdk/preview.py new "$d/org.example.$source" --source "$source"
done
for flags in '-O2' '-O1 -fsanitize=address,undefined -fno-sanitize-recover=all'; do
    for test in discovery trial resources; do
        sources=("tools/tests/plugins/$test.c")
        if [[ $test == resources ]]; then sources+=(machine/arm/plugins/{access,reserve,dispatch}.c); fi
        # The trial counts the scanner's directory and file reads in recovery.c.
        if [[ $test != trial ]]; then sources+=(machine/arm/plugins/scan.c); fi
        cc -std=c11 $flags -Wall -Wextra -DBM_FAT_HOST_TEST -Imachine/arm -Imachine/arm/plugins \
            -Itools/tests/fat -I"$m1" -I"$m2" machine/arm/plugins/{manifest,compat}.c \
            machine/arm/{bm_fat,bm_mkfs,bm_crypto}.c tools/tests/fat/card.c "$m1/vm.c" \
            "$m2/tick.c" "$m2/host.c" "${sources[@]}" -o "$d/$test"
        (cd "$d" && "./$test")
        if [[ $test == trial ]]; then
            (cd "$d" && ./trial cold && ./trial recovery fat32 && ./trial recovery exfat)
        fi
    done
done

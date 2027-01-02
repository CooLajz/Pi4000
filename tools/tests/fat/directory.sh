#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
for flags in '-O2' '-O1 -fsanitize=address,undefined -fno-sanitize-recover=all'; do
    cc -std=c11 $flags -Wall -Wextra -DBM_FAT_HOST_TEST -Imachine/arm \
        tools/tests/fat/{card,directory}.c machine/arm/{bm_fat,bm_mkfs}.c -o "$d/test"
    "$d/test"
done

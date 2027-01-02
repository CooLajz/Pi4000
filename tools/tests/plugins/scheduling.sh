#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
cd "$(dirname "$0")/../../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
for flags in '-O2' '-O1 -fsanitize=address,undefined -fno-sanitize-recover=all'; do
    cc -std=c11 $flags -Wall -Wextra -Werror -DBM_FAT_HOST_TEST \
        -Imachine/arm -Imachine/arm/plugins machine/arm/bm_crypto.c \
        machine/arm/plugins/{compat,access,reserve,dispatch}.c \
        tools/tests/plugins/scheduling.c -o "$d/scheduling"
    "$d/scheduling"
done

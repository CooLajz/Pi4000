#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
cd "$(dirname "$0")/../../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
python3 -B tools/tests/plugins/argon_fixture.py > "$d/argon_fixture.h"
common=(-std=c11 -Wall -Wextra -Werror -DBM_FAT_HOST_TEST
        -Imachine/arm -Imachine/arm/plugins machine/arm/bm_crypto.c
        machine/arm/plugins/{compat,access,reserve,dispatch}.c)
for flags in '-O2' '-O1 -fsanitize=address,undefined -fno-sanitize-recover=all'; do
    cc $flags "${common[@]}" tools/tests/plugins/scheduling.c -o "$d/scheduling"
    "$d/scheduling"
    cc $flags "${common[@]}" -I"$d" -Iplugin-sdk/experimental/{m1,m2} \
        machine/arm/plugins/manifest.c plugin-sdk/experimental/{m1/vm,m2/tick}.c \
        tools/tests/plugins/argon.c -o "$d/argon"
    "$d/argon"
done

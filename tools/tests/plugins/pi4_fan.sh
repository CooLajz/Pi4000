#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
cd "$(dirname "$0")/../../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
python3 -B tools/tests/plugins/argon_fixture.py --trial > "$d/argon_fixture.h"
for flags in '-O2' '-O1 -fsanitize=address,undefined -fno-sanitize-recover=all'; do
    cc -std=c11 $flags -Wall -Wextra -Werror -DBM_FAT_HOST_TEST -DP4_I2C_TEST \
        -I"$d" -Imachine/arm -Imachine/arm/plugins -Iplugin-sdk/experimental/m1 \
        machine/arm/bm_crypto.c machine/arm/plugins/{manifest,compat,access,reserve,dispatch,pi4_board,pi4_i2c}.c \
        plugin-sdk/experimental/m1/vm.c tools/tests/plugins/{argon_trial,pi4_fan}.c -o "$d/bench"
    "$d/bench"
done

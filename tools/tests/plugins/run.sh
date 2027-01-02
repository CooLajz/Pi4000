#!/usr/bin/env bash
# Host checks only. SPDX-License-Identifier: MIT
set -euo pipefail
cd "$(dirname "$0")/../../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
m1=plugin-sdk/experimental/m1
m2=plugin-sdk/experimental/m2
for flags in '-O2' '-O1 -fsanitize=address,undefined -fno-sanitize-recover=all'; do
    cc -std=c11 $flags -Wall -Wextra -Werror -Imachine/arm -Imachine/arm/plugins \
        -I"$m1" -I"$m2" machine/arm/plugins/{manifest,compat}.c machine/arm/bm_crypto.c \
        "$m1/vm.c" "$m2/tick.c" tools/tests/plugins/compat.c -o "$d/compat"
    "$d/compat"
done

preview() { python3 plugin-sdk/preview.py "$@"; }
reject() {
    local expected="$1"
    shift
    if preview "$@" >"$d/result" 2>&1 || ! grep -Fq "$expected" "$d/result"; then
        cat "$d/result"
        echo "Expected rejection: $expected" >&2
        exit 1
    fi
}
p="$d/org.example.monitor"
preview new "$p" --source both
preview check "$p"
reject 'already exists' new "$p"
reject 'already exists' new "$d/ORG.EXAMPLE.MONITOR"
reject 'invalid ID' new "$d/disabled.flag"
reject 'invalid ID' new "$d/bad..name"
test ! -e "$d/bad..name"
preview simulate "$p" >"$d/result"
grep '^drive=' "$d/result" >"$d/actual"
diff -u "$d/actual" - <<'EXPECTED'
drive=0 motor=0 -> 0
drive=1 motor=0 -> 1
drive=0 motor=1 -> 2
drive=1 motor=1 -> 3
EXPECTED
touch "$d/DISABLED.FLAG"
reject 'Simulation disabled' simulate "$p"
unlink "$d/DISABLED.FLAG"
# Run the optional-service exercise from the SDK guide with the same Wasm.
python3 - "$p/plugin.ini" <<'PY'
from pathlib import Path
import sys
ini = Path("plugin-sdk/README.md").read_text().split("```ini\n", 1)[1].split("```", 1)[0]
Path(sys.argv[1]).write_text(ini.replace("floppy.motor=1.0", "floppy.motor=2.0"))
PY
preview simulate "$p" >"$d/result"
grep -q 'optional floppy.motor 2.0 unavailable' "$d/result"
grep '^drive=' "$d/result" | awk '{print $NF}' | paste -sd ',' - | grep -q '^0,1,0,1$'
for source in drive motor; do
    preview new "$d/org.example.$source" --source "$source"
    preview simulate "$d/org.example.$source" >"$d/result"
    if [[ $source == drive ]]; then
        grep -q '^drive=1 motor=1 -> 1$' "$d/result"
    else
        grep -q '^drive=1 motor=1 -> 2$' "$d/result"
    fi
done
sed '/^\[optional\]$/d' "$p/plugin.ini" >"$d/required"
cp "$d/required" "$p/plugin.ini"
reject 'floppy.motor 2.0' check "$p"
unlink "$p/plugin.ini"
reject 'regular file' check "$p"
ln -s "$d/org.example.drive/plugin.ini" "$p/plugin.ini"
reject 'regular file' simulate "$p"
echo 'OK: SDK examples, diagnostics, collisions and emergency stop'

"""Embed the generated package in a disposable host or board test."""
# SPDX-License-Identifier: MIT
from pathlib import Path
import subprocess
import sys
import tempfile

if sys.argv[1:] not in ([], ["--trial"]):
    raise SystemExit("Expected no arguments or --trial.")
with tempfile.TemporaryDirectory() as out:
    subprocess.run([sys.executable, "-B", "plugin-sdk/experimental/argon-one-v2/build.py",
                    out, *sys.argv[1:]], check=True)
    package = Path(out) / "org.example.argon-one-v2"
    for suffix in ("ini", "wasm"):
        data = (package / ("plugin." + suffix)).read_bytes()
        print("static const uint8_t argon_" + suffix + "[] = {")
        for i in range(0, len(data), 16):
            print("    " + ", ".join(map(str, data[i:i+16])) + ",")
        print("};")

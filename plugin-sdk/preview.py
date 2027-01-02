#!/usr/bin/env python3
"""Build a tiny example or check a package against the M2 host simulator.
SPDX-License-Identifier: MIT
"""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[1]
ARM = ROOT / "machine" / "arm"
M1 = ROOT / "plugin-sdk" / "experimental" / "m1"
M2 = M1.parent / "m2"


def build(out):
    subprocess.run([
        "cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
        "-I", ARM, "-I", ARM / "plugins", "-I", M1, "-I", M2,
        ARM / "plugins/manifest.c", ARM / "plugins/compat.c", ARM / "bm_crypto.c",
        M1 / "vm.c", M2 / "tick.c", M2 / "check.c", "-o", out,
    ], check=True)


def example(folder, source):
    from experimental.m1.examples import module

    # Generated examples return the active bits in their original positions.
    mask = {"drive": 1, "motor": 2, "both": 3}[source]
    needs = []
    if mask & 1:
        needs.append("drives.activity=1.0")
    if mask & 2:
        needs.append("floppy.motor=1.0")
    ini = f"""[plugin]
format=1
id={folder.name}
name=Activity Monitor
version=0.1.0
profile=wasm.tick.v1
api=1.0

[requires]
""" + "\n".join(needs) + "\n"
    return ini.encode("ascii"), module(bytes([0x20, 0, 0x41, mask, 0x71]))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="action", required=True)
    new = sub.add_parser("new", help="create a new example folder without overwriting files")
    new.add_argument("--source", choices=("drive", "motor", "both"), default="drive")
    new.add_argument("folder", type=Path)
    for name in ("check", "simulate"):
        sub.add_parser(name).add_argument("folder", type=Path)
    args = parser.parse_args()
    folder = args.folder.absolute()
    for p in folder.parent.iterdir():
        if args.action == "simulate" and p.name.lower() == "disabled.flag":
            sys.exit("Simulation disabled by disabled.flag.")
        if p.name.lower() == folder.name.lower() and (args.action == "new" or p.name != folder.name):
            sys.exit("Duplicate folder ID or destination already exists.")
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "check"
        build(exe)
        if args.action == "new":
            ini, wasm = example(folder, args.source)
            (Path(tmp) / "plugin.ini").write_bytes(ini)
            (Path(tmp) / "plugin.wasm").write_bytes(wasm)
            subprocess.run([exe, "check", folder.name], cwd=tmp, check=True)
            folder.mkdir()
            for name, data in (("plugin.ini", ini), ("plugin.wasm", wasm)):
                with (folder / name).open("xb") as f:
                    f.write(data)
        else:
            for path in (folder / "plugin.ini", folder / "plugin.wasm"):
                if folder.is_symlink() or path.is_symlink() or not path.is_file():
                    sys.exit(f"Expected a regular file in the package: {path.name}")
            subprocess.run([exe, args.action, folder.name], cwd=folder, check=True)


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
    except (OSError, UnicodeError) as error:
        sys.exit(str(error))

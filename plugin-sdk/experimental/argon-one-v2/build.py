"""Build the fan policy for the simulator or the separate Pi 4 bench trial."""
# SPDX-License-Identifier: MIT
import argparse
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1]))
from experimental.m1.examples import module


def hysteresis(boost_at, hold_from):
    """Request boost at the upper limit and keep it down to the lower limit."""
    if not 1 <= hold_from < boost_at <= 63:
        raise ValueError("Expected 1 <= hold_from < boost_at <= 63.")

    # sim.fan.v1 passes a temperature in bits 0..5 and the previous boost
    # flag in bit 6. Adding (64 - limit) sets bit 6 at or above the limit.
    sample = bytes.fromhex("2000")  # local.get 0
    temperature = sample + bytes.fromhex("413f 71")  # & 63
    bit6 = bytes.fromhex("4120 4120 6a")  # 32 + 32

    def at_least(limit):
        return temperature + bytes([0x41, 64 - limit, 0x6A])

    start = at_least(boost_at)
    keep = at_least(hold_from) + sample + b"\x71"
    return module(start + keep + b"\x72" + bit6 + b"\x71")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--trial", action="store_true", help="Use the private Pi 4 trial profile")
    parser.add_argument("parent", type=Path, help="Existing output directory")
    args = parser.parse_args()
    program = hysteresis(boost_at=60, hold_from=55)
    package = args.parent / "org.example.argon-one-v2"
    package.mkdir()
    manifest = "trial.ini" if args.trial else "plugin.ini"
    (package / "plugin.ini").write_bytes((HERE / manifest).read_bytes())
    (package / "plugin.wasm").write_bytes(program)

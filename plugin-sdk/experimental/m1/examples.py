"""Generate two minimal standard Wasm modules. No toolchain or dependencies."""
from pathlib import Path
import sys


def module(code):
    header = bytes.fromhex("0061736d01000000 01060160017f017f 03020100 070801047469636b0000")
    body = b"\x00" + code + b"\x0b"
    return header + bytes([10, len(body)+2, 1, len(body)]) + body


# Bit 0 = drive activity, bit 1 = floppy motor. Return a logical LED mask.
examples = {
    "m1disk.wasm": module(bytes.fromhex("2000 4101 71")),
    "m1flip.wasm": module(bytes.fromhex("2000 4103 71 4103 73")),
}

if __name__ == "__main__":
    for name, data in examples.items():
        (Path(sys.argv[1]) / name).write_bytes(data)

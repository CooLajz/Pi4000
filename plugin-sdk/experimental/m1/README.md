# M1 – external module experiment

This isolated experiment is excluded from regular Pi4000 builds. Its interface
is experimental. Do not distribute plugins targeting this profile yet.

## Run on a computer

From the repository root, run `bash plugin-sdk/experimental/m1/test.sh`
with Python 3, Node.js and a C compiler supporting ASan and UBSan. The script
generates standard Wasm modules and a shared C library in a temporary
directory, checks the modules in Node.js, loads both implementations and
measures them. Use the first run without sanitizers for performance numbers.
Library load time includes the host operating system's dynamic loader.

## Profile

Each module exports only `tick(i32) -> i32`. The synthetic input uses bit 0
for drive activity and bit 1 for the floppy motor. The first example returns
bit 0. The second inverts the two low bits. The numeric result never drives
physical pins. Run `python3 examples.py DIRECTORY` from this folder to generate
the examples. The destination directory must already exist.

The interpreter accepts the exact header in `vm.c`, one function with no
extra locals, `local.get 0`, `i32.const` from 0 to 63, `i32.add`, `i32.sub`,
`i32.and`, `i32.or`, `i32.xor`, a non-nested `loop` with no result, `br 0`
with an empty stack, and `end`. Limits are 128 bytes per file, eight stack
values and 64 instructions per invocation. There are no imports, linear
memory, pointers or system calls. General C or Rust compiler output will
usually exceed this subset.

## Reproduce the Pi 4 experiment

In a disposable build tree, add `vm.c`, `native.c`, `pi4.c` and `vm.h` to
`machine/arm`. Link all three sources into `Emu68.elf`. On core 2 call
`m1_service()` after `bm_led_service()` in the service loop. Keep the updater
idle. Only this experiment expects both modules under `amiga/config` on
the data partition. Read them back for verification and compare their
contents before removal. The built-in web interface exposes this directory.
Keep production plugin loading separate from it.

After ten seconds the benchmark loads each file once. About 50 times per
second it makes 16 calls per implementation. Look for `[M1]` log entries.
The columns are disk, flip and native flip. Calculate nanoseconds per call
as ticks × 10⁹ / Hz / calls. Max16 is the longest batch of 16 calls in timer
ticks. Measurement stops after 1,500 batches. The native reference is
linked into the kernel. No native program is loaded from the card.

Four 30-second DEV1 windows on the Pi 4 established the idle criteria before
evaluation. Require 49.9–50.1 FPS on average, zero skipped frames, no frame
gap over 21 ms and zero wrong results. The combined computation budget is
100 µs per batch. Sum the individual maxima for a conservative estimate.
Measure SD reads separately. Game performance needs a separate test.

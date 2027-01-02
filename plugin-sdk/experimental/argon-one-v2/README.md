# Argon ONE V2 fan example

The same Wasm policy ran in a simulator and in a
[physical Pi 4B fan trial](../../../docs/plugins/ARGON_V2.md).
The commands below run on the development computer. Keep both packages
there. The regular Pi4000 firmware cannot run them and the preview
correctly rejects these private profiles.

From the repository root, run the following command with Python 3.9 or
later and a C11 compiler available as `cc`.

```sh
bash tools/tests/plugins/scheduling.sh
bash tools/tests/plugins/pi4_fan.sh
```

The first test builds the two package files in a temporary directory, validates
them, checks every input in the interpreter and runs ten simulated timer
samples. The second test exercises the board adapter with simulated
registers and a firmware mailbox. To inspect the files separately, choose an existing output
directory and pass its path to the generator from the repository root.

```sh
python3 -B plugin-sdk/experimental/argon-one-v2/build.py /path/to/output
```

The generator creates `org.example.argon-one-v2/` there and refuses to
replace an existing folder. Use a separate output directory and add
`--trial` to build the [bench manifest](trial.ini). It has a different
profile and requires its own review. The default `sim.fan.v1` files
retain their original behavior.

## What belongs to the package

[plugin.ini](plugin.ini) requests a temperature reading and a fan setting.
[build.py](build.py) compiles the hysteresis rule into a small Wasm module.
The example uses `hysteresis(boost_at=60, hold_from=55)`. Starting at
59 °C keeps the lower level. Reaching 60 °C switches to boost. Cooling
back to 59 °C keeps boost on until the reading falls below 55 °C.
These are test values. Verify thermal behavior separately on the actual case.

## What the simulation supplies

The [test adapter](../../../tools/tests/plugins/argon.c) supplies one
sample per simulated second. The input holds a whole Celsius value capped
at 63 in bits 0–5 and the last confirmed boost flag in bit 6. The only
accepted results are 0 and 64. The adapter maps these to 30% and 100%.
A missing sample requests 100% in the simulation. An unsuccessful write
gets one retry. A second failure stops the instance and leaves the resource
reserved until cleanup is confirmed. A failed transfer gives no evidence
of the physical fan speed.

The reservation uses I²C bus 1 at `0x1A`, following the
[manufacturer's command reference](https://github.com/Argon40Tech/Argon-ONE-i2c-Codes).
The module receives no raw bus access. An address alone cannot establish
the model. The simulator makes no electrical changes.

## What ran on the Pi

The [private trial adapter](../../../tools/tests/plugins/argon_trial.c)
requires explicit activation on a verified Pi 4B. After a short fixed
pattern, the Wasm module selected between 40% and 100% using live sensor
data. The bench harness alone handled the final return to rest after
three cool samples. This is a one-shot test for a specific setup.
Persistent regulation, automatic case identification, the button, power
control, Pi 5 and V3 remain outside the example.

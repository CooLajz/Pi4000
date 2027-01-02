# Argon ONE V2 fan simulation

This is the first hardware example planned for Pi 4. The example runs
against a simulated temperature sensor and bus. Keep the package on the
development computer. Stock Pi4000 cannot run it and the preview correctly
rejects the separate `sim.fan.v1` profile.

From the repository root, run the following command with Python 3.9 or
later and a C11 compiler available as `cc`.

```sh
bash tools/tests/plugins/scheduling.sh
```

The test builds the two package files in a temporary directory, validates
them, checks every input in the interpreter and runs ten simulated timer
samples. To inspect the files separately, choose an existing output
directory and pass its path to the generator from the repository root.

```sh
python3 -B plugin-sdk/experimental/argon-one-v2/build.py /path/to/output
```

The generator creates `org.example.argon-one-v2/` there and refuses to
replace an existing folder.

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

The simulated reservation uses I²C bus 1 at `0x1A`, following the
[manufacturer's command reference](https://github.com/Argon40Tech/Argon-ONE-i2c-Codes).
The module receives no raw bus access. The test neither probes for the case
nor sends commands. An address alone cannot establish the model. Detection,
fan handover on stop, the button and power control require independent
board tests. Pi 5 and V3 are outside this example.

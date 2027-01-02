# Pi4000 plugin SDK preview

Build a drive activity indicator on your computer. The simulator supplies the
input signals and prints the output. The regular Pi4000 firmware does not yet
load these packages. Keep the examples on your computer.

## Try it

Run these commands from the repository root with Python 3.9 or later and
a C11 compiler available as `cc`. The preview needs no external Python packages
or Raspberry Pi toolchain.

```sh
python3 plugin-sdk/preview.py new org.example.monitor --source both
python3 plugin-sdk/preview.py check org.example.monitor
python3 plugin-sdk/preview.py simulate org.example.monitor
```

- `new` creates a folder containing a description in `plugin.ini` and a program
  in `plugin.wasm`. Pick a unique ID such as `org.example.panel`. The parent
  directory must exist. The tool refuses to overwrite an existing package.
- `check` validates the manifest, service versions and program instructions
  without running the module. For an unavailable required service, it reports
  the service name, requested version and line number.
- `simulate` grants access to the available synthetic inputs for this run
  only. The numbers represent indicator states. No GPIO pins are involved.

```text
drive=0 motor=0 -> 0
drive=1 motor=0 -> 1
drive=0 motor=1 -> 2
drive=1 motor=1 -> 3
```

Use `--source drive` to monitor drive activity including CD, `--source motor`
for the floppy motor, or `--source both` for both signals. A result of 2 means
only the second indicator is on. The motor can run without a disk write.
A file named `disabled.flag` alongside the package folders blocks simulation.
You can still use `check` to diagnose the packages.

For a separate experiment with temperature and a stateful output, see the
[Argon ONE V2 fan simulation](experimental/argon-one-v2/README.md).
It uses a dedicated test adapter and the same restricted Wasm interpreter.

## Make the motor signal optional

The program defines what the plugin does. The manifest declares what it
needs. Keep the program from the two-signal example. In the file
`org.example.monitor/plugin.ini`, move the motor requirement into its own
`[optional]` section.

```ini
[plugin]
format=1
id=org.example.monitor
name=Activity Monitor
version=0.1.0
profile=wasm.tick.v1
api=1.0

[requires]
drives.activity=1.0

[optional]
floppy.motor=1.0
```

Change just `floppy.motor=1.0` to `floppy.motor=2.0` and run `check` and
`simulate` again. The simulator reports `unavailable`. The drive indicator
still works and the outputs are 0, 1, 0, 1. Remove the `[optional]` header
to make the same service required. The check now fails. Restore the example
before continuing.

## Guidelines for developers and AI assistants

1. Request the lowest version of each service that supplies the required
   behavior. The simulator provides `drives.activity` and `floppy.motor`,
   both at 1.0. Omit firmware and board versions from the manifest.
2. Use `[requires]` for services essential to the plugin. For each optional
   service, document and test the behavior when it is unavailable. The
   example leaves the indicator off when its signal is invalid.
3. For custom computations, see the [generator](preview.py) and the
   [restricted Wasm profile](experimental/m1/README.md). In `tick(i32) -> i32`,
   bits 0 and 1 carry drive and motor states. Bits 4 and 5 indicate whether
   the corresponding state is valid. An invalid state bit is cleared.
4. Only use documented services. If a signal is missing, describe its
   intended meaning, units, validity and expected output. GPIO, displays,
   menus and persistent settings are on the [roadmap](../docs/plugins/PLAN.md).
5. Check and simulate the package. The tool uses the same C implementation
   as the [compatibility tests](../tools/tests/plugins/run.sh). This preview
   requires the project source tree. A standalone SDK is planned.

See [compatibility rules](../docs/plugins/COMPATIBILITY.md) for precise
limits, version negotiation and upgrade behavior, and the
[discovery tests](../docs/plugins/M2.md) for the read-only card experiment.

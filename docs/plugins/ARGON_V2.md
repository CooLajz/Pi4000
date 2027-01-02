# Argon ONE V2 on Raspberry Pi 4B

The fan responded to the first physical trial. A Pi 4B in a manually
identified Argon ONE V2 ran a 62-second sequence, including 30 seconds
under Wasm control. The operator heard the fan. The controller acknowledged
five writes. No RPM measurement was available.

This was a disposable Pi4000 2.08 FAN1 IPF4 build based on upstream
`f1e087a`, the local paired development transport, IPF4 and the fork's FAT
reader. [Board support](../../machine/arm/plugins/pi4_board.c) and the
[BSC1 adapter](../../machine/arm/plugins/pi4_i2c.c) are at `70099a5`.
The [trial](../../tools/tests/plugins/argon_trial.c) and
[package](../../plugin-sdk/experimental/argon-one-v2/README.md) are at
`ad91335`. The normal build has no hook for this code.

## Physical observations

The operator reported a likely stationary fan before the test. The
development client checked the running image and requested a read-only
inspection. The first sample was 43.779 °C. Both bus lines were high,
both pins were inputs and the controller was disabled and idle. An
explicit second action repeated the inspection and started the sequence.

| Elapsed time | Source of the request | Duty acknowledged |
|---|---|---:|
| 0 s | Initial spin-up | 100% |
| 10 s | Lower test level | 40% |
| 22 s | Second high interval | 100% |
| 32 s | First Wasm evaluation with the real temperature | 40% |
| 62 s | End of trial after consecutive cool readings | 0% |

The test harness sampled the SoC 32 times. The development client observed
41.831–44.753 °C across the samples it retrieved. The final sample was
42.805 °C. The Wasm module ran 15 times at two-second intervals and
selected the lower level throughout. Repeated values caused no additional
bus traffic. The high-temperature transition was tested on the host. The
physical Pi did not reach that threshold. These readings do not establish
cooling performance under load.

The final status confirmed the request to stop the fan, completion of
the owner's cleanup, both pins back in input mode, both lines high and
the controller idle. The paired client then restored DEV1 IPF4 and
verified a different boot ID, the original SHA-256, the running version
and no pending activation. Automatic regulation ended with the trial.

## Boundaries of the experiment

- **Explicit selection.** The operator identified the case. A board
  revision identifies the Pi only. No address scan or automatic case
  detection took place. Do not select a case solely by an I²C response.
- **Inventory.** On core 2 after LED and joystick initialization, verify
  the [Pi 4B revision](https://www.raspberrypi.com/documentation/computers/raspberry-pi.html#raspberry-pi-revision-codes)
  and both MMU translations. Check serial, LED and joystick reservations,
  GPIO 2 and 3 pin modes, line levels and BSC1 state. Reject any conflict.
  The inventory covers this trial's bus. It is not a full board database.
- **Policy.** The two files were built outside the kernel and embedded
  in the disposable image. The private `trial.fan.v1` manifest and the
  simulation use the same Wasm program. Review and reserve both targets.
  Read the SoC temperature using the existing firmware mailbox lock and
  a private buffer. Skip lock contention. During regulation, map the
  module's two results to 40% and 100%. The physical trial uses a higher
  lower level than the 30% simulation.
- **Transfers.** The trusted harness accepts only the selected bus, the
  [Argon address](https://github.com/Argon40Tech/Argon-ONE-i2c-Codes) and
  the three duty values shown above. Zero is restricted to the final
  cool handover. The module has no access to raw bytes, addresses, GPIO
  or power commands. The [BCM2711 BSC1 controller](https://pip-assets.raspberrypi.com/categories/545-raspberry-pi-4-model-b/documents/RP-008248-DS-1-bcm2711-peripherals.pdf#page=25)
  performs one byte per job. Check completion and errors on subsequent
  service passes. Apply a 50 ms job deadline and keep the bus reserved
  if a transfer cannot be confirmed stopped.
- **Handover.** Test timing runs on the Pi independently of the client.
  A missing reading, current throttle flag or invalid policy result
  requests full cooling and ends the trial. A failed transfer leaves
  the actual state unknown. At normal completion, request 0% only after
  three consecutive readings below 55 °C, otherwise request 100%.
  This rule reflects the reported initial state of this test setup.
  A general installation needs an explicit fallback for a previously
  running fan. The trial cannot read or restore an unknown PWM value.
  Shutdown mid-transfer and controller faults were exercised with mocks.

## Repeatable checks

Run `bash tools/tests/plugins/pi4_fan.sh` from the repository root.
The [host test](../../tools/tests/plugins/pi4_fan.c) supplies a fake
mailbox and register bank to the same adapter and trial. It covers the
wrong board, missing address mapping, occupied pins, changed pin modes,
a stuck line, a busy bus, temperature thresholds, sensor failures, NACK,
clock stretching, incomplete transfers, cancellation and timeouts.
The optimized and ASan/UBSan builds passed on the Mac.

For board reproduction, use the trial fixture generator with `--trial`
and embed the resulting `argon_fixture.h` only in a dedicated bench
build. A trusted controller must call `fan_inspect` before an explicitly
requested `fan_start`, then service `fan_step` on core 2 with monotonic
milliseconds. Keep one zero-initialized instance for the entire boot.
The private deployment transport and boot images are excluded from the
fork. Remove the trial translation units and the temporary service call
to omit hardware support.

## Before enabling an installed package

Test a reviewed package from the data partition with a separate host
fallback, user-selected cooling settings and a repeatable handover.
Measure on a warm Pi under emulator load and verify recovery on restart
and loss of the sensor. Keep the case button, power removal, Pi 5 and
Argon ONE V3 outside the fan trial.

## Controller update after the trial

The merge at `3bdb09f` incorporates the controller mapping changes in
`9c220a4` and the four-player adapter in `b6c07f4`. The GPIO joystick
pin parser and driver were unchanged. The real fan trial used the
preceding base.

The six [branch checks](README.md) passed from a clean archive, as did
the LED, Copper jump and configuration tests. The Mac also passed
`test_v209_joy4`, `test_pi4_gpio_joy`, `test_pi4_gpio_joy_one`,
`test_v208_gpiopins`, `test_v208_gpiopins_rp1`, `test_pi4_usb_pad`,
`test_bt_joy4` and `test_v170_padset`. The first USB test link failed
on the optional `kprintf` symbol. The successful host run supplied a
no-op logger for it. No firmware source needed a workaround.

Following the [existing Mac procedure](M2.md#upstream-integration),
the regular kernel sizes were 6,914,080 bytes for Pi 3, 6,787,104 for
Pi 4 and 6,778,912 for Pi 500. The linked images excluded the plugin
host and I²C adapter. Existing build warnings remain. These images
were not installed on a board.

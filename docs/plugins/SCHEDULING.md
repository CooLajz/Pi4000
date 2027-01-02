# Reservations, service queues and shutdown

The [owner](../../machine/arm/plugins/dispatch.h) is a private experiment
before M3. It runs on one service core with a fixed inventory and a
monotonic millisecond clock. Only the test builds link it. Installed
packages gain no new services. The existing manifest, approval comparison
and `wasm.tick.v1` input layout are unchanged.

## From review to an active instance

1. The trusted adapter supplies the board's available pins, occupied pins,
   canonical controller routes and resources held by the kernel. Include
   built-in indicators, serial, joysticks and multiplexed pins. Use stable
   controller indices even if two users name the same bus differently.
2. Resolve a package and its [target selections](COMPATIBILITY.md#resource-approval-experiment).
   Build the claim table in manifest order from those same targets. Keep
   the binding and digest alive through cleanup. A change of physical
   route must invalidate the target generation before any further use.
   The plugin cannot supply a claim table or an approval mask.
3. After review, `p4_open` grants a fresh session and checks
   [all approved claims](../../machine/arm/plugins/reserve.c) together.
   A conflict identifies the requested service and its owner. No partial
   reservation survives. A service such as a sensor snapshot may have
   no exclusive claim and still needs permission.
4. Initialize only after acquiring the group. Use `p4_ready` after
   successful initialization. Call `p4_stop` on any failure, including
   an interrupted initialization. Reserve the entire group until cleanup
   of every partially initialized component is confirmed.

| Resource | Conflict rule |
|---|---|
| GPIO input or output | Claim the pin exclusively, including its alternate uses. |
| I²C | Share the controller pins. Reserve the seven-bit address on that controller. |
| SPI | Share the controller pins. Reserve a separate chip-select GPIO. |
| TCP listener | Reserve the local port across all addresses in this experiment. |

Kernel-owned controllers without a shared queue must mark their pins
occupied. The current mask represents GPIO 0–31. The Pi 4 fixture offers
only 2–27 and reserves additional pins for synthetic system users.
The inventory is fixed during the run. Connecting it to actual settings
and reconciling changes in the kernel were outside this first test.
The [later Pi 4B trial](ARGON_V2.md) checks the real LED and joystick
configuration before using GPIO 2 and 3.

## Bounded work

The owner supports eight slots, each with four waiting requests and
one active operation. A trusted service validates values, selects the
queue policy and supplies a deadline of 1–5000 ms from submission.
Ordered work stays in FIFO order. Only an adjacent pending state update
for the same service can be replaced. A full queue returns `P4_FULL` to
that client. The owner tracks peak depth, replacements, rejections due
to capacity, cancellations and expiry for the lifetime of the instance.

Each `p4_poll` checks grants and expiry, then returns at most one action.
The adapter must start work without blocking. Split long transfers into
bounded operations and submit each separately. Each bus has its own
round-robin cursor and permits one active transaction. A busy bus leaves
unrelated queues runnable. A request at the head of a plugin's own queue
can delay later work from that plugin.

Report the original session and ticket to `p4_complete` once the driver
has finished, including after cancellation or failure. A true return
allows delivery of the driver's result, including errors. A false return
forbids delivery. Session and ticket counters refuse to wrap. A stale
completion cannot release a newer transfer or reach a restarted plugin.

## Stopping an instance

- Stop requests bypass the FIFO. `p4_stop` revokes the grant immediately,
  rejects new submissions and discards waiting work. The adapter must
  stop delivering timer and event callbacks at this point.
- Expired queued requests are discarded. An active timeout stops the
  instance. Loss of an optional grant cancels only the affected work.
  Loss of a required grant or a changed package stops the instance.
- `P4_CANCEL_IO` asks the adapter to abort once. Keep the active bus
  locked until completion. `P4_CLEANUP` follows only after all active
  work for that instance has settled. Remove subscriptions and timers,
  close handles and put outputs into their agreed state. Any necessary
  bus access during recovery must use the controller owner.
- Only a positive `p4_closed` confirmation releases the group. After
  250 ms without confirmation, or on reported cleanup failure, the
  instance enters `P4_HELD`. Keep conflicting resources unavailable.
  A late confirmation can finish cleanup. Without one, report the
  failure and require recovery.
- `p4_stop_all` also blocks new instances. `p4_stopped` becomes true
  only after every instance closes. An idle poll alone proves nothing
  about pending cancellation. Storage synchronization and permission
  to cut power are [separate requirements](PLAN.md#separate-poweroff-sequencing-fix).

## Verification

Run `bash tools/tests/plugins/scheduling.sh` from the repository root.
The [scheduler tests](../../tools/tests/plugins/scheduling.c) use simulated
time. Both optimized and AddressSanitizer/UndefinedBehaviorSanitizer
builds passed on macOS at `fcacb72` with the owner from `f50213c`.

| Scenario | Observation |
|---|---|
| Overlap, initialization failure, retry | A conflicting second claim left the first available. Failed initialization held both pins until cleanup succeeded. |
| Two I²C devices plus a busy SPI client | A single shared cursor initially favored slot zero. Independent bus cursors alternated the two devices for all 32 rounds. |
| Saturated WebDAV client | One outstanding response and four queued operations blocked a sixth submission. The LED, display and fan each completed 100 jobs while it stalled. |
| Shutdown during that response | One cancellation, no false completion at the 250 ms deadline and no port reuse before cleanup. |
| Revocation and restart | Changed optional and required grants, a changed digest, a stale ticket and an old session all prevented delivery. |
| [Argon ONE V2](../../plugin-sdk/experimental/argon-one-v2/README.md) | All 128 inputs matched the hysteresis rule. Ten samples exercised a missing reading, one successful retry and a persistent failure. |

The four-client scenario schedules work items. It does not implement
WebDAV or display packets. The separate [package and volume test](COMPATIBILITY.md#resource-approval-experiment)
exercises discovery, a chunked read and volume replacement. The fan test
executes generated Wasm. A second check in Node's WebAssembly engine
agreed on all 128 inputs.

The later [host integration test](../../tools/tests/plugins/resources.c)
in `bash tools/tests/plugins/discovery.sh` uses all four discovered
packages with the scheduler. On both RAM-backed FAT32 and exFAT, the
volume changed while a response awaited delivery and the next read was
queued. Both were cancelled. The old session caused zero reads or writes
on the replacement volume. The listener stayed reserved until cleanup.
The three other clients finished work and then stopped normally.

### Pi 4 trial

The disposable 2.08 M2Q IPF4 development image included upstream
`1f172c0`, the development transport, the IPF4 changes and this branch's
FAT reader. The [one-shot harness](../../tools/tests/plugins/scheduling_pi4.c)
ran on core 2 after startup. It used the same C checks and the exact
two files generated by [the fixture](../../tools/tests/plugins/argon_fixture.py),
embedded in the test image. Both suites returned zero on the big-endian
AArch64 build. The test did not install a package on the card, open a
socket or operate any pins, buses or power controls.

| One run at 54 MHz counter frequency | Ticks | Elapsed |
|---|---:|---:|
| Entire scheduling suite, including 300 peer completions | 21,835 | 404.35 µs |
| Entire fan suite, including parsing, validation and 128 inputs | 3,621 | 67.06 µs |

`sizeof(p4_dispatch)` was 4,432 bytes on both platforms. This includes
eight clients, queues, grants, the board inventory and claims. It excludes
live bindings, the Wasm interpreter, adapter buffers and stack. These
single-run timings measure whole synthetic suites. Service latency under
emulator load and the cost of real transfers remain unmeasured.

After rollback the paired client verified a new boot ID, the original
DEV1 IPF4 boot digest, the running version and no pending activation.
The regular build contains no scheduler hook. To omit the experiment
from a test build, remove its extra translation units and the temporary
core 2 call.

### Upstream configuration changes

The later merge at `ba6cba6` includes the upstream F11 save and
configuration switch changes from `f1e087a`. The five [branch checks](README.md),
LED checks and all four Copper jump cases passed on the Mac.
The updated `test_configs.c` also passed. The first link failed on
the optional `bm_log_flush` symbol. The disposable macOS test used
a no-op definition for that symbol and dead stripping. It exercises
configuration handling only. The firmware sources were unchanged.

Clean regular kernel builds used the [same cross-build procedure](M2.md#upstream-integration).
Pi 3 produced 6,905,888 bytes, Pi 4 produced 6,783,008 bytes and Pi 500
produced 6,774,816 bytes. All three linked without the interpreter,
service owner or test hooks. Existing build warnings remain. The updater
and VERSION match upstream. The [FAN1 board trial](ARGON_V2.md) later
ran on this base. It did not exercise the F11 save dialog on the board.

When adding F11 support, recheck all targets on configuration switches.
Saving a named configuration must never copy an approval to a different
physical selection. Changes that require a restart must use the same
shutdown checks as other restarts.

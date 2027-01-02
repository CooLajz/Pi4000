# Pi4000 external plugins – development plan

**Status** — M1, M2 and the interrupted discovery trial ran on a physical
Pi 4 using Pi4000 2.08 at `61cb092`. The [service owner and fan simulation](SCHEDULING.md)
also ran on the Pi 4 with upstream `1f172c0`. The branch includes the
[F11 changes at `f1e087a`](SCHEDULING.md#upstream-configuration-changes),
tested on the host, in regular builds and in the first
[physical Argon ONE V2 fan trial](ARGON_V2.md). The subsequent
[controller update](ARGON_V2.md#controller-update-after-the-trial)
at `b6c07f4` passed the host checks and regular builds. Review the
[M1 measurements](M1.md), [M2 discovery and Pi 4 results](M2.md),
[compatibility policy](COMPATIBILITY.md) and [SDK preview](../../plugin-sdk/README.md).
The regular build still excludes the plugin host. The public SDK and fork
update channel are pending.

**Goal** — users add hardware support by copying a package to the data
partition. Developers should need only the public SDK, examples and a test
environment. A device using available services should require no kernel
changes or rebuild.

**Next step** — take the [Pi 4B fan trial](ARGON_V2.md) from an embedded
fixture to a reviewed external package. Keep control disabled until
explicit selection. Define the fallback for a previously running fan,
test handover during restart and measure real temperature transitions
under load before offering persistent regulation.
Complete the four behavior simulations in section 6, including a slow
[WebDAV](#webdav-reference-package) client. Preserve the limited M1 profile.
Measure the emulator under
load before closing M1 and M2. A controlled restart with a stop marker
passed on the board. A cold start after removing power remains unverified.
Direct deployment from a development computer covers test builds. The
deferred M4 update channel does not block M2 or M3.

## 1. Keep changes small and easy to adopt

1. Base each series on a clean upstream revision. Record the base commit,
   scope, measurements, limits and removal procedure for each milestone.
2. Keep host code in `machine/arm/plugins/`, public tools in `plugin-sdk/`
   and documentation in `docs/plugins/`. Follow upstream style, build and
   licensing rules. Write all plugin project material in English.
3. Reuse existing interfaces before adding hooks. Limit edits in upstream
   files to essential adapter calls or passing an existing value. Avoid
   broad conditionals, copied drivers, formatting churn and unrelated fixes.
4. Plugins must have no access to private emulator symbols, registers or
   internal structures. Keep accessory brands, addresses, protocols, fan
   curves and artwork out of the kernel.
5. Preserve a build without plugin support. An enabled host with no packages
   should add no F11 entry, reserved pins, network activity or regular
   peripheral polling. Measure the idle cost.
6. Keep foreign code, allocations, lock waits, logging and network calls out
   of timing-sensitive paths. Event processing must keep the emulated CPU,
   sound, display and storage responsive.
7. Give each commit one purpose. Separate dependency imports, integration,
   interfaces, drivers and fork changes. Preserve shared branch history.
8. For each edit to an upstream file, record the reason, alternatives,
   data owner, idle cost and regression test. The first example is the
   [standalone FAT fix](M2.md#why-the-fat-reader-changed). Before proposing
   a patch, remove unnecessary edits and review the full upstream diff.
9. Follow the [compatibility rules](COMPATIBILITY.md). Test the same old
   package bytes and previous grants after every upstream merge. Investigate
   failures before delivery. Preserve the reference fixtures.

## 2. Branches, synchronization and upstream review

| Branch | Purpose |
|---|---|
| `upstream/main` | Author's reference history |
| `origin/main` | Clean mirror advanced only by fast-forward |
| `origin/plugins` | Long-running integration branch for generic interfaces, SDK and tests |
| `feature/plugin-*` | Short-lived work on a milestone |
| `fix/*` | Standalone Pi4000 fixes |
| `plugin-edition` | Future downstream branch for edition branding and the fork's update channel |

Fetch both remotes and inspect divergence. Investigate any failure to
fast-forward main before continuing. Test each new upstream base on a
temporary branch. Move changes from upstream through `plugins` to
`plugin-edition` in that direction only. Repeat builds, tests and the diff
review after each merge. Keep edition updates out of the generic branch
and avoid hidden dependencies on unrelated work.

Prepare each pull request from current upstream main with only the relevant
commits. Omit this internal plan, [fork rules](README.md), the fork workflow
`.github/workflows/plugin-compatibility.yml`, any catalog, edition branding,
version numbers specific to the fork and its update URL. Build from a clean
checkout without local artifacts. Under [CONTRIBUTING.md](../../CONTRIBUTING.md),
discuss large changes with the author in an issue before submitting a
series. Agree on scope and ordering. The fork experiment carries no upstream
endorsement.

### Pre-handoff checks

```sh
git fetch --no-tags upstream main
git status --short --branch
git log --oneline upstream/main..HEAD
git diff --stat upstream/main...HEAD
git diff --check upstream/main...HEAD
git diff upstream/main...HEAD -- machine/arm/bm_update.c scripts/make-update.sh VERSION
bash plugin-sdk/experimental/m1/test.sh
bash tools/tests/plugins/run.sh
bash tools/tests/fat/directory.sh
bash tools/tests/plugins/discovery.sh
bash tools/tests/plugins/scheduling.sh
bash tools/tests/plugins/pi4_fan.sh
```

The updater and VERSION diff should be empty. Include newly added files
and any upstream changes since the common ancestor in the review.

## 3. Boundaries between emulator, host and package

| Integration point to review | Proposed scope | Verification |
|---|---|---|
| Kernel build | One option, a source list and a no-op adapter when disabled | Both variants for targets 3, 4 and 500 |
| `machine/Emu68/src/aarch64/start.c` | Initialize after storage becomes available and service bounded work | Core 2 time and disk latency |
| `machine/arm/bm_fat.h` | Use existing directory and file reads through the storage owner | FAT32, exFAT, missing and corrupt files |
| `machine/arm/bm_net.c`, `bm_fat_usb.h` | Evaluate restricted request handling and read-only access to selected folders | Slow clients, occupied ports, media swaps and active images |
| `machine/arm/aga_hvs.c` | One F11 entry and generic controls | Unchanged menu with no packages, long text and navigation |
| `machine/arm/bm_led.c`, `aga_glue.c` | Reuse signal sources independently of LED pin allocation | Verify with all physical LEDs disabled |
| `machine/arm/bm_cfg.c`, `bm_sd.c`, `bm_xhci.c` | Distinguish shutdown requests from confirmed storage completion | Failure, reboot, update and power-off |

Inspect these points before deciding which files need changes. The host
owns lifecycle, queues, budgets and permissions. Adapters access resources
on a plugin's behalf. Each device lives in a separate package. The menu on
core 3 reads a consistent snapshot and queues changes. Never run plugins or
write the card while rendering.

## 4. Program format and execution

M1 compared a bounded interpreter and a trusted native reference for
big-endian AArch64. [The results](M1.md) support using restricted Wasm
for M2. Before selecting a public profile, compare program size, RAM, load
and execution times, tool requirements, licenses, termination of faulty
code and portability across boards. Verify bare-metal availability,
alignment and byte order.

- Check memory bounds, forbidden imports, instruction budgets and infinite
  loops. Limit time spent in host services too.
- Native code requires relocation, entry-point, ABI and instruction/data
  cache checks. A native module shares the kernel address space. A timer
  and a permissions list cannot safely stop it. Keep native experiments
  restricted to trusted code and document their limits.
- For simple LED or button mappings, evaluate a declarative option backed
  by the same services. Keep a test of loading real external code.
- Ship one programmable format initially. Record the evidence, trade-offs
  and reasons for declining alternatives. Avoid maintaining multiple
  independent execution engines.

## 5. Packaging, activation and recovery

The proposed layout on the data partition is as follows.

```text
amiga/plugins/<id>/plugin.ini
amiga/plugins/<id>/plugin.wasm
amiga/plugins/disabled.flag
```

The optional stop marker belongs alongside the package directories.
Keep the runnable manifest and exercise in the [SDK guide](../../plugin-sdk/README.md).
Before adding `settings.ini` or `lang/<language>.ini`, define how approval
covers their contents. Keep user-owned settings outside the package at
`amiga/dat/plugins/<id>/config.ini` so they survive replacement.

1. **Discovery.** Check limits, file sizes, directory identity, case-insensitive
   collisions, path separators, versions and available services before
   loading code. Run no program while scanning.
2. **Approval.** New plugins start disabled. Display the origin, version and
   requested resources. Bind consent to specific content and resources.
   Request new consent when the package changes or privileges expand.
3. **Detection.** Check the board and available resources first. Avoid bulk
   bus probing and speculative control writes. Hide absent devices from the
   main menu while keeping the reason visible in diagnostics.
4. **Activation.** Reserve resources as a group, initialize and subscribe.
   Undo partial allocations on failure.
5. **Operation.** Dispatch only subscribed events and timers. Track time,
   peak memory, queue overflow and the last error.
6. **Deactivation.** Stop new requests, cancel timers and subscriptions,
   finish in-flight operations and release pins. If safe unloading cannot
   be guaranteed, apply the change at restart and say so in the menu.
7. **Recovery.** Check `amiga/plugins/disabled.flag` before reading any
   package, including after a crash before F11 opens. Verify removal of a
   bad package, rollback and preservation of settings.

## 6. Modular SDK and Amiga data

Each service has an ID, version and availability query. An unavailable
required function blocks activation with an explanation. Optional functions
can be absent. Keep firmware, API, package and settings versions independent.
Define units, validity, sample time, memory ownership and reset behavior for
each value. Distinguish an unknown value from zero.

| Service | Initial testable scope | Independent extensions |
|---|---|---|
| System | Board, version, monotonic clock, timer, log | Temperature, frequency and network state |
| Amiga | Power, filter, aggregate drive activity and floppy motor | DF0–DF3, medium, track, read/write, separate HDD and CD |
| Events | Initial snapshot, changes, reset and shutdown | Video, FPS, AGA/RTG, memory, audio and input |
| Hardware | Reservations, temperature, constrained fan output and a GPIO fixture | GPIO input, PWM, general I²C, SPI, UART and board-specific USB |
| Network | Optional UDP service | TCP, authenticated HTTP requests, bounded response streaming and controlled inter-plugin data sharing |
| User interface | F11, toggle, number, pin selector and test | Submenus, translations, dependencies and diagnostics |
| Storage | Bounded settings for the plugin's own ID | Quotas, export and recovery, separate grants for volume discovery, directory listings and chunked reads |
| Control | Read-only Amiga state initially | Separate grants for pause, media, restart and power-off requests |

In base 2.08, `bm_hd_last_req` represents combined drive and CD activity.
`frf_floppy_lit()` reflects the floppy motor. Neither identifies a specific
drive, transfer direction or track. Read the CIA filter state before PWM
conversion. Expose more detailed events only after validating their source.

Bound each queue. Coalesce repeated activity and capture short pulses with
a last-activity time or counter. Request a fresh snapshot after lost changes.
Keep critical shutdown transitions out of lossy queues. Limit the number of
messages and the time spent on each service pass.

### Before stabilizing the first API

Before M3, simulate all four use cases from section 7 with the same package
manager, permission model and settings. Substitute simulated devices, clients
and volumes. Record results before promising public compatibility.

| Example | What the interface must support |
|---|---|
| Indicator LED | Bind a signal, select an available pin and choose polarity without hand-writing Wasm instructions |
| Display | Select several fields in the menu, receive a first snapshot, capture short pulses, limit refresh rate and recover after disconnect |
| Fan | Retain state across calls, use a timer and hysteresis, handle a missing sensor, denied reservation and transfer failure |
| WebDAV | Handle an incoming request, list an approved folder, stream a large file with bounded memory and cancel on disconnect or removal |

Check simultaneous operation and removal of one plugin while the others
continue. Authors should work with service names and SDK types. Keep bit
positions, internal layouts and binary editing out of routine authoring.
The M2 profile covers only part of these requirements. If state or a general
message transport is needed, revise the profile and adapter before release
while keeping common package and service checks independent.

## 7. Shared resources, safe shutdown and reference packages

The resource manager must account for devices already owned by Pi4000.
Review [GPIO joysticks](../GPIO_ATARI.md), [LEDs](../LEDS.md), serial I/O,
pin multiplexing and RP1 differences on Pi 5. Reserve the pin and its mode,
the bus and address for I²C, or the controller and chip select for SPI.
Serialize shared bus access with a timeout. Report the owner of any conflict
before changing the electrical mode. Test conflicts with the kernel and
two other plugins plus cleanup after failure.

The [first service owner](SCHEDULING.md) covers an explicit inventory,
per-instance FIFO queues, independent bus scheduling, cancellation and
confirmed cleanup. The inventory and service operations are simulated.
Connect real owners through adapters and retain the same conflict tests.

### Separate PowerOFF sequencing fix

At the base revision, `bm_cfg.c` sets `off_state = 2` before `bm_log_flush()`.
That state is enough for `aga_hvs.c` to show the disconnect prompt. Only
afterwards does `bm_pi_poweroff()` in `bm_sd.c` call `sd_last_flush()` and
`bm_usb_last_sync()`. Neither returns a success confirmation. A timeout
while waiting for the SD lock can skip synchronization.

- Keep this correction separate from plugin support. First test delayed
  and failed synchronization with logging on and off and writes on SD
  and USB.
- Stop new writes on a shutdown request. Give plugins a bounded opportunity
  to finish before closing log and network services. Confirm completion
  for every active storage device and propagate all errors.
- Only after success display the disconnect prompt and allow a single
  previously approved power-controller action. Perform no further writes,
  including logs. On a timeout or error, explain the failure, withhold
  the safe-to-disconnect message and block automatic power removal.
- Distinguish shutdown, restart, configuration change and firmware update.
  Verify that a reboot or OTA never triggers power removal. Keep power
  control unavailable until the sequence is verified on hardware.

### Reference packages

1. **Argon ONE V2.** Make the Pi 4 fan the first physical accessory.
   The [Wasm simulation](../../plugin-sdk/experimental/argon-one-v2/README.md)
   covers hysteresis, missing readings and transfer failure. The first
   [physical trial](ARGON_V2.md) used manual case selection. Verify cooling
   during startup, stop, errors and restart before enabling regular use.
   Keep fan commands separate from power commands. Address `0x1A`
   alone cannot identify the device. Test the button and actual power
   removal separately. Pi 5 and V3 require independent protocol and
   firmware validation. Keep the production Home Assistant device out of
   testing.
2. **External LED.** Keep one drive-activity output as a simple SDK and
   GPIO test fixture. Add power, floppy motor, polarity and pulse duration.
   Let users select an available pin and test it in F11. Preserve the
   existing built-in LED configuration.
3. **Waveshare.** For the network display example, send only state and
   changes. Test reconnects and packet loss. Keep emulation responsive
   when the display is slow or disconnected. Exclude inbound control
   commands from this example.
4. **WebDAV.** Exercise a stateful service that needs both networking and
   file access. Simulate it before M3. Defer a live server to a separate
   trial after the interface and resource limits have been measured.

### WebDAV reference package

The user selects a folder on the data partition or an attached FAT32 or
exFAT USB volume in F11 and connects from Finder. Start with read-only
browsing and downloads. The current [USB support](../USB-STICK.md) exposes
one volume for file reads. The ability to update sectors inside an HDF
does not grant permission to modify the USB filesystem.

Keep WebDAV methods and XML in the package. Evaluate a separate, versioned
profile for stateful requests. Preserve the limits and behavior of
`wasm.tick.v1` and keep its existing fixtures unchanged. Reuse the same
package validation, review, revocation and emergency stop for both profiles.
These are design requirements. The preview SDK offers no server or file
access to plugin code today.

- **Host responsibilities.** Own the listener, TLS, authentication, session
  limits and filesystem operations. Deliver bounded requests and short-lived
  handles. Grant a specific endpoint, volume, folder and operation separately.
  Keep the service off until approved. Never pass raw sectors, kernel
  pointers, credentials or unrestricted paths to a plugin.
- **Storage boundaries.** Resolve paths inside the approved root. Exclude
  boot files, secrets, packages, private settings and mounted disk images.
  Invalidate handles when a volume is ejected, unplugged or replaced, even
  when the next volume has the same label. Cancel outstanding work on
  revocation, restart, shutdown or update.
- **Pre-M3 simulation.** Exercise discovery, `OPTIONS`, `PROPFIND` at depths
  0 and 1, `HEAD` and `GET`. Reject writes, out-of-root paths, malformed and
  oversized requests. Test denied grants, a busy port, a slow reader, a
  dropped connection, a partial directory read and USB replacement mid-read.
  Verify that no stale handle can read the replacement volume.
- **Acceptance.** Stream a file larger than the memory budget while the
  LED, display and fan examples run. Record peak memory, queue depth, service
  time, disk latency and frame and audio impact. Verify timely cancellation,
  release of every handle and port, and continued operation of the other
  examples. Test the live implementation separately with Finder over HTTPS
  and concurrent access through the built-in web interface and SMB.
- **Future writes.** Require a separate design and grant for SD uploads.
  Prove conflict detection, safe replacement, full-volume handling and
  recovery from an interrupted transfer before enabling writes. General
  USB writes require independent support in the storage driver.

## 8. Documentation for users, developers and AI assistants

Deliver the following under `plugin-sdk/` with the first usable API.

- `README.md` and `QUICKSTART.md` covering installation, F11, replacement,
  backups, removal, emergency startup and a concrete LED test.
- `API_REFERENCE.md`, `EVENTS.md`, `HARDWARE.md` and `SETTINGS.md` listing
  types, examples, units, limits, errors and supported boards. Document
  what each build and API version actually provides.
- `AI_INSTRUCTIONS.md` explaining requirement analysis, service selection,
  templates, builds, validation and testing. Never guess missing functions.
  For unavailable services, explain the limitation and propose an API
  extension without reaching into emulator internals.
- A template, a minimal hardware-free example, an external LED example
  and the Pi 4 fan example. Provide tools for scaffolding, building,
  validating and simulating events.
  Test the exact examples shown in the guide.
- A clean SDK exercise without kernel sources. A developer or AI assistant
  should create a plugin with two optional pins, build it, detect a conflict
  and simulate events. Record everything that needed an external lookup and
  add that information to the guide.

## 9. Updates from the fork's GitHub releases

This work belongs only to `plugin-edition`. Preserve the explicit
F11 → System → Update action and confirmation before installation. Select
GitHub Releases for `CooLajz/Pi4000` at edition build time. The generic
branch retains the author's update source.

- In `bm_update.c`, validate the channel, tag, package name and origin.
  The current parser accepts two numeric components and skips prereleases.
  Before adopting a label such as `2.08-p3`, compare base versions and edition
  revisions separately. Test p9 → p10, a changed base, equal versions,
  foreign tags, downgrade, missing ZIP and empty release lists. Never
  silently substitute a different channel.
- Before the first package, inspect actual distributed versions,
  `scripts/update-base/from.txt` and `scripts/make-update.sh`. The 1.93 value
  in the baseline describes upstream. Derive edition support from its own
  releases. Preserve required migrations and retain them if uncertain.
  Only introduce temporary test-data conversions on request. Remove them
  before public release.
- Preserve SHA-256 verification, read-back, recovery after interruption and
  rollback. Test clean installation, skipped releases, incompatible settings
  without overwriting them, a full card and a corrupt ZIP. Leave user
  packages and their data intact.
- Moving to the edition initially needs a separate installation. Check
  the active `kernel=` in `config.txt`. The updater replaces standard
  images and leaves the kernel selection unchanged. With a custom name,
  the previous kernel may still boot. Verify the running version, channel
  and configuration after restart.
- Initially limit automation to builds, tests and draft releases. Check
  sources, licenses, archive contents and exclusion of private material
  before distribution. Package updates and a catalog are separate proposals.

## 10. Milestones and acceptance criteria

Record each milestone's commit, method, observed result and remaining risks.
Update status only with evidence.

- [x] **M0 – foundation.** Separate branch based on upstream, plan, working
  rules and integration map.
- [ ] **M1 – measurements and technology selection.** The [first trial](M1.md)
  and Wasm selection for M2 are complete. Full comparisons against stock,
  an empty host and loaded configurations are pending.
- [ ] **M2 – minimal path on Pi 4.** [The trial](M2.md) ran two external
  packages under one kernel with manifest checks, timer dispatch, logging,
  activation control and an emergency rescan. No physical pin access.
  A [separate board trial](M2.md#interrupted-discovery-on-pi-4) interrupted
  discovery and verified a fresh startup with the stop marker present.
  A full power cycle and the comparison under load remain open.
- [ ] **Before M3 – four reference simulations.** Record the results for
  the LED, Waveshare display, Argon ONE fan and WebDAV service together.
  Their shared [permission exercise](COMPATIBILITY.md#resource-approval-experiment)
  covers a volume swap, changed settings and requests after revocation.
  The [scheduling trial](SCHEDULING.md#verification) covers a stalled
  response, simultaneous jobs and fan behavior. Finish the protocol,
  signal, disconnect and load tests before committing to an API.
- [ ] **M3 – first public fork interface.** F11, persistent settings, signal
  subscriptions, a simulator and a standalone SDK. Start with the Argon
  ONE V2 fan on Pi 4 and keep the LED example for simple mappings.
  Replace plugins without replacing the kernel. Verify conflicts, cooling
  handover and deactivation.
- [ ] **M4 – extended edition trial.** Update between two test releases
  from the fork and roll back. Record upstream merges and keep edition OTA
  edits separate from the generic code.
- [ ] **M5 – more devices.** Extend services in response to concrete use
  cases. Test wider I²C support, safe shutdown and UDP independently. Give
  each interface tests and documentation. Run the read-only WebDAV trial
  separately once the host can enforce its resource and permission limits.
- [ ] **M6 – demonstration and handoff.** Provide a stability record,
  performance comparison, installation demonstration, board matrix,
  upstream discussion and a series of small buildable, testable patches.

### Required comparison before closing a milestone

On the same board with the same card, settings and workload compare stock,
support compiled out, an empty manager, an active LED and a loaded queue.
Set tolerances and time budgets using repeated baseline runs before
evaluation. Record image size, free and peak RAM, startup time, frame times
including outliers, audio dropouts, I/O latency, dropped messages and plugin
service time. Check repeated activation and deactivation, configuration
switches, games with disk access, extended use and fault recovery. Investigate
any regressions before closing the milestone.

Use the [build guide](../BUILDING.md), `tools/tests/run_led_test.sh` and
`tools/tests/update/` as appropriate. Separate results from the host, QEMU
and physical boards. Mark untested combinations explicitly.

| Stage | Base and environment | Evidence | Open items |
|---|---|---|---|
| M0 | `61cb092`, source review | This plan and branch rules | Technology choice and measurements at the time |
| M1 | `e9a1e56`, Pi 4 DEV1 IPF4, M1 IPF4 and Mac | [Measurements and decision](M1.md) | Load matrix, RAM, audio, startup time and I/O |
| M2 part 1 | `8a08555`, Mac and Pi 4 object builds | [Compatibility](COMPATIBILITY.md), [SDK guide](../../plugin-sdk/README.md) | Standalone SDK and persistence |
| M2 part 2 | `74c4076`, `79eb6c6`, `ee1a268`, `ab7e694`, Mac and Pi 4 M2 IPF4 | [Directory tests, physical trial and rollback](M2.md) | Further recovery checks below |
| M2 recovery | `4eb5c7d`, Mac and Pi 4 M2R IPF4 | [Interrupted scan, startup block and return to review](M2.md#interrupted-discovery-on-pi-4) | Full power cycle and loaded measurements |
| Upstream integration | `1f172c0` merged in `fb65da3` | [Regression checks and three regular kernel builds](M2.md#upstream-integration) | Board tests used the earlier base |
| Before M3 | `f17514b`, Mac and Cortex-A72 object checks | [Four packages, resource selection and stale requests](COMPATIBILITY.md#resource-approval-experiment) | Live volume and device changes |
| Before M3 | `f50213c`, `fcacb72`, Mac and Pi 4 M2Q IPF4 | [Reservations, queues, shutdown and Argon ONE V2 simulation](SCHEDULING.md#verification) | Live inventory, real fan, protocols and load tests |
| Upstream integration | `f1e087a` merged in `ba6cba6` | [F11 configuration regression and regular builds](SCHEDULING.md#upstream-configuration-changes) | Physical F11 dialog check |
| Before M3 | `70099a5`, `ad91335`, Mac and Pi 4B FAN1 IPF4 | [Physical Argon ONE V2 fan control and rollback](ARGON_V2.md) | External loading, warm-board thresholds, fallback and restart |
| Upstream integration | `b6c07f4` merged in `3bdb09f` | [Controller and GPIO regressions, regular builds](ARGON_V2.md#controller-update-after-the-trial) | Physical fan trial predates this merge |

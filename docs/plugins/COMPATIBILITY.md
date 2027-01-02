# Pi4000 plugin compatibility

**M2 working policy** — routine firmware updates should keep existing
plugins usable without a rebuild, a replacement download or a settings
reset. Test this with the exact bytes of an earlier package.

When this policy was written, upstream releases through 2.08 and the fork's
releases contained no previously distributed interface for these plugins.
M1 and M2 are experiments. The 1.0 labels in the examples exercise the
policy. Before the first public release, review the actual distribution
history again and list the supported versions. Internal builds alone do
not establish a compatibility obligation.

## What stays stable

| Field | Role during an update |
|---|---|
| Firmware version | Diagnostics only. A change to the Pi4000 version alone has no effect on admission. |
| `id` | Persistent identity and settings key. The display name may change. |
| `version` | Plugin release number in `x.y.z` form. It grants no permissions and implies no host requirements. |
| `format` | Manifest grammar and package files. The reader must explicitly support this format. |
| `profile` | Execution model, supported instructions, inputs, outputs and resource limits. |
| `api` | Minimum host interface version in the requested major series. |
| `[requires]` and `[optional]` | Minimum version of each individual service. Services evolve independently. |
| `config` | Schema version for this plugin's settings. Omit it for a stateless package with no saved settings. |

Compare numeric components. A 1.9 request accepts 1.9 and 1.10. A host
offering only 2.0 cannot satisfy it. A host can provide both major series
through separate adapters. Advertise one adapter per profile and API major
with the highest minor version actually supported. Each adapter has its own
service catalog. Resolve the whole package against a single adapter.

- Within a major series, preserve all previous meanings when adding features.
  This includes units, byte order, validity, error handling, permissions,
  data lifetimes and reset behavior. Floppy motor activity and writes need
  separate signals.
- Isolate a change to an individual measurement in its service. Use a new
  profile for a changed binary interface. Keep an adapter for each supported
  version. If an old behavior cannot be reproduced faithfully, report it as
  unavailable. Never substitute a different measurement under an existing ID.
- Preserve the minimum resource guarantees of a supported profile. For a
  necessary safety exception, publish the reason, affected versions and
  recovery procedure.
- Before retiring support, publish the replacement, last supported release,
  effect on settings and rollback instructions. Retain the original package
  tests throughout the support period. Neither a firmware version change
  nor an upstream merge justifies dropping an adapter.

## Minimize changes to upstream

When upstream changes an internal source, update its mapping to a service.
Reuse existing data. The emulator supplies a snapshot or a short event.
The manager owns adapter selection, access, budgets and lifecycle. Device
protocols, presentation and device-specific knowledge belong in packages.

Use named services with a documented data representation. Keep C structures,
pointers, internal table indices, register addresses and private functions
inside the host. A change to their layout must leave plugin inputs unchanged.
Document each new service's type, units, validity, sample time, overflow
behavior and maximum cost. Add an example and a test for unavailable service.
Share the same compatibility logic between the SDK and the device host.

## Decisions for a single package

| Situation | Result |
|---|---|
| A newer host still provides the requested interface | The same package keeps its approved inputs. |
| Missing required service or incompatible service version | Block activation. Identify the service, version and line in diagnostics. |
| Missing optional service or grant | Keep running with that input marked invalid. |
| A new host provides a previously missing service | Keep it inaccessible until explicitly granted. |
| New package or changed content | Require review even if the ID and version are unchanged. |
| Unknown format, unsupported profile or API major, invalid code | Reject this package. Other valid candidates can still be used. |
| Instruction budget exhausted | Stop the affected instance and discard its output. |
| Newer settings or missing upgrade path | Stop before any write to the settings file. |

Inspection executes no plugin code. Consent covers exact content. For format
1, hash the concatenation of the ASCII string `Pi4000/package/1`, one zero
byte, the original manifest bytes, one zero byte and the original Wasm bytes
with SHA-256. Even a comment change alters the digest. The digest cannot
authenticate the publisher. M2 stores grants only in memory. Grant bits
follow declaration order in that exact manifest. Only available services
can be granted. Run a private copy of the validated instructions.

Before persisting consent, define a versioned record, revocation, checks for
specific resources and conflict handling. A grant for one pin must never
authorize a different pin after a settings change. Cover every future file
that affects behavior or the approval prompt in its package format. Reject
incomplete reads and all colliding candidates before activation. Check
emergency disable before reading package contents.

### Resource approval experiment

The [host experiment](../../machine/arm/plugins/access.h) introduced at
`f17514b` adds a second check after the existing package and service
review. It is an in-memory prototype. The public manifest, the original
approval record and the inputs to `wasm.tick.v1` remain unchanged.

1. The host resolves each setting into an object and a generation.
   The host must allocate fresh generations when a volume changes or an
   object identifier is reused. Zero means unavailable. A volume label,
   path, port or pin number alone cannot identify the approved resource.
2. One service owner issues a new session for every approval. Requests
   capture that session when queued. Drain outstanding work before
   discarding the owner. The session counter refuses to wrap.
3. Before each operation, including each transfer chunk, the owner
   checks the session, package digest, available services and selected
   targets. Keep the selection stable until the operation completes.
   The service must check its own bit in the resulting mask.
4. Losing a required target returns the package to review. Changing an
   optional target removes only its permission. Restoring the previous
   setting does not grant it again. A late request from an old session
   cannot use or revoke a newer approval.

Run `bash tools/tests/plugins/discovery.sh` to exercise the
[four-package scenario](../../tools/tests/plugins/resources.c) on RAM-backed
FAT32 and exFAT. The real scanner, manifest parser, resolver and Wasm
interpreter are used. A test-only profile and the existing echo module
make the granted mask observable. The preview adapter rejects this profile.
No new permissions are available to installed plugins.

| Simulated client | Check |
|---|---|
| LED | Selecting another pin invalidates the grant. |
| Display | A lost optional signal stays unavailable until approved again. |
| Fan | An unavailable bus target blocks activation. |
| WebDAV | Listing alone cannot authorize reading. Changing a listener or root requires review. |

The test interleaves all four clients during a 64 KiB transfer in 128
chunks. A second transfer starts before replacing the RAM volume with a
fresh one containing different bytes at the same path. The old request
causes no block reads even after a new approval. A newly opened request
reads the replacement bytes. Revoking the file service leaves the other
three clients operational. Both optimized and ASan/UBSan builds passed.

With GCC 15.2.Rel1 at `-O2` for big-endian Cortex-A72, the approval record
occupied 304 bytes per instance, a selection 256 bytes, and the shared
session counter 8 bytes. These are object sizes, excluding queues, buffers
and stack usage. The mock owner supplies identities and generations.
The [service owner trial](SCHEDULING.md) adds reservations, queue limits
and cancellation on a synthetic board. A [Pi 4B bench trial](ARGON_V2.md)
exercised a real I²C reservation. Persistent settings, USB detach detection,
protocol handling and performance under load still need separate tests.

## Settings and rollback

Store settings separately from the installation. Use the current schema
on first installation. Distinguish an absent file from an I/O failure and
an unsupported schema. The resolver accepts an existing schema number.
Zero means the file is known to be absent. A match can proceed. A mismatch
returns a reason without changing data. M2 has no settings reader or
migration, so the trial host declines packages declaring a settings schema.

Before enabling writes, validate the entire file, write a separate copy,
verify it and retain a way to restore the last working package and settings
pair after power loss. Test direct upgrades from every supported version,
full media, corrupt files and downgrade. Never let an older plugin replace a
newer schema with defaults. Remove internal-only migration code before the
first public release.

## Current prototype limits

- Format 1 reads `plugin.ini` and `plugin.wasm`. Other package files are
  ignored. See the [SDK guide](../../plugin-sdk/README.md) for a tested example.
- The manifest limit is 2,048 bytes. Each line allows 127 bytes excluding
  the line ending. The reader accepts LF, CRLF and an optional leading UTF-8
  BOM. It trims surrounding spaces and tabs, skips empty lines and accepts
  whole-line comments starting with `#` or `;`. The first section must be
  `[plugin]`. Both service sections are optional. Unknown header fields,
  unknown sections and duplicate declarations are errors.
- Match the ID against its folder ignoring ASCII case. A manifest ID has
  at least two dot-separated labels using lowercase ASCII letters, digits
  and internal hyphens. The name `disabled.flag` is reserved. The ID and
  printable ASCII display name each allow 63 bytes. UI localization remains
  open.
- Profile and service names allow 31 bytes. A package can declare up to
  16 services. Numeric components are decimal integers from 0 to 65,535
  without leading zeros. API and service majors and the settings schema
  must be positive.
- Profile `wasm.tick.v1` uses the [M1 limits](M1.md) of 128 program bytes,
  eight stack values and 64 instructions per call. Bits 0 and 1 carry
  drive and motor state. Bits 4 and 5 indicate validity. Other input bits
  are zero. Stateful drivers, additional signals and bulk data transfers
  require a broader profile and cost measurements before the SDK is stable.

## Checks before merging and releasing

Run the [branch checks](README.md) before merging. The
[reference package](../../tools/tests/plugins/v1.h) contains fixed bytes
and a prior approval. Never regenerate it with the SDK under test. Add
separate fixtures for later supported versions. Starting with the first
release, also keep distributed packages, stored settings and recorded
expected behavior for all supported transitions.

On the Mac, revision `8a08555` passed optimized, ASan and UBSan tests.
The same package ran on a 1.0 host, a simulated 1.10 host alongside major 2,
and back on 1.0. Tests cover service reordering, a host with only major 2,
permission changes, incompatible settings, budget exhaustion and 40,960
manifest mutations or truncations. A disposable build with deliberately
swapped drive and motor inputs failed the regression test as intended.

GCC 15.2.Rel1 at `-O2` for big-endian Cortex-A72 reported 2,083 bytes for
the parser, 929 for compatibility and 1,017 for the adapter. These figures
include text and constants in individual objects at that revision. They
exclude the M1 interpreter and `bm_crypto`. See [M2](M2.md) for the later
card discovery and trial implementation.

# Working on the Pi4000 plugins branch

Read the [development plan](PLAN.md), [compatibility rules](COMPATIBILITY.md)
and [upstream contribution guidelines](../../CONTRIBUTING.md) before making
changes. To build an example, start with the [SDK guide](../../plugin-sdk/README.md).
This page belongs to the fork.

- Start with the next outstanding step of the agreed milestone. The plan
  alone does not authorize releases, SD card changes, issues or pull requests.
- Keep the `plugins` branch portable to upstream. Edition branding, version
  numbering and changes to the update channel belong on `plugin-edition`.
- Keep device-specific code outside the kernel. Account for every edit to
  an upstream file. Leave unrelated code and formatting untouched.
- Write guides, examples, diagnostics, test reports and project notes in
  English. Update the SDK, examples, documentation and tests together when
  an interface changes. Record evidence and open questions in the plan.
- Before a merge and after importing upstream changes, run the commands
  below. Keep existing reference packages unchanged. Add fixtures for new
  profiles. The [fork workflow](../../.github/workflows/plugin-compatibility.yml)
  checks `plugins`, `feature/plugin-*` and pull requests targeting `plugins`.
- Report host tests, emulation and physical board results separately.
  Record failed and missing checks. A timer, LED or menu state alone can
  never authorize a power cut.
- Review the file list before committing. Exclude user media, disk images,
  logs and local test data.

```sh
bash plugin-sdk/experimental/m1/test.sh
bash tools/tests/plugins/run.sh
bash tools/tests/fat/directory.sh
bash tools/tests/plugins/discovery.sh
bash tools/tests/plugins/scheduling.sh
bash tools/tests/plugins/pi4_fan.sh
```

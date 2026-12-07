# WORK-000128: Project sdkconfig: an isolated candidate build with the audit's library items, for the board to judge

**Test-Run:** 20261206T200248-3551138
**Status:** needs-review
**Type:** REFACTOR
**Request:** requests/processing/2026-12-06-owner-2026-12-06-answering-the-req-chat-20261206-007.md
**Requirements:** SOT-STO-003
**Decision:** ADR-000225
**Evidence:** VER-000132

## Scope

The owner decided on 2026-12-06 to rebuild the framework's ESP-IDF libraries with a project
sdkconfig (audit 16.8), each item to be kept only when the coordinator's board figures show its
gain and no loss. This record is the first part: how the rebuild works in the installed
platform, a candidate firmware built without touching the repository's build or the shared
PlatformIO directory, each setting verified in the build's own files, and the board steps
written down. Measuring on the board and adopting an item are the request's next part; the
request stays open for them, and the default environment `cyd-i2c100` builds exactly as before.

## Implementation

- `docs/decisions/ADR-000225-project-sdkconfig-candidate-build-isolated.md` (and its line in
  `docs/decisions/decisions.txt`): what pioarduino's `custom_sdkconfig` does in platform
  55.03.313 (the rebuilt libraries are copied into the installed package
  `framework-arduinoespressif32-libs`; the project's `CMakeLists.txt`, here the desktop build, is
  deleted; every other environment then deletes and downloads the Arduino packages), why the
  candidate is therefore built from a shadow project with a private copy of the PlatformIO
  directory, the seven items, what the rebuild changes beside them, and that an item is adopted
  only on the board's figures.
- `firmware/sdk_build.py` (new): `items`, `stock`, `build [--items ...]`, `report`, `check`. It
  writes the environment `cyd-i2c100-sdk` into the shadow project's `platformio.ini` only,
  refuses to run when the private directory or the shadow project is not apart from the shared
  directory and the repository, checks after every build that the shared Arduino packages and
  the repository's root are unchanged, and compares each wanted setting with the generated
  `sdkconfig` and with the `sdkconfig.h` the firmware was compiled with.
- Item `fat-sector` needs the definition `_MAX_SS=512` in both compile passes: Arduino 3.3.13's
  SD library tests that name, which FatFs no longer defines, and otherwise reads a field FatFs
  lacks when it is built for 512-byte sectors only.
- Images built from 097e104 (the firmware sources of master) and from b8bb25d, in
  `build/sdk/out/<commit>/`: `stock`, `none` (the rebuild with the framework's values) and `all`.
  `all` of 097e104 was built a second time from an empty shadow project with the final tool:
  the same configuration and section sizes, 81 bytes of build time and checksums apart.
- Result for 097e104, stock against all (bytes): `firmware.bin` 2,190,464 / 2,203,984; code in
  RAM 94,403 / 73,763; static RAM 81,884 / 79,647; `sizeof(FATFS)` 4,152 / 564; `sizeof(FIL)`
  4,136 / 40; lwIP's socket table 320 / 80; the TCP window constant 5,760 / 2,920; boot loader
  and partition table identical. Every wanted setting is in `sdkconfig` and `sdkconfig.h`.
- Found on the way: the rebuild compiles PSRAM support out and starts the CPU at 240 MHz (both
  from the board definition), and its C code gets unwind tables through the project's
  `-fexceptions` (61,248 bytes more flash; `EXTRA_CFLAGS` does not help, the project's flag
  comes later on the command line). Written into the ADR.
- `docs/audits/memory-pipeline-audit.md` 16.10: the static figures, each item's expected effect
  (estimates, marked), what could break and how the board would show it, the board steps with
  the ordinary firmware's figures to compare with, and an empty results table.
- `docs/BUILD_AND_TEST.md` "Candidate build with a project sdkconfig": the commands, the
  output files, the flash command for the application only, and the warning against
  `custom_sdkconfig` in the repository's `platformio.ini`.

## Tests

- `firmware/tests/test_sdk_build.py` (new, 21 cases, run by the `sot_firmware` suite): the
  item table and the generated environment; the repository's `platformio.ini` has no
  environment that rebuilds the libraries; settings read from `sdkconfig` and `sdkconfig.h`;
  the isolation checks, the scrubbed environment, the shadow project from a commit and from
  the working tree, the refusals, and the check that nothing outside changed, on a temporary
  git repository. They build nothing.
- The candidate builds themselves are the tool's own verification: exit 0 means built, every
  setting as wanted, the repository and the shared packages untouched. Outputs copied into
  the evidence directory.
- t2 in private trees (`build/req018-debug`, firmware in `build/req018-pio`): run
  20261206T200248-3551138, PASS (the affected scope: the process checks and `sot_firmware`,
  which runs the firmware tools' tests and builds the default firmware).

## Regression impact and documentation

- The device's firmware, `platformio.ini`, the default environment and the desktop build are
  unchanged; nothing in the repository's build refers to the tool.
- The shared PlatformIO packages have the same fingerprint before and after all builds
  (`sdk_build.py check`).
- `build/sdk` (git-ignored, about 6 GB) belongs to the installed platform: delete it after a
  platform update.
- Documentation: ADR-000225, `docs/BUILD_AND_TEST.md`, audit 16.10.

## Escalation 2026-12-06

Reason: waiting for the coordinator's board figures. The candidate is built and each setting is
verified in the build, but whether an item gives its gain without a loss can only be read on
the real board, which this session may not touch; and the default firmware changes only when
the owner's measurements accept an item.

Evidence: VER-000132 (build figures); `docs/audits/memory-pipeline-audit.md` 16.10 (the board
steps, the ordinary firmware's figures, the empty results table).

What is needed: the board steps of audit 16.10 with `build/sdk/out/097e104/all/firmware.bin`
(and `none` or single items where a step fails), the figures written into 16.10's results
table, and for each item: kept or dropped.

Options once the figures are in: (A) no item is worth it: the tool stays as a record, the
request is closed with that result; (B) some items are kept: decide how the device's firmware
is then built (through `firmware/sdk_build.py`, or the PlatformIO project moved out of the
repository's root; ADR-000225 item 5), with its own decision record, and update SOT-STO-003
and the audit's figures in the same change.

## Traceability

REQ-CHAT-20261206-007 -> SOT-STO-003 -> WORK-000128 -> evidence (pending)

## Transitions

- 2026-12-07T00:56:30.041583+00:00 created in active by agent-dev-20261206185613-2a7eae
- 2026-12-07T01:05:28.418183+00:00 active -> needs-review by agent-dev-20261206185613-2a7eae: Waiting for the coordinator's board figures: the candidate firmware (project sdkconfig, seven items) is built and verified in the build; each item is kept only when the board shows its gain and no loss (audit 16.10)

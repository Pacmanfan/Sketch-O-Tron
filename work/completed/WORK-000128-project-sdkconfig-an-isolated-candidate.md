# WORK-000128: Project sdkconfig: an isolated candidate build with the audit's library items, for the board to judge

**Test-Run:** 20261206T200248-3551138
**Test-Run:** 20261208T220804-3578509
**Test-Run:** 20261207T002717-1132870
**Test-Run:** 20261206T213042-4029370
**Status:** completed
**Type:** REFACTOR
**Request:** requests/processing/2026-12-06-owner-2026-12-06-answering-the-req-chat-20261206-007.md
**Requirements:** SOT-STO-003
**Decision:** ADR-000225
**Evidence:** VER-000132, VER-000136, VER-000144, VER-000154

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

## Second part: the board round of the image `all` (2026-12-06)

The coordinating session ran the ordinary firmware and the candidate `all`, both built from
1f7d8ff, through the same round on the board (`tmp/memtest/sdkround.sh`: `devtool.py boot`,
`audit167.py`, `audit167w.py`, `qrcheck.py`, `looksnew.py`) and handed over the logs. This
session did not touch the board. It read the eight logs and the start-up logs and wrote:

- `docs/audits/memory-pipeline-audit.md` 16.10, "Results": the round's figures side by side
  (start-up, idle, the card's mount, the access point on, off and cycled, the status page, an
  upload and a Lines conversion twice, the phone screen, ten Pattern and Crosshatch
  conversions, the task stacks), what they say, a table of what is measured and what is open,
  and the items' table with the board figure each item has. "Kept" stays undecided for every
  item: that is the owner's, after a drawing.
- In short, ordinary to `all`: free heap 103,360 to 114,012 at idle and 67,604 to 79,472 with
  the access point on; the card's mount 20,204 to 3,564; with the card mounted after an upload
  43,844 to 72,492 free and 15,348 to 59,380 for the largest block; the phone's Lines
  conversion at full size instead of from a reduced picture; esp_timer used at most 848 of
  4,096 B and sys_evt 1,144 of 3,584 B; no restart, no failed allocation, nothing refused.
- The coordinator's question, answered in 16.10: the Crosshatch paths differ between the two
  firmwares by design. The plan stage sizes its stroke batches, its ink map and its route
  search from the memory that is free when it starts (`limits.workMemory` in
  `core/application/app.cpp`; `orderBatch`, `inkCellFor`, `wayCells`, `tileCap`), as
  `docs/IMAGE_PROCESSING.md` and `docs/KNOWN_LIMITATIONS.md` say. The strokes are the same in
  number in every pair, Pattern is identical, and on the host 49 of 72 combinations of
  algorithm and style give another number of path points when only the working memory is
  changed. The wording of SOT-IMG-004 ("identical image and settings always give identical
  results") does not carry that exception: written down for the owner, outside this work.
- Two observations written into 16.10 for a decision elsewhere: the plan stage of Celtic Knot
  Crosshatch took 4,727 ms on the ordinary firmware and 7,064 ms on the candidate (the routes
  differ, so the cause is not separated; the scratch files of that stage are on the internal
  store, not on the card, and the rebuilt libraries are configured for a flash frequency of
  40 MHz where the shipped ones have 80 MHz, which ADR-000225 described wrongly and now
  states; an image with every item but `fat-cache` is built for a comparison); and the
  phone-screen check's page request got no answer on 1f7d8ff with
  either firmware, where 097e104 answered (a reading of AsyncTCP's `begin()` and lwIP's bind
  rule that fits the three runs is given as an estimate, for a request of its own).
- `docs/decisions/ADR-000225-project-sdkconfig-candidate-build-isolated.md`, item 5 and the new
  section "Item 5": a proposal with four options for how an accepted configuration becomes the
  device's build (A: through `firmware/sdk_build.py`; B: the PlatformIO project out of the
  repository's root; C: a prebuilt library package; D: none), what each changes and what is
  known about each, and a proposed order. Status of the record unchanged; nothing adopted.
- Builds for this part, all under `build/sdk` (the repository and the shared packages
  unchanged after each, `sdk_build.py check`): the ordinary image of 1f7d8ff
  (`sdk_build.py stock`: the same size as the image the coordinator flashed, 70 bytes of build
  time and checksums apart), the report of `all` against it, the image with every item but
  `fat-cache`, and three trials of option C (the plain environment against the rebuilt
  package: the third links, with two flags removed).
- No file of the firmware, of `platformio.ini` or of the tool changed in this part.

Tests of this part: documents and evidence only, so the affected scope of t2 is the process
and documentation audits and the `sot_firmware` suite; the run is linked above. The board's
measurements are the coordinating session's and are recorded as such in the evidence.

## Escalation 2026-12-06

Reason: waiting for the owner's drawing test and decision. The first reason this work was
parked for (the coordinator's board figures) is answered: the image with all seven items
passed one round on the board with the gains of audit 16.10 and no failure. What a round
without the machine cannot show is a drawing: the job file is read from the card while the
motors run, and the candidate reads it without a buffer per file. The machine moves, so the
owner must be there. And which items are kept, and how the device's firmware is then built,
are the owner's decisions (ADR-000225, items 4 and 5). Until then the default environment and
the device's firmware stay the ordinary ones.

Evidence: VER-000132 (the builds); VER-000136 (the board round: the eight logs, the two
start-up logs, the side-by-side list, the build reports of 1f7d8ff);
`docs/audits/memory-pipeline-audit.md` 16.10; ADR-000225 "Item 5".

What is needed from the owner:

1. A drawing on the candidate (`build/sdk/out/1f7d8ff/all/firmware.bin`, written at 0x10000;
   `docs/BUILD_AND_TEST.md` "Candidate build with a project sdkconfig"), from a job on the card,
   with `api GET /diagnostics` read afterwards (motion: `queue_low_water`,
   `queue_near_underruns`) beside the same drawing on the ordinary firmware. Also open and
   worth doing in the same sitting: a real phone on the phone screen.
2. Which items are kept: all seven; all but `fat-cache` (image built) if the drawing stutters;
   or none.
3. How the device's firmware is then built: option A, B, C or D of ADR-000225 "Item 5"
   (proposed: A with its three additions).

Options: (A) the drawing is clean and items are kept: a request of its own makes the chosen
build the device's, with SOT-STO-003, the audit's figures and the documents changed in the
same change; this request is then completed. (B) the drawing is disturbed: repeat it with the
image without `fat-cache`; if it is clean, keep the other six the same way. (C) no item is
kept: the tool and the figures stay as a record and the request is closed with that result.

## Third part (2026-12-07): the owner's decision on item 5, and its three additions

The owner, 2026-12-06, on the coordinator's item "4. Library rebuild: one
drawing on the candidate with you there, then your choice of how to adopt
it. I recommend the separate build tool with a guard against flashing the
wrong libraries": "4 - library rebuild - go with your suggestions". That is
ADR-000225 item 5, option A, with the three additions proposed there. The
additions are built; no item is adopted, and the candidate is not the
device's firmware until one drawing on it with the owner present.

- `firmware/src/library_set.h` (new): the name and the constant of the
  libraries an image was compiled for, from its `sdkconfig.h`.
  `firmware/src/main.cpp`: the `ready:` line ends with `libraries <name>`;
  console `libs`.
- `firmware/device_libraries.txt` (new): the one name the device's firmware
  is to have; `stock`.
- `firmware/devtool.py`: `boot` ends with the comparison line
  (`libraries_named`, `accepted_libraries`, `library_check`).
- `firmware/sdk_build.py`: `upload` (`upload_command`,
  `only_the_application`, `cmd_upload`), `check_image` at the end of
  `build`, `stock` and `report` and before an upload, `read_accepted`,
  `build --items accepted`, `library_name`, `library_marker`,
  `image_markers`.
- Tests: `firmware/tests/test_sdk_build.py` (`Libraries`, `Image`,
  `Upload`: 24 cases), `firmware/tests/test_devtool.py` (`Libraries`: 5
  cases); run by `sot_firmware`.
- Documents: ADR-000225 (item 5 decided), `docs/BUILD_AND_TEST.md`
  (candidate build), `docs/requirements/sketch_o_tron.md` SOT-DIAG-002,
  `docs/audits/memory-pipeline-audit.md` 16.10's last paragraph.
- Not changed, on purpose: `AGENTS.md` ("Deployment"), `platformio.ini`,
  the default environment. They change, with SOT-STO-003, when a set is
  accepted. Nothing was run on the board: the upload command was exercised
  with `--dry-run` and in its tests only.

## Fourth part (2026-12-08): the owner adopts the set `all`

The owner, 2026-12-08, to the coordinator's question "should the rebuilt
libraries become the device's official firmware (REQ-CHAT-20261206-007)?
... I recommend adopting it. Say 'adopt' and I'll record it.": **"adopt"**.
The same day, before it: "phone tests went well." (recorded in WORK-000133).
The three things the escalation asked of the owner are answered: a drawing
on the candidate (the owner's own), which items (all seven, as a set), and
how the device's firmware is built (option A, decided on 2026-12-06).

**What the decision rests on** (ADR-000225, "Adoption"):

- The owner's drawing of Elephant on the board with the image
  e7822196... (REQ-CHAT-20261206-014's last code, libraries `all`):
  job-0053, 10,741 points, completed. Read afterwards by the coordinator,
  22.3 h after the board's start (`board-2026-12-08-after-the-owners-drawing.log`
  in this part's evidence): motion queue never below 26 of 32, no
  near-underrun, no failed allocation, lowest free heap since the start
  56,248 bytes. It was not drawn beside the same drawing on the ordinary
  firmware, as the escalation had proposed, and the owner was not asked how
  it looked; the owner was told so before deciding.
- The owner's phone tests: no log; that they ran on this image is the
  coordinator's inference from what the board held.
- Today's ten conversions in five fresh starts with `all` for
  REQ-CHAT-20261206-013 (VER-000153), and audit 16.10's round.

**Changed.**

- `firmware/device_libraries.txt`: `all` (was `stock`), with the record of
  the decision in its heading.
- Tests that held `stock` hold `all`: `firmware/tests/test_sdk_build.py`
  (`test_the_devices_libraries_are_the_set_the_owner_accepted`, which also
  checks that the name means all seven items) and
  `firmware/tests/test_devtool.py`
  (`test_the_accepted_set_comes_from_the_repositorys_file`,
  `test_boot_ends_with_the_line`: a board with the shipped libraries is now
  the one warned about).
- `firmware/sdk_build.py`: one line of its description. No behaviour of the
  tool changed.
- Documents: ADR-000225 (status, "Adoption"), `docs/decisions/decisions.txt`,
  SOT-STO-003 (`docs/requirements/sketch_o_tron.md`),
  `docs/BUILD_AND_TEST.md` (the section is now "The device's firmware:
  libraries built with a project sdkconfig"), `README.md` (quick start),
  `docs/audits/memory-pipeline-audit.md` 16.10, `docs/KNOWN_LIMITATIONS.md`
  (three places that said the shipped libraries were the device's).
- Not changed: `platformio.ini`, the default environment, any firmware
  source. `AGENTS.md` "Deployment" still names `pio run -t upload`: it is a
  protected artifact, and its new wording is proposed in
  REQ-AUTO-20261208-002 for the owner's review.

**Run for this part** (host only; the board was not contacted):

- `python3 -m unittest discover -s firmware/tests`: 84 cases, OK.
- `python3 firmware/sdk_build.py build --source worktree --items accepted`:
  builds the variant `all` (2,226,336 bytes, 84.9 % of the application
  partition; "settings: every one as wanted"; the image names `all`).
  **The first of three tries failed**: `pio run` ended with exit 1 after
  9 s and no error text in its log (62 compile lines, then "FAILED"); the
  tool said so and exited 1. The second try (with `--verbose`) and the
  third built. The cause was not found; two other builds were running on
  the PC at the time.
- `python3 firmware/sdk_build.py upload --source worktree --dry-run`: the
  accepted set is chosen without `--variant`, the checks pass, the command
  writes one file at 0x10000.
- `firmware/devtool.py`'s comparison (`library_check`) on the three start
  logs read from the board on 2026-12-08 for REQ-CHAT-20261206-013, with
  the file as it is now: the two starts with `all` give "libraries: `all`,
  as the device's firmware is to have", the start with the shipped
  libraries gives the warning.
- The t2 run linked above.

**Seen on the way, filed apart:** after the failed build the image of
2026-12-07 was still in `build/sdk/out/worktree/all/`, and `upload
--source worktree --dry-run` passed its checks on it: with `--source
worktree` a failed build leaves an older tree's image where `upload` finds
it (REQ-AUTO-20261208-003).

**Not verified.** `sdk_build.py build --items accepted` from a commit (the
default, `HEAD`): the commit of this part did not exist yet; it was run on
the working tree. The new image on the board: the board was not written
to, it runs e7822196..., whose code is older than the repository's head
(it lacks REQ-CHAT-20261206-013's diagnostics). The scripted phone
sessions of REQ-CHAT-20261206-014's third to fifth part with `all`.

## Traceability

REQ-CHAT-20261206-007 -> SOT-STO-003 (and SOT-DIAG-002 for the third part) -> WORK-000128 -> VER-000132, VER-000136, VER-000144, VER-000154

## Transitions

- 2026-12-07T00:56:30.041583+00:00 created in active by agent-dev-20261206185613-2a7eae
- 2026-12-07T01:05:28.418183+00:00 active -> needs-review by agent-dev-20261206185613-2a7eae: Waiting for the coordinator's board figures: the candidate firmware (project sdkconfig, seven items) is built and verified in the build; each item is kept only when the board shows its gain and no loss (audit 16.10)
- 2026-12-07T02:08:56.614195+00:00 needs-review -> active by agent-dev-20261206185613-2a7eae
- 2026-12-07T02:35:28.594031+00:00 active -> needs-review by agent-dev-20261206185613-2a7eae: Waiting for the owner's drawing test and decision: the image with all seven items passed one round on the board beside the ordinary firmware (audit 16.10, VER-000136); a drawing on the candidate, which items are kept and how the device's firmware is then built (ADR-000225 item 5, options A to D) are the owner's; nothing is adopted
- 2026-12-07T05:14:08.623871+00:00 needs-review -> active by agent-dev-20261206185613-2a7eae: The owner's decision of 2026-12-06 (option A of ADR-000225 item 5 with its three additions): the additions are built now; the candidate is still not the device's firmware
- 2026-12-07T05:31:15.266175+00:00 active -> needs-review by agent-dev-20261206185613-2a7eae: Item 5 of ADR-000225 is decided by the owner (option A) and its three additions are built and verified on the host (VER-000144). Still open, and not this session's to do: one drawing on the candidate with the owner at the machine, then the owner's choice of the items; that choice is recorded by changing firmware/device_libraries.txt from stock, with SOT-STO-003 and AGENTS.md Deployment. Not verified on a board: sdk_build.py upload (busy check, write, ready: naming the libraries) and devtool.py boot's comparison line.
- 2026-12-09T03:01:19.127294+00:00 needs-review -> active by agent-dev-20261208201500-fe188f: The owner's decision of 2026-12-08: 'adopt' (the set all is the device's). The drawing on the candidate was the owner's own Elephant drawing on the libraries all; recording the adoption.
- 2026-12-09T03:09:42.030837+00:00 active -> completed by agent-dev-20261208201500-fe188f

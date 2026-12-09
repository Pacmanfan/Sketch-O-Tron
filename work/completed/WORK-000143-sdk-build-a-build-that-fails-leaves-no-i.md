# WORK-000143: sdk_build: a build that fails leaves no image to flash, an image of the working tree is flashed only while the tree is as built, and a failure shows the end of its log

**Test-Run:** 20261208T230641-3857295
**Status:** completed
**Type:** bug
**Request:** requests/processing/2026-12-08-firmware-sdk-build-py-with-sou-req-auto-20261208-003.md
**Requirements:** SOT-DIAG-002
**Evidence:** VER-000158

## Scope

Seen by the coordinator on 2026-12-08 while the adoption of the rebuilt libraries was
recorded (WORK-000128, "Fourth part"): `python3 firmware/sdk_build.py build --source
worktree --items accepted` ended with exit 1 after 9 s, with 62 compile lines, `[FAILED]`
and no error line. `build/sdk/out/worktree/all/firmware.bin` was then still the image of
2026-12-07, built from other code, and `upload --source worktree --dry-run` passed its
checks on it. The device's firmware is flashed with this tool since that day
(ADR-000225 "Adoption").

**Two causes in the tool, both removed.**

1. A build wrote its log into the output folder and returned on a failure; whatever an
   earlier build had left there stayed.
2. The working tree's folder has one name for every state of the tree and did not say which
   state its image was built from. The image of 2026-12-07 would have been written as "the
   working tree's" also without any failed build in between.

**Not found: why that build failed.** It did not fail again: the two builds that followed it
on 2026-12-08 passed, and so did the three of the working tree made for this ticket (one of
them the first after a change of the sources, as the failed one was). The failed log was
overwritten by the build after it; from now on it would be kept. This is an open point, not
a result.

## Implementation

`firmware/sdk_build.py`:

- `clear_outputs()`: a build (`build` and `stock`) that begins removes from its folder what
  the tool wrote there before (the images, ELF, map, settings, `source.txt`, `report.txt`,
  `build.log`, the option lists). `build-failed.log` and files the tool did not write stay.
- `build_failed()`, `withdraw_image()`: every path that ends with exit code 1 ends with a
  line `NO IMAGE: <why>` and without `firmware.bin` and `firmware.factory.bin`: PlatformIO
  failed, an output is missing, the report or the image check failed, or the build changed
  the repository or the shared packages. Before, the last three printed "image to flash:"
  and left the image. The ELF, the map and the settings stay for whoever looks into it.
- `keep_failed_log()`: the log of a failed build is renamed `build-failed.log`, which the
  next build does not remove.
- `sources_digest()`, `write_record()`, `read_record()`: `source.txt` gets a second line,
  `sources <digest>`: every file of `firmware/`, `core/`, `ui/`, `third_party/` by name and
  content, and the text of `platformio.ini`, taken from the copy that is built, before the
  build adds its own files. What a build or Python leaves in those folders
  (`web_assets.h`, `__pycache__`, `*.pyc`: the names the copy is made without) is not
  counted.
- `cmd_upload`: prints what the image was built from. With `--source worktree` it takes the
  digest of the tree as it is and refuses when `source.txt` has none (an image of before
  this change) or another, naming the build command. A commit's folder has the commit's
  name and is not compared.
- `run_pio()`, `names_a_cause()`: lines with `fatal error:`, `undefined reference`, and
  SCons's own `scons: *** ...` are printed as they come (before: only `: error:`, and `***`
  at the start of a line). When the build fails and no line named a cause, that is said and
  the last 20 lines are printed.
- Two files were left open (the pipe of PlatformIO's output, the variant stamp); closed.

No change to what is written to a board, to the busy check, or to the checks of an image.

## Tests

`firmware/tests/test_sdk_build.py`, 16 new cases (61 in the file), run by `sot_firmware`:

- `FailedBuild` (the command functions, with a stand-in for PlatformIO's run): a failed
  build leaves no image of an earlier one and `upload` then asks for a build (the case of
  2026-12-08); the build after it passes and the failed log stays; the record has the
  digest of the tree, `upload` accepts it, refuses after a change of the tree and accepts
  again with `web_assets.h` added; a build whose report fails, that changed the shared
  packages or that misses its image leaves nothing to flash; `stock` follows the same
  rule; a commit's folder is cleared as well.
- `Sources`: a copy has the digest of its original; a changed file, a new empty file, a
  renamed file and a changed `platformio.ini` change it; generated files do not.
- `BuildOutput` (the real `run_pio` with a script in PlatformIO's place): 62 compile lines
  and `[FAILED]` give "none of the 63 lines ... names an error" and the last 20; a
  `fatal error:` and `*** [...] Error 1` are printed as they come, without a tail; which
  lines name a cause and which (the rebuild's banners) do not.
- `Upload`: an image of the working tree only while the tree is as built; an image in a
  commit's folder without a digest is still accepted.

With the real PlatformIO (host only, the board was not touched):

- The image of 2026-12-08 22:04 in `out/worktree/all`: `upload --source worktree --dry-run`
  is refused ("does not say which state of the working tree").
- `build --source worktree --items accepted`: passes; `upload --dry-run` accepts; with one
  new file in `firmware/` it refuses ("have changed since"); with the file removed it
  accepts again.
- A build that fails for real: a commit object that no branch names (HEAD plus one file
  that cannot compile, made with a private index; the working tree and the branches were
  not touched), built into a folder where an image of other sources had been put by hand.
  Result: the compiler's `fatal error:` and SCons's `Error 1` printed, `NO IMAGE:`, the
  folder holds `build-failed.log` only, `upload --dry-run` for it is refused. The folder is
  removed again; the commit object stays unreferenced until git collects it.
- The build of the working tree after that: passes.

Not tested: a build that fails without an error line on the real PlatformIO (it did not
happen again); `upload` writing to a board (unchanged code, and no board session was made).

## Regression impact and documentation

- **What changes for whoever flashes.** `upload --source worktree` now refuses an image
  that was built before this change (no digest) and after any change to the tree's sources:
  build again first. `upload` of a commit (the default, HEAD) is unchanged; the images in
  `build/sdk/out/<commit>/` stay valid.
- A build that fails removes the image an earlier build of the same commit and variant had
  left: after a failed rebuild there is nothing to flash until a build passes.
- Documents: `docs/BUILD_AND_TEST.md` (the files of a build's folder, the rule, `upload`),
  SOT-DIAG-002 and its manifest line, the tool's own header.

## Traceability

REQ-AUTO-20261208-003 -> SOT-DIAG-002 -> WORK-000143 -> VER-000158

## Transitions

- 2026-12-09T03:57:44.643816+00:00 created in active by agent-dev-20261208201500-fe188f
- 2026-12-09T04:07:49.745420+00:00 active -> completed by agent-dev-20261208201500-fe188f

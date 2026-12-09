# VER-000153: the lowest free heap, what it is made of, and the conversion's periods on the board (REQ-CHAT-20261206-013, WORK-000140)

The request: the board's `min` read about 7.1 KB after a Crosshatch
conversion with the access point on, none of whose stages had gone below
16 KB. Is free memory really that low for a moment outside the stage marks,
or does the figure only look low?

## What was run, and by whom

**On the host, by this session:** the t2 run `20261208T214809-3465100` for
the request in the private tree `build/heapmin-debug` after a build of it
(`run-20261208T214809-3465100.json`: 10 groups, all PASS), and `pio run -e
cyd` on the same sources in `build/heapmin-pio` (it is also the run's
`sot_firmware/build` group). The run's browser group starts the shared
tree's `build/debug/sketch-o-tron-sim` (built 2026-12-07 22:24, without
this change), so the browser test was run again directly on this change's
simulator (`browser-own-tree.log`: 40 checks, all passed; no run id).

**On the board, by the coordinating session, on 2026-12-08:** `heapmin.py`
on the real ESP32-2432S028R through the serial console, 15 fresh starts.
The session that wrote this record did not open the serial port and ran
nothing against the board: it wrote the script and built the two images,
and read the logs. Per start: `heap`, `heap watch on`, `heap`, the access
point on (nobody joined), F-1 Jet, Pattern with a path, Crosshatch with a
path, the access point off; the serial port read until each conversion's
task had ended. The memory card was in.

| Image (this change's code: 5224683 plus the change, the same firmware sources as the commit) | Size | sha256 | Starts |
| --- | ---: | --- | ---: |
| shipped libraries (`stock`) | 2,212,816 B | `7ea94806afac38b155ea69cb9ddde4e3e00467bba1b0bdb6953219bb8ab45f23` | 10 (two runs of 5) |
| rebuilt libraries (`all`) | 2,226,464 B | `01ff71cddbc7c51a48910565e8c3372a3d31dcd92b2cfe5823cc240a9e6b2059` | 5 |

Both are application images (never `firmware.factory.bin`), built with
`firmware/sdk_build.py` into a private library directory and checked
against the board's partition table before they were written.

**The board now** holds the firmware it had before the runs: the
coordinating session wrote back `build/sdk/out/worktree/all/firmware.bin`
(2,223,360 B, sha256
`e7822196abc1fb016094d735f909f253203c5ea97b22287ef40d2227c3469ecc`) and
started it (`boot-restore.log`: `ready: free heap 166172, largest block
73716, ... libraries all`). No build of this change is on the board.

**Not run on the board:** Wi-Fi off; a phone or PC joined; Lines; an upload;
the old builds (1f7d8ff, f39efa7) with the marks.

## Result

Classification: PASS for what was run. The request's central reading is
NOT REPRODUCED and its cause is NOT ESTABLISHED; that part is handed to the
owner (the work record's escalation).

- All 30 conversions were made; `heap watch: on` answered in every start;
  the `heap` line before and after `heap watch on` is the same in all 15
  starts (the watch costs no heap). The count of failed allocations is not
  in the logs and was not read.
- Shipped libraries: 10 heap regions. Lowest period `read`, 21,096 to
  21,240 B. The time that had no mark before this change, read as one
  period as the old firmware did: 21,016 to 21,164 B, 36 to 112 B below
  the lowest of its parts.
- Rebuilt libraries: 4 regions. Lowest period `plan`, 24,172 to 24,200 B
  (Pattern) and 26,096 to 26,168 B (Crosshatch). The unmarked time as one
  period: 29,980 to 31,472 B, 0 to 44 B below its parts.
- At the end of every one of the 300 periods one region (3ffe4350 to
  40000000) held all the free memory but 116 to 812 B (shipped) and 112 to
  788 B (`all`): with the access point on, the figure is the lowest free
  memory to within 1 KB on this board.
- No reading near 7 KB in any start.

What follows for the old 7.1 KB (7,120 on 1f7d8ff; 7,152 and 7,156 on
f39efa7; 3 of 14 starts, the `earlier-*.log` files): the adding-up of the regions cannot
account for more than 1 KB of it (the heap maps of 88cbcf7 with the access
point on, `earlier-apcycle-88cbcf7.log`, show at most 580 and 360 B outside
the last region), so it was a real moment of 7.1 to about 8 KB, on the
assumption that the regions were as full on those builds. What took the
memory was not found. Today's runs do not pass through the old situation:
with the shipped libraries the conversion is now made without the arena,
with the rebuilt ones the arena is placed without its spacer. The whole
account is in `docs/PERFORMANCE.md` ("What the lowest free heap is, and a
conversion's periods on the board"), `docs/audits/memory-pipeline-audit.md`
16.12 and the work record.

## Files

| File | What it is | sha256 |
| --- | --- | --- |
| `heapmin.py` | the script of the three board runs (written by this session, run by the coordinating session) | `4bd13b8c17b31ccc37d0a1f59e8be4b26af2b2197aaf1f79e1660f82664bf2c1` |
| `heapmin-stock.log` | shipped libraries, starts 1 to 5 (2026-12-08 21:11): every period's reading with the regions behind it | `1359a7effb9556f39caa67deb13e71dc20512cc26dd0600d2db33048e0222beb` |
| `heapmin-stock-b.log` | shipped libraries, 5 more starts | `9e4a5ea53b5ed9907aac95bad8702202022bbe1c67c801a5bbf43b7e97081da9` |
| `heapmin-all.log` | rebuilt libraries `all`, 5 starts | `02940dfffde72da3c068eaf5371f161a25cc4258a09fbc79840594c089513e78` |
| `boot-stock.log` | `devtool.py boot` after the image with the shipped libraries was written | `0176902d35bd767a2c12cd53dba289330546993e20a72b1afe836f727133d389` |
| `boot-all.log` | the same after the image `all` of this change | `c64f2611dc36196e5d5783c12485970f75304542531bae3f14dcb5ff71d6a4b4` |
| `boot-restore.log` | the same after the board's previous image was written back | `44d775f1c8941659616b79aca50c610497789d88071e5167c1b11b3eafb5df94` |
| `upload-stock-excerpt.txt` | the write of the image with the shipped libraries (lines of the tool's output) | `3acede2c4bf4ba7986415bdf3bd692f12470c847f139f5b953b601420ab991a9` |
| `upload-all-excerpt.txt` | the write of the image `all` of this change | `4032bd1be64db5bcb02295d5fe364edda920a6767ff73efbfe264c604c7ca670` |
| `upload-restore-excerpt.txt` | the write of the board's previous image | `8f05f70be532636ee05385aa6ca25963888ee040a39c7ae48520d16f3181fffc` |
| `browser-own-tree.log` | `node tests/web/e2e.mjs build/heapmin-debug/sketch-o-tron-sim`, this session, 40 checks passed | `2335f62426605e46063d23851cc5442d39c587fe3e210f22b0c05e19a0c20f5d` |
| `earlier-apdip-f39efa7.log` | the request's log (`tmp/memtest/apdip-f39efa7.log`, 2026-12-06): 7,156 after the Crosshatch of start 1 | `1899bb1b754a31810cf7d78470739ed0c95e462edf18baea661348a1e5fa03b0` |
| `earlier-apdip-f39efa7-xfirst.log` | the same sequence with Crosshatch first, 6 starts, no such reading | `a763f4187e724ba5f2a4592cafdb8365e672ec226c762c676059b58f0629a163` |
| `earlier-looksnew-1f7d8ff-stock.log` | `tmp/memtest`, 1f7d8ff with the shipped libraries: 7,120 | `2506486d803a5e27a22d4810e228007d73eb84eb5be63a2d9e10d40415ab0b61` |
| `earlier-looksnew-f39efa7.log` | `tmp/memtest`, f39efa7: 7,152 | `de920ad68b22602c95584f8b7bcd97bee681ca74874512b42fecd8f7f087985a` |
| `earlier-looksnew-f39efa7-round.log` | `tmp/memtest`, f39efa7 again: no such reading | `8e55ac5b4160a47130fe967444582657d4a7638a344d9c86d60e864c3143fdbd` |
| `earlier-apcycle-88cbcf7.log` | `tmp/memtest`, heap maps of 88cbcf7 with the access point on (free blocks of 2 KB and more are all in the last region) | `f6e236eb0623551f3fc0c05970c10c8dfa584271c9cabb34922cab6cc33b1b1e` |
| `earlier-apmap-88cbcf7.log` | `tmp/memtest`, heap map of 88cbcf7 at idle, Wi-Fi off (22.6 KB of free blocks outside the last region) | `e33aeace53618347f2312e14bd679f22344b3e30b3d2d17c985072338551dec1` |
| `run-20261208T214809-3465100.json` | the t2 run's record | |

`heapmin.py` imports the coordinating session's `tmp/memtest/memtest.py`,
`frag.py` and `looksnew.py` (the serial console and the API through it),
which are not kept here. The three `upload-*-excerpt.txt` are the lines of
the write tool's output that name the image, its size, the verification
and the address; the board's hardware address and the tool's progress
lines are left out.

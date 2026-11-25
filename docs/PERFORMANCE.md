# Sketch-O-Tron — Performance and Device Measurements

Everything here was measured on 2026-11-23/24. Nothing is an estimate
unless it says so. The device memory minima, the limits table, the two
conversion tables and "Long drawings" were measured again on 2026-11-24
with the path written to scratch storage (REQ-CHAT-20261124-007); the
workflow run and the desktop tables are from the day before. Two machines:

* **Device**: one ESP32-2432S028R (ESP32, 4 MB flash, no PSRAM), firmware
  environment `cyd`, driven over its USB serial console with
  `firmware/devtool.py` (the console calls the same API as the browser).
  Motors are simulated; no motor hardware is connected.
* **Desktop**: x86-64 Linux, g++ 13.3, Release build.

What was **not** measured: anything visible on the physical display, real
touch input, the Wi-Fi link from a second device (so no browser upload
times against the board), and anything involving real motors.

## Firmware size

| Item | Value |
|---|---|
| Firmware image (`firmware.bin`) | 1,820,192 bytes, 87 % of the 2,097,152-byte application partition |
| Code + read-only data / initialized data / zero-initialized data | 1,450,403 / 346,067 / 53,202 bytes |
| Static RAM (data + bss) | about 78 KB |
| Browser interface embedded in the image | 3 files, 38 KB uncompressed (stored gzip-compressed) |
| LittleFS partition | 2,031,616 bytes usable; a factory-fresh store with the four samples uses about 160 KB |

## Memory on the device

Heap figures are for memory that `malloc`/`new` can actually use
(`MALLOC_CAP_8BIT`); the larger numbers printed by the boot line include a
32-bit-only region.

| Situation | Free heap | Largest block |
|---|---:|---:|
| After start-up, Wi-Fi off, main screen | 178 KB | 110 KB |
| After start-up, access point on | 108 KB | 94 KB |
| While drawing (simulated motors), Wi-Fi off | 146 KB | 94 KB |
| Lowest during the conversion benchmark, Wi-Fi off | 25.4 KB | — |
| Lowest during the conversion benchmark, Wi-Fi on | 8.7 KB | — |
| After a large conversion with Wi-Fi on (results held for preview) | 64 KB | 30 KB |

The low point of both benchmarks is the Rings / Landscape conversion (an
outline drawing of 1,153 to 1,631 movements, whose strokes are held in
memory while they are ordered), not a long path. With Wi-Fi on the minimum
varied between runs of the benchmark on 2026-11-24 (3.9 KB to 10.7 KB over
five runs of intermediate builds, 8.7 KB in the final one); on 2026-11-23,
with an earlier firmware, one run gave 14.8 KB. Which change since then
lowered it was not investigated. A conversion that finds no memory ends
with "Not enough memory for this conversion"; none did.

The access point costs about 70 KB. LVGL has its own 28 KB pool; its peak
use over every screen, a dialog and the on-screen keyboard was 14.8 KB.

These numbers are the reason for the device limits
(`ResourceLimits::embedded()` in `core/image/image.cpp`):

| Limit | Value | With little free heap (below 110 KB, i.e. Wi-Fi on) |
|---|---:|---:|
| Upload size / source image | 192 KB, at most 320 × 240 pixels (640 per side) | same |
| Stored artwork | 160 pixels on the long side | same |
| Working image width | 160 pixels | 112 pixels |
| Marks ordered in memory (stipple dots, connected-path points) | 8,000 | 4,000 |
| Movements per drawing | no fixed limit: bounded by free storage (below) | same |
| Imported job file | 48 KB | same |

The drawing path is not held in memory. Up to 8 KB of encoded path (about
3,500 movements) stays on the heap; a longer path continues in a scratch
file on the internal flash (`/tmp/path.scratch`), written 2 KB at a time,
and the preview, the saved job and the browser download are read back from
it. The scratch file may take half of the free storage minus 32 KB, the
other half being needed to save the path as a job: on a store with only
the four samples that is 919 KB, about 440,000 movements at the measured
2.05 bytes per movement. Until 2026-11-24 a drawing was limited to 8,000
movements (4,000 with Wi-Fi on) because the path was a vector on the heap.

When a limit reduces a conversion the interfaces say so; when a result
would exceed a limit it is refused with a message, never truncated.
During development the first measurements on the board showed every
conversion failing for lack of memory, the browser's profile list failing
with Wi-Fi on, and the parameter list screen exhausting LVGL's pool; the
pipeline, the API responses and the list screens were changed until the
tables below were reached.

## Conversion on the device

`firmware/devtool.py bench`: every built-in profile on each of the four
bundled samples (160 × 115 stored). "Convert" is framing, adjustment and the
algorithm; "Path" is strokes, planning and the time estimate; "Wall" is
measured from the host and includes polling.

### Wi-Fi off — 36 of 36 succeed

Started with the access point disabled (free heap 177 KB).

| Artwork | Profile | Result | Movements | Est. time | Convert (ms) | Path (ms) | Wall (s) | Min free heap |
|---|---|---|---:|---:|---:|---:|---:|---:|
| Sketch-O-Tron | Photograph | ok | 6902 | 1306s | 492 | 1807 | 2.7 | 73888 |
| Sketch-O-Tron | Portrait | ok | 723 | 1074s | 486 | 224 | 1.1 | 73216 |
| Sketch-O-Tron | Landscape | ok | 665 | 226s | 574 | 272 | 1.1 | 60160 |
| Sketch-O-Tron | High Contrast | ok | 7164 | 1474s | 479 | 2217 | 3.0 | 60160 |
| Sketch-O-Tron | Fine Detail | ok | 10827 | 1600s | 491 | 2894 | 4.0 | 58556 |
| Sketch-O-Tron | Line Art | ok | 90 | 72s | 575 | 85 | 1.1 | 58556 |
| Sketch-O-Tron | Logo | ok | 114 | 73s | 479 | 43 | 1.1 | 58556 |
| Sketch-O-Tron | Halftone Portrait | ok | 2190 | 597s | 489 | 459 | 1.4 | 50200 |
| Sketch-O-Tron | Crosshatched Sketch | ok | 1874 | 662s | 476 | 473 | 1.2 | 50200 |
| Rings | Photograph | ok | 9601 | 1626s | 493 | 2401 | 3.3 | 50200 |
| Rings | Portrait | ok | 1047 | 1147s | 488 | 259 | 1.1 | 50200 |
| Rings | Landscape | ok | 1631 | 441s | 632 | 530 | 1.4 | 25476 |
| Rings | High Contrast | ok | 10338 | 1870s | 481 | 3018 | 3.8 | 25476 |
| Rings | Fine Detail | ok | 15088 | 1888s | 494 | 3864 | 5.0 | 25476 |
| Rings | Line Art | ok | 524 | 172s | 634 | 151 | 1.1 | 25440 |
| Rings | Logo | ok | 694 | 184s | 481 | 234 | 1.1 | 25440 |
| Rings | Halftone Portrait | ok | 4016 | 956s | 492 | 685 | 1.4 | 25440 |
| Rings | Crosshatched Sketch | ok | 2779 | 807s | 479 | 619 | 1.4 | 25440 |
| Mountains | Photograph | ok | 8839 | 1542s | 493 | 2393 | 3.2 | 25440 |
| Mountains | Portrait | ok | 442 | 556s | 487 | 187 | 1.1 | 25440 |
| Mountains | Landscape | ok | 438 | 142s | 577 | 238 | 1.1 | 25440 |
| Mountains | High Contrast | ok | 6840 | 1515s | 481 | 2352 | 3.2 | 25440 |
| Mountains | Fine Detail | ok | 14284 | 1853s | 494 | 4069 | 5.2 | 25440 |
| Mountains | Line Art | ok | 118 | 50s | 578 | 83 | 1.1 | 25440 |
| Mountains | Logo | ok | 38 | 25s | 481 | 24 | 1.1 | 25440 |
| Mountains | Halftone Portrait | ok | 3319 | 801s | 490 | 620 | 1.4 | 25408 |
| Mountains | Crosshatched Sketch | ok | 683 | 410s | 478 | 244 | 1.1 | 25408 |
| Sphere | Photograph | ok | 4852 | 916s | 492 | 950 | 1.8 | 25408 |
| Sphere | Portrait | ok | 244 | 313s | 487 | 169 | 1.1 | 25408 |
| Sphere | Landscape | ok | 290 | 94s | 595 | 209 | 1.1 | 25408 |
| Sphere | High Contrast | ok | 3951 | 1040s | 481 | 790 | 1.5 | 25408 |
| Sphere | Fine Detail | ok | 9697 | 1294s | 492 | 2263 | 3.2 | 25408 |
| Sphere | Line Art | ok | 55 | 27s | 596 | 49 | 1.1 | 25408 |
| Sphere | Logo | ok | 72 | 20s | 481 | 26 | 1.1 | 25408 |
| Sphere | Halftone Portrait | ok | 1456 | 390s | 489 | 329 | 1.1 | 25408 |
| Sphere | Crosshatched Sketch | ok | 447 | 217s | 479 | 223 | 1.1 | 25408 |

The seven raster conversions that used to be refused as too large (more
than 8,000 movements) now succeed; the largest has 15,088 movements. Minimum free heap is the lowest value since start-up, so
it only ever falls from row to row.

### Wi-Fi on — 36 of 36 succeed

Conversions run at 112 pixels wide (free heap at the start 106 KB).

| Artwork | Profile | Result | Movements | Est. time | Convert (ms) | Path (ms) | Wall (s) | Min free heap |
|---|---|---|---:|---:|---:|---:|---:|---:|
| Sketch-O-Tron | Photograph | ok | 3453 | 763s | 272 | 739 | 1.3 | 41424 |
| Sketch-O-Tron | Portrait | ok | 458 | 734s | 271 | 211 | 1.1 | 40968 |
| Sketch-O-Tron | Landscape | ok | 416 | 190s | 315 | 230 | 1.1 | 37900 |
| Sketch-O-Tron | High Contrast | ok | 3569 | 894s | 265 | 843 | 1.4 | 35072 |
| Sketch-O-Tron | Fine Detail | ok | 5400 | 951s | 271 | 1402 | 2.0 | 29800 |
| Sketch-O-Tron | Line Art | ok | 79 | 72s | 319 | 42 | 1.1 | 29800 |
| Sketch-O-Tron | Logo | ok | 78 | 70s | 271 | 41 | 0.6 | 29800 |
| Sketch-O-Tron | Halftone Portrait | ok | 1150 | 390s | 270 | 363 | 1.1 | 29504 |
| Sketch-O-Tron | Crosshatched Sketch | ok | 1101 | 482s | 264 | 368 | 1.1 | 29504 |
| Rings | Photograph | ok | 4849 | 961s | 269 | 1034 | 1.7 | 29504 |
| Rings | Portrait | ok | 661 | 762s | 271 | 260 | 1.1 | 29504 |
| Rings | Landscape | ok | 1153 | 407s | 346 | 469 | 1.1 | 8728 |
| Rings | High Contrast | ok | 5288 | 1123s | 264 | 1388 | 2.0 | 8728 |
| Rings | Fine Detail | ok | 7436 | 1102s | 271 | 1772 | 2.4 | 8728 |
| Rings | Line Art | ok | 427 | 175s | 343 | 292 | 1.1 | 8728 |
| Rings | Logo | ok | 540 | 175s | 265 | 230 | 1.1 | 8700 |
| Rings | Halftone Portrait | ok | 2106 | 616s | 271 | 461 | 1.1 | 8700 |
| Rings | Crosshatched Sketch | ok | 1505 | 573s | 264 | 568 | 1.1 | 8700 |
| Mountains | Photograph | ok | 4392 | 905s | 271 | 1122 | 1.8 | 8700 |
| Mountains | Portrait | ok | 310 | 393s | 268 | 112 | 1.1 | 8700 |
| Mountains | Landscape | ok | 324 | 133s | 317 | 213 | 1.1 | 8700 |
| Mountains | High Contrast | ok | 3388 | 927s | 266 | 927 | 1.8 | 8700 |
| Mountains | Fine Detail | ok | 7034 | 1059s | 270 | 1741 | 2.4 | 8700 |
| Mountains | Line Art | ok | 106 | 50s | 318 | 38 | 1.1 | 8700 |
| Mountains | Logo | ok | 31 | 25s | 265 | 20 | 0.6 | 8700 |
| Mountains | Halftone Portrait | ok | 1629 | 505s | 270 | 390 | 1.1 | 8700 |
| Mountains | Crosshatched Sketch | ok | 424 | 304s | 261 | 236 | 1.1 | 8700 |
| Sphere | Photograph | ok | 2399 | 554s | 271 | 481 | 1.1 | 8700 |
| Sphere | Portrait | ok | 159 | 221s | 271 | 59 | 1.1 | 8700 |
| Sphere | Landscape | ok | 227 | 92s | 327 | 200 | 1.1 | 8700 |
| Sphere | High Contrast | ok | 1977 | 655s | 265 | 446 | 1.1 | 8700 |
| Sphere | Fine Detail | ok | 4736 | 778s | 271 | 1009 | 1.6 | 8700 |
| Sphere | Line Art | ok | 37 | 24s | 327 | 27 | 1.1 | 8700 |
| Sphere | Logo | ok | 55 | 20s | 265 | 21 | 0.6 | 8700 |
| Sphere | Halftone Portrait | ok | 741 | 249s | 269 | 233 | 1.1 | 8700 |
| Sphere | Crosshatched Sketch | ok | 252 | 158s | 267 | 164 | 1.1 | 8700 |

## Long drawings on the device

`tmp/measure_long_path.py` (2026-11-24): the densest drawing the device
offers — profile Fine Detail with detail 10, line spacing 1 and path
simplification 0 — for each of the four samples, then the path saved as a
job, the job validated on the device and deleted. "Path" includes writing
the scratch file; "Save" is writing and validating the job file.

| Wi-Fi | Artwork | Movements | Path (ms) | Save (s) | Job file | Min free heap |
|---|---|---:|---:|---:|---:|---:|
| on (112 px) | Sketch-O-Tron | 8,091 | 1554 | 1.9 | 17,343 bytes | 35.2 KB |
| on | Rings | 11,619 | 2072 | 2.0 | 24,366 bytes | 34.9 KB |
| on | Mountains | 10,729 | 2093 | 2.3 | 22,617 bytes | 34.9 KB |
| on | Sphere | 6,488 | 1111 | 1.3 | 14,187 bytes | 34.9 KB |
| off (160 px) | Sketch-O-Tron | 16,365 | 3133 | 2.6 | 33,900 bytes | 41.3 KB |
| off | Rings | 23,638 | 4082 | 2.5 | 48,404 bytes | 41.3 KB |
| off | Mountains | 21,834 | 4149 | 3.0 | 44,810 bytes | 40.5 KB |
| off | Sphere | 13,195 | 2500 | 2.6 | 27,582 bytes | 40.5 KB |

All sixteen steps succeeded and every job validated. These are the cases
that failed before with "more than 4000 points" (Wi-Fi on) or "more than
8000 points". For the "off" rows the access point was switched off at run
time, not at start-up (free heap 140 KB before the first conversion).

23,638 movements is the longest path the device's own conversions produce
at its 160-pixel working width. Longer paths were exercised in the tests
only: 150,000 points through the scratch file and back, a plan of more
than 100,000 points compared point for point with the in-memory planner, and a store that
is too full (`pathstore_*`, `drawing_streamed_planning_equals_planning_in_memory`,
`app_path_too_long_for_free_storage_is_refused_with_the_reason`). Running
out of storage was not provoked on the board.

On 2026-11-23, after the benchmark of that day and with Wi-Fi still on, a
Photograph conversion (3,453 movements) was followed by downloads of the before/after previews (4.6 KB
and 1.3 KB), the path (13.8 KB), the artwork image and thumbnail, the
profile list, the parameter schema, status and diagnostics, and saving the
job (8,050 bytes): all succeeded.

## Workflow on the device

Recorded run of `tmp/device-workflow.py` logic over the console (start from
a factory reset; simulated-motor profile):

```text
PASS boots with motion unavailable (no motor hardware) 
PASS position invalid at start-up 
PASS Wi-Fi off by default 
PASS control acquired by the serial session 
PASS jog refused without motor hardware {'error': {'code': 'unsupported', 'message': 'No motor hardware is configured'}}
PASS demo machine profile selected 
PASS motion available, reported as simulated 
PASS four sample artworks in the internal library 
PASS path generated on the device {'width': 560, 'height': 400, 'points': 448, 'movements': 447, 'length': 14939.9, 'connector_length': 5244.26, 'dire
PASS job saved to flash 2137
PASS start refused without an origin The position is not valid: jog to the start and set a drawing origin
PASS jog accepted 
PASS motor counters after jog {'x': 80, 'y': 40}
PASS origin set, counters untouched 
PASS jog outside the travel limits refused 
PASS drawing started 
PASS drawing progresses {'percent': 3, 'done': 14, 'total': 447, 'elapsed_seconds': 4.086, 'remaining_seconds': 210.55, 'speed': 72}
PASS pause holds 
PASS resume continues 
PASS restart logs the interruption 
PASS job marked interrupted 
PASS position invalid after restart The previous drawing was interrupted by a restart; erase, reposition and set a new origin
PASS nothing moved after restart: never resumes 
PASS resume refused after interruption 
PASS start refused until re-prepared and re-origined The job is interrupted; prepare it again
PASS artwork, job and settings survived the restart 
PASS after loading the job and setting a new origin it starts again 
PASS stop ends the job 
PASS a stopped job cannot continue 
PASS reloaded, returned to the origin, started again 
PASS drawing completes on the device completed in 218s (estimate 217s)
```

The drawing (447 movements, 14,940 units) took **218 s against an estimate
of 217 s**. Free heap while drawing was 146 KB.

```text
PASS touchscreen navigation on the device by injected taps: browser > detail > prepare > detail > browser > main > settings > settings_page > settings > main > manual
artwork selected by touch: art-0004 has_path True job prepared
```

(Taps were injected through the console; they go through the same LVGL
input path as the touch panel.)

## Desktop

`sketch-o-tron-sim bench` (Release). Processing is conversion plus path
generation for one image; times below 1 ms are at the clock's resolution.

### Desktop limits (working width <= 280 px, path <= 400000 points)

| Image | Profile | Movements | Path length (units) | Joins (units) | Est. drawing time | Processing (ms) | Job size |
|---|---|---:|---:|---:|---:|---:|---:|
| fine_texture | Photograph | 11933 | 59990 | 391 | 32m 52s | 3.5 | 24.4 KB |
| fine_texture | Portrait | 637 | 48157 | 16073 | 11m 28s | 1.0 | 2.6 KB |
| fine_texture | Landscape | 145 | 2975 | 1881 | 44s | 1.3 | 1.4 KB |
| fine_texture | High Contrast | 16950 | 81707 | 394 | 45m 05s | 8.7 | 34.2 KB |
| fine_texture | Fine Detail | 44365 | 105336 | 399 | 1h 04m | 26.2 | 87.7 KB |
| fine_texture | Line Art | - | - | - | - | - | refused: invalid_argument |
| fine_texture | Logo | 7571 | 46740 | 8288 | 17m 01s | 3.2 | 15.9 KB |
| fine_texture | Halftone Portrait | 5798 | 52806 | 316 | 21m 28s | 1.8 | 12.4 KB |
| fine_texture | Crosshatched Sketch | 475 | 22609 | 7365 | 5m 24s | 1.0 | 2.1 KB |
| geometric | Photograph | 8524 | 55333 | 391 | 27m 06s | 2.7 | 17.7 KB |
| geometric | Portrait | 1769 | 99985 | 59775 | 23m 48s | 1.1 | 5.0 KB |
| geometric | Landscape | 2478 | 41809 | 7773 | 10m 45s | 1.7 | 6.0 KB |
| geometric | High Contrast | 10948 | 63346 | 394 | 30m 56s | 3.5 | 22.5 KB |
| geometric | Fine Detail | 27380 | 103119 | 399 | 59m 59s | 12.5 | 54.6 KB |
| geometric | Line Art | 870 | 18358 | 2327 | 4m 44s | 1.3 | 2.8 KB |
| geometric | Logo | 894 | 19965 | 3361 | 5m 05s | 1.0 | 2.9 KB |
| geometric | Halftone Portrait | 5109 | 46452 | 302 | 18m 35s | 1.8 | 11.1 KB |
| geometric | Crosshatched Sketch | 3964 | 70806 | 33287 | 17m 13s | 1.6 | 9.0 KB |
| high_contrast | Photograph | 6133 | 57032 | 391 | 26m 09s | 3.1 | 13.1 KB |
| high_contrast | Portrait | 608 | 61891 | 10534 | 14m 55s | 0.8 | 2.7 KB |
| high_contrast | Landscape | 417 | 8690 | 2198 | 2m 08s | 1.0 | 1.9 KB |
| high_contrast | High Contrast | 9079 | 64461 | 394 | 30m 55s | 4.4 | 18.9 KB |
| high_contrast | Fine Detail | 23453 | 102551 | 399 | 59m 11s | 16.4 | 47.0 KB |
| high_contrast | Line Art | 116 | 2335 | 842 | 35s | 0.9 | 1.3 KB |
| high_contrast | Logo | 127 | 2757 | 467 | 40s | 0.7 | 1.3 KB |
| high_contrast | Halftone Portrait | 3036 | 32990 | 373 | 12m 35s | 1.3 | 7.0 KB |
| high_contrast | Crosshatched Sketch | 731 | 36159 | 7075 | 8m 43s | 1.0 | 2.8 KB |
| landscape | Photograph | 6265 | 37461 | 391 | 16m 48s | 1.9 | 13.3 KB |
| landscape | Portrait | 352 | 22191 | 8950 | 5m 34s | 0.8 | 1.9 KB |
| landscape | Landscape | 577 | 9362 | 2054 | 2m 28s | 1.1 | 2.2 KB |
| landscape | High Contrast | 4181 | 47014 | 394 | 18m 11s | 2.3 | 9.3 KB |
| landscape | Fine Detail | 29200 | 78848 | 399 | 40m 18s | 10.1 | 58.1 KB |
| landscape | Line Art | 126 | 2251 | 639 | 36s | 0.9 | 1.3 KB |
| landscape | Logo | 93 | 1679 | 206 | 24s | 0.7 | 1.3 KB |
| landscape | Halftone Portrait | 2948 | 26428 | 344 | 10m 36s | 1.3 | 6.9 KB |
| landscape | Crosshatched Sketch | 725 | 18468 | 7247 | 4m 38s | 1.0 | 2.6 KB |
| line_drawing | Photograph | 1028 | 23216 | 391 | 6m 24s | 0.7 | 3.2 KB |
| line_drawing | Portrait | 62 | 4744 | 4430 | 1m 09s | 0.8 | 1.2 KB |
| line_drawing | Landscape | 661 | 10943 | 1290 | 2m 50s | 1.1 | 2.4 KB |
| line_drawing | High Contrast | 1014 | 33857 | 394 | 8m 55s | 0.6 | 3.2 KB |
| line_drawing | Fine Detail | 2944 | 54752 | 399 | 18m 40s | 1.5 | 7.0 KB |
| line_drawing | Line Art | 245 | 5857 | 1047 | 1m 29s | 1.0 | 1.6 KB |
| line_drawing | Logo | 169 | 3830 | 1153 | 1m 00s | 0.7 | 1.4 KB |
| line_drawing | Halftone Portrait | 929 | 6792 | 103 | 2m 43s | 0.8 | 2.9 KB |
| line_drawing | Crosshatched Sketch | 461 | 8262 | 3291 | 2m 05s | 2.1 | 2.0 KB |
| logo | Photograph | 4614 | 45610 | 391 | 19m 50s | 4.0 | 10.1 KB |
| logo | Portrait | 729 | 64403 | 30674 | 15m 26s | 1.8 | 3.0 KB |
| logo | Landscape | 587 | 12515 | 3271 | 3m 01s | 2.1 | 2.2 KB |
| logo | High Contrast | 6219 | 53916 | 394 | 23m 18s | 5.1 | 13.3 KB |
| logo | Fine Detail | 16522 | 86775 | 399 | 45m 51s | 19.0 | 33.4 KB |
| logo | Line Art | 107 | 4317 | 772 | 1m 03s | 1.9 | 1.3 KB |
| logo | Logo | 101 | 4294 | 768 | 1m 01s | 1.5 | 1.3 KB |
| logo | Halftone Portrait | 2526 | 25640 | 262 | 9m 56s | 2.4 | 6.0 KB |
| logo | Crosshatched Sketch | 1594 | 39541 | 17658 | 9m 28s | 2.2 | 4.3 KB |
| low_contrast | Photograph | 10511 | 48980 | 391 | 25m 42s | 5.7 | 21.6 KB |
| low_contrast | Portrait | 157 | 24352 | 3076 | 5m 48s | 1.7 | 1.5 KB |
| low_contrast | Landscape | 43 | 1368 | 558 | 19s | 1.9 | 1.2 KB |
| low_contrast | High Contrast | 4004 | 45818 | 394 | 17m 30s | 2.9 | 9.0 KB |
| low_contrast | Fine Detail | 42596 | 94806 | 399 | 55m 23s | 33.1 | 84.3 KB |
| low_contrast | Line Art | - | - | - | - | - | refused: invalid_argument |
| low_contrast | Logo | 77 | 1439 | 364 | 21s | 1.4 | 1.2 KB |
| low_contrast | Halftone Portrait | 5798 | 48628 | 316 | 20m 14s | 3.7 | 12.4 KB |
| low_contrast | Crosshatched Sketch | 166 | 16640 | 1874 | 3m 57s | 1.8 | 1.5 KB |
| photo_detail | Photograph | 9672 | 50250 | 391 | 25m 44s | 5.2 | 20.0 KB |
| photo_detail | Portrait | 972 | 74388 | 44179 | 17m 52s | 1.9 | 3.5 KB |
| photo_detail | Landscape | 1825 | 25979 | 8069 | 6m 59s | 3.3 | 4.6 KB |
| photo_detail | High Contrast | 8549 | 59141 | 394 | 27m 31s | 5.7 | 17.9 KB |
| photo_detail | Fine Detail | 39462 | 95431 | 399 | 55m 13s | 25.0 | 78.2 KB |
| photo_detail | Line Art | 607 | 9883 | 3035 | 2m 41s | 2.5 | 2.3 KB |
| photo_detail | Logo | 836 | 10340 | 2659 | 2m 51s | 1.9 | 2.7 KB |
| photo_detail | Halftone Portrait | 5332 | 46509 | 303 | 18m 54s | 3.9 | 11.5 KB |
| photo_detail | Crosshatched Sketch | 2619 | 51233 | 26944 | 12m 36s | 2.9 | 6.3 KB |
| portrait | Photograph | 8785 | 42893 | 391 | 21m 04s | 5.3 | 18.2 KB |
| portrait | Portrait | 431 | 43386 | 20918 | 10m 30s | 1.8 | 2.2 KB |
| portrait | Landscape | 469 | 8482 | 3052 | 2m 08s | 2.1 | 2.0 KB |
| portrait | High Contrast | 3964 | 45230 | 394 | 17m 10s | 3.1 | 8.9 KB |
| portrait | Fine Detail | 38055 | 86037 | 399 | 47m 03s | 25.2 | 75.4 KB |
| portrait | Line Art | 108 | 2309 | 888 | 35s | 1.9 | 1.3 KB |
| portrait | Logo | 127 | 2481 | 744 | 38s | 1.4 | 1.3 KB |
| portrait | Halftone Portrait | 5207 | 40339 | 316 | 16m 54s | 3.3 | 11.3 KB |
| portrait | Crosshatched Sketch | 755 | 22640 | 8859 | 5m 30s | 2.0 | 2.7 KB |

### ESP32 (embedded) limits (working width <= 160 px, path <= 8000 points)

| Image | Profile | Movements | Path length (units) | Joins (units) | Est. drawing time | Processing (ms) | Job size |
|---|---|---:|---:|---:|---:|---:|---:|
| fine_texture | Photograph | - | - | - | - | - | refused: too_large |
| fine_texture | Portrait | 377 | 42691 | 13653 | 10m 10s | 1.5 | 2.1 KB |
| fine_texture | Landscape | 100 | 2535 | 1537 | 37s | 1.8 | 1.3 KB |
| fine_texture | High Contrast | - | - | - | - | - | refused: too_large |
| fine_texture | Fine Detail | - | - | - | - | - | refused: too_large |
| fine_texture | Line Art | 2 | 951 | 555 | 13s | 1.3 | 1.1 KB |
| fine_texture | Logo | 3742 | 28798 | 5675 | 9m 37s | 3.3 | 8.4 KB |
| fine_texture | Halftone Portrait | 4439 | 46494 | 285 | 18m 03s | 2.9 | 9.8 KB |
| fine_texture | Crosshatched Sketch | 307 | 18609 | 5422 | 4m 26s | 1.7 | 1.8 KB |
| geometric | Photograph | - | - | - | - | - | refused: too_large |
| geometric | Portrait | 1461 | 86736 | 53262 | 20m 39s | 1.9 | 4.3 KB |
| geometric | Landscape | 2228 | 40779 | 7386 | 10m 35s | 3.0 | 5.5 KB |
| geometric | High Contrast | - | - | - | - | - | refused: too_large |
| geometric | Fine Detail | - | - | - | - | - | refused: too_large |
| geometric | Line Art | 808 | 18200 | 2591 | 4m 45s | 1.9 | 2.7 KB |
| geometric | Logo | 688 | 18796 | 2682 | 4m 46s | 1.5 | 2.5 KB |
| geometric | Halftone Portrait | 4029 | 41453 | 260 | 15m 58s | 3.0 | 9.0 KB |
| geometric | Crosshatched Sketch | 3288 | 63986 | 30198 | 15m 40s | 2.8 | 7.6 KB |
| high_contrast | Photograph | 6133 | 57032 | 391 | 26m 09s | 6.5 | 13.1 KB |
| high_contrast | Portrait | 528 | 53681 | 9103 | 12m 57s | 1.4 | 2.5 KB |
| high_contrast | Landscape | 381 | 8483 | 2260 | 2m 06s | 1.7 | 1.8 KB |
| high_contrast | High Contrast | - | - | - | - | - | refused: too_large |
| high_contrast | Fine Detail | - | - | - | - | - | refused: too_large |
| high_contrast | Line Art | 103 | 2636 | 930 | 40s | 1.3 | 1.3 KB |
| high_contrast | Logo | 102 | 2727 | 464 | 40s | 1.0 | 1.3 KB |
| high_contrast | Halftone Portrait | 2413 | 29330 | 371 | 10m 44s | 2.1 | 5.8 KB |
| high_contrast | Crosshatched Sketch | 666 | 32199 | 6754 | 7m 47s | 1.8 | 2.6 KB |
| landscape | Photograph | 6265 | 37461 | 391 | 16m 48s | 3.9 | 13.3 KB |
| landscape | Portrait | 304 | 19679 | 8108 | 4m 55s | 1.4 | 1.8 KB |
| landscape | Landscape | 521 | 9115 | 2029 | 2m 26s | 1.8 | 2.1 KB |
| landscape | High Contrast | 4181 | 47014 | 394 | 18m 11s | 4.7 | 9.3 KB |
| landscape | Fine Detail | - | - | - | - | - | refused: too_large |
| landscape | Line Art | 113 | 2477 | 658 | 40s | 1.3 | 1.3 KB |
| landscape | Logo | 80 | 1661 | 205 | 25s | 1.0 | 1.2 KB |
| landscape | Halftone Portrait | 2282 | 23562 | 307 | 9m 02s | 2.1 | 5.6 KB |
| landscape | Crosshatched Sketch | 585 | 15966 | 5905 | 4m 02s | 1.7 | 2.3 KB |
| line_drawing | Photograph | 1028 | 23216 | 391 | 6m 24s | 1.5 | 3.2 KB |
| line_drawing | Portrait | 22 | 1424 | 1284 | 21s | 1.4 | 1.1 KB |
| line_drawing | Landscape | 520 | 10306 | 833 | 2m 39s | 1.9 | 2.1 KB |
| line_drawing | High Contrast | 1014 | 33857 | 394 | 8m 55s | 1.2 | 3.2 KB |
| line_drawing | Fine Detail | 1394 | 34040 | 394 | 11m 20s | 1.5 | 3.9 KB |
| line_drawing | Line Art | 209 | 5360 | 651 | 1m 22s | 1.4 | 1.5 KB |
| line_drawing | Logo | 52 | 2208 | 958 | 33s | 1.0 | 1.2 KB |
| line_drawing | Halftone Portrait | 731 | 6124 | 129 | 2m 20s | 1.3 | 2.5 KB |
| line_drawing | Crosshatched Sketch | 294 | 6327 | 1534 | 1m 36s | 1.7 | 1.7 KB |
| logo | Photograph | 4614 | 45610 | 391 | 19m 50s | 4.0 | 10.1 KB |
| logo | Portrait | 609 | 56166 | 27171 | 13m 28s | 1.5 | 2.6 KB |
| logo | Landscape | 475 | 12008 | 3113 | 2m 53s | 1.8 | 2.0 KB |
| logo | High Contrast | 6219 | 53916 | 394 | 23m 18s | 5.2 | 13.3 KB |
| logo | Fine Detail | 6608 | 54331 | 394 | 25m 13s | 5.5 | 14.0 KB |
| logo | Line Art | 84 | 4281 | 766 | 1m 02s | 1.3 | 1.3 KB |
| logo | Logo | 78 | 4264 | 764 | 1m 01s | 1.0 | 1.2 KB |
| logo | Halftone Portrait | 1924 | 21916 | 200 | 8m 12s | 1.9 | 4.9 KB |
| logo | Crosshatched Sketch | 1323 | 34910 | 15807 | 8m 21s | 1.8 | 3.8 KB |
| low_contrast | Photograph | - | - | - | - | - | refused: too_large |
| low_contrast | Portrait | 137 | 21347 | 2903 | 5m 06s | 1.4 | 1.5 KB |
| low_contrast | Landscape | 65 | 1620 | 650 | 23s | 1.6 | 1.2 KB |
| low_contrast | High Contrast | 4004 | 45818 | 394 | 17m 30s | 2.9 | 9.0 KB |
| low_contrast | Fine Detail | - | - | - | - | - | refused: too_large |
| low_contrast | Line Art | 2 | 951 | 555 | 13s | 1.2 | 1.1 KB |
| low_contrast | Logo | 55 | 1425 | 367 | 21s | 1.0 | 1.2 KB |
| low_contrast | Halftone Portrait | 4439 | 42831 | 285 | 17m 02s | 2.8 | 9.8 KB |
| low_contrast | Crosshatched Sketch | 145 | 14736 | 1868 | 3m 30s | 1.4 | 1.4 KB |
| photo_detail | Photograph | - | - | - | - | - | refused: too_large |
| photo_detail | Portrait | 772 | 64326 | 38448 | 15m 27s | 1.6 | 3.0 KB |
| photo_detail | Landscape | 1525 | 24233 | 7032 | 6m 28s | 2.7 | 4.1 KB |
| photo_detail | High Contrast | - | - | - | - | - | refused: too_large |
| photo_detail | Fine Detail | - | - | - | - | - | refused: too_large |
| photo_detail | Line Art | 505 | 9817 | 2866 | 2m 38s | 1.7 | 2.1 KB |
| photo_detail | Logo | 632 | 9345 | 2148 | 2m 32s | 1.4 | 2.3 KB |
| photo_detail | Halftone Portrait | 4140 | 40389 | 258 | 15m 50s | 3.1 | 9.2 KB |
| photo_detail | Crosshatched Sketch | 2103 | 45908 | 24113 | 11m 17s | 2.4 | 5.3 KB |
| portrait | Photograph | - | - | - | - | - | refused: too_large |
| portrait | Portrait | 367 | 37021 | 17750 | 8m 58s | 1.5 | 2.1 KB |
| portrait | Landscape | 368 | 7552 | 2510 | 1m 53s | 1.7 | 1.8 KB |
| portrait | High Contrast | 3964 | 45230 | 394 | 17m 10s | 3.2 | 8.9 KB |
| portrait | Fine Detail | - | - | - | - | - | refused: too_large |
| portrait | Line Art | 82 | 3022 | 1258 | 45s | 1.3 | 1.2 KB |
| portrait | Logo | 96 | 2478 | 832 | 37s | 1.0 | 1.3 KB |
| portrait | Halftone Portrait | 4071 | 35832 | 285 | 14m 25s | 2.6 | 9.0 KB |
| portrait | Crosshatched Sketch | 625 | 19926 | 7825 | 4m 51s | 1.6 | 2.4 KB |

Peak resident memory of the benchmark process: 6804 KB (desktop; includes all images held at once).


* Slowest desktop case: about 33 ms for 44,000 movements.
* Simulator speed: a complete 4-minute drawing runs in about 30 ms of host
  time in the headless tests; the interactive simulator offers 0.25× to 64×
  real time.
* Largest drawing in the regression set: 44,365 movements, an 88 KB job
  file (about 2 bytes per movement).
* Test suites: 87 unit, 31 integration, 14 simulator/network, 4 regression
  (81 image/profile combinations) and the browser end-to-end test; together
  under 40 s.

## Observations for the algorithms

From the regression table (`tests/image_regression/reference.tsv`, rendered
paths in `tests/image_regression/reference/`):

* Raster profiles (Photograph, High Contrast, Fine Detail) give the most
  faithful tone but the longest drawings (tens of minutes to over an hour at
  the default, uncalibrated speed) and the most movements.
* Crosshatch and outline styles are much shorter, but 25–50 % of their line
  length is joining strokes, which are visible on a real Etch A Sketch.
* Line Art produces nothing for images without sharp edges (low-contrast and
  fine-texture test images): it is refused with a message.

Drawing times assume the default machine (4 steps per unit, 90 units/s) and
say nothing about real motors.

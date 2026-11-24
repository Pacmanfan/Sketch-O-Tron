# Sketch-O-Tron — Performance and Device Measurements

Everything here was measured, on 2026-11-23/24, with the code of this
revision. Nothing is an estimate unless it says so. Two machines:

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
| Firmware image (`firmware.bin`) | 1,770,256 bytes, 84 % of the 2,097,152-byte application partition |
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
| Lowest during the conversion benchmark, Wi-Fi off | 27.7 KB | — |
| Lowest during the conversion benchmark, Wi-Fi on | 14.8 KB | — |
| After a large conversion with Wi-Fi on (results held for preview) | 64 KB | 30 KB |

The access point costs about 70 KB. LVGL has its own 28 KB pool; its peak
use over every screen, a dialog and the on-screen keyboard was 14.8 KB.

These numbers are the reason for the device limits
(`ResourceLimits::embedded()` in `core/image/image.cpp`):

| Limit | Value | With little free heap (below 110 KB, i.e. Wi-Fi on) |
|---|---:|---:|
| Upload size / source image | 192 KB, at most 320 × 240 pixels (640 per side) | same |
| Stored artwork | 160 pixels on the long side | same |
| Working image width | 160 pixels | 112 pixels |
| Movements per drawing | 8,000 | 4,000 |
| Stored job | 48 KB | same |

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

### Wi-Fi off — 29 of 36 succeed, 7 refused as too large, none out of memory

| Artwork | Profile | Result | Movements | Est. time | Convert (ms) | Path (ms) | Wall (s) | Min free heap |
|---|---|---|---:|---:|---:|---:|---:|---:|
| Sketch-O-Tron | Photograph | ok | 6902 | 1306s | 476 | 1428 | 2.1 | 68812 |
| Sketch-O-Tron | Portrait | ok | 723 | 1074s | 509 | 161 | 0.9 | 68812 |
| Sketch-O-Tron | Landscape | ok | 665 | 226s | 605 | 288 | 1.1 | 53968 |
| Sketch-O-Tron | High Contrast | ok | 7164 | 1474s | 500 | 1665 | 2.4 | 53968 |
| Sketch-O-Tron | Fine Detail | too_large | | | | | 0.9 | 53968 |
| Sketch-O-Tron | Line Art | ok | 90 | 72s | 632 | 36 | 1.0 | 53968 |
| Sketch-O-Tron | Logo | ok | 114 | 73s | 538 | 44 | 1.0 | 53968 |
| Sketch-O-Tron | Halftone Portrait | ok | 2190 | 597s | 558 | 510 | 1.3 | 38784 |
| Sketch-O-Tron | Crosshatched Sketch | ok | 1874 | 662s | 547 | 365 | 1.1 | 38784 |
| Rings | Photograph | too_large | | | | | 0.8 | 38784 |
| Rings | Portrait | ok | 1047 | 1147s | 536 | 222 | 0.9 | 37456 |
| Rings | Landscape | ok | 1631 | 441s | 690 | 515 | 1.6 | 36552 |
| Rings | High Contrast | too_large | | | | | 0.9 | 36552 |
| Rings | Fine Detail | too_large | | | | | 1.0 | 36552 |
| Rings | Line Art | ok | 524 | 172s | 690 | 215 | 1.3 | 36552 |
| Rings | Logo | ok | 694 | 184s | 539 | 160 | 1.0 | 36552 |
| Rings | Halftone Portrait | ok | 4016 | 956s | 560 | 677 | 1.5 | 27728 |
| Rings | Crosshatched Sketch | ok | 2779 | 807s | 548 | 655 | 1.6 | 27728 |
| Mountains | Photograph | too_large | | | | | 1.7 | 27728 |
| Mountains | Portrait | ok | 442 | 556s | 537 | 110 | 0.9 | 27728 |
| Mountains | Landscape | ok | 438 | 142s | 636 | 264 | 1.3 | 27728 |
| Mountains | High Contrast | ok | 6840 | 1515s | 528 | 1978 | 2.7 | 27728 |
| Mountains | Fine Detail | too_large | | | | | 0.9 | 27728 |
| Mountains | Line Art | ok | 118 | 50s | 636 | 38 | 0.9 | 27728 |
| Mountains | Logo | ok | 38 | 25s | 541 | 23 | 1.0 | 27728 |
| Mountains | Halftone Portrait | ok | 3319 | 801s | 561 | 642 | 1.6 | 27712 |
| Mountains | Crosshatched Sketch | ok | 683 | 410s | 550 | 229 | 1.3 | 27712 |
| Sphere | Photograph | ok | 4852 | 916s | 513 | 807 | 1.8 | 27712 |
| Sphere | Portrait | ok | 244 | 313s | 511 | 81 | 0.9 | 27712 |
| Sphere | Landscape | ok | 290 | 94s | 627 | 255 | 1.3 | 27712 |
| Sphere | High Contrast | ok | 3951 | 1040s | 502 | 727 | 1.5 | 27712 |
| Sphere | Fine Detail | too_large | | | | | 1.2 | 27712 |
| Sphere | Line Art | ok | 55 | 27s | 654 | 22 | 0.9 | 27712 |
| Sphere | Logo | ok | 72 | 20s | 540 | 25 | 1.0 | 27712 |
| Sphere | Halftone Portrait | ok | 1456 | 390s | 558 | 311 | 1.3 | 27712 |
| Sphere | Crosshatched Sketch | ok | 447 | 217s | 549 | 211 | 1.0 | 27712 |

Largest practical drawing: about 7,100 movements (job file 13–15 KB).
The seven refusals are raster conversions whose path would exceed 8,000
movements; the message tells the user to lower the detail level or widen the
line spacing.

### Wi-Fi on — 29 of 36 succeed, 7 refused as too large, none out of memory

Conversions run at 112 pixels wide and at most 4,000 movements.

| Artwork | Profile | Result | Movements | Est. time | Convert (ms) | Path (ms) | Wall (s) | Min free heap |
|---|---|---|---:|---:|---:|---:|---:|---:|
| Sketch-O-Tron | Photograph | ok | 3453 | 763s | 362 | 688 | 1.4 | 35788 |
| Sketch-O-Tron | Portrait | ok | 458 | 734s | 268 | 253 | 0.9 | 35352 |
| Sketch-O-Tron | Landscape | ok | 416 | 190s | 359 | 222 | 0.9 | 31572 |
| Sketch-O-Tron | High Contrast | ok | 3569 | 894s | 264 | 809 | 1.6 | 31572 |
| Sketch-O-Tron | Fine Detail | too_large | | | | | 0.9 | 31572 |
| Sketch-O-Tron | Line Art | ok | 79 | 72s | 323 | 83 | 0.9 | 31572 |
| Sketch-O-Tron | Logo | ok | 78 | 70s | 263 | 41 | 0.9 | 31572 |
| Sketch-O-Tron | Halftone Portrait | ok | 1150 | 390s | 269 | 386 | 1.0 | 31532 |
| Sketch-O-Tron | Crosshatched Sketch | ok | 1101 | 482s | 262 | 296 | 1.0 | 31532 |
| Rings | Photograph | too_large | | | | | 0.8 | 31532 |
| Rings | Portrait | ok | 661 | 762s | 270 | 292 | 1.0 | 31532 |
| Rings | Landscape | ok | 1153 | 407s | 389 | 501 | 1.3 | 15612 |
| Rings | High Contrast | too_large | | | | | 0.5 | 15612 |
| Rings | Fine Detail | too_large | | | | | 0.5 | 15612 |
| Rings | Line Art | ok | 427 | 175s | 389 | 244 | 1.0 | 15612 |
| Rings | Logo | ok | 540 | 175s | 263 | 300 | 1.0 | 15612 |
| Rings | Halftone Portrait | ok | 2106 | 616s | 270 | 488 | 1.0 | 14780 |
| Rings | Crosshatched Sketch | ok | 1505 | 573s | 263 | 493 | 1.0 | 14780 |
| Mountains | Photograph | too_large | | | | | 1.2 | 14780 |
| Mountains | Portrait | ok | 310 | 393s | 268 | 165 | 1.0 | 14780 |
| Mountains | Landscape | ok | 324 | 133s | 326 | 269 | 1.0 | 14780 |
| Mountains | High Contrast | ok | 3388 | 927s | 261 | 968 | 1.4 | 14780 |
| Mountains | Fine Detail | too_large | | | | | 0.5 | 14780 |
| Mountains | Line Art | ok | 106 | 50s | 328 | 97 | 1.0 | 14780 |
| Mountains | Logo | ok | 31 | 25s | 264 | 20 | 0.5 | 14780 |
| Mountains | Halftone Portrait | ok | 1629 | 505s | 268 | 448 | 1.0 | 14780 |
| Mountains | Crosshatched Sketch | ok | 424 | 304s | 262 | 305 | 1.0 | 14780 |
| Sphere | Photograph | ok | 2399 | 554s | 389 | 399 | 1.0 | 14780 |
| Sphere | Portrait | ok | 159 | 221s | 275 | 125 | 0.9 | 14780 |
| Sphere | Landscape | ok | 227 | 92s | 395 | 178 | 0.9 | 14780 |
| Sphere | High Contrast | ok | 1977 | 655s | 262 | 475 | 1.0 | 14780 |
| Sphere | Fine Detail | too_large | | | | | 0.9 | 14780 |
| Sphere | Line Art | ok | 37 | 24s | 351 | 50 | 1.0 | 14780 |
| Sphere | Logo | ok | 55 | 20s | 264 | 23 | 0.5 | 14780 |
| Sphere | Halftone Portrait | ok | 741 | 249s | 268 | 296 | 1.0 | 14780 |
| Sphere | Crosshatched Sketch | ok | 252 | 158s | 261 | 201 | 1.0 | 14780 |

After the benchmark, with Wi-Fi still on, a Photograph conversion (3,453
movements) was followed by downloads of the before/after previews (4.6 KB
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

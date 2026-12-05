# Line Drawing on the Device — Design Stage

**Request:** REQ-CHAT-20261205-017. The PC vectorizer
(`tools/vectorize/vectorize.py`, SOT-GAL-007) is to run **on the board**, and the
line drawing becomes **the default look for every picture**. The owner's words:
"line drawing wins every single time and should be the default on the device";
"Do what you need to do to make room and to optimize for memory".
A picture that already has a PC drawing (an SVG) keeps using it.

This file delivers only the **design stage**. It answers the stage's questions by
measurement and chooses the design. Nothing in `core/` is changed yet.

| | |
|---|---|
| **Work** | WORK-000087 |
| **Decision** | ADR-000215 |
| **Evidence** | VER-000090: prototypes, every result, the reproduction commands and the test run |
| **Requirements** | SOT-IMG-006, SOT-GAL-007, SOT-STO-003 and SOT-PERF-001. None is changed here; step 5 of §9 changes them. |
| **Code basis** | The scorer was built from commit `8240941` in a separate worktree. Later commits up to `a836f93` do not touch the scoring path: they change `app.*`, `library.*`, the partition table and the host heap accounting. |
| **Date** | 2026-12-05 |

> **Status of this document.** This is a design and a plan, not a requirement.
> The accuracy figures for the device design are **estimates**. They come from a
> Python prototype whose drawings are scored by the device's own C++ pipeline.
> The figure of record will come from the C++ port through `sot-art-lab`
> (§9 step 6). The memory figures for the device are **estimates**: counts
> measured by the prototype, multiplied by planned data layouts. They were
> **not** measured on the board, and the board was not used.

### Reading this report

| Label | Meaning |
|---|---|
| **Measured (prototype)** | A drawing was made by the Python prototype (`proto.py` in VER-000090) and scored by `sot-art-lab score-svg`. That scorer is the device's SVG reader, planner, margin (20 units in 559 × 388) and embedded limits, compared with the full original. It is the same scorer as SOT-GAL-007, and it is built from the C++ core. |
| **Measured (C++)** | Produced by the C++ core alone, with `sot-art-lab score-svg` or `analyze`. |
| **Estimate** | Arithmetic from measured counts and planned layouts, or from recorded board figures. The basis is always given. |

**Accuracy** is 100 × (0.6 F1 + 0.2 tone + 0.2 structure), with F1 taken from the
precision and recall of the line within 0.5 mm (SOT-GAL-007). The mean of the 24
pictures is the main figure. The 95 % interval is a bootstrap over the 24 pictures
(20,000 resamples), and differences are paired by picture.

**Paper crossed** was added for this stage. The device draws one continuous
line, so everything it moves over is drawn. This figure is the length of the path
**as the device plans it** (`pathdump`, the same pipeline as the scorer) that runs
over bare paper, meaning outside the ink of the original at K = 2. Path segments
on the border of the area (the way in) are left out. It is given in cm.

**K** is the number of working pixels per drawing unit (1 unit = 0.256 mm). The
area inside the margin is 519 × 348 units:

| K | Working picture | Note |
|---|---|---|
| 2 | 1038 × 696 | What the PC works at |
| 1 | 519 × 348 | |
| 0.31 | 160 × 107 | Today's working canvas on the device |

**Reproduced first** (both Measured (C++)):

* The 24 PC drawings (`examples/gallery/svg/`) score **94.55**. This equals `measures.tsv`.
* Today's best raster look per picture scores **74.30**. This is the best of the 8 looks for each picture, using `sot-art-lab analyze` on the gallery bundle.

The prototype run at K = 2, with the originals and each picture's searched
parameters, gives **94.55**. That is vectorize.py's own result.

---

## 1. Summary

1. **Resolution.** With each picture's searched parameters, accuracy falls
   slowly from 94.55 at K = 2:
   * 93.66 at K = 1;
   * 92.76 at K = 0.75;
   * 91.11 at K = 0.5;
   * 88.61 at the 160 px canvas (K = 0.31).
2. **Fixed defaults replace the per-picture search.** One fixed set of tone
   parameters for every picture ("tone for all", the median of the searched
   values) loses only 0.72 against the search at K = 1. That loss is within
   noise: CI −0.28 to +1.95.
   * No cheap automatic rule (Otsu threshold, run lengths, a choice of method)
     beat "tone for all".
   * Ink (Otsu threshold) fails on some pictures from the stored copy, down to 60.1.
3. **The stored 160 px copy is enough.** With the tone defaults, the stored copy
   scores as well as a 480 px JPEG decoded at the working size:
   * difference +0.09, CI −0.20 to +0.37;
   * it is also as good as the full original.

   The stored copy is also already resident: the device's framed 160 px canvas
   costs only 0.14 against it. **No new decoder is needed**, and the 64 KB /
   160 px upload limits stay.
4. **Every device substitute is accurate.**

   Identical to the PC, byte for byte:
   * disk opening on bitsets;
   * speck removal without labels;
   * the read-only tracer on the 1-bit skeleton;
   * Zhang–Suen on a 1-bit mask, which is vectorize.py's own algorithm.

   Within 0.2 of the PC:
   * the banded integer Gaussian;
   * contour tracing by boundary pixels;
   * streaming row hatching.

   All of them together cost 0.11 (CI −0.35 to +0.14).
5. **Routing.** The whole-picture postman route does not fit the device. On the
   PC strokes its graph has up to 6,653 nodes and 60,000 join candidates.

   Instead, a **tiled postman route** works on tiles of a bounded number of
   stroke ends, one tile at a time. It loses nothing measurable against the
   whole-picture route.

   **Today's device planner** costs about 3 points on the same strokes and
   crosses about 2.6 times the paper:

   | Router | Accuracy | Paper crossed |
   |---|---:|---:|
   | Tiled postman | 92.85 | 21.4 cm |
   | Today's planner | 89.86 | 56.5 cm |

   The difference is −2.99, CI −3.87 to −2.18.
6. **Chosen design** (ADR-000215):
   * the **tone method** (XDoG centre lines plus two hatched tone levels) with
     fixed defaults;
   * from the **resident 160 px canvas**;
   * at the largest **K the free memory allows** (five tiers, §7);
   * routed by the **tiled postman**;
   * drawn by the planner **as written**.
7. **Expected accuracy** on these 24 pictures, all Estimates:

   | Situation | Expected tier | Accuracy | 95 % CI | Against the PC | Against today's device |
   |---|---|---:|---|---:|---:|
   | Wi-Fi off | Tier 1, about 44 KB | **92.85** | 91.7–93.9 | −1.70 | +18.6 |
   | Wi-Fi on | Tier 3, about 19 KB | **92.18** | 91.1–93.1 | −2.37 | +17.9 |

   * The PC reaches 94.55. Today's device reaches 74.30.
   * **The line drawing beats today's best raster look on 24 of 24 pictures,
     in every tier.** The smallest margin is +3.1.
   * Porting the prototype to C++ adds an estimated ±0.5.
8. **Flash.** About 2,100 new lines, which comes to about 47–62 KB (Estimate,
   calibrated on today's modules). After ADR-000214, 562,064 B are free in
   the application partition.

---

## 2. Method

* **Pictures.** These are the 24 owner's pictures that have PC drawings
  (`examples/gallery/catalog.json`, kind `raster`). The inputs are:
  * the originals from `examples/artwork/`;
  * the device's stored 160 px grey copies (`build/gallery/<id>.gray` from
    `tools/gallery/build_gallery.py`);
  * JPEG uploads made the way the browser makes them: reduced to N px, then
    quality stepped down from 90 to 40 until the file is at most 64 KB.
* **Prototype** (`proto.py`, `rules.py` and `run.py` in VER-000090, Python +
  OpenCV). It is vectorize.py's two methods with K as a parameter:
  * **ink:** threshold, then centre lines, plus opening for broad ink, inset
    outlines and hatching;
  * **tone:** XDoG lines, then centre lines, plus hatched tone levels.

  It also has every device substitute, behind a switch.

  The constants that vectorize.py gives in pixels at K = 2 are converted to
  units, so that K = 2 reproduces vectorize.py exactly (94.55 above).
* **Routes** (all in the prototype):

  | Route | What it does |
  |---|---|
  | **postman** | vectorize.py's: MST joins over a paper cost, odd nodes paired by retracing (Dijkstra) or by a straight join, then a Hierholzer walk. |
  | **tiled** | The same, over tiles. Tiles are made by recursive median split of the stroke midpoints, with at most *cap* stroke ends per tile. Tiles are visited nearest first. Each tile is entered from where the last one ended, and the pair left open is chosen for the cheapest way in. |
  | **pN** | Retrace candidates per odd node limited to N, and straight candidates to min(8, N). |
  | **greedy** | A bounded walk without matching. |
  | **device** | Today's planner: unordered strokes, greedy batches, A* joins through ink. |

* **Scoring.** Every drawing is written as an SVG. Routed drawings carry
  `data-sot-order="as-written"`. Each SVG is scored by `sot-art-lab score-svg`
  and planned by `pathdump`, a 90-line C++ wrapper around
  `runConversionPipeline` with the same input as the scorer, for the paper
  measure. The runs use the C++ core from a separate worktree; the prototype
  does no scoring of its own.

---

## 3. Question 1 — Resolution

The originals were run with each picture's searched parameters (scaled to K)
and the PC's postman route. Measured (prototype):

| K | Working picture | Accuracy | Lowest | Precision | Recall | Tone | Structure | Paper crossed, cm | Minutes |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 2.0 (the PC) | 1038 × 696 | 94.55 | 89.1 | 0.988 | 0.984 | 0.875 | 0.894 | 7.6 | 15.3 |
| 1.5 | 779 × 522 | 93.76 | 87.5 | 0.981 | 0.985 | 0.853 | 0.886 | 8.6 | 16.0 |
| 1.0 | 519 × 348 | 93.66 | 88.9 | 0.982 | 0.974 | 0.868 | 0.881 | 6.6 | 15.6 |
| 0.75 | 390 × 261 | 92.76 | 87.5 | 0.980 | 0.957 | 0.855 | 0.879 | 7.1 | 15.5 |
| 0.5 | 260 × 174 | 91.11 | 83.5 | 0.981 | 0.935 | 0.826 | 0.860 | 10.8 | 15.2 |
| 0.31 (160 px) | 160 × 107 | 88.61 | 77.2 | 0.971 | 0.905 | 0.814 | 0.812 | 42.4 | 14.8 |

**Recall** is what resolution costs: thin lines merge or vanish.

For the chosen design (tone defaults, stored 160 px copy, `tiled1024p4`), the
curve is flatter. Measured (prototype):

| K | 1.25 | 1.0 | 0.75 | 0.625 | 0.5 | 0.31 |
|---|---:|---:|---:|---:|---:|---:|
| Accuracy | 92.98 | 92.86 | 92.69 | 92.49 | 92.28 | 90.15 |
| Lowest | 85.5 | 85.4 | 86.5 | 83.7 | 81.2 | 80.5 |
| Paper crossed, cm | 17.2 | 18.1 | 21.6 | 22.9 | 25.6 | 57.3 |

The gain above K = 1 is 0.12, which does not pay for its memory. From K = 1 to
0.75 the cost is 0.37, CI +0.15 to +0.67. **Use K = 1 when memory allows, and
smaller K only when memory forces it.**

## 4. Question 2 — Fixed defaults and automatic rules against the search

The originals were run with the postman route. The rules look only at the
working picture, never at the original or a score. Measured (prototype), K = 1:

| Rule | Accuracy | Lowest | Precision | Recall | Paper crossed, cm |
|---|---:|---:|---:|---:|---:|
| Searched per picture (the PC) | 93.66 | 88.9 | 0.982 | 0.974 | 6.6 |
| The right method known, its median values (oracle) | 92.44 | 85.2 | 0.979 | 0.971 | 4.9 |
| The right method known, vectorize.py's start values (oracle) | 92.49 | 87.8 | 0.979 | 0.976 | 7.7 |
| The better of ink and tone per picture, median values (oracle) | 93.34 | — | — | — | — |
| **Tone for every picture** (median values) | **92.94** | 85.2 | 0.977 | 0.988 | 16.1 |
| Ink for every picture (median values) | 92.17 | 85.2 | 0.979 | 0.964 | 3.1 |
| Ink, threshold by Otsu | 92.16 | 88.2 | 0.982 | 0.978 | 8.9 |
| Method by a rule + Otsu + run-length thickness | 90.65 | 86.7 | 0.980 | 0.967 | 8.8 |
| Best single-feature method rule, leave-one-out | 92.88 | — | — | — | — |

The same at K = 0.75:

| Rule | Accuracy | Lowest |
|---|---:|---:|
| Tone for every picture | 92.52 | 85.3 |
| Ink, Otsu | 92.02 | 86.9 |
| Ink for every picture | 91.16 | **67.4** (fern) |

**From the stored 160 px copy** (K = 1, `tiled1024p4`). Measured (prototype):

| Rule | Accuracy | Lowest |
|---|---:|---:|
| **Tone for every picture** | **92.86** | 85.4 |
| The searched values | 91.40 | 82.2 |
| Ink, Otsu | 89.97 | **60.1** (fern) |
| Better of the two methods (oracle) | 93.03 | — |

**Tone defaults compared** (stored copy, K = 1). Measured (prototype):

| Variant | Accuracy | Lowest | Paper crossed, cm | Minutes |
|---|---:|---:|---:|---:|
| **A: median of the search** (sigma 1.2, edge 0.5, levels 0.35/0.6, spacing 3.4, angle 45) | **92.86** | 85.4 | 18.1 | 12.9 |
| B: vectorize.py start values (sigma 0.8, spacing 2.5) | 92.23 | 86.4 | 20.3 | 16.7 |
| C: spacing 2.5 | 92.46 | 86.3 | 18.8 | 15.9 |
| D: three levels 0.25/0.45/0.65 | 92.67 | 86.6 | 24.6 | 16.8 |
| E: three levels, spacing 2.6 | 91.31 | 86.6 | 27.4 | 20.5 |
| F: sigma 0.8 | 92.70 | 85.3 | 20.2 | 13.5 |
| G: levels 0.3/0.55/0.8 | 89.23 | 85.1 | 90.2 | 19.4 |
| H: sigma 1.8 | 92.86 | 83.6 | 15.2 | 12.2 |

Tone islands smaller than (2 spacings)², as in vectorize.py, are best
(A at the framed canvas). Larger thresholds lose 0.06–0.22:

| Islands removed below | (2 spacings)² | (3 spacings)² | (4 spacings)² | (6 spacings)² |
|---|---:|---:|---:|---:|
| Accuracy | 92.85 | 92.79 | 92.72 | 92.63 |

**Answer.**
* Use **one fixed default: tone, variant A**.
* The search's advantage at K = 1 is 0.72, CI −0.28 to +1.95: not significant.
* Tone beats ink for all by 0.77, CI −0.09 to +1.67, and has no collapse.
* No automatic rule beat "tone for all".
* Caveat: A is the median of the search on these same 24 pictures, and the
  rules' thresholds were set by looking at them. The figures are therefore
  optimistic for unseen pictures (§10).

## 5. Question 3 — Device-feasible substitutes

The originals were run with each picture's searched parameters and the
postman route. Every substitute is switched on alone, then all together.
Measured (prototype), K = 1:

| Substitute | Accuracy | Lowest | Precision | Recall | Paper crossed, cm | Note |
|---|---:|---:|---:|---:|---:|---|
| PC (vectorize.py, OpenCV) | 93.66 | 88.9 | 0.982 | 0.974 | 6.6 | baseline |
| Banded separable integer Gaussian, 8-bit (Q12 kernel to 3σ, edge rows repeated) | 93.44 | 87.4 | 0.979 | 0.974 | 6.8 | for XDoG and the tone blur |
| The same, 16-bit | 93.47 | 87.9 | 0.979 | 0.974 | 6.4 | |
| Disk opening on bitsets (row spans of the same ellipse) | 93.66 | 88.9 | 0.982 | 0.974 | 6.6 | **identical SVGs** |
| Square opening (cheaper) | 93.22 | 87.9 | 0.981 | 0.972 | 6.6 | rejected |
| Speck removal by fills bounded to the minimum area, started only at a component's first pixel in raster order (no set W, NW, N or NE neighbour), no labels | 93.66 | 88.9 | 0.982 | 0.974 | 6.6 | **identical SVGs**; exact by construction |
| Zhang–Suen thinning on a 1-bit mask | 93.66 | 88.9 | 0.982 | 0.974 | 6.6 | vectorize.py's own thinning: identical by construction |
| Read-only tracer on the 1-bit skeleton (node-ness computed when needed; each chain walked from both ends and kept from the end first in raster order; pure loops from their first pixel) | 93.66 | 88.9 | 0.982 | 0.974 | 6.6 | **identical SVGs** |
| Contours by boundary pixels + thinning + the same tracer | 93.49 | 88.9 | 0.980 | 0.974 | 6.6 | for the ink method only |
| Streaming row hatching: open run per hatch line, joins to the next line within 2.5 spacings, decided in a band | 93.58 | 88.9 | 0.982 | 0.974 | 6.5 | |
| The same, runs only (no joins) | 93.51 | 88.9 | 0.980 | 0.974 | 6.4 | |
| **All device substitutes together** | **93.55** | 87.8 | 0.981 | 0.974 | 6.3 | −0.11 (CI −0.35 to +0.14) |

The same at K = 0.75 (PC 92.76):

| Substitute | Accuracy |
|---|---:|
| blur q8 | 92.75 |
| blur q16 | 92.73 |
| bitset opening | 92.76 |
| square opening | 92.17 |
| speck fill | 92.76 |
| tracer | 92.76 |
| boundary contours | 92.76 |
| hatch stream | 92.81 |
| hatch runs | 92.94 |
| **all** | **92.67** |

**Blurring on the 160 px canvas.** The tone method's blurs (XDoG's two
Gaussians and the tone blur) can run on the 160 px canvas, with the results
upsampled bilinearly where they are thresholded. No blurred image the size of
the working picture then exists. Measured (prototype), stored copy, tone A:

| Where the blurs run | K = 1 | K = 0.75 | K = 0.5 |
|---|---:|---:|---:|
| At the working size (float) | 92.86 | 92.69 | 92.28 |
| On the 160 px copy, 16-bit | 93.04 | — | — |
| On the 160 px copy, 8-bit | 93.00 | 92.61 | 92.26 |

**Routing.** The PC strokes from the originals with searched parameters.
Measured (prototype), K = 1:

| Route | Accuracy | Lowest | Precision | Paper crossed, cm |
|---|---:|---:|---:|---:|
| Whole-picture postman (vectorize.py) | 93.66 | 88.9 | 0.982 | 6.6 |
| Postman, joins not cut at ink | 93.70 | 87.9 | 0.983 | 6.7 |
| Postman, 4 / 2 candidates per odd node | 93.65 / 93.68 | 88.9 / 88.9 | 0.982 / 0.983 | 7.1 / 7.1 |
| Tiles of 4096 / 2048 / 1024 stroke ends | 93.73 / 93.80 / 93.77 | 87.9 / 88.3 / 88.0 | 0.983 / 0.984 / 0.984 | 7.2 / 8.6 / 9.9 |
| Tiles of 512 / 256 | 93.76 / 93.58 | 87.8 / 87.4 | 0.984 / 0.982 | 11.7 / 13.9 |
| Bounded greedy walk (no matching) | 93.17 | 86.7 | 0.975 | 14.1 |
| **Today's device planner** | **92.01** | 85.2 | 0.968 | **35.2** |

The router's paper map can be coarse. Tiles of 1024, 4 candidates; the map
holds one bit per cell:

| Ink map cell | Accuracy | Paper crossed, cm |
|---|---:|---:|
| Full resolution | 93.75 | 10.5 |
| 2 units | 93.65 | 11.7 |
| 4 units | 93.57 | 13.4 |
| 8 units | 93.36 | 15.4 |

## 6. Question 4 — Input

Each picture's searched parameters, `postman`. Measured (prototype):

| Source | K = 1 | K = 0.75 |
|---|---:|---:|
| Stored 160 px copy, bilinear | 91.29 | 90.76 |
| Stored copy, nearest (today's resampling) | 90.79 | 90.39 |
| JPEG upload of 320 px | 93.02 | 92.40 |
| JPEG upload of 480 px | 93.26 | 92.95 |
| JPEG upload of 640 px | 93.24 | 92.85 |

JPEG size limits:
* A 480 px JPEG fits 64 KB only at reduced quality: median 59.8 KB, quality
  below 90 for 11 of 24 pictures.
* A 640 px JPEG does not fit 64 KB for 3 pictures, even at quality 40.

With **the tone defaults** (`tiled1024p4`, K = 1), the larger input buys
nothing. Measured (prototype):

| Source | Accuracy | Lowest |
|---|---:|---:|
| Original | 92.79 | 86.4 |
| JPEG 480 px | 92.77 | 86.8 |
| **Stored 160 px copy** | **92.86** | 85.4 |
| The device's framed 160 px canvas (`Converted::tone`, the "before" view) | 92.85 | 85.1 |
| Framed 112 px canvas (today's low-memory width) | 91.56 | **75.3** |

Paired differences:
* Stored copy against JPEG 480 px: +0.09 (CI −0.20 to +0.37).
* Framed canvas against stored copy: −0.14 (CI −0.39 to +0.07).
* With the searched parameters, the JPEG is better (+1.97, CI +1.15 to +2.96).
  That needs a per-picture search the device does not have.

**Decoders** (Verified (code): the ESP-IDF headers in `~/.platformio/packages`).
None is needed for this design. They are recorded for a later decision.

* **TJpgDec in ROM** (`esp32/rom/tjpgd.h`):
  * 512-byte input buffer;
  * RGB888 output per MCU;
  * 1/2, 1/4 and 1/8 scaling;
  * baseline only, no progressive;
  * a work pool of about 3 KB (TJpgDec's documented size; not measured).
* **tinfl in ROM** (`miniz.h`): the decompressor struct alone is about 11 KB
  (three Huffman tables of 3,488 B). Streaming PNG needs a further 32 KB
  window (`TINFL_LZ_DICT_SIZE`), which does not fit with Wi-Fi on.
* **PNGdec** is not in ROM.

The audit's step 3.4 (streaming decoder, ADR) stays as it is.

**Answer.** Use the **framed 160 px canvas**, always at 160 px wide for lines,
even when today's low-memory rule would choose 112. It is already resident,
because it is the "before" view.

The 112 px canvas costs 1.29 points (minimum 75). Its memory is better spent
on K. The 160 canvas at Tier 3 gives 92.18; the 112 canvas at Tier 1 settings
gives 91.56.

## 7. Question 5 — Memory per stage, tiers, flash

### 7.1 The stages

All are Estimates: planned layouts × the maxima measured over the 24
pictures. The working canvas (160 × 107, about 17 KB) and the 12 KB process
stack are allocated before the stage runs. They are outside the budget.

* **A. XDoG lines into the edge bitset.**
  * Two separable integer Gaussians run on the 160 px canvas, in row bands (a
    ring of 2R + 1 16-bit rows each).
  * Two blurred rows are upsampled bilinearly per working row.
  * The threshold is (21 g1 − 20 g2) < 0.75 + atanh(edge − 1)/8.
  * Each working row is written into a 1-bit image of the working size.
  * The speck removal of the edge mask removes islands under (1.0 K)² px. That
    is nothing for K ≤ 1, so it is left out.
* **B. Thinning and tracing.**
  * Zhang–Suen runs in place on the bitset. Each sub-iteration keeps three row
    copies, so its decisions see the previous state.
  * Measured iterations:

    | K | Median | Maximum |
    |---|---:|---:|
    | 1 | 13 | 81 |
    | 0.75 | 10 | 61 |

  * The read-only tracer then follows the skeleton into a chain buffer. Spurs
    under 6 K are dropped.
  * Each chain is smoothed and simplified (Douglas–Peucker, 0.3 K) in place,
    and appended to the stroke IR.
  * A chain longer than the buffer is cut there; the cut becomes a node.
* **C. Tone hatching**, per level (0.35 at 45°, 0.6 at 105°).
  * The tone blur runs on the canvas in a band.
  * The level's mask is made row by row.
  * The mask is kept in a ring of A + 1 rows, where A = (2 × spacing × K)² is
    the island limit.
    * An island under A pixels starts at its first pixel in raster order, so
      it spans fewer than A rows. The banded fill is therefore exact.
  * Hatch lines keep their open run and their last end. Runs and joins go to
    the stroke IR.
* **D. Tiled postman route.**
  * The stroke IR is split into tiles of at most *cap* stroke ends: median
    split of midpoints, made by histogram passes over the file.
  * Each tile, in turn, gets:
    * nodes: ends merged within 1 px, through a 32 × 32 spatial grid;
    * joins: the MST over each node's 12 nearest nodes in other components,
      costed as paper crossed + 0.05 × length. Borůvka finds it without a
      candidate list.
    * pairing of the odd nodes: each odd node's candidates are made in cost
      order when needed, and a heap of odd nodes merges them. This is the same
      matching as sorting all candidates.
    * the open pair chosen for the cheapest way in;
    * an Euler walk;
    * the walk written as an **ordered** stroke set.
  * The ink map (one bit per cell) stays resident across tiles.
* **E. Path.** The planner reads the ordered set **as written**, as it does for
  `data-sot-order="as-written"` SVGs. There is no second ordering. The path
  goes to the path store as today.

### 7.2 Memory per stage and tier

Estimate, from `memory_model.py` in VER-000090.

| Stage | Tier 1 (K = 1, 519 × 348) | Tier 2 (K = 1, 519 × 348) | Tier 3 (K = 0.75, 390 × 261) | Tier 4 (K = 0.5, 260 × 174) | Tier 5 (K = 0.31, 160 × 108) |
|---|---:|---:|---:|---:|---:|
| Edge bitset alone | 22.1 KB | 22.1 KB | 12.5 KB | 5.6 KB | 2.1 KB |
| A. XDoG into the bitset | 27.5 KB | 27.5 KB | 17.6 KB | 10.5 KB | 6.8 KB |
| B. Thinning + tracing | 28.1 KB | 28.1 KB | 17.2 KB | 9.0 KB | 3.9 KB |
| C. Tone hatching (one level at a time) | 9.2 KB | 9.2 KB | 7.5 KB | 6.5 KB | 6.2 KB |
| D. Route, candidates in a sorted list (not chosen) | 53.9 KB | 22.8 KB | 17.5 KB | 12.6 KB | 5.2 KB |
| D. Route, candidates made when needed (chosen) | 39.8 KB | 21.2 KB | 16.0 KB | 11.6 KB | 4.9 KB |
| of which the ink map (cell 2 / 2 / 4 / 4 / 8 units) | 5.5 KB | 5.5 KB | 1.4 KB | 1.4 KB | 0.3 KB |
| **Peak** | **39.8 KB** | **28.1 KB** | **17.6 KB** | **11.6 KB** | **6.8 KB** |
| **Work memory a tier needs** (peak + 10 %) | **44 KB** | **31 KB** | **19 KB** | **13 KB** | **7 KB** |

Measured maxima of any tile (prototype) used above:

| Tier | Nodes | Odd nodes | Edges with retraces | Candidates | Longest chain |
|---|---:|---:|---:|---:|---:|
| 1 (cap 1024) | 630 | 332 | 912 | 2,318 | 1,134 px |
| 2 (cap 384) | 255 | 144 | 404 | 432 | 1,134 px |
| 3 (cap 384) | 241 | 128 | 367 | 384 | 818 px |
| 4 (cap 256) | 157 | 84 | 236 | 252 | 507 px |
| 5 (cap 64) | 46 | 28 | 74 | 84 | 114 px |

**Layouts** (bytes):

| Item | Bytes | Fields |
|---|---:|---|
| Node | 8 | x, y int16; degree; flags; adjacency head |
| Edge | 10 | a, b, ref, next-at-a, next-at-b (uint16) |
| Tile stroke | 6 | IR offset uint32 + flags |
| Dijkstra | 6 per node + 6 per heap entry | |
| Odd-node heap | 12 per odd node | |
| Pairs | 8 per pair | |
| Euler | 4 per edge + 1 bit | |
| Spatial grid | 2 per cell (1,024 cells) + 2 per node | |

**Bounds for unseen pictures.** A picture can exceed these maxima. The design
keeps them as limits, not as expectations:
* a tile whose merged graph does not fit the budget is split again;
* a chain longer than the buffer is cut;
* stroke and point counts live in the stroke IR on storage, not in memory.

Stroke IR size at K = 1: at most 4,474 strokes and 11,693 points. At about
2.5 B a point that is under 60 KB of scratch file. LittleFS has 1.5 MB after
ADR-000214.

### 7.3 Budgets with Wi-Fi off and on

Estimate, from recorded figures. The stage asks `ResourceLimits::workBudget()`,
which is min(free − 20 KB, largest block). It is queried when the stage starts.

| | Wi-Fi off | Wi-Fi on |
|---|---:|---:|
| Free at `ready:`, card mounted (task figure) | about 116 KB | about 46 KB (the access point costs about 70 KB) |
| Card buffers given back by `relax()` before a conversion | +24–26 KB | +24–26 KB |
| `sot-process` stack | −12 KB | −12 KB |
| Working canvas | −17 KB | −17 KB |
| Free at the line stage | about 112 KB | about 42 KB |
| Less the 20 KB reserve | about 92 KB | about 22 KB |
| Largest block (61 KB at `ready:`, Wi-Fi off; not recorded with Wi-Fi on) | about 61 KB | unknown (≥ 22 KB assumed) |
| **Budget** | **about 60 KB** | **about 22 KB** |
| **Tier taken** | **Tier 1** (needs 44 KB) | **Tier 3** (needs 19 KB) |

These are estimates; the board figures (§9 step 7) decide.

* The Wi-Fi-on figure is close to the Tier 3 limit. Tier 4 is the next step
  down.
* Tier 5 needs 7 KB, about the device's minimum work memory (6 KB), so a
  conversion is never refused for lack of memory (SOT-STO-003).
* The tier taken is **reported**, never silent: "Memory is low while Wi-Fi is
  on: line drawing at reduced detail".

### 7.4 Accuracy per tier

Measured (prototype), the full design:
* framed 160 px canvas;
* tone A;
* 8-bit blurs on the canvas;
* bitset opening, fill specks, read-only tracer, streaming hatching;
* the tiled route.

| Tier | Settings | Needs | Accuracy (95 % CI) | Lowest | Against the PC (CI) | Against today's best raster look (CI); better on | Lowest precision / recall | Paper crossed, cm: mean / max | Minutes: mean / max |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | K = 1, tiles of 1024 ends, 4 candidates, ink map 2 units | 44 KB | **92.85** (91.7–93.9) | 85.1 | −1.70 (−2.8 to −0.8) | +18.6 (+15.9 to +21.1); 24 of 24 | 0.937 / 0.837 | 21.4 / 74.8 | 12.5 / 32.7 |
| 2 | K = 1, tiles of 384, 2 candidates, ink map 2 units | 31 KB | 92.47 (91.3–93.5) | 84.8 | −2.09 (−3.2 to −1.1) | +18.2 (+15.6 to +20.7); 24 of 24 | 0.914 / 0.835 | 24.2 / 72.1 | 13.0 / 33.4 |
| 3 | K = 0.75, tiles of 384, 2 candidates, ink map 4 units | 19 KB | **92.18** (91.1–93.1) | 85.4 | −2.37 (−3.4 to −1.4) | +17.9 (+15.4 to +20.3); 24 of 24 | 0.909 / 0.813 | 29.1 / 78.9 | 12.9 / 33.3 |
| 4 | K = 0.5, tiles of 256, 2 candidates, ink map 4 units | 13 KB | 91.68 (90.2–92.9) | 80.1 | −2.87 (−3.9 to −1.9) | +17.4 (+15.0 to +19.8); 24 of 24 | 0.893 / 0.772 | 33.7 / 77.6 | 13.6 / 35.1 |
| 5 | K = 0.31, tiles of 64, 2 candidates, ink map 8 units | 7 KB | 89.11 (87.8–90.2) | 79.8 | −5.44 (−6.4 to −4.5) | +14.8 (+12.8 to +16.8); 24 of 24 | 0.858 / 0.789 | 73.5 / 171.8 | 17.0 / 44.1 |

The references are:

| Reference | Accuracy | Lowest precision / recall | Paper crossed, cm | Minutes: mean / max |
|---|---:|---:|---:|---:|
| PC drawings | 94.55 | 0.958 / 0.946 | 7.6 | 15.3 / 32.3 |
| Today's best raster look per picture | 74.30 | — | — | — |

**Routes on the design's strokes**, Measured (prototype):

| Route | K = 1 accuracy | K = 1 paper, cm | K = 0.75 accuracy | K = 0.75 paper, cm |
|---|---:|---:|---:|---:|
| Whole-picture postman (does not fit) | 92.60 | 17.6 | 92.56 | 21.3 |
| Tiles of 2048 / 1536 | 92.90 / 92.92 | 19.2 / 19.9 | — | — |
| **Tiles of 1024** | **92.85** | 21.4 | 92.48 | 24.5 |
| Tiles of 384 | 92.47 | 24.2 | 92.19 | 28.1 |
| Tiles of 384, ink map 4 units | — | — | 92.18 | 29.1 |
| Tiles of 256 | 92.42 | 25.9 | 92.01 | 30.1 |
| Bounded greedy walk (stored copy) | 92.17 | 25.7 | — | — |
| **Today's device planner** | **89.86** | **56.5** | — | — |

Paired differences at K = 1:
* tiles of 1024 against the whole-picture postman: +0.25 (CI −0.11 to +0.68);
* tiles of 1024 against today's planner: +2.99 (CI +2.18 to +3.87).

**Per picture**, Measured (prototype):

| Picture | PC drawing | Today's best raster look | Tier 1 | Tier 1 precision / recall | Tier 1 paper, cm | Tier 1 minutes | Tier 3 | Tier 1 strokes, today's planner |
|---|---:|---|---:|---:|---:|---:|---:|---:|
| ancient-tree | 92.0 | 67.1 (outline_shade) | 91.1 | 0.979 / 0.937 | 39.2 | 10.1 | 90.3 | 87.4 |
| bird-tessellation | 97.2 | 77.0 (photo) | 94.5 | 0.989 / 0.989 | 22.6 | 19.8 | 93.7 | 89.9 |
| butterfly | 97.0 | 73.7 (outline_shade) | 95.6 | 0.988 / 0.989 | 20.0 | 11.5 | 94.7 | 89.4 |
| cat | 95.1 | 75.7 (crosshatch) | 94.6 | 0.985 / 0.977 | 18.7 | 9.7 | 94.0 | 90.6 |
| celtic-knot | 95.9 | 81.1 (photo) | 95.5 | 0.994 / 0.985 | 16.1 | 24.5 | 94.6 | 89.9 |
| city-skyline | 93.2 | 67.5 (crosshatch) | 90.7 | 0.964 / 0.915 | 27.5 | 5.8 | 90.7 | 90.3 |
| eagle | 97.2 | 69.8 (outline_shade) | 95.0 | 0.988 / 0.962 | 19.9 | 12.0 | 93.8 | 88.8 |
| elephant | 97.3 | 80.9 (crosshatch) | 94.5 | 0.995 / 0.993 | 10.9 | 13.2 | 93.8 | 92.9 |
| fern | 89.1 | 63.9 (sketch) | 86.5 | 0.945 / 0.837 | 27.5 | 1.8 | 85.4 | 84.7 |
| flower-of-life | 95.9 | 62.4 (photo) | 95.3 | 0.979 / 1.000 | 22.0 | 11.6 | 94.4 | 86.6 |
| full-moon | 94.5 | 80.0 (crosshatch) | 89.6 | 0.999 / 0.998 | 8.1 | 23.5 | 89.1 | 89.1 |
| gothic-cathedral | 94.3 | 81.9 (crosshatch) | 94.1 | 0.986 / 0.996 | 2.9 | 11.8 | 94.4 | 93.3 |
| impossible-triangle | 95.8 | 72.8 (crosshatch) | 93.2 | 0.957 / 0.999 | 0.2 | 2.4 | 90.5 | 91.8 |
| lone-tree | 93.6 | 75.4 (photo) | 92.5 | 0.981 / 0.979 | 49.6 | 17.6 | 91.8 | 89.8 |
| owl | 90.8 | 83.4 (photo) | 92.5 | 0.999 / 0.993 | 19.3 | 32.7 | 92.3 | 90.4 |
| pagoda | 97.2 | 74.5 (crosshatch) | 94.8 | 0.989 / 0.997 | 19.9 | 16.7 | 94.5 | 90.3 |
| pinecone | 92.9 | 76.1 (crosshatch) | 94.8 | 0.987 / 0.978 | 4.7 | 8.1 | 94.5 | 92.7 |
| pocket-watch | 92.5 | 71.3 (crosshatch) | 93.4 | 0.988 / 0.987 | 5.2 | 10.4 | 92.6 | 91.0 |
| profile | 96.1 | 82.0 (crosshatch) | 85.1 | 0.989 / 1.000 | 0.3 | 7.5 | 85.4 | 85.4 |
| roses | 95.9 | 77.4 (crosshatch) | 95.1 | 0.989 / 0.987 | 5.8 | 7.9 | 94.1 | 93.2 |
| saturn | 95.4 | 76.4 (crosshatch) | 91.9 | 0.966 / 0.965 | 74.8 | 9.5 | 91.5 | 90.2 |
| seashell | 94.3 | 74.3 (crosshatch) | 94.6 | 0.987 / 0.959 | 14.6 | 8.5 | 93.6 | 91.7 |
| spaceship | 93.1 | 61.6 (outline_shade) | 91.5 | 0.937 / 0.940 | 23.4 | 5.1 | 90.5 | 88.8 |
| stone-bridge | 92.9 | 77.1 (crosshatch) | 92.2 | 0.963 / 0.986 | 61.2 | 18.9 | 91.8 | 88.4 |

The largest losses against the PC are:

| Picture | Tier 1 | PC | Loss |
|---|---:|---:|---:|
| profile | 85.1 | 96.1 | 11.0 |
| full-moon | 89.6 | 94.5 | 4.9 |
| saturn | 91.9 | 95.4 | 3.5 |

The PC uses the ink method with searched values for profile. From the stored
copy, that gives 95.6 (§10, item 2).

**Uncertainty of the expected figure.** Three sources:

1. **Sampling.** The CIs above treat the 24 pictures as a sample of the
   owner's pictures.
2. **The port.**
   * The substitutes together measured −0.11 (CI −0.35 to +0.14).
   * Borůvka and the lazily merged matching give the same result as the
     prototype's sorted lists by construction, except for tie order.
   * The prototype frames the 160 px canvas with OpenCV's resampling, not
     with `frameImage`.
   * Fixed point replaces floats.

   Together this is an estimated ±0.5.
3. **Selection.** The defaults were chosen on the same pictures (§4).

**Expected, Wi-Fi off: 92.9 ± 0.5 (port), 91.7–93.9 (pictures).**
Expected, Wi-Fi on: 92.2 ± 0.5, 91.1–93.1.

The figure of record comes from the C++ port (§9 step 6).

### 7.5 Flash

Estimate. Today's modules give 20–29 B per source line. Source: the map of
the `cyd-i2c100` build (`build/pio/cyd-i2c100/firmware.map`, `firmware.bin`
2,056,512 B):

| Module | Lines | Flash | Bytes per line |
|---|---:|---:|---:|
| `svg.cpp` | 962 | 25,652 B | 26.7 |
| `styles.cpp` | 732 | 21,224 B | 29.0 |
| `planner.cpp` | 725 | 15,862 B | 21.9 |
| `convert.cpp` | 498 | 11,813 B | 23.7 |
| `stroke_store.cpp` | 150 | 3,003 B | 20.0 |

| New part | Lines (estimate) | Flash |
|---|---:|---:|
| Bitset helpers, banded integer Gaussian, bilinear rows, XDoG | 280 | 6–8 KB |
| Zhang–Suen in place | 120 | 3 KB |
| Read-only tracer with spurs, fixed-point smoothing, Douglas–Peucker | 420 | 9–12 KB |
| Banded speck fill | 100 | 2–3 KB |
| Streaming hatcher with joins | 220 | 5–6 KB |
| Router: tile split, node merging, spatial grid, ink map | 300 | 7–9 KB |
| Router: Borůvka joins, Dijkstra, lazy greedy pairing, open pair | 400 | 9–12 KB |
| Router: Euler walk, ordered output | 150 | 3–4 KB |
| Algorithm, tiers, settings, progress and cancel | 150 | 3–4 KB |
| **Total** | **about 2,140** | **about 47–62 KB** |
| Stroke IR v1 (audit step 4.1; shared with REQ-018) | about 300 | 7–9 KB |

Even at twice the estimate (templates, inlining), it is under 140 KB. After
ADR-000214, 562,064 B are free: `firmware.bin` 2,059,376 of 2,621,440 B, as
reported by the REQ-018 agent. That is well inside the 400 KB the task
assumed.

**Time** is not measured; Python times mean nothing for the board. Operation
counts at K = 1:

| Item | Median | Maximum |
|---|---:|---:|
| Zhang–Suen iterations over 180,612 px | 13 | 81 |
| Skeleton pixels | 7,166 | 18,855 |
| Strokes | 1,852 | 4,474 |
| Tiles | 4 | 16 |

The board runs a 5 s task watchdog, so every loop yields through `progress`
(`breathe()`), as today's stages do. Steps 6–7 measure the time.

## 8. The chosen design (ADR-000215)

1. **Method.** One method, **tone**, with the fixed defaults of variant A:
   * XDoG lines: sigma 1.2 units, k 1.6, p 20, edge 0.5, spur 6, epsilon 0.3;
   * tone levels 0.35 and 0.6, hatched at 45° and 105°;
   * spacing 3.4 units, tone blur 1.5 units;
   * islands under (2 spacings)² dropped.

   There is no per-picture search and no method rule. The ink method is not
   ported now (§10).
2. **Input.** The framed 160 px canvas (`Converted::tone`), always 160 px wide
   for lines. Blurs run on it in bands. Only thresholded rows exist at the
   working size.
3. **Resolution by memory.** The tier is the highest one whose need fits
   `workBudget()` when the line stage starts:

   | Tier | K | Cap | Ink map | Needs |
   |---|---:|---:|---:|---:|
   | 1 | 1 | 1024 | 2 | 44 KB |
   | 2 | 1 | 384 | 2 | 31 KB |
   | 3 | 0.75 | 384 | 4 | 19 KB |
   | 4 | 0.5 | 256 | 4 | 13 KB |
   | 5 | 0.31 | 64 | 8 | 7 KB |

   Any tier below Tier 1 is reported in the conversion note.
4. **Stages.**
   * A, B and C run one after another. Each frees its memory before the next.
   * They write unordered strokes into the **stroke IR** (audit step 4.1). The
     vectorizer port is its first producer.
   * D, the **tiled postman route**, reads the IR and writes an **ordered** IR.
     It is the only ordering.
   * The planner draws the ordered set as written (stage E). It does not order
     again.
   * The bitset tracer is the centre-line tracer that audit step 4.2 allows
     ("or REQ-017's centre-line tracer on the same interface"). No second
     tracer is built.
5. **Inside the margin.** Every stroke lies in the working frame [0, w] ×
   [0, h], and joins are straight segments between points in it. The planner
   maps that frame into the area inside the 20-unit margin, as for every
   conversion today. The way in from the start position is the planner's, as
   today.
6. **"Lines" becomes the default for every picture.**
   * A new algorithm **`Algorithm::LineDrawing`** ("Line drawing") runs the
     on-device vectorizer on the picture's canvas.
   * `Algorithm::Vector` ("SVG lines") stays: it draws a picture's own SVG
     (SOT-IMG-006).
   * The look **Lines** is no longer `vectorOnly`. It is resolved when it is
     applied:
     * a picture with an SVG (an SVG upload, or a gallery picture linked to
       its PC drawing) gets `Vector`, so **its PC drawing is kept**;
     * every other picture gets `LineDrawing`.
   * **Lines is the default look** of every picture:
     * the import saves it as the new picture's conversion;
     * a gallery copy's first look is Lines;
     * the kiosk starts on Lines and cycles on through the eight looks.
   * The other looks stay as they are.
7. **Formats.** Two formats are affected:
   * A new algorithm name in the settings and in job headers is a versioned
     format change (SOT-CFG-001, SOT-JOB-001). Version handling, documents
     and tests change together in step 5.
   * The stroke IR has its own version (step 1).

## 9. Implementation plan

The steps are reviewable one at a time. Each goes through the process: t2,
and `pio run` for every step that touches `core/`, `ui/cyd/` or `firmware/`.

| Step | Change | Owner of the paths | Verify |
|---|---|---|---|
| 1 | **Stroke IR v1** (= audit step 4.1, its ADR): integer ⅛-px delta-varint records, version, header with the frame size and an ordered flag, CRC, completion record. `StrokeStore` writes it, and today's styles keep their output. | `core/drawing/stroke_store.*`; coordinate with REQ-018 (Ember), which plans 4.1 | Round trip. Every image-regression path identical at ⅛ px (or the references reviewed). Scratch size halved (host). |
| 2 | **Bitset and centre lines:** a 1-bit image with row access, Zhang–Suen in place, the read-only tracer with spurs, fixed-point smoothing and Douglas–Peucker, all into the IR. | new `core/image/bitset.*`, `core/image/centerline.*` | The prototype's fixtures (synthetic, `tests/image_regression/make_images.py`) give identical traces. `alloc_track` peak within the tier table. Pathological images: checkerboard, solid black. |
| 3 | **Tone producer:** banded Gaussian on the canvas, bilinear rows, XDoG into the bitset, banded speck fill, streaming hatcher with joins. | new `core/image/line_drawing.*` | Same strokes as the prototype's `method_tone_src` on fixtures (within ⅛ px). Memory within the tier table. Cancel at every row band. |
| 4 | **Tiled postman router:** tile split by histogram passes over the IR, node merging, ink map, Borůvka joins over 12 nearest, odd pairing (Dijkstra retrace against a straight join, lazily merged candidates), open pair for the way in, Euler walk, ordered IR out. | new `core/drawing/route.*` | Every stroke drawn once plus the counted retraces. The route is one line per tile and stays in the frame. Deterministic. Same pairs as a sorted list on fixtures. Memory per tile within budget; a tile over budget is split. |
| 5 | **Wiring and the default:** `Algorithm::LineDrawing` with settings and job version handling; tier from `workBudget()`, reported in the note; Lines resolved per picture; Lines the default look; kiosk, full mode and browser lists. Requirements change here (§8 item 6): SOT-UI-012 ("never offered for another picture"), SOT-IMG-006 or a new SOT-IMG requirement, SOT-GAL-003 (first look), SOT-STO-003 (tiers). Documents to update: `docs/IMAGE_PROCESSING.md`, `docs/API.md`, `docs/DRAWING_JOB_FORMAT.md`, `docs/ART_GALLERY.md`. | `core/image/looks.*`, `core/image/settings.*`, `core/application/pipeline.*`; **`core/application/app.*`, `core/storage/library.*`, `core/storage/gallery.*` (main session)**; `ui/cyd/`, `ui/web/` | `app_*` tests (import default, SVG picture keeps Vector, raster gets LineDrawing, reduction reported). Kiosk simulator test. `tests/web/e2e.mjs`. |
| 6 | **Accuracy of record from C++:** `sot-art-lab` draws the 24 pictures with the new look at each tier. The result replaces this report's estimate, and SOT-GAL-007 / a new requirement records the device's mean and minima. Host time per stage and `alloc_track` peaks per tier. | `tools/art_lab/` | Mean and per-picture table compared with §7.4. A difference over 0.5 is explained before step 7. |
| 7 | **Board:** flash (only when the operator makes the board available), then `devtool.py boot`. Measure `cmd heap` at the line stage with Wi-Fi off and on (free and largest), the tier taken, conversion time per stage, and `firmware.bin` size. Record in `docs/PERFORMANCE.md`. | operator; firmware diagnostics (REQ-018) | Tier 1 with Wi-Fi off, and at least Tier 3 with Wi-Fi on, or the tier table revised. No reset, no watchdog. |

## 10. Open questions

1. **The board budget.** §7.3 is arithmetic from recorded figures. The real
   free heap and largest block at the line stage, with Wi-Fi off and on,
   decide the tier. Wi-Fi on is close to the Tier 3 limit. Measure in step 7.
2. **Distance to the PC.** Tier 1 is 1.7 below the PC on average. Most of
   that is three pictures: profile (−11.0), full-moon (−4.9), saturn (−3.5).
   * The ink method with profile's searched values reaches 95.6 from the
     stored copy, but no automatic method choice measured here beat "tone for
     all" (§4).
   * Should a second method (ink) follow later, with a choice the owner
     makes per picture?
3. **Paper crossed.** The tone hatching and the tiles cross more paper than
   the PC:

   | Drawing | Mean | Maximum |
   |---|---:|---:|
   | Tier 1 | 21.4 cm | 74.8 cm (saturn) |
   | PC | 7.6 cm | — |

   Is that acceptable? Joins over paper are visible lines.
4. **Precision and recall minima.**

   | Drawing | Lowest precision | Lowest recall |
   |---|---:|---:|
   | Tier 1 | 0.937 | 0.837 (fern) |
   | PC (SOT-GAL-007) | 0.958 | 0.946 |

   The device version needs its own recorded minima (step 6).
5. **Chosen on the test pictures.** The defaults and every rule were set on
   these 24 pictures, so the figures are optimistic for unseen pictures.
   Step 6 should also draw pictures that played no part here, for example the
   owner's next photos. This report does not claim a figure for them.
6. **Generated gallery pictures** (vector art, showcase, calibration charts)
   were not measured. If the gallery holds their SVG, Lines draws it.
   Otherwise the vectorizer draws them, with no measured figure.
7. **Controls.** In this design Lines has no controls; the tier follows
   memory. Should Detail map to K (for example Low → Tier 3 settings)?
8. **Limits.** The 64 KB / 160 × 160 px upload limit stays. Nothing measured
   argues for raising it with the tone default (§6).
9. **Ownership.** Step 5 touches the main session's paths (`app.*`,
   `library.*`, `gallery.*`, `docs/ART_GALLERY.md`) and the UI. Step 1 is
   shared with REQ-018's phase 4.

## 11. Reproducing

Everything is in VER-000090 (`evidence/VER-000090/`). Reproducing from that
directory:

* `README.md` gives the exact commands.
* It builds `sot-art-lab` and `pathdump` from the core.
* It makes `check/out.tsv` and `check/looks.tsv` (the C++ references above).
* It runs `run.py <experiment>` for each table:
  * `resolution`, `rules`, `rules2`, `subst@1.0`, `subst@0.75`, `input`, `final`;
  * `tone_k`, `tonedef@1.0`, `island`, `srcblur`, `frame`, `frame112`;
  * `route@1.0`, `route@0.75`, `tiles@1.0`, `inkgrid@1.0`, `rfinal`, `caps`;
  * `tiers`, `tiers_low`.
* `tables.py` and `memory_model.py` print the tables.

`results.tsv.gz` holds every scored drawing: one row per picture and
configuration, with the counts the memory model uses.

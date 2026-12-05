# ADR-000215: Line drawing on the device: the tone method with fixed defaults from the 160 px canvas, at a resolution set by free memory, routed by a tiled postman route into the stroke IR; Lines becomes the default look for every picture, and a picture with an SVG keeps it

**Status:** ACCEPTED (design stage; the tier table is revised by the board measurements of step 7)
**Date:** 2026-12-05
**Type:** architecture (image processing, stroke ordering, memory use, looks)
**Requirements:** SOT-IMG-006, SOT-GAL-007, SOT-STO-003, SOT-PERF-001. They are not changed by this ADR; step 5 of the plan changes them.
**Request:** REQ-CHAT-20261205-017. **Work:** WORK-000087. **Evidence:** VER-000090.
**Report:** `docs/audits/line-drawing-on-device.md`. It has every table this ADR cites.

## Context

**The owner's request.** The owner wants the PC vectorizer (`tools/vectorize/vectorize.py`,
SOT-GAL-007, ADR-000213) on the board, and the line drawing as the default look
for every picture: "line drawing wins every single time".
* The PC drawings of the 24 owner's pictures score 94.55.
* Today's best raster look per picture scores 74.30.
* Both figures come from `sot-art-lab`, the C++ core.

**Why vectorize.py cannot be copied.** It works at 2 px per drawing unit
(1038 × 696):
* with float images;
* with OpenCV;
* with a per-picture parameter search, in which every candidate is drawn and
  scored;
* with a whole-picture postman route whose graph reaches 6,653 nodes and
  60,000 join candidates.

**What the device has** (ESP32, no PSRAM):
* about 60 KB of work memory with Wi-Fi off and about 22 KB with it on
  (estimates in report §7.3);
* the stored 160 px grey copy of each picture (SOT-STO-003);
* 562,064 B of free application flash after ADR-000214.

**What was measured.** The design stage measured the following with a Python
prototype. Every drawing was scored by the device's own pipeline
(`sot-art-lab score-svg`):
* the working resolution;
* fixed defaults and automatic rules in place of the search;
* the input;
* every device substitute;
* the routes;
* the memory of each stage.

## Decision

1. **One method: tone.**
   * XDoG centre lines plus two hatched tone levels.
   * Fixed defaults: the median of the PC search (sigma 1.2, edge 0.5, levels
     0.35/0.6, spacing 3.4, angle 45°, islands under (2 spacings)² dropped).
   * No search and no method rule.
   * Why: "tone for all" loses 0.72 against the search at K = 1 (CI −0.28 to
     +1.95). It beat every automatic rule and "ink for all", and it never
     collapses. Ink (Otsu threshold) from the stored copy falls to 60.1 on the fern.
2. **Input: the framed 160 px canvas** (`Converted::tone`), always 160 px wide
   for lines.
   * The blurs run on it in row bands, and only thresholded rows exist at the
     working size.
   * No new decoder is added, and the 64 KB / 160 px limits stay.
   * Why: with the tone defaults, the stored copy equals a 480 px JPEG
     (+0.09, CI −0.20 to +0.37) and the original. The 112 px canvas would cost
     1.29.
3. **Resolution by free memory.** The line stage takes the highest tier whose
   need fits `workBudget()`. A tier below Tier 1 is reported in the
   conversion note, never silently.

   | Tier | K (px per unit) | Tile cap (stroke ends) | Ink-map cell | Needs (estimate) | Accuracy (prototype) |
   |---|---:|---:|---:|---:|---:|
   | 1 | 1 | 1024 | 2 units | 44 KB | 92.85 |
   | 2 | 1 | 384 | 2 units | 31 KB | 92.47 |
   | 3 | 0.75 | 384 | 4 units | 19 KB | 92.18 |
   | 4 | 0.5 | 256 | 4 units | 13 KB | 91.68 |
   | 5 | 0.31 | 64 | 8 units | 7 KB | 89.11 |

   Expected use: Tier 1 with Wi-Fi off, Tier 3 with Wi-Fi on. Every tier beats
   today's best raster look on 24 of 24 pictures.
4. **Stages.** The stages run one after another, and each frees its memory
   before the next. All write integer strokes into the **stroke IR** (audit
   step 4.1), whose first producer this is.

   | Stage | What it does | Device substitute |
   |---|---|---|
   | A | XDoG into a 1-bit edge image | Banded integer Gaussians on the canvas, bilinear rows |
   | B | Zhang–Suen in place, then trace into strokes | Read-only tracer with spurs, fixed-point smoothing, Douglas–Peucker |
   | C | Tone hatching, streamed | Mask ring of A + 1 rows; exact speck fill bounded to the island size, started at each component's first pixel in raster order; hatch lines with joins |

   The device substitutes measured −0.11 together (CI −0.35 to +0.14). Bitset
   opening, speck fill and the tracer give byte-identical drawings.
5. **One ordering: the tiled postman route.**
   * It splits the IR into tiles of a bounded number of stroke ends and
     routes them one at a time, as vectorize.py routes a whole picture:
     * MST joins over paper cost (Borůvka over 12 nearest);
     * odd nodes paired by retracing (Dijkstra) or a straight join, with
       candidates made lazily and merged by a heap: the same pairs as a
       sorted list;
     * the open pair chosen for the way in;
     * a Hierholzer walk.
   * It writes an **ordered** IR, which the planner draws **as written**.
     There is no second ordering and no second tracer. The bitset tracer is
     the centre-line tracer audit step 4.2 allows.
   * Why: tiles lose nothing measurable against the whole-picture route
     (+0.25, CI −0.11 to +0.68). Today's planner on the same strokes is 2.99
     worse (CI −3.87 to −2.18) and crosses 56.5 cm of paper instead of 21.4.
6. **Inside the margin.** Strokes and joins stay in the working frame. The
   planner maps that frame into the area inside the 20-unit margin, as for
   every conversion.
7. **Lines is the default look for every picture.**
   * The new algorithm `Algorithm::LineDrawing` ("Line drawing") runs the
     on-device vectorizer.
   * `Algorithm::Vector` ("SVG lines") stays for a picture's own SVG.
   * The look Lines is no longer `vectorOnly`. It resolves to `Vector` for a
     picture with an SVG (an SVG upload, or a gallery copy linked to its PC
     drawing), which therefore **keeps its PC drawing** (94.55 against 92.85).
     It resolves to `LineDrawing` for every other picture.
   * Lines is the look:
     * the import saves for a new picture;
     * a gallery copy gets first;
     * the kiosk starts on.
   * The other looks stay.
   * The new algorithm name is a versioned settings and job-format change
     (SOT-CFG-001, SOT-JOB-001), handled in the step that adds it.
8. **Steps.** The order is:
   1. stroke IR v1 (with REQ-018);
   2. bitset and centre lines;
   3. tone producer;
   4. router;
   5. wiring and default (with the main session's paths);
   6. accuracy of record from C++ through `sot-art-lab`;
   7. board measurements.

   Each step goes through t2 and `pio run`.

## Rejected

| Option | Why rejected |
|---|---|
| **Porting the search** | Each candidate is a full drawing plus a score. It was not measured as better than the fixed tone default (+0.72, not significant), and it needs the original. |
| **Ink method, or a rule choosing ink or tone** | Ink for all scored 92.17 from the originals. Ink with an Otsu threshold scored 92.16 from the originals and 89.97 from the stored copy (lowest 60.1). The method rule with Otsu and thickness scored 90.65. The best rule, leave-one-out, scored 92.88, against 92.94 for tone for all. It stays an open question for later, as an owner's choice per picture (report §10). |
| **Re-decoding the original at the working size** (TJpgDec or tinfl in ROM, PNGdec) | It brings nothing with the tone defaults (+0.09 for a 480 px JPEG). tinfl's 32 KB window does not fit with Wi-Fi on. |
| **The 112 px canvas in low memory** | 1.29 worse, with a lowest picture of 75.3. The memory is better spent on K. |
| **The whole-picture postman route** | It does not fit, and it is not better than tiles. |
| **A bounded greedy walk** | 0.7 worse than tiles, and more paper. |
| **Today's planner** | 3 points worse and 2.6 × the paper. |
| **Candidates kept in a sorted list** | 54 KB at Tier 1, against 40 KB when they are made as needed. |
| **K above 1** | +0.12, not worth the memory. |

## Consequences

* The expected accuracy on these 24 pictures (estimate) is:

  | Situation | Accuracy | 95 % CI (pictures) | Port uncertainty |
  |---|---:|---|---:|
  | Wi-Fi off | 92.9 | 91.7–93.9 | ±0.5 |
  | Wi-Fi on | 92.2 | 91.1–93.1 | ±0.5 |

  The PC reaches 94.55 and today's device 74.30. The figure of record comes
  from the C++ port (step 6).
* About 2,100 new lines and an estimated 47–62 KB of flash, plus 7–9 KB for
  the stroke IR.
* About 60 KB of scratch file per drawing, at most.
* The joins of the tone hatching and of the tiles cross more paper than the
  PC drawings: 21.4 cm on average at Tier 1, against 7.6 cm.
* The lowest recall is 0.837 (fern), against 0.946 for the PC.
* The defaults were chosen on the measured pictures, so unseen pictures may
  score lower.
* Requirements SOT-UI-012, SOT-IMG-006 (or a new SOT-IMG requirement),
  SOT-GAL-003 and SOT-STO-003 change in step 5, together with the documents
  the formats and the looks are described in.
* The board figures of step 7 can move the tier thresholds. They do not
  change the design.

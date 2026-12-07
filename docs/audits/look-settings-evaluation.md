# Look Settings by Simulation — Rounds, Winners and Default Picture Ideas

**Request:** REQ-CHAT-20261205-003. The owner's words: "We need some better basic
art for the default pictures. Generate some ideas. Add an F-1 jet. Run some
simulations for visual simulation vs actual picture, quantify, rate, improve
over several rounds to determine best settings and conversion for each supported
picture conversion type."

| | |
|---|---|
| **Work** | WORK-000118 |
| **Evidence** | VER-000124 (`evidence/VER-000124/`: the rounds, the scores of every drawing, the cost records) |
| **Requirements** | SOT-UI-012 (the looks' values), SOT-GAL-006 (how they are measured) |
| **Tool** | `sot-art-lab` (`tools/art_lab/art_lab.cpp`): `tune`, `tune-lines`, `compare` |
| **Date** | 2026-12-06 |

> **Status.** An audit and a record, not a requirement. The figures are host
> measurements of simulated drawings made by the device's own conversion
> pipeline under the device's limits. Nothing here was drawn or measured on the
> board; §7 lists what to check there.

## 1. Summary

* **Already delivered, recorded not redone (§2).** The F-1 Jet is in the
  gallery (`examples/gallery/vector/f1-jet.svg`, a starter). The default
  pictures are the gallery's 25 starters, which replace the four generated
  samples on a card with a gallery. The Lines look's line drawing was searched
  in depth at its design stage.
* **Method (§3).** Fifty pictures are drawn in every look by the device's own
  pipeline and limits. Each simulated drawing is the stylus line along the
  planned path, joins included. It is scored against its picture by
  **balanced** = 100 × (structure + tone + gradation) / 3, and Lines also by its
  **accuracy**. The cost is counted: drawing minutes, movements, conversion time
  on the host, and blank paper crossed.
* **Rounds (§4).** There were seven rounds per look: free and constrained
  coordinate searches, a split-half check, one change at a time, grids, tone
  curves, and the line drawing's own values.
* **Winners, applied (§5).** These are in `core/image/looks.cpp`; every other
  value stays as it was.

| Look | Change | Balanced | Score | Minutes |
|---|---|---:|---:|---:|
| **Pattern** | `raster_amplitude` 80 → 100 (marks at full height); `bayer_spread` 100 → 70 | 69.2 → **74.7** | 59.6 → 66.5 | 15.7 → 17.7 (+13 %) |
| **Crosshatch** | `hatch_angle` 45 → 0 (first layer level with the knobs); `hatch_tone` 50 → 60 | 64.2 → **70.0** | 55.0 → 61.4 | 8.5 → 9.7 (+14 %) |
| **Lines** | none: the searched values did not clearly win (§4.7) | 88.7 | 84.8 | 19.9 |

* **The gains hold everywhere measured.**
  * They hold in each class of picture, in both halves of the set, and in every
    gallery category.
  * Pattern improves 49 of the 50 pictures; the exception is Fern, −6.9.
  * Crosshatch improves 49 of the 50; the exception is the regression set's line
    drawing, −6.8.
  * The joins stay Shortest and the simplification stays at its default.
  * Crosshatch crosses 20 % less blank paper in the mean: less on 35 pictures,
    more on 14 (§5.2).
* **The cost is drawing time (§5.2).** Conversion time, heap and stack are
  unchanged on the host and on the device heap model. Crosshatch takes more than
  25 % longer on 18 of the 50 pictures, those with much light area.
* **Not taken (§4).** These scored higher but are recorded only:
  * a near black-and-white tone curve, which loses gradients and faces;
  * Artistic joins, which cross blank paper;
  * a larger path simplification, which cuts the route's retraces across paper;
  * more ink, which needs 25–60 % more drawing time;
  * new line drawing values: +1.4 accuracy, but more blank paper and worse tone
    on photo-like pictures.
* **Ideas for better default pictures** are in §6, for the owner to choose.
* **To check on the board:** §7.

## 2. Already delivered

| Asked | Where it stands | Delivered by |
|---|---|---|
| "Add an F-1 jet" | **F-1 Jet**, a swept-wing jet fighter seen from above. It is SVG art drawn by `examples/gallery/make_art.py`, catalog id `f1-jet`, category Objects, a starter picture. Its own SVG lines are drawn by Lines. | REQ-CHAT-20261205-008 (ed9de0f) |
| "better basic art for the default pictures" | The built-in gallery has 39 pictures in 10 categories (`examples/gallery/catalog.json`). Its 25 starters are the default pictures on a card with the gallery; the four generated samples (`core/application/samples.cpp`) remain only for a card without one (SOT-GAL-005). The owner's 24 pictures have PC line drawings (SOT-GAL-007). | REQ-CHAT-20261205-008, -015, -016 |
| "simulations … quantify, rate" | `sot-art-lab` draws every picture in every look through the device's pipeline and scores the stylus line against the picture. The gallery builder ranks the looks with it and sets the difficulty (`build/gallery-analysis/report.md`, SOT-GAL-006). | REQ-CHAT-20261205-008 |
| "improve over several rounds … for each conversion type" | **Lines** (the line drawing made on the device): its values were searched per picture on the PC and against fixed defaults at the design stage. The per-picture search's advantage was not significant (`docs/audits/line-drawing-on-device.md` §4), so one fixed default, variant A, was chosen. **Pattern and Crosshatch** had never been tuned: Pattern's values date from the simple mode (REQ-CHAT-20261128-004), and Crosshatch is the full mode's Portrait preset. | REQ-CHAT-20261205-017 |
| The looks themselves | Since REQ-CHAT-20261205-017 there are three: Lines (the default), Pattern and Crosshatch. The owner retired six others because they looked bad on the plotter (ADR-000218). | REQ-CHAT-20261205-017 |

This request therefore adds:

* the rounds for Pattern and Crosshatch;
* a confirmation round for the line drawing on the C++ port;
* a measure that protects middle tones (gradation);
* the before and after images;
* the ideas list.

## 3. Method

### 3.1 The pictures (50)

| Class | n | Pictures |
|---|---:|---|
| Owner's pictures | 24 | The gallery's raster pictures: engravings, woodcuts, line art and a photograph. They are the 24 owner's pictures of SOT-GAL-007. |
| Graphics | 16 | F-1 Jet, Mandala, Spirograph, Cafe Wall, Logo, Brick Wall, five of the six calibration charts, the image regression's geometric, high-contrast and line drawing pictures, and the Rings and Sketch-O-Tron samples. |
| Photo-like | 10 | Smooth Portrait, Shaded Sphere, Clouds, the Grey Gradient chart, the image regression's landscape, low-contrast, photo-detail and fine-texture pictures, and the Mountains and Sphere samples. |

* Each picture is stored as the device stores it: the gallery's `<id>.gray`, or
  for the others a 160 px copy made the same way.
* Each is compared with a larger original: the gallery's 480 px references, the
  regression image itself, or the sample's 240 × 172 rendering.
* Two regression pictures were left out because they are the gallery's Smooth
  Portrait and Logo.
* The set was split in alternate halves (A, B) to check that a winner is not
  fitted to the pictures it was found on.
* **Categories** are the gallery's, plus "photo-like" (the regression images) and
  "samples".

### 3.2 The simulation

* `runConversionPipeline` runs with `ResourceLimits::embedded()` on the owner's
  machine: 559 × 388 units, a 20-unit margin, and the default motion settings.
  This is the same code as the board.
* The planned path is what a job file holds and what `renderJobStream` replays.
  It is rendered as the stylus leaves it: a line 1.6 units (0.4 mm) wide, every
  join included, on a supersampled canvas.
* Lines is the line drawing made on the device. In the rounds it runs at
  Tier 1, the board's tier with Wi-Fi off; the gallery builder uses Tier 3.

### 3.3 The measures, and why

| Measure | What it is | Why |
|---|---|---|
| structure | Correlation of drawing and picture band-passed at 0.8–2.5 mm. It compares with the picture's tones for Pattern and Crosshatch, and with its edges and tones for Lines. | It is what makes a picture recognizable: eyes, outlines, windows. Scan-line texture (finer) and overall tone (coarser) are excluded. |
| tone | 1 − mean darkness difference at arm's length (1.3 mm blur), where either has ink. | It checks the light and dark. Blank paper left blank earns nothing. |
| **gradation** (new) | Correlation of the two at 2 mm blur over the whole area, blank paper included. | Structure and tone both reward turning a picture into black and white: more ink where it is darkest, and sharper features. Round 1 found exactly that, and visually it loses every middle tone of a gradient, a sphere or a face (§4.1). Gradation counts whether the drawing keeps the picture's order of tones. It is a correlation, not a difference, because the toy's darkest tone is not the picture's black. |
| **balanced** | 100 × (structure + tone + gradation) / 3 | The objective of every Pattern and Crosshatch round. |
| score | 100 × (0.5 structure + 0.5 tone) | The gallery's ranking measure (SOT-GAL-006), reported for continuity. |
| accuracy | 100 × (0.6 F1 + 0.2 tone + 0.2 structure). F1 is the ink's precision and recall within 0.5 mm at one pixel per unit. | The line drawing's measure (SOT-GAL-007). The objective of the Lines round, since a line drawing must put its lines where the picture's are. |
| minutes, movements | The pipeline's drawing-time estimate, and the path's segments. | The owner's time at the toy. The board's conversion writes every movement to the card. |
| host ms | Wall-clock conversion time on this computer. | A proxy for the board's conversion time. It is noisy while a search keeps every core busy; §5.2 has it measured on one thread. |
| blank cm | Blank paper crossed by bridges, as the planner counts it (`PathStats::blankLength`). | The no-lift rule (SOT-DRAW-002): it must not grow. |

* These measures are a measurement aid, not a model of perception.
* Every winner was looked at, and §4 says where the eye and the numbers disagreed.

### 3.4 The search and the rule for a win

* `sot-art-lab tune` does a coordinate search.
  * Each round tries every parameter the look can set over its candidates, all
    pictures each, and keeps the best.
  * Later rounds narrow the candidates around the current values.
  * It stops when a round finds nothing.
* `tune-lines` does the same with the line drawing's values (`lineKnobs()`).
* `compare` scores and renders given values side by side.
* The search is penalized for drawing time over a cap (here +15 % of the
  start's) and for host conversion time over 1.5 × the start's. The weight is
  20 points per 100 % in rounds 1–4 and 100 in rounds 5–7.
* Kept out of every search:
  * the picture's brightness (a look keeps the picture's own);
  * the joins (Artistic joins are not routed and cross blank paper);
  * the path simplification (from round 5; §4.4).
* **A look's values change only when all of these hold:**
  * the balanced mean improves by at least 2 points over all 50, in each class
    and in both halves;
  * the mean drawing time grows by at most 15 %;
  * the mean conversion time and the mean movements do not grow by more than
    25 %;
  * the mean counted blank paper does not grow;
  * the drawings are not worse to the eye on the before and after sheets;
  * the device's memory tests still pass under their limits.

## 4. The rounds

### 4.1 Round 1: every parameter, free

| Look | Start | Found | Balanced | Minutes |
|---|---|---|---:|---:|
| Pattern | preset | `contrast` 65, `gamma` 32, `raster_amplitude` 92 | 69.2 → 73.7 | 15.7 → 18.0 |
| Crosshatch | preset | `contrast` 63, `gamma` 92, `hatch_angle` 90, `hatch_tone` 81, `simplify` 22 | 64.2 → 74.6 | 8.5 → 10.6 |

* Both searches reached for a very steep tone curve: almost black and white.
* An earlier exploration, which still allowed Artistic joins and used `score`
  as the objective, went further. It found `contrast` 67 and `gamma` 20 for
  both looks, and Crosshatch scored 55 → 79.
* The sheets show why it scored well and why it is not taken. The owner's
  engravings (Cat) become clearly better, but the Grey Gradient becomes a black
  block and white, the Shaded Sphere a crescent, and the Landscape's three
  mountain tones one.
* **Not taken.** This round is why gradation was added.
* A steep tone curve suits pictures that are already black and white. It is
  recorded per category in §4.8.

### 4.2 Round 2: drawing values only (tone curve kept)

| Look | Found | Balanced | Minutes |
|---|---|---:|---:|
| Pattern | `bayer_spread` 45, `raster_amplitude` 100 | 69.2 → 74.4 | 15.7 → 17.6 |
| Crosshatch | `hatch_layers` 4, `hatch_angle` 0, `hatch_tone` 67, `simplify` 28 | 64.2 → 76.2 | 8.5 → 11.4 (+34 %) |

### 4.3 Round 3: each half on its own

| Half | Pattern found | Crosshatch found |
|---|---|---|
| A (25) | `bayer_spread` 70, `raster_amplitude` 100 | `hatch_layers` 4, `hatch_angle` 0, `hatch_tone` 63, `simplify` 30 |
| B (25) | `bayer_spread` 45, `raster_amplitude` 100 | `hatch_layers` 4, `hatch_angle` 90, `hatch_tone` 63, `simplify` 25 |

* The two halves agree. The winners are not fitted to particular pictures.
* `hatch_angle` 0 and 90 are the same set of axis-aligned layers in a different
  order.

### 4.4 Round 4: one change at a time (Crosshatch)

| Values | Balanced | Gradation | Minutes | Movements | Blank cm |
|---|---:|---:|---:|---:|---:|
| preset (`hatch_angle` 45, `hatch_tone` 50, three layers, spacing 4) | 64.2 | 0.826 | 8.5 | 1233 | 16.0 |
| `hatch_layers` 4, `hatch_angle` 0, `hatch_tone` 67, `simplify` 28 (round 2) | 76.2 | 0.910 | 11.4 | 886 | 10.7 |
| `hatch_layers` 4, `hatch_angle` 0, `hatch_tone` 67 | 78.0 | 0.923 | 13.6 | 1762 | 10.7 |
| `hatch_layers` 4, `hatch_angle` 0 | 71.6 | 0.875 | 11.1 | 1506 | 12.8 |
| `hatch_layers` 4, `hatch_tone` 63 (angle 45) | 75.8 | 0.907 | 12.9 | 1740 | 14.1 |
| `hatch_angle` 0, `hatch_tone` 63 | 71.0 | 0.880 | 10.0 | 1333 | 11.8 |
| `hatch_angle` 0 | 66.5 | 0.844 | 8.5 | 1180 | 13.3 |
| `simplify` 28 | 62.4 | 0.816 | 6.8 | 587 | 16.0 |

* Every gain in balanced is paid for in drawing time: more layers and a darker
  tonal balance both mean more ink.
* **`simplify` 28 bought the time back, but at a cost.**
  * Alone, it loses 1.8 points and saves 20 % of the time.
  * On the sheets it cuts the route's retraces short with diagonals across the
    face (Cat, Smooth Portrait).
  * A route must go back over its own ink (the no-lift rule), so the path's
    simplification was kept out of every later round.
* `hatch_angle` 0 alone gains 2.3 points at the same time and crosses less
  blank paper. Lines level with the knobs are drawn by one knob at a time,
  without the stair steps of a diagonal.

### 4.5 Round 5: within the time cap

* With simplification out and a hard cap (penalty 100), the coordinate search
  stopped at `hatch_angle` 90 (66.9): a local optimum.
* A grid then covered the levers with axis-aligned hatching: layers 3 or 4,
  tonal balance 50–67, spacing 4–6. The Pareto front, balanced against minutes:

| Crosshatch values (axis-aligned) | Balanced | Minutes | vs. preset |
|---|---:|---:|---:|
| `hatch_layers` 4, `hatch_tone` 67 | 78.0 | 13.6 | +60 % |
| `hatch_layers` 3, `hatch_tone` 67 | 73.0 | 10.6 | +24 % |
| `hatch_layers` 3, `hatch_tone` 63 | 71.0 | 10.0 | +18 % |
| `hatch_tone` 62 | 70.7 | 9.9 | +16 % |
| **`hatch_tone` 60** | **70.0** | **9.7** | **+14 %** |
| `hatch_layers` 4, `hatch_tone` 55, `hatch_spacing` 5 | 68.5 | 9.6 | +13 % |
| `hatch_layers` 3, `hatch_tone` 67, `hatch_spacing` 5 | 67.6 | 8.6 | +1 % |
| preset (`hatch_angle` 45, `hatch_tone` 50) | 64.2 | 8.5 | — |

* `hatch_tone` 60 is the best within +15 %. It is a change of the look's base
  only: its controls (Layers Three, Lines Normal 4) keep the Portrait preset's
  values.
* Angle 0 and 90 score alike (70.0 and 69.9). Angle 0 is taken.
* The Pattern grid covered `bayer_spread` 45–100 × `raster_amplitude` 80–100:

| Pattern values | Balanced | Gradation | Minutes |
|---|---:|---:|---:|
| preset (`bayer_spread` 100, `raster_amplitude` 80) | 69.2 | 0.884 | 15.7 |
| `raster_amplitude` 100 | 74.0 | 0.925 | 18.0 (+15 %) |
| `bayer_spread` 45, `raster_amplitude` 100 | 74.4 | 0.895 | 17.6 |
| `bayer_spread` 55, `raster_amplitude` 100 | 74.6 | 0.901 | 17.6 |
| **`bayer_spread` 70, `raster_amplitude` 100** | **74.7** | **0.910** | **17.7 (+13 %)** |
| `bayer_spread` 45, `raster_amplitude` 90 | 72.4 | 0.876 | 16.4 |

* The marks' height is the lever: at 80 % a dark area's raster rows leave paper
  between them.
* A spread of 70 % adds a little contrast at less time. It also does best on the
  photo-like class (75.5).

### 4.6 Round 6: tone curves on top

* With the round 5 values, a moderate tone curve still adds ink, and with it
  time:
  * Crosshatch `gamma` 90: 73.1 at 10.6 min (+25 %).
  * Crosshatch `gamma` 70: 76.0 at 11.9 min (+40 %).
  * Pattern `gamma` 80: 75.6 at 19.0 min (+21 %).
* None fits the time cap. **Not taken.**
* The owner can buy this ink in the look's own controls: Crosshatch's Layers
  "Four", and Pattern's Contrast "Strong".

### 4.7 Round 7: the line drawing's values (Lines), Tier 1

`tune-lines` ran three rounds over 18 values, at Tier 1 with accuracy as the
objective. It found `p` 22.3, `eps` 0.53, levels 0.256 and 0.5,
`angle` 0, `angle_step` 67.5, `spacing` 2.57, `tone_blur` 1.29 and `island` 0.5.

| Lines | Accuracy | Owner | Graphics | Photo-like | Balanced | Photo-like balanced | Minutes | Blank cm |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Device values (variant A) | 90.9 | 93.2 | 94.0 | 80.3 | 88.7 | 81.2 | 19.9 | 15.6 |
| Searched values | 92.3 | 93.3 | 95.5 | 84.9 | 88.1 | 72.7 | 20.9 | 23.9 |
| `angle` 0 alone | 90.9 | 93.3 | 94.0 | 80.0 | 88.8 | 80.7 | 19.6 | 16.5 |

* **Not taken.**
  * On the owner's pictures the gain is +0.1. Those pictures draw their own SVG
    lines anyway.
  * On photo-like pictures the accuracy gain comes with a loss of 8.5 balanced
    points.
  * The counted blank paper grows by 53 %.
* This confirms the design stage: one fixed default, and no search on the device.

### 4.8 Per category

Each category was searched on its own pictures: three rounds from the earlier
values, within +15 % drawing time (penalty 100). One search covered the drawing
values only, and one covered every value, the tone curve included. "Class" rows
are the three classes of §3.1. A `detail` above 5 is left out: the device
converts at 160 px whatever it says.

**Pattern**

| Category | n | Start | Drawing values only | Balanced | Minutes | Every value (tone curve too) | Balanced | Minutes |
|---|---:|---:|---|---:|---:|---|---:|---:|
| Animals | 5 | 72.7 | `bayer_spread` 10, `raster_amplitude` 95 | 76.7 | 16.0 → 17.9 | `contrast` 67, `raster_amplitude` 95 | 76.8 | 17.9 |
| Architecture | 4 | 72.0 | `bayer_size` 0, `bayer_spread` 70, `raster_amplitude` 100 | 77.3 | 14.4 → 16.4 | `contrast` 43, `gamma` 20 | 75.0 | 16.5 |
| Botanical | 5 | 64.0 | `raster_amplitude` 100 | 68.3 | 9.4 → 10.5 | `contrast` 0, `bayer_spread` 97, `raster_amplitude` 100 | 68.7 | 10.6 |
| Calibration | 6 | 69.8 | unchanged | 69.8 | 14.4 → 14.4 | `contrast` 43, `gamma` 20 | 72.9 | 16.1 |
| Class: graphics | 16 | 69.9 | `bayer_spread` 35, `raster_amplitude` 100 | 75.5 | 15.9 → 18.1 | `contrast` 34, `threshold` 133, `bayer_spread` 90, `raster_amplitude` 100 | 75.9 | 18.2 |
| Class: owner's pictures | 24 | 69.1 | `bayer_size` 0, `bayer_spread` 25, `raster_amplitude` 100 | 73.6 | 13.9 → 15.7 | `contrast` 56, `gamma` 20, `bayer_spread` 10, `raster_amplitude` 87 | 72.9 | 16.0 |
| Class: photo-like | 10 | 68.2 | `bayer_size` 2, `bayer_spread` 65, `raster_amplitude` 100 | 75.3 | 19.7 → 21.8 | `contrast` 33, `raster_amplitude` 100 | 75.3 | 21.8 |
| Geometric | 7 | 70.9 | `bayer_spread` 15, `raster_amplitude` 100 | 76.8 | 14.0 → 16.1 | `contrast` 100, `raster_amplitude` 100 | 76.9 | 16.1 |
| Nature | 3 | 69.9 | `bayer_size` 0, `bayer_spread` 85, `raster_amplitude` 95 | 74.2 | 17.1 → 17.8 | `contrast` 33, `gamma` 73, `bayer_size` 0, `bayer_spread` 90, `raster_direction` 1, `raster_amplitude` 100 | 78.1 | 19.6 |
| Objects | 2 | 66.5 | `bayer_size` 0, `bayer_spread` 55, `raster_amplitude` 100 | 72.0 | 9.8 → 10.8 | `contrast` 43, `threshold` 142, `bayer_size` 0, `bayer_spread` 85, `raster_direction` 1, `raster_amplitude` 100 | 73.4 | 11.2 |
| Photo-like | 7 | 65.6 | `bayer_size` 0, `bayer_spread` 50, `raster_amplitude` 100 | 71.6 | 20.1 → 23.1 | `contrast` 43, `raster_amplitude` 100 | 72.2 | 23.2 |
| Portraits | 2 | 68.2 | `bayer_spread` 70, `raster_amplitude` 100 | 75.0 | 16.6 → 17.3 | `contrast` 33, `gamma` 73, `threshold` 133, `raster_amplitude` 100 | 75.3 | 18.0 |
| Samples | 4 | 73.3 | `bayer_size` 0, `bayer_spread` 67, `raster_amplitude` 95 | 79.2 | 19.3 → 20.8 | `contrast` 22, `gamma` 91, `bayer_spread` 85, `raster_amplitude` 100 | 80.6 | 21.8 |
| Showcase | 11 | 70.8 | `bayer_spread` 55, `raster_amplitude` 100 | 76.8 | 18.3 → 20.3 | `contrast` 32, `gamma` 91, `raster_amplitude` 100 | 77.1 | 20.8 |
| Space | 3 | 67.2 | unchanged | 67.2 | 16.7 → 16.7 | `bayer_size` 0, `raster_amplitude` 100 | 73.5 | 19.0 |

**Crosshatch**

| Category | n | Start | Drawing values only | Balanced | Minutes | Every value (tone curve too) | Balanced | Minutes |
|---|---:|---:|---|---:|---:|---|---:|---:|
| Animals | 5 | 70.7 | `hatch_angle` 100, `hatch_tone` 63 | 73.5 | 9.8 → 11.2 | `contrast` 41, `hatch_angle` 0, `hatch_tone` 54 | 75.1 | 11.3 |
| Architecture | 4 | 69.5 | `hatch_angle` 0, `hatch_tone` 62 | 75.9 | 8.6 → 9.9 | `contrast` 89, `gamma` 190, `hatch_angle` 90 | 74.5 | 9.9 |
| Botanical | 5 | 61.8 | `hatch_angle` 90, `hatch_tone` 54 | 66.8 | 3.7 → 4.1 | `contrast` 33, `hatch_angle` 90 | 66.6 | 4.2 |
| Calibration | 6 | 56.1 | `hatch_angle` 95, `hatch_tone` 63 | 67.1 | 7.2 → 8.3 | `contrast` -18, `hatch_layers` 4, `hatch_angle` 90 | 70.9 | 7.7 |
| Class: graphics | 16 | 62.7 | `hatch_angle` 90, `hatch_tone` 63 | 71.0 | 9.4 → 10.6 | `contrast` 100, `gamma` 83, `hatch_angle` 0 | 70.7 | 10.7 |
| Class: owner's pictures | 24 | 66.4 | `hatch_angle` 90, `hatch_tone` 63 | 73.0 | 7.8 → 9.0 | `contrast` 53, `gamma` 91, `hatch_angle` 90 | 71.8 | 8.9 |
| Class: photo-like | 10 | 61.4 | `hatch_angle` 90, `hatch_tone` 55 | 65.0 | 8.9 → 10.1 | `contrast` 33, `gamma` 100, `hatch_angle` 90 | 66.4 | 10.4 |
| Geometric | 7 | 66.2 | `hatch_angle` 90, `hatch_tone` 63 | 72.3 | 8.0 → 9.1 | `contrast` 96, `gamma` 83, `hatch_angle` 0, `hatch_tone` 54 | 74.4 | 9.2 |
| Nature | 3 | 62.1 | `hatch_angle` 90 | 64.5 | 7.7 → 7.9 | `contrast` 67, `hatch_angle` 75 | 65.1 | 8.7 |
| Objects | 2 | 61.9 | `hatch_angle` 135 | 64.3 | 3.1 → 3.1 | `contrast` 26, `hatch_angle` 162, `hatch_tone` 51 | 66.6 | 3.5 |
| Photo-like | 7 | 57.6 | `hatch_angle` 90, `hatch_tone` 55 | 63.1 | 10.6 → 11.7 | `contrast` 33, `gamma` 100, `hatch_angle` 90 | 63.0 | 11.9 |
| Portraits | 2 | 68.4 | `hatch_angle` 90, `hatch_tone` 68 | 71.8 | 9.0 → 10.2 | `contrast` 71, `hatch_angle` 0, `hatch_tone` 63 | 72.6 | 8.6 |
| Samples | 4 | 71.4 | `hatch_angle` 90, `hatch_tone` 59 | 75.1 | 11.4 → 13.1 | `contrast` 48, `hatch_angle` 90 | 74.4 | 12.9 |
| Showcase | 11 | 68.0 | `hatch_angle` 90, `hatch_tone` 60 | 71.4 | 10.7 → 12.1 | `contrast` 48, `hatch_angle` 90, `hatch_tone` 55 | 72.8 | 12.2 |
| Space | 3 | 66.0 | `hatch_angle` 135, `hatch_tone` 77 | 74.6 | 10.9 → 12.7 | `contrast` 48, `gamma` 30, `hatch_angle` 0, `hatch_tone` 43 | 73.9 | 12.4 |

Reading the tables:

* **Pattern.**
  * Every category that changes wants the marks at full height
    (`raster_amplitude` 95–100).
  * The spread it wants runs from 10 to 85 % with no order by subject
    (Botanical keeps 100). The balanced measure is nearly flat across it: 74.4
    to 74.7 between 45 and 70 % on all 50.
  * 70 % is the portraits' and the architecture's choice and close to the
    photo-like class's (65). It costs the owner's line art nothing: 73.8 at 70 %
    against 73.7 at 45 %.
* **Crosshatch.**
  * Every class and 10 of the 12 categories put the first layer level or
    upright, or within 10° of it (0, 90, 95, 100). 0 and 90 are the same layers
    in another order.
  * 9 of the 12 categories move the tonal balance to 54–68 %. Space moves it to
    77; Nature and Objects keep 50.
  * Objects (2 pictures) and Space (3) took the other diagonal, 135°.
* **With the tone curve free.**
  * Most categories add contrast (`contrast` 22–100). On their own pictures
    this is worth up to about 4 points more (Nature in Pattern, Calibration in
    Crosshatch); in some it scores lower than the drawing values alone, where
    the search stopped early.
  * This is round 1's direction again. It suits engravings and graphics, and it
    removes the middle tones of anything smooth.
  * It is recorded, not applied. The Pattern look's own Contrast control offers
    it: "Strong" is `contrast` 30.
* **No category asks for values of its own.** The categories agree on the two
  changes applied to each look, and differ otherwise without an order by
  subject. One set of values per look is kept.

## 5. Applied: the new values

### 5.1 Before and after, all 50 pictures

| Measure | Pattern before | Crosshatch before | Lines (unchanged) | Pattern after | Crosshatch after |
|---|---:|---:|---:|---:|---:|
| Balanced | 69.2 | 64.2 | 88.7 | 74.7 | 70.0 |
| Score (50 structure + 50 tone) | 59.6 | 55.0 | 84.8 | 66.5 | 61.4 |
| Structure | 0.511 | 0.586 | 0.868 | 0.596 | 0.628 |
| Tone | 0.680 | 0.514 | 0.829 | 0.734 | 0.600 |
| Gradation | 0.884 | 0.826 | 0.964 | 0.910 | 0.873 |
| Accuracy (line measure) | 63.1 | 66.0 | 90.9 | 68.1 | 72.0 |
| Minutes (mean) | 15.7 | 8.5 | 19.9 | 17.7 | 9.7 |
| Movements (mean) | 5060 | 1233 | 5569 | 4893 | 1305 |
| Blank paper counted, cm (mean) | 0.0 | 16.0 | 15.6 | 0.0 | 12.7 |
| Failed | 0 | 0 | 0 | 0 | 0 |

| Balanced by group | n | Pattern before | Crosshatch before | Lines (unchanged) | Pattern after | Crosshatch after |
|---|---:|---:|---:|---:|---:|---:|
| Owner's pictures | 24 | 69.1 | 66.4 | 90.1 | 73.8 | 71.8 |
| Graphics | 16 | 69.9 | 62.7 | 91.3 | 75.5 | 69.5 |
| Photo-like | 10 | 68.2 | 61.4 | 81.2 | 75.5 | 66.7 |
| Half A | 25 | 67.9 | 61.4 | 88.6 | 73.6 | 68.5 |
| Half B | 25 | 70.5 | 67.0 | 88.7 | 75.8 | 71.6 |
| Category animals | 5 | 72.7 | 70.7 | 91.6 | 77.2 | 75.5 |
| Category architecture | 4 | 72.0 | 69.5 | 90.4 | 77.1 | 74.9 |
| Category botanical | 5 | 64.0 | 61.8 | 92.3 | 66.2 | 67.4 |
| Category calibration | 6 | 69.8 | 56.1 | 91.9 | 75.4 | 66.8 |
| Category geometric | 7 | 70.9 | 66.2 | 92.9 | 76.0 | 73.1 |
| Category nature | 3 | 69.9 | 62.1 | 84.3 | 76.3 | 67.8 |
| Category objects | 2 | 66.5 | 62.0 | 89.6 | 71.8 | 70.6 |
| Category photo-like | 7 | 65.6 | 57.6 | 86.4 | 72.8 | 62.1 |
| Category portraits | 2 | 68.2 | 68.4 | 74.6 | 73.7 | 70.1 |
| Category samples | 4 | 73.3 | 71.4 | 84.8 | 80.3 | 75.5 |
| Category showcase | 11 | 70.8 | 68.0 | 84.6 | 76.6 | 72.3 |
| Category space | 3 | 67.2 | 66.0 | 87.6 | 73.1 | 69.6 |

* Pattern improves 49 of the 50 pictures. The exception is Fern, −6.9: its thin
  fronds are lost under full-height marks.
* Crosshatch improves 49 of the 50. The exception is the regression set's line
  drawing, −6.8: a drawing of half a minute.
* The longest drawings: Pattern 31.0 → 37.4 min (Owl); Crosshatch 24.2 → 26.5 min.

### 5.2 Cost on the device

Measured on the host, with the device's limits. Nothing here is a board figure.

| Cost | Pattern before → after | Crosshatch before → after |
|---|---:|---:|
| Conversion time, one thread, mean of 50 (median of three runs) | 1.83 → 1.82 ms | 6.03 → 5.88 ms |
| Conversion time, slowest picture (median of three runs) | 4.2 → 4.3 ms | 17.7 → 15.4 ms |
| Movements, mean | 5060 → 4893 (−3 %) | 1233 → 1305 (+6 %) |
| Movements, largest drawing | 10,837 → 10,908 | 4,396 → 5,099 |
| Drawing time, mean | 15.7 → 17.7 min (+13 %) | 8.5 → 9.7 min (+14 %) |
| Drawing time, per picture: median, largest ratio | +14 %, +21 % | +17 %, × 2.04 |
| Blank paper counted, mean | 0 → 0 cm | 16.0 → 12.7 cm (−20 %) |
| Device heap model: arena peak | 34,560 → 34,560 B | 34,560 → 34,560 B |
| Device heap model: heap beside the arena, largest | 17,408 → 17,408 B | 17,408 → 17,408 B |
| Device heap model: lowest free heap | 11,532 → 11,588 B | 11,580 → 11,624 B |
| Stack of a conversion, host probe (bound 13 KB) | 5,152 → 5,168 B | 11,856–11,888 → 11,872–11,904 B |

* **Conversion time and memory do not change.** The values change what is
  drawn, not how the planner runs.
  * The heap model is `memory_looks_in_any_order_on_a_model_of_the_device_heap`
    with its lab output, run on the committed values and on the new ones.
  * The stack is `join_rule_gallery_pictures_convert_in_every_look_in_little_memory_on_a_bounded_stack`:
    Pagoda, Cat, Celtic Knot and F-1 Jet at 24, 13 and 6 KB of work memory. The
    16 B more are the new pointer in `PipelineInput` (8 B on the host, 4 on the
    device). On the board Crosshatch had 1,732 of 12,288 B to spare at 88cbcf7;
    §7 asks for that line again.
    *Added 2026-12-06 (REQ-CHAT-20261206-009):* the board then showed 1,484 B at
    097e104, 248 B less, not 16 to 48. The probe was right about what it
    measures: the application's chain is the same with the old and the new
    values, and its frames are the same in both firmware builds. It does not
    run the path's writes to the scratch file, which on the device are the
    deepest point and take 2.0 to 2.4 KB more in the file system; the 248 B
    are there. See ADR-000227 and "The conversion task's stack" in
    `docs/PERFORMANCE.md`; a prediction for the board's line now needs the
    device's frames, not the host probe alone.
* **Drawing time is the cost.** The mean is inside the rule; single pictures
  are not all inside it.
  * Pattern: 48 of the 50 drawings take longer, none more than 21 % longer. The
    largest step is the Owl, 31.0 → 37.4 min.
  * Crosshatch: 48 of the 50 take longer, 18 of them more than 25 % longer.
    These are pictures with much light area, which a tonal balance of 60 % now
    hatches. The largest steps are Brick Wall, 11.9 → 16.6 min, and the
    low-contrast picture, 6.8 → 10.6 min. The largest ratio is the regression
    set's line drawing, 0.2 → 0.5 min.
* **Blank paper: less in total, not on every picture.**
  * The join rule is unchanged: Shortest joins, routed back over ink, every
    crossing of blank paper counted (`PathStats::blankLength`).
  * Pattern crosses none, before and after.
  * Crosshatch crosses less on 35 of the 50 pictures and more on 14. The most
    more: Flower of Life 38.2 → 49.7 cm, Eagle 21.2 → 30.9 cm, Concentric
    Circles 31.4 → 40.1 cm. The most less: Line Spacing 24.4 cm less, the Rings
    sample 20.4 cm less.
  * On the join report's nine pictures (`SOT_JOIN_REPORT`, compared with
    VER-000114): measured on the rendered drawing 2,633 → 2,194 u, counted
    3,956 → 3,072 u. Lines and the SVG drawings are identical to VER-000114,
    figure for figure.
* **The gallery**, rebuilt with the new values (`build/gallery`, not committed):
  * Lines is recommended first for 35 of the 39 pictures, Pattern for 3 and
    Crosshatch for 1, as before. Crosshatch is second for 14 (10 before).
  * The difficulty's tone steps follow Pattern's longer drawings: 10.5 and
    24 min become 11.9 and 27 (`DENSITY_STEPS`). 37 of the 39 pictures keep
    their difficulty; Cat and Ancient Tree go from Advanced to Medium.

### 5.3 The images

`tmp/art-eval/after/<picture>.png` (not committed; regenerate with the command
in §8). Each has two rows: the picture, Pattern before and Crosshatch before
over Lines, Pattern after and Crosshatch after (`tmp/art-eval/after/README.txt`).
The scores of every drawing are in `tmp/art-eval/after/scores.tsv`, copied to
`evidence/VER-000124/before-after-scores.tsv`.

## 6. Ideas for better default pictures (for the owner to choose)

What the rounds say makes a good default:

* **Line art wins.** The line drawing's accuracy is 86–98 on the owner's
  pictures and the graphics, most of them above 92. On smooth photographs it is
  56–81: the low-contrast picture 56, Clouds 71, the Mountains sample 79,
  Smooth Portrait 81.
* **Fill the 3:2 area.** The drawing area is 519 × 348 units inside the margin.
  A square picture leaves a third of it empty.
* **Keep it to 10–25 minutes.** Large dark areas cost time in every look. As
  the line drawing made on the device, the Owl takes 52 min and the Full Moon
  39.
* **Keep a clear silhouette.** Profile (accuracy 86) and Fern (87, a drawing of
  2 minutes) score lowest among the owner's pictures.

Ideas, none added without the owner's choice:

1. **One-line classics, the toy's own subjects.**
   * A house with a path, a tree and smoke curling from the chimney.
   * A maze.
   * A sailboat on waves.
   * A lighthouse on rocks.
   * Each is drawn as one continuous line, so there is nothing to retrace.
2. **Vehicles beside the F-1 Jet.**
   * A steam locomotive and a vintage car, both in side view.
   * A hot-air balloon.
   * A biplane.
   * Bold outlines, landscape format.
3. **Landmarks in line art.**
   * The Eiffel Tower, Big Ben, the Golden Gate Bridge.
   * Mount Fuji with a Hokusai wave.
   * Strong verticals and arches suit the knobs.
4. **Lettering.** A name or "HELLO" in single-stroke script. It is drawn in
   minutes and shows off the Lines look.
5. **Seasonal set.** A snowflake, a Christmas tree, a jack-o'-lantern, a
   heart. These are quick, symmetric, and good for gifts.
6. **A photograph with strong side light** (a portrait or a still life) as the
   Crosshatch showcase. Crosshatch's new values do best on clear light and
   shadow.
7. **Replace the weakest starters.** Fern, Profile and Full Moon could each be
   swapped for one of the above.

## 7. What to check on the board

* Convert Cat, Pagoda, Celtic Knot and F-1 Jet in **Pattern** and **Crosshatch**.
  * There must be no restart.
  * Note the conversion time. At 88cbcf7 Crosshatch took 5.7 s on Pagoda, 6.2 s
    on Celtic Knot and 2.1 s on F-1 Jet.
  * Note the stack line `sot-process: stack never used … of 12288`. Crosshatch
    had 1,732 B to spare at 88cbcf7; the host's probe changes by 16–48 B (§5.2).
  * Note the lowest free heap with the access point on.
* Watch the drawing-time estimate on the Draw screen. In the mean Pattern is
  13 % longer and Crosshatch 14 % longer than before; a light picture in
  Crosshatch can be a third longer (§5.2).
* Draw one **Crosshatch**, for example Cat.
  * Its hatching is now level and upright (0° and 90° first, then the
    diagonals). Check that the lines are cleaner than the 45° ones were.
  * On Flower of Life or Eagle the route crosses more blank paper than before
    (§5.2). Check whether the crossings show.
* Draw one **Pattern**, for example F-1 Jet. Its marks now reach the full
  height of a row. Check that neighbouring rows do not run together on the
  toy's wider line; the simulation draws the line 0.4 mm wide.
* Rebuild the gallery for the card (`tools/gallery/build_gallery.py`) when it
  is next copied. Its recommendations and minutes are measured with these
  values (§5.2).

## 8. Reproducing

```bash
cmake -S . -B build/willow-art -DCMAKE_BUILD_TYPE=Release && cmake --build build/willow-art --target sot-art-lab
python3 tools/gallery/build_gallery.py --lab build/willow-art/sot-art-lab   # build/gallery, build/gallery-analysis
# the set: tmp/art-eval/set (stored), tmp/art-eval/refs (originals), ids in tmp/art-eval/all-ids.txt
L=build/willow-art/sot-art-lab; S="--pictures-from tmp/art-eval/set --refs tmp/art-eval/refs --ids $(cat tmp/art-eval/all-ids.txt)"
$L tune --rounds 4 --cap-factor 1.15 --ms-factor 1.5 $S --looks pattern --out tmp/art-eval/r1              # round 1
$L tune --rounds 4 --cap-factor 1.15 --ms-factor 1.5 --skip contrast,gamma,threshold $S --looks crosshatch --out tmp/art-eval/r2
$L tune-lines --tier 1 --rounds 3 --cap-factor 1.15 --ms-factor 1.5 --penalty 100 $S --out tmp/art-eval/r7
$L compare $S --tier 1 --col source --col pattern:bayer_spread=100,raster_amplitude=80 \
   --col crosshatch:hatch_angle=45,hatch_tone=50 --col lines --col pattern --col crosshatch --cols 3 --out tmp/art-eval/after
```

* The rounds were started from the earlier values. Now that the looks carry the
  new ones, pass the old ones as `key=value` start values to repeat a search
  from where it began.
* The set's stored copies are built as `tools/gallery/build_gallery.py` builds
  them: 160 px, LANCZOS. The four samples come from `sot-art-lab
  export-samples`.

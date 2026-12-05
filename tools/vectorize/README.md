# tools/vectorize — the gallery's pictures as line drawings

`vectorize.py` turns the owner's 24 gallery pictures into SVG line drawings on a PC
(REQ-CHAT-20261205-016). The device draws them as they are, with the "Lines" look, so a
picture is converted once, with time to measure, and not on the toy each time.

    python3 tools/vectorize/vectorize.py                       # every catalog picture of kind "raster"
    python3 tools/vectorize/vectorize.py --ids cat,fern        # some of them
    python3 tools/vectorize/vectorize.py --rounds 3 --minutes 30   # what made the committed drawings

Needs numpy, scipy, OpenCV (`cv2`) and Pillow, and `build/debug/sot-art-lab`
(`cmake --build build/debug --target sot-art-lab`). It writes:

| Output | What |
|---|---|
| `examples/gallery/svg/<id>.svg` | the chosen drawing (committed; `tools/gallery/build_gallery.py` puts it on the card) |
| `examples/gallery/svg/measures.tsv` | per picture: method, parameters, accuracy, precision, recall, chamfer distance, tone, structure, minutes, movements |
| `build/vectorize/compare/index.html` | the side-by-side page: original, the SVG as the stylus draws it, and the device's best raster look |

## How a picture becomes lines

The stylus draws one line about 0.4 mm wide (1.6 drawing units of 0.256 mm); the picture
fills 519 x 348 units inside the 20-unit margin. Two methods are tried for every picture:

* **ink**, for ink drawings: threshold, then
  * ink thinner than `thick` units becomes **centre lines**: Zhang–Suen thinning to a
    one-pixel skeleton, traced into strokes (a diagonal step is not a junction when an
    orthogonal neighbour already joins the two pixels; otherwise every staircase breaks
    the line), short spurs and specks removed, smoothed, simplified (Douglas–Peucker,
    `eps`);
  * thicker ink becomes its **outline** (inset half a line width) filled with
    **hatching** `spacing` units apart, crossed where the picture is darkest.

  Outline tracers (potrace, Inkscape's Trace Bitmap) draw a thin line as two lines, its
  two edges; centre-line tracing draws it once.
* **tone**, for shading and photographs: lines from an extended difference of Gaussians
  (XDoG), cleaner and more drawing-like than Canny, and the tones as layers of hatching,
  each layer where the picture is darker than its level, at its own angle.

**One continuous line.** The toy never lifts its stylus, so every join between strokes is
drawn. The route is a Chinese-postman tour: the strokes are a graph; components are
joined by a minimum spanning tree whose cost is the paper a join would mark; odd ends are
paired, preferably by **retracing along ink already drawn** (Dijkstra over the strokes,
up to 1000 units, 12 candidates per end, repeated rounds) or by a straight join; the
dearest pair is left as the two ends; a Hierholzer walk gives one path. The SVG's root
says `data-sot-order="as-written"`, so the device draws the shapes in that order and
direction instead of re-planning them. Paths hold at most 400 points (the device reads
up to 1024 per shape). Paper crossed by joins, greedy order against this route:
spaceship 26.3 → 10.2 cm, cat 12.1 → 5.1 cm, elephant 4.3 → 1.5 cm.

## How it is measured

Every candidate is drawn through the device's own pipeline (`sot-art-lab score-svg`: the
same SVG reader, planner, joins, margin and embedded limits), rendered as the stylus
leaves it, and compared with the original at 0.25 mm per cell (the picture's ink: a cell
where any part is at least half dark, so hairlines count):

* **precision**: the share of the drawn line within 0.5 mm of the picture's ink;
* **recall**: the share of the picture's ink within 0.5 mm of a drawn line;
* **chamfer**: the mean distance between the two, both ways, in mm on the toy;
* **tone** and **structure**: as in `tools/art_lab/art_lab.cpp`.

Accuracy = 100 × (0.6 F1 + 0.2 tone + 0.2 structure). The search (coordinate descent over
threshold, spacing, angle, crossing, simplification, XDoG sigma and edge, tone levels)
keeps the best accuracy, less 0.5 per minute of drawing over `--minutes`.

## Results (committed drawings, `--rounds 3`)

Mean accuracy 94.6 after three rounds of search (93.3 at the start values); every
picture has precision ≥ 0.958 (the lowest: impossible-triangle) and recall ≥ 0.946 (the lowest: seashell). (An earlier run, with a reference
picture reduced to the conversion's working size, measured 90.8 and 92.7 after its search;
those figures are not comparable.) The full table is `measures.tsv`.

| Picture | Method | Accuracy | Precision | Recall | Chamfer mm | Minutes |
|---|---|---:|---:|---:|---:|---:|
| owl (lowest) | ink | 90.8 | 1.00 | 0.98 | 0.06 | 32.3 |
| fern | tone | 89.1 | 0.97 | 0.96 | 0.46 | 3.5 |
| elephant (highest) | ink | 97.3 | 1.00 | 1.00 | 0.05 | 16.1 |

## Sources

* Centre-line tracing and the double-line problem: [inkscape-centerline-trace](https://github.com/fablabnbg/inkscape-centerline-trace),
  [Inkscape tracing tutorial](https://inkscape.org/doc/tutorials/tracing/tutorial-tracing.html), [VTracer](https://github.com/visioncortex/vtracer).
* XDoG: Winnemöller, Kyprianidis, Olsen, [XDoG: an eXtended difference-of-Gaussians compendium](https://users.cs.northwestern.edu/~sco590/winnemoeller-cag2012.pdf) (2012).
* One-line drawings for an Etch A Sketch: [TekaSketch (Hackaday)](https://hackaday.com/2025/09/29/tekasketch-where-etch-a-sketch-meets-graph-theory),
  [etch-a-sketch-vectorizer](https://github.com/stretchmaniac/etch-a-sketch-vectorizer).
* Plotter practice: [DrawingBotV3 path-finding modules](https://drawingbotv3.readthedocs.io/en/latest/pfms.html),
  [linedraw](https://github.com/LingDong-/linedraw) / [BrachioGraph](https://brachiograph.readthedocs.io/en/latest/how-to/use-linedraw/).
* Learned line drawing and vectorization (read, not tried: they need trained models and a machine-learning stack):
  [Informative Drawings](https://github.com/carolineec/informative-drawings) ([paper](https://arxiv.org/pdf/2203.12691)),
  [arXiv 2312.11556](https://arxiv.org/pdf/2312.11556), [arXiv 2505.23740](https://arxiv.org/pdf/2505.23740), [arXiv 2602.21461](https://arxiv.org/pdf/2602.21461).

Before/after comparison of the simple mode's looks (REQ-CHAT-20261205-003, WORK-000118).

One PNG per picture (50 pictures: the gallery's 39, the image regression's other 7,
the 4 built-in samples), each the area inside the margin on the toy's grey:

    row 1:  the picture        | Pattern BEFORE              | Crosshatch BEFORE
    row 2:  Lines (unchanged)  | Pattern AFTER               | Crosshatch AFTER

Every drawing is the planned path of the device's own conversion pipeline under the
device's limits (the owner's machine: 559 x 388 units, margin 20), rendered as the
stylus line (0.4 mm) with every join. Lines is the line drawing made on the device
at Tier 1 (a gallery picture with its own SVG draws that instead).

Before: Pattern bayer_spread 100, raster_amplitude 80; Crosshatch hatch_angle 45, hatch_tone 50.
After:  Pattern bayer_spread 70, raster_amplitude 100; Crosshatch hatch_angle 0, hatch_tone 60.

scores.tsv: every measure of every drawing (balanced, score, accuracy, structure, tone,
gradation, precision, recall, minutes, movements, host ms, tier, blank paper counted).
Made by:
  build/willow-art/sot-art-lab compare --pictures-from tmp/art-eval/set --refs tmp/art-eval/refs \
    --ids <tmp/art-eval/all-ids.txt> --tier 1 --col source \
    --col pattern:bayer_spread=100,raster_amplitude=80 --col crosshatch:hatch_angle=45,hatch_tone=50 \
    --col lines --col pattern --col crosshatch --cols 3 --out tmp/art-eval/after
The rounds that led there are in tmp/art-eval/r*/ and docs/audits/look-settings-evaluation.md.

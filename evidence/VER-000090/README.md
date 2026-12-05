# VER-000090: line drawing on the device, design-stage measurements

**Request:** REQ-CHAT-20261205-017. **Work:** WORK-000087. **Decision:** ADR-000215.
**Report:** `docs/audits/line-drawing-on-device.md`.

**These are PROTOTYPE ESTIMATES.** The drawings of the device design come from
a Python prototype (`proto.py`). The C++ core scores every one of them, as
`sot-art-lab score-svg`: it is the device's own SVG reader and planner, with
559 × 388 units, a margin of 20 and `ResourceLimits::embedded()`, compared
against the full original. The figure of record for the device version will
come from the C++ port (report §9, step 6).

The memory figures are counts measured here, multiplied by the planned data
layouts (`memory_model.py`). The board was not used.

## Files

| File | What it is |
|---|---|
| `proto.py` | The prototype. It holds vectorize.py's ink and tone methods with K, the number of working pixels per drawing unit, as a parameter. It also holds the device substitutes (banded integer blur, bitset opening, bounded-fill speck removal, read-only tracer, boundary contours, streaming hatching) and the routes (postman, tiled postman, bounded greedy, and today's device planner, which gets the unordered strokes). Finally it holds the scoring calls and the paper-crossed measure. |
| `rules.py` | Fixed defaults (the median of `measures.tsv`), the tone variants A–I, and the automatic rules (Otsu, run lengths, method choice). |
| `run.py` | The experiments. `run.py <experiment> --jobs N` writes `results/<experiment>.tsv` and prints the means. |
| `tables.py` | Prints a markdown table of configurations: `tables.py "exp:label=name;label=name"`. |
| `memory_model.py` | The memory per stage and tier. It uses the counts in `results/tiers*.tsv`. |
| `pathdump.cpp` | A wrapper of about 90 lines around `runConversionPipeline`. Its input is the same as `score-svg`'s. It writes the planned path, which the paper-crossed measure uses. It is a measurement aid, not product code. |
| `results.tsv.gz` | All 4,944 scored drawings: `experiment, label, pid, K, source, rule, accuracy, precision, recall, tone, structure, minutes, movements, length_m, paper_cm, counts`. The counts (graph sizes per tile, chain lengths, strokes) are given for the design experiments only: `tiers`, `tiers_low`, `frame`, `caps`. |
| `reference_pc_drawings.tsv` | The 24 PC drawings scored by `sot-art-lab score-svg`. Measured (C++). Mean accuracy 94.55, which equals `examples/gallery/svg/measures.tsv`. |
| `reference_raster_looks.tsv` | Today's 8 raster looks per picture, from `sot-art-lab analyze`. Measured (C++). The best look per picture has a mean of 74.30. |
| `tables.md` | Every table used in the report, generated from the results. It also has the bootstrap intervals and the per-picture table. |
| `run-20261205T153103-890829.json` | The t2 test run record. It ran the t0 checks only: this work changes documents, no code. |

## Labels in the results

| Label | Meaning |
|---|---|
| `K<k>` | Working pixels per drawing unit. 0.308 is the 160 px canvas. |
| Source `orig` | The full original. |
| Source `store` | The stored 160 px grey copy, upscaled bilinearly. |
| Source `store_nn` | The stored copy, nearest neighbour. |
| Source `frame` | The stored copy framed into the 160 px working canvas, then upscaled. |
| Source `frame112` | The same, with a 112 px canvas. |
| Source `jpgN` | A browser-style JPEG upload of N px, at most 64 KB, quality stepped down from 90 to 40. |
| Rule `chosen` | Each picture's searched values from `measures.tsv`. |
| Rule `median_*` and `toneA`..`toneI6` | Fixed defaults. |
| Rules `otsu_*`, `auto*` | Automatic rules. |
| Route `postman` | vectorize.py's whole-picture route. `_noseg` means joins are not cut at ink. |
| Route `tiled<cap>[p<N>]` | Tiles of at most *cap* stroke ends, with N retrace candidates and min(8, N) straight candidates per odd node. |
| Route `greedy` | Bounded walk without matching. |
| Route `device` | Today's planner. |
| Option `srcblur` | The blurs run on the 160 px copy. `-q8` / `-q16` give the integer precision. |
| Option `grid<c>` | The router's ink map, in cells of *c* units. |

## Reproducing

The scripts expect the layout of `tmp/req017/` at the repository root:
* the scripts themselves;
* `build/` with `sot-art-lab`;
* `pathdump`;
* `wt/`, a worktree;
* `check/`, with the references.

The commands below were run on 2026-12-05 with Python 3, OpenCV 4.13.0,
NumPy 2.2.6, SciPy 1.17.0 and Pillow 12.1.0.

```bash
cd <repository root>
mkdir -p tmp/req017 && cp evidence/VER-000090/*.py evidence/VER-000090/pathdump.cpp tmp/req017/
# the stored 160 px copies and the analysis references
python3 tools/gallery/build_gallery.py                  # -> build/gallery, build/gallery-analysis
# the scorer from the C++ core, in a separate worktree (the scoring path is unchanged from 8240941 to a836f93)
git worktree add --detach tmp/req017/wt 8240941
cmake -S tmp/req017/wt -B tmp/req017/build -DCMAKE_BUILD_TYPE=RelWithDebInfo -DSOT_BUILD_SIMULATOR=OFF -DSOT_BUILD_TESTS=OFF
cmake --build tmp/req017/build --target sot-art-lab -j 12
(cd tmp/req017 && g++ -std=c++17 -O2 -I wt/core -I wt/simulator/include -I wt/third_party pathdump.cpp \
    build/libsot_desktop.a build/libsot_core.a -lpthread -o pathdump)
# the C++ references (reference_pc_drawings.tsv, reference_raster_looks.tsv)
mkdir -p tmp/req017/check
python3 - <<'EOF'
import json, os
c = json.load(open('examples/gallery/catalog.json'))
with open('tmp/req017/check/jobs.tsv', 'w') as f:
    for p in c['pictures']:
        if p['kind'] == 'raster':
            f.write(f"examples/gallery/svg/{p['id']}.svg\t{os.path.normpath(os.path.join('examples/gallery', p['file']))}\n")
EOF
tmp/req017/build/sot-art-lab score-svg --jobs tmp/req017/check/jobs.tsv > tmp/req017/check/out.tsv
ids=$(python3 -c "import json;c=json.load(open('examples/gallery/catalog.json'));print(','.join(p['id'] for p in c['pictures'] if p['kind']=='raster'))")
tmp/req017/build/sot-art-lab analyze --bundle build/gallery --refs build/gallery-analysis --ids $ids > tmp/req017/check/looks.tsv
# the experiments (each prints its means; a few seconds to a few minutes each with --jobs 14)
cd tmp/req017
for e in resolution rules rules2 input final tone_k tonedef@1.0 island srcblur frame frame112 \
         subst@1.0 subst@0.75 route@1.0 route@0.75 tiles@1.0 inkgrid@1.0 rfinal caps tiers tiers_low; do
  python3 run.py $e --jobs 14
done
python3 memory_model.py
python3 tables.py "tiers:K1.000-frame-toneA-tiled1024p4-grid2=Tier 1;K0.750-frame-toneA-tiled384p2-grid4=Tier 3"
```

Notes on reproducing:
* The prototype uses no random numbers. The `tiers` experiment was rerun
  three times while the counts were added, and gave the same means each time.
* The JPEG experiments depend on the installed libjpeg through OpenCV and
  Pillow.
* `run.py` also writes every drawing to `tmp/req017/runs/` (about 560 MB).
  Those drawings are not kept here.

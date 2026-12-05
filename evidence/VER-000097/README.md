# VER-000097: the line drawing's accuracy of record (REQ-CHAT-20261205-017 step 6)

The measurements behind `docs/audits/line-drawing-on-device.md` section 12, the
figures of SOT-GAL-007 and the step 6 sections of `docs/PERFORMANCE.md`.
Commands run from the repository root, with a Release tree in `build/<tree>`
(`cmake --preset release` or an equivalent `-DCMAKE_BUILD_TYPE=Release` tree)
built from the step 6 commit.

| File | Made by |
|---|---|
| `jobs24.tsv`, `jobs15.tsv`, `jobs9.tsv`, `jobs4.tsv` | the picture sets: `<stored copy> TAB <original>`; the 24 and 15 use the gallery bundle (`python3 tools/gallery/build_gallery.py` makes `build/gallery/` and `build/gallery-analysis/`), the 4 the samples from `sot-art-lab export-samples --out tmp/samples` |
| `lines<set>.tsv` | `sot-art-lab score-lines --jobs jobs<set>.tsv --paths tmp/paths<set>` |
| `paper<set>.tsv` | `python3 evidence/VER-000097/paper.py jobs<set>.tsv tmp/paths<set>` (the design report's `proto.paper_cm`; `paper24.centred.tsv` with `--centred`) |
| `exact24.tsv` | `score-lines --jobs jobs24.tsv --exact-reference` |
| `time24.tsv`, `time4.tsv` | `score-lines --threads 1` (stage times, one thread) |
| `tables.md` | `python3 evidence/VER-000097/tables.py` from the files above |
| `bench9.md`, `bench4.md` | `sketch-o-tron-sim bench --images tests/image_regression/images` and `--images` the four stored samples |
| `photograph_split.cpp`, `photograph_split.tsv` | the host split of Photograph and Lines into conversion and path (`g++ -O3 -DNDEBUG -Icore photograph_split.cpp build/<tree>/libsot_core.a`); `.loaded.tsv` the same while the tests ran |
| `shift.patch` | the temporary change for the shift table of section 12.3, and its results |
| `reference-tsv-diff.txt` | `git diff tests/image_regression/reference.tsv`: only the 9 Lines rows |
| `firmware-size.txt` | the size line of `pio run -e cyd-i2c100` |
| `run-*.json` | the t2 run records |

Heap per tier: `SOT_MEMLAB=1 build/<debug tree>/sot_unit_tests memory_line_drawing` and
`SOT_MEMLAB=1 SOT_MEMLAB_WORK=<need> sot_unit_tests memory_lab` (Debug tree).

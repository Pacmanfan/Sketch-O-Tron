# VER-000156: what is here (WORK-000142, REQ-CHAT-20261208-002: the V2 concept's bodies as STL files)

The owner, 2026-12-08: "export all the models as stl into a new directory".
The files themselves are not here and not in git: they are generated into
`hardware/cad_v2/exports/concept-stl/` (31 files and `README.txt`, about
32 MB) by `python3 hardware/cad_v2/build_v2.py stl`.

| File | What |
|---|---|
| `run-20261208T224521-3754366.json` | the t2 run: PASS (static checks and `sot_cad_v2`). Started without `--build`: no CMake-built suite is in its plan |
| `stl-export.txt` | the export: 31 of 31 bodies, each with its triangle count, its size and "closed"; ten with the number of edges along which surfaces touch |
| `concept-stl-README.txt` | the `README.txt` the command wrote beside the files |
| `check.txt` | `build_v2.py check`: PASS, with the 31 concept files in place (the printable-file rule 1 of 1, 25 scenes and interference checks, V1 frozen parts 3 of 3 unchanged) |
| `printable-rule-cases.txt` | the rule on five cases: as exported it passes; a stray STL elsewhere, G-code, a file the model does not list and concept files without their README each fail |
| `compare-modules.txt`, `compare_modules.py`, `probe.scad` | every module of the parts library exported from the committed files and from the changed ones, twice each: 26 of 28 identical triangle for triangle; the chassis the same count, volume and box but not steady between two runs of the committed files; the hood reported as different, which the next file explains |
| `hood-runs.txt`, `hood_runs.py` | the hood six times from each: the committed files give more than one triangle set themselves, the changed ones the same sets; one and the same set of corner points in all twelve runs, 2 to 4 triangles apart |
| `compare-scenes.txt` | nine whole scenes from both: the same triangle count and the same volume to 0.001 cm3 each; 83 to 613 triangles differ, as runs of the committed files differ among themselves |
| `all-29-files-loaded-together.png` | the 29 single files imported together into OpenSCAD (colours arbitrary): they make the assembled machine on the toy |
| `drive-and-kickstand-files-from-below.png` | the carriers, pinions, knob gears, the kickstand panel and its sleeve, from below |

## Not shown by this record

A slicer or a 3D viewer opening the files; a print. That a body fits the
toy or the motors: the model rests on assumed values
(`hardware/cad_v2/documentation/assumptions_v2.md`). Nothing ran on the
board.

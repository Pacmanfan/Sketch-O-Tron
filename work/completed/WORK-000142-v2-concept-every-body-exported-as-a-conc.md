# WORK-000142: V2 concept: every body exported as a concept STL file into exports/concept-stl, by the owner's request

**Test-Run:** 20261208T224521-3754366
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-08-export-all-the-models-as-stl-i-req-chat-20261208-002.md
**Requirements:** SOT-MECH-011
**Evidence:** VER-000156

## Scope

The owner, 2026-12-08: "export all the models as stl into a new directory", after asking
"where are we with the new models?" and being shown the state of the V2 case concept. The
coordinator's reading: the models are the bodies of the V2 concept (`hardware/cad_v2/`); V1's
concept STL files already exist in `hardware/cad/exports/concept-stl/` and V1 is not touched.

**The conflict, and how it is settled.** SOT-MECH-011 said "V2 exports no printable part while
a value it rests on is assumed or a placeholder", and `build_v2.py check` failed on any STL
under `hardware/cad_v2/`. The request is the owner's and is newer: the requirement is amended
explicitly (a bullet of its own, dated, with the request), and the rule is kept for
everything but the files the owner asked for. They are named `CONCEPT_V2_*`, live in one
directory, and come with a README that says they are the concept's shapes on assumed
values, not parts released for printing.

## Implementation

- `hardware/cad_v2/assembly_v2.scad`: the list `PARTS` (31 bodies: name, group, what it
  is), `one_part()` that draws each where it sits in the machine, and the scenes `"part"`
  (with `part`) and `"parts"` (echoes the list, which is the script's one source for it).
- `hardware/cad_v2/lib/parts_v2.scad`: `P()` draws only the bodies of the colour `$only`
  when that is set (`""`, the default, draws everything as before), so that one material
  of a module can be taken out: the printed carrier apart from the motor in it, the
  kickstand's panel apart from its sleeve and magnets. The carrier's colour, a literal
  there, is `c_carrier` in `config_v2.scad` (the same value, tagged [D]).
- `hardware/cad_v2/build_v2.py`: the command `stl [part ...]` (`cmd_stl`,
  `concept_parts`, `stl_facts`, `stl_edges`): one binary STL per body into
  `exports/concept-stl/CONCEPT_V2_<part>.stl`, a file of a part the model no longer lists
  removed, a body that exports with an error, a warning, no solid or a hole in its surface
  refused, and `README.txt` written beside them. `check_no_printables` now allows exactly
  those files and fails on any other printable file, on a file there that the model does
  not list, on concept files without their README and on a list that cannot be read.
  `all` does not export.
- `.gitignore`: `/hardware/cad_v2/exports/concept-stl/`, as V1's concept STL directory is.
- No geometry changed. No printed part is affected: V1 is not touched, and V2 has no
  printed part.

## Tests

- `python3 hardware/cad_v2/build_v2.py stl`: 31 of 31 bodies written (about 32 MB),
  every one a closed surface; in 10 of them surfaces touch along a line (the chassis 72
  edges, the dash 84, each knob gear 98, each motor carrier 2, the badge 1, the left side
  panel 10, the two whole-machine files 648), which the README lists.
- The model did not change. Every module of the parts library was exported from the
  committed files and from the changed ones, twice each (a probe file in copies of both
  trees under `tmp/`): 26 of 28 identical triangle for triangle. The chassis has the same
  triangle count, volume and box and is not steady from run to run even with the committed
  files (66 triangles differ between two runs of them, 3 between committed and changed).
  The hood in six runs of each: the committed files give two triangle sets, the changed
  ones those two and a third, all with one and the same set of corner points and 2 to 4
  triangles apart. Nine whole scenes: the same triangle count and the same volume to
  0.001 cm3 each; a few hundred of up to 222,342 triangles differ (83 to 613 in the recorded
  run, 52 to 777 in the one before), as three runs of the committed assembled scene differ
  among themselves (413 to 448).
- `python3 hardware/cad_v2/build_v2.py check` and the t2 run (suite `sot_cad_v2`), below.
- Not tested: a slicer or a viewer opening the files; a print. The mesh check is the
  script's own (every edge shared by an even number of triangles).

## Regression impact and documentation

- `docs/requirements/sketch_o_tron_mechanical.md` SOT-MECH-011: the bullet "The concept as
  STL files, by the owner's request"; "exports no printable part" reworded to "releases no
  part for printing"; the verification names the `stl` command.
- `hardware/cad_v2/README.md` (status, build commands, the section "Concept STL files",
  the rule), `documentation/concept_v2.md` ("What this is not").
- OpenSCAD's export is not the same from run to run for the larger bodies (found here; it
  is why whole scenes cannot be compared byte for byte). V1's frozen-part check compares
  byte hashes of small parts and passed.
- The exported files are on this PC only (generated, ignored by git).

## Traceability

REQ-CHAT-20261208-002 -> SOT-MECH-011 -> WORK-000142 -> VER-000156

## Transitions

- 2026-12-09T03:28:36.497163+00:00 created in active by agent-dev-20261208201500-fe188f
- 2026-12-09T03:53:39.035021+00:00 active -> completed by agent-dev-20261208201500-fe188f

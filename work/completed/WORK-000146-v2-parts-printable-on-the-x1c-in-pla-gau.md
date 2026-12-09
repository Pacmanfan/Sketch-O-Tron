# WORK-000146: V2 parts printable on the X1C in PLA: gauges for the assumed values first, then every part in its print orientation with its fastening

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-08-let-s-focus-on-getting-the-mod-req-chat-20261208-003.md
**Requirements:** SOT-MECH-011
**Evidence:** VER-000162

## Scope

The owner's request "let's focus on getting the models into a printable state", with the
answers of 2026-12-08: Bambu X1C (256³), PLA, gauges first, the three shells upright with tree
supports from the build plate on hidden faces only, no AMS (silver trim separate, glued on).
Every V2 part printable in its print orientation with its fastenings; three gauges that check
the assumed toy, motor and display values before the large parts; a print set command that
writes and checks the files; SOT-MECH-011 amended for the owner's decision.

## Implementation

- `hardware/cad_v2/build_v2.py`: `print [part ...]` writes `exports/print/V2_<part>.stl` (scene
  "print" of the model), lays each on the bed, and checks a clean closed surface (no open or
  touching edges), the X1C's volume less a 2 mm margin, and overhangs (steeper than 45° from the
  vertical with 1° for facets, or flat spans wider than `bridge_max`) where its entry allows no
  supports; writes `README.txt` (gauges first, orientation, supports). `check` allows the print
  set beside the concept STLs.
- `hardware/cad_v2/lib/gauges_v2.scad` (new): the toy gauge (knob holes, ten slots against
  engraved scales read from the knob axes), the motor gauge (carrier plate and corner walls,
  the real pinion with its teeth trimmed off), the display gauge (cut out of the dash).
- `hardware/cad_v2/lib/parts_v2.scad`: pinion (Ø 18 hub, press-fit bore keyed only where the
  shaft's flat is, M3 set screw just under the teeth); one-piece motor cartridge printed on its
  inner wall (teardrop boss bore, chamfered bed corners, four pan ears with countersunk screws
  into inserts in the pods, pockets that bridge); kickstand (45° bevel on the face printed
  down, teardrop pin bore, barrel turned half a facet); belly hatch with two screw ears and
  insert bosses; dash held by two screws through the hood ledge into posts on the console floor
  and by nose magnets; display board on four posts with short inserts; hood thumb screws into
  inserts in thicker rear lugs; trim seats; badge on a backing; bezel ring with a flat
  underside; beltline bead as one profile swept along the contour and unrolled for printing
  (two strips); clean solids (V2 gear outline with a covering root circle, seam cut 0.05 above
  the pebble's equator, knuckle root and nose pads off coincident planes).
- `hardware/cad_v2/lib/skin_v2.scad`: the seam cut at `seam_dz` above the equator.
- `hardware/cad_v2/config_v2.scad`: printer, material, fit and fastener values; gauge values;
  pan ears, hood lug, hatch ears, dash screws, nose magnets, trim seat and bead.
- `hardware/cad_v2/assembly_v2.scad`: `PRINT` (17 files) and `print_part()`; thumb screws.

## Tests

- `python3 hardware/cad_v2/build_v2.py print`: 17 of 17 files closed, within the bed, no
  unsupported overhang.
- `python3 hardware/cad_v2/build_v2.py check` (suite `sot_cad_v2`): V1 mirror 71/71,
  firmware 6/6, render 3/3, concept model 25/25 (interference checks), printables, calculations
  54 rows 0 failed, V1 frozen parts 3/3.

**Test-Run:** 20261209T015949-1063191

## Regression impact and documentation

- V1 untouched (`hardware/cad/`); frozen V1 parts compared by the check. No printed part is
  invalidated: V2 has never been printed.
- The concept bodies changed with the fastenings (thumb screws instead of quarter-turn locks,
  one-piece cartridge, bead in a seat); the concept pictures are rendered again.
- Documentation: `documentation/print_guide_v2.md` (new), `concept_v2.md`, `assumptions_v2.md`,
  `measurements_required.md`, `README.md`, SOT-MECH-011 and its manifest line.

## Traceability

REQ-CHAT-20261208-003 -> SOT-MECH-011 -> WORK-000146 -> evidence (pending)

## Transitions

- 2026-12-09T05:45:14.302771+00:00 created in active by agent-dev-20261208201500-fe188f
- 2026-12-09T07:05:34.415808+00:00 active -> completed by agent-dev-20261208201500-fe188f

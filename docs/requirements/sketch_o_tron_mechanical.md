# Sketch-O-Tron — Mechanical (Physical Design) Requirements

**Specification:** `docs/PHYSICAL_DESIGN_SPEC.md`, revised by
`docs/PHYSICAL_DESIGN_SPEC_REV2.md` and, for the clamps,
`docs/PHYSICAL_DESIGN_SPEC_CLAMP.md`, then
`docs/PHYSICAL_DESIGN_SPEC_SCREW_CLAMP.md` and
`docs/PHYSICAL_DESIGN_SPEC_SCREW_CLAMP_V2.md`, and for the V2 redesign
`docs/PHYSICAL_DESIGN_SPEC_V2.md` (all are the user's texts, kept verbatim;
where they differ, the later text applies) ·
**Implementation:** `hardware/cad/` (OpenSCAD) ·
**Requests:** REQ-CHAT-20261124-006 (first concept), REQ-CHAT-20261124-008 (revision 2), REQ-CHAT-20261126-001 (clamps), REQ-CHAT-20261126-002 (screw clamps), REQ-CHAT-20261126-003 (compact screw clamps), REQ-CHAT-20261126-007 (jaw pads, captive foot), REQ-CHAT-20261127-001 (knob socket depth, printed parts frozen), REQ-CHAT-20261128-001 (clamp frame keyed into the body's rail, gear covers that clip, re-audit), REQ-CHAT-20261128-002 (electronics selected: wiring reference), REQ-CHAT-20261201-001 (name label), REQ-CHAT-20261201-002 (name label: Racing Sans One chosen), REQ-CHAT-20261204-002 (knob gear socket 4 mm longer, tighter grip), REQ-CHAT-20261205-023 (V2 redesign: audit first, separate revision)

These requirements cover the printable attachment only. Software behaviour is
owned by `sketch_o_tron.md`. The CAD model is at **concept stage**: every
dimension is classified in `hardware/cad/config.scad` and
`hardware/cad/documentation/dimensions.md`, and nothing is production-ready
until the placeholders are replaced by measurements.

## SOT-MECH-001 — Lowered onto the knobs, held by the clamps, unmodified toy

The attachment is installed by lowering it straight down onto the toy's two
knobs and is then fastened to the toy's housing by the two clamps of
SOT-MECH-007; it is released and lifted off without tools. The knob gears
locate the attachment on the knobs and transmit rotation only: they are not
what holds the attachment on the toy. No part of the design requires any
modification of the toy or its knobs, and no part covers the drawing screen.
(Revised by the clamp addendum, REQ-CHAT-20261126-001: revision 2 had no
retention at all; the clip and saddle retention of the first concept stays
withdrawn.) The knob gear's socket ends a fixed distance above the toy's
front face and is open at the top, so how far it reaches down the knob does
not depend on the knob's height, which is not measured
(REQ-CHAT-20261127-001: placed from the knob top, it moved inside the gear
when the toy's thickness was corrected, and the gears printed before did not
reach the knobs). The owner's printed case stands off the toy's face, so the gears
ride higher and slipped on the knobs: the socket reaches 4 mm further down
than that fixed distance allows on a flush case (it would end 2 mm below the
face, so it clears the face only while the case stands off by more than
2 mm) and its grip ribs press 0.15 mm into the knob (REQ-CHAT-20261204-002;
the owner's decision).

*Verification:* `hardware/cad/build.py check` (interference test: the body
touches the toy only at the front shoes, the clamp frames only at the jaws;
the socket's grip ribs must touch the knob, and an intended contact that no
longer touches fails; screen keep-out); installation and clamp previews.

## SOT-MECH-002 — Low-profile layout

The toy lies flat. Both motors stand below their knobs (toward the user), the
left motor drives the left knob and the right motor the right knob, and the
CYD lies flat, screen up, centred between the motors, with its screen surface
flush with the top surface of the case. There is no raised or tilted console.
The lowest point of the toy's back (the ridge under it) and the bottoms of
both motors are in one plane, within the small gap by which that ridge
clears the clamp jaws (REQ-CHAT-20261126-007); that plane is above the table
by the thickness the clamp jaws need under the toy's back, and the lower
edge of the attachment stands on the table. The
overall height of the body is as low as the hardware allows, and the
documentation states what sets each height; the two clamps may stand higher
than the body (REQ-CHAT-20261126-002: a robust clamp is preferred to a low
one). (Revised by the clamp addendum: before it, that plane was the table
itself.)

*Verification:* clearance report (planes, motor positions, CYD centred and
flat, heights); side, front and bottom previews.

## SOT-MECH-003 — All-gear drive

Each axis is driven by one printed pinion on the motor shaft and one printed
gear that fits over the toy's knob; the teeth are involute, herringbone
(REQ-CHAT-20261125-007), with the helix angle a parameter. There are no belts,
pulleys or tensioners. The centre distance follows from the gear geometry
and is fixed by the body, which centres each motor by its boss in a deck bore
and holds it with screws through the deck into the motor's face
(REQ-CHAT-20261125-006; flush heads, clear of the gears); the knob gear's tooth forces
are carried by the body and not by the knob, and module, pressure angle,
tooth counts, face width, backlash, bore and hub are parameters. The pinion
is keyed to a flat on the motor shaft and clamped by a screw in a threaded
insert in its hub. Gears are
replaceable and protected by domed covers that lock into the body.

* **Lock.** A fitted cover cannot be pulled off. It is located by rigid
  legs in the body's slots and locked by sliding: hooks on the legs go under
  the deck. The shaft cap, fitted round the pinion's hub, stops it sliding
  back. No part of the cover bends to fit or to hold, because a part
  printed standing would bend across its layers.
* **Gears held down.** The cap keeps the pinion down, and the herringbone
  keeps the knob gear with the pinion.
* **Shape.** The covers are smooth to the touch: a domed top, every outside
  edge rounded, no windows in the wall. The shaft caps have round tops.
* **History.**
  * REQ-CHAT-20261128-001: the first covers slid back off their barbs and
    lifted off.
  * REQ-CHAT-20261129-003: the tongues of the second covers broke.
  * REQ-CHAT-20261130-001: the third covers did not latch and their legs
    broke.

*Verification:*

* **Clearance report:**
  * centre distance and its minimum, contact ratio, undercut, clearances,
    motor location and screws;
  * hook engagement locked and with the cap's play, leg thickness, the
    hub passing the opening while sliding, the dome over the ceiling, cover
    inside the deck's edge, cap clearances.
* **Interference test:**
  * the gear pair in two rotation phases;
  * the cover set back and halfway through its slide, clear of the body,
    the gears and the clamp screw.
* **Pairs that must collide:**
  * the locked cover moved 0.2 mm beyond its gaps up, forward and sideways
    hits the body;
  * moved backward with the cap, it hits the pinion's hub;
  * the knob gear lifted hits the pinion;
  * the pinion lifted hits the cap.
* **Gear detail previews.**

## SOT-MECH-004 — Electronics, power and access

The power switch and the DC barrel jack are in the front face, toward the
user. The CYD is mounted without pressure on the LCD or touch surface, by screws
into threaded inserts (REQ-CHAT-20261125-007), and a
light hole in the case sits over its photoresistor.
The microSD slot faces the user and is reachable through an opening in the
front face (REQ-CHAT-20261125-001). Outside access to the micro-USB
connector is not required (REQ-CHAT-20261124-010). Internal space, mounting provisions, cable
routes and a removable service panel are provided for drivers, regulation
and wiring; there is no battery compartment. The electronics are selected in
`sketch_o_tron_electrical.md` (two A4988 carriers, an MCP23017 module, an
LM2596 module, fuse and terminal blocks; REQ-CHAT-20261128-002), with a
suggested arrangement in `hardware/electrical/layout.svg`. The CAD does not
model these modules; their sizes are checked on the parts before they are
fixed in the body.

*Verification:* clearance report (front-panel parts, electronics space); front-panel and CYD detail previews.

## SOT-MECH-005 — No invented measurements

Every dimension in `hardware/cad/config.scad` is marked as given by the
owner, taken from a named reference (and not checked against the physical
part), provisional placeholder, or design choice. The measurements still
needed are listed in `hardware/cad/documentation/dimensions.md`. Exports made
from unverified dimensions are labelled concept and are not presented as
production files, and a check that rests on a placeholder says so. The
reference models of the toy, the board, the motors and the purchased parts
are never part of a printable export.

*Verification:* `hardware/cad/build.py check` (every parameter line carries a
status tag; exported part files come from the part modules only).

## SOT-MECH-006 — Parametric, renderable, printable

The design is a modular OpenSCAD project with one configuration file. Every
printed part renders without error, is exported individually, and is designed
for FDM printing in the orientation given in
`hardware/cad/documentation/print_guide.md`. The assembled, exploded,
installation, orthographic and detail views and the dimensioned sheets are
produced by one command.

Parts the owner has printed and will not print again are recorded with a
hash of the file they were printed from (`hardware/cad/frozen_parts.json`);
any change to the model that would alter one of them fails the check, and
the other parts are designed to fit them as printed. Every export lists the
printable parts with their plastic volume and file hash
(`hardware/cad/exports/parts_manifest.md`), and files of parts that no
longer exist are removed, so that a superseded part is not printed by
mistake (REQ-CHAT-20261127-001).

The previews have two looks (REQ-CHAT-20261203-007), set by `look` in
`hardware/cad/config.scad`: "parts" gives every printed part a colour of its
own, so the parts can be told apart (the CAD previews and the build guide);
"owner" shows the device in the owner's colours, with the main body, the
clamps and the gears in the toy's red, the gear covers and pinion caps silver,
and the name label with black letters on the same red (the user manual's
pictures). The section views, which cut through parts that touch, keep a
colour per part in both looks. Colours are preview settings only; they change
no exported part.

*Verification:* `python3 hardware/cad/build.py all` (renders every part and
view; fails on any OpenSCAD error or warning; `check` and `parts` compare the
printed parts with their recorded hashes).

## SOT-MECH-007 — Printed screw clamps

The attachment is fastened to the toy's housing by two independent clamps,
one at each side of the toy behind the gear covers, as specified in
`docs/PHYSICAL_DESIGN_SPEC_SCREW_CLAMP.md` as slimmed by
`docs/PHYSICAL_DESIGN_SPEC_SCREW_CLAMP_V2.md` (REQ-CHAT-20261126-002, -003; it
replaces the swing arms with cam levers of `docs/PHYSICAL_DESIGN_SPEC_CLAMP.md`,
whose contact arrangement it keeps):

* **Three contacts per side.** A fixed front shoe, part of the main body,
  bears on the front frame of the toy and neither touches the drawing screen
  nor loads the knob; a fixed side guide surface bears on the toy's side; a
  jaw reaches under the toy's back and is drawn toward the shoe when the
  clamp is tightened. The jaw bears on the toy's back inside the ridge under
  it, directly below the pressure foot, so that the clamping force does not
  tilt the clamp (REQ-CHAT-20261126-007).
* **Screw clamp.** Each clamp is tightened by a printed screw with a
  coarse thread (10 to 14 mm diameter, 2 to 3 mm pitch, rounded root,
  a profile that prints without support),
  an integral hand knob with finger grooves, and a pressure foot broader than
  the screw's end. The foot bears directly on the toy's case, with no part of
  the attachment between them; it is fastened to the end of the screw
  without springing tabs or glue, cannot come off by itself loaded or
  unloaded and in any position of the clamp, and is taken off and put on
  without taking the clamp apart. The clamp is no higher than
  its function needs; the thread engagement is the least that the
  documentation can justify for load, wear and guidance. Diameter, pitch,
  engagement, riser and nut height, knob and foot dimensions, the foot's
  retention geometry, the jaw's pad, wall thicknesses and the clearances of
  thread and foot fastening (separately for PLA and ABS) are named parameters. There are no levers, cams, snap fits or hinges in the
  clamp.
* **Printed only.** Every part of the clamps is printed in PLA or ABS. The
  clamps contain no metal screws, bolts, inserts or springs, and no TPU,
  rubber or other soft material. Contact surfaces are broad and their edges
  are rounded or chamfered.
* **Stops.** The screw cannot be turned out of its thread in normal use and
  its travel is limited in both directions by solid stops. The clamp
  **frame** holds the main body by a form fit: it sits squarely in the U of
  the body's side rail, so that the body can lift at that clamp by no more
  than a few tenths of a millimetre, cannot slide along the toy's side by
  more than that, and is stopped outward by the frame; the clamp does not
  press the body down. The clamp is designed to the main body as printed
  (SOT-MECH-006). (REQ-CHAT-20261128-001: a frame whose shoulder lay 2.8 mm
  above the body's rail, with nothing locating the body along the side, did
  not hold the printed body; a foot with an arm in the rail was rejected.)
* **Loads.** The clamping force is carried by the clamp alone; the
  knob gears, the knobs and the CYD mounting carry none of it. The
  documentation gives an estimate of the loads and names the weakest regions.
* **Service.** Each clamp comes apart by hand and every part can be replaced
  by printing it again.

Where the model departs from the wording of the specification, the clamp
documentation says so and why. A clamp that renders and passes the geometry
checks is not thereby mechanically validated; the documentation says what
has and has not been tested.

*Verification:* `hardware/cad/build.py check` (clamp, thread, stop and
strength checks; interference test of the frame tightened, released and half
drawn out with the toy riding over the jaw's pad, and of frame, screw and
foot with the threads in mesh, and of the frame at six points of its travel
as it slides on, with the toy and the body raised as far as the jaw's pad
lifts them there; pairs that must collide: the screw pulled out of the
hanging foot, and the main body moved 0.2 mm beyond each of the frame's
gaps, up, along the toy's side both ways and outward);
the clamp previews (installed, released, section, exploded, print layout);
the comparison of sizes before and after in the clamp documentation.

## SOT-MECH-008 — Name label

The attachment carries a printed name label: "Sketch-O-Tron" on the first
line and "3000" centred on the second, in 1950s lettering that stays
readable (REQ-CHAT-20261201-001).

* **Construction.** The letters stand on a thin backing that holds them
  all in one piece. It is printed backing down, and the owner gives the
  letters a contrasting colour by changing filament at the backing's
  thickness. Backing and letter heights are whole layers of 0.2 mm, and
  its outside edges are rounded (no sharp edges on a part that is touched).
* **Place.** It is fixed to the front wall below the microSD card and
  above the barrel jack and the power switch, about 100 mm long. It keeps
  clear of the card's finger recess, the jack and switch nuts and the edges
  of the flat wall. The front wall is a frozen printed part
  (SOT-MECH-006): the label is glued on and changes nothing in the body.
* **Options.** Several lettering options are kept, each exported as its own
  part and checked on the wall. The fonts are kept in the repository with
  their licences, and may be redistributed.
* **Chosen.** The owner chose Racing Sans One (REQ-CHAT-20261201-002). It
  is the label in the assembly and the one checked against the body and the
  clamp frame; the other options stay exported and checked on the wall.

*Verification:* `hardware/cad/build.py check` (layer and edge checks in the
report; each option clear of the keep-outs on the front wall, the
default option clear of the body and the clamp frame, and a required hit
of the label moved 2 mm up against the keep-out);
`hardware/cad/build.py parts` (one STL per option) and `views`
(`label_options.png`, `detail_label.png`, `part_name_label_<option>.png`);
`hardware/cad/label_fit.py --check` (the sizes in `config.scad` match a
fresh fit).

## SOT-MECH-009 — Build guide and bill of materials

A builder who has not seen the project can build the device from one
document (REQ-CHAT-20261203-006): `docs/build/index.html`.

* **Contents.** A bill of materials (printed parts with quantities and
  volumes; electronics by reference designator; fasteners; wire and
  connectors), the tools, the parts that can be salvaged from an old 3D
  printer and what to check on them, and step-by-step instructions for
  printing (test pieces first, orientation and supports per part),
  preparing the motors and the electronics, assembly, wiring, the first
  power-up, the firmware, the gears, the clamps and calibration.
* **Plain English with pictures.** Every step is illustrated from the
  design itself: renders and exploded views of the CAD model, a render of
  each printed part in its printing orientation, the dimensioned drawings,
  the wiring diagram and layout, and animations of the assembly. The
  pictures are generated (`docs/build/build_guide.py`), so they follow
  the design.
* **Honest about the design's state.** Placeholders and unmeasured values
  are listed as open points; nothing is presented as measured that was not.
* **One source of facts.** The guide repeats facts from the design
  documents (`hardware/cad/documentation/`, `hardware/electrical/`) and is
  updated with them; where they disagree, the design files win.
* **Published.** The guide is published with the user manual on GitHub
  Pages, unchanged, at https://pacmanfan.github.io/Sketch-O-Tron/build/
  (`.github/workflows/pages.yml`, REQ-CHAT-20261203-008).

*Verification:* `python3 docs/build/build_guide.py --animate` regenerates
every picture; the page is checked by rendering it (desktop and phone
widths); `scripts/doc_integrity.py`.

## SOT-MECH-010 — Main body revision 3 (concept)

The next main body (REQ-CHAT-20261203-013) follows the gear covers and 1950s
"atomic age" cars: smooth curves, rounded edges, no square corner on its
outside. It is modelled beside the printed revision 2
(`hardware/cad/modules/main_body_r3.scad`, parameters `r3_*` in
`config.scad`) and stays a concept until the owner approves it; revision 2
remains the frozen, printed body.

* **Same interfaces.** Every surface another part touches is the one of
  revision 2: the deck plane with the motor bores and screws, the knob gear
  journals, the cover seats and their slots and the screen opening; the
  centre cavity (the base plate's fit), the CYD bosses and seat, the motor
  pockets; the clamp rails, front shoes, side guides and ears; the jack's
  and switch's X, height and panel thickness; the name label.
* **Outside.** The shell is the hull of horizontal slices: a front face
  `r3_nose` forward of the old one joined to the deck by an elliptical
  hood, elliptical front corners, sides that bulge at the belt line and
  meet the gear covers flush at the deck, rolled bottom and rear edges, a
  rounded bead (spear) along each side and horizontal louvres in the motor
  bays. The nose is hollow, with a floor; the old front wall stays inside.
* **Base plate fixing.** The base plate's screws go into M3 heat-set inserts
  in the posts (hole `insert_hole_d`, `r3_insert_len` long).
* **Reprint.** Adopting it replaces the main body only.

*Verification:* `python3 hardware/cad/build.py views` renders the concept
in the owner's colours (`exports/previews/r3_*.png`); `build.py check`
passes with it in the model (the printed parts unchanged).

## SOT-MECH-011 — V2 redesign: audit first, a separate revision, assumptions stated, gauges before the parts

The V2 redesign of `docs/PHYSICAL_DESIGN_SPEC_V2.md` (REQ-CHAT-20261205-023)
asks for a 1950s atomic-age body with a slimmer front fascia, a perimeter
clamping collar from the toy's front edge to the drawing window, NEMA 14
motors investigated so that the motors sit closer to the knobs with a better
gear ratio, the power button and USB on the left side, the barrel jack on the
right, a more recessed microSD and an integrated folding kickstand. It is
developed as follows:

* **Separate revision.** V2 is modelled in `hardware/cad_v2/` with its own
  configuration (`config_v2.scad`), every value tagged as SOT-MECH-005
  requires. The V1 model in `hardware/cad/` stays the current, buildable
  design and V2 work does not change it: the frozen printed parts
  (SOT-MECH-006) stay as printed and `hardware/cad/build.py check` keeps
  passing. A V2 value that restates a V1 measurement or reference names its
  V1 parameter, and the V2 check fails when the two differ.
* **Audit first.** The baseline of the printed prototype (parts, layout, gear
  ratio, interfaces, dimensional constraints, what works, what V2 must fix,
  where the CAD, the documents and the firmware disagree) is recorded in
  `hardware/cad_v2/documentation/audit_v1_baseline.md` before V2 geometry is
  designed.
* **Measurements before anything is printed.** A V2 decision that rests on a
  dimension or a force not yet measured is not final. The measurements, each
  with where and how to take it, are listed in
  `hardware/cad_v2/documentation/measurements_required.md`. Until 2026-12-09
  V2 released no part for printing while a value it rests on was assumed or
  a placeholder; the owner's decision recorded under "The print set" below
  replaces that rule with gauges that check those values before the parts
  are printed.
* **A concept on stated assumptions** (amended 2026-12-07,
  REQ-CHAT-20261207-002: the owner asked for the complete machine with
  renderings, "Use the measurements from before. make assumptions"). The
  whole V2 machine may be modelled as a concept before the measurements
  exist. Every measured or recorded value is kept. Each missing one is an
  assumption: tagged `[A]` in `config_v2.scad` and listed in
  `hardware/cad_v2/documentation/assumptions_v2.md` with the measurement that
  replaces it and what changes if it is wrong. No assumed value is presented
  as measured. The concept is described in
  `hardware/cad_v2/documentation/concept_v2.md`, which names where it departs
  from the brief and what it does not model; its pictures are generated
  (`build_v2.py renders`, `hardware/cad_v2/exports/renders/`).
* **The concept as STL files, by the owner's request** (amended 2026-12-08,
  REQ-CHAT-20261208-002: "export all the models as stl into a new
  directory"). `build_v2.py stl` exports every body of the concept, as
  `assembly_v2.scad` lists them, into `hardware/cad_v2/exports/concept-stl/`
  under the name `CONCEPT_V2_<part>.stl`: the shapes a print would be made
  from, the trim, the felt and rubber, the bought parts drawn for
  reference, and the whole machine in one file. Each is drawn where it sits
  in the machine, so the files load together into the assembled machine.
  They are the concept's shapes and are named and described as that: drawn
  on assumed values, with no print orientation, split, support or tolerance
  worked out and nothing test-printed; the `README.txt` written with them
  says so and lists each file with its size. The directory is generated
  and is not in git. Whether one of them is printed is the owner's
  decision; a print from them is a model of the concept and is not
  expected to fit the toy or the motors. `check` fails on any other STL,
  3MF, AMF or G-code under `hardware/cad_v2/` but the print set of the next
  bullet, on a file in either directory that the model does not list, and on
  either set without its `README.txt`.
* **The print set, gauges first** (amended 2026-12-09, REQ-CHAT-20261208-003:
  "let's focus on getting the models into a printable state"; the owner's
  answers of 2026-12-08: a Bambu X1C, 256 × 256 × 256 mm; PLA; "gauges
  first"; the large shells keep their styling and are printed the right way
  up with tree supports from the build plate on hidden faces only; no AMS, so
  the silver trim is printed separately and glued on). `build_v2.py print`
  writes every printable part into `hardware/cad_v2/exports/print/`
  (generated, not in git) as `V2_<part>.stl`, already turned the way it goes
  on the bed and standing on Z = 0, with a `README.txt` that gives each
  file's size, count, orientation and supports and says to print and use the
  gauges first. The list is `PRINT` in `assembly_v2.scad`; each file is the
  concept model's own part, so what is printed is what the interference
  checks examined. For every file the command checks a clean closed surface,
  the bed less a 2 mm margin, and no overhang steeper than 45° from the
  vertical or flat span wider than 30 mm except on the faces its list entry
  gives supports to. Small gauges come first: one that drops over the
  toy's knobs and reads the toy's edges and the drawing window from the knob
  axes, one that checks the motor's hole square and boss and the pinion's
  fit on the shaft, and one cut out of the dash round the display that
  checks the opening over the screen. Their readings replace the assumed
  values in `config_v2.scad` before the large parts are printed. Nothing in
  the set has been printed yet; `documentation/print_guide_v2.md` describes
  the set, the settings, the bought parts and what touches supports.
* **Screws, inserts and magnets** (amended 2026-12-09, REQ-CHAT-20261209-001:
  "ensure that all posts requireing a m3 screw have a matching threaded
  insert area - this was an issue with almost all posts on the previous
  design"). Every M3 screw that goes into a printed part of V2 goes into a
  heat-set insert; none cuts its own thread in the plastic (the motors'
  screws go into the motor's thread). One table in
  `hardware/cad_v2/lib/parts_v2.scad` (`fasteners()`) lists every screw with
  its insert, screw length and position, and `build_v2.py check` fails unless,
  for every entry, the insert's hole is clear, at least `insert_wall` (2 mm) of
  printed material stands round it, the screw meets printed material only in
  its clearance and insert holes (it neither cuts a thread nor bottoms), and
  it reaches at least `insert_engage` (two thirds) of its insert. The motor
  gauge carries a long insert's post and the pinion's short insert, so the
  holes are tried on the owner's inserts before the large parts. The hood's
  thumb screws are printed: a silver knob on an M3 cap screw whose head is
  pressed into it, into a short insert in the hood's lug. The magnets are the
  owner's (Ø 7.93 × 1.7 for the dash's nose and the stowed kickstand, Ø 5.9 ×
  3 for the open stop: "choose a size that fits"); a second table
  (`magnets()`) cuts every pocket, and the check fails unless each keeps
  0.8 mm of material round it and its floor behind it.
* **The concept's parts do not collide.** `build_v2.py check` builds every
  scene of the concept model (`assembly_v2.scad`) and intersects its parts
  group by group: nothing over the drawing window; the toy, its knobs and
  the gears free of the body; motors, display board, modules, connectors,
  fasteners and cables in their places; the kickstand free through its
  swing, round its pin and its magnets; standing on its kickstand and lying
  flat, only the feet reaching the table; the hood lifting straight off, the
  toy lifting straight out with its knob gears, a motor cartridge leaving
  downward. Each intersection is empty. These are statements about the
  model, not about the toy or a printed part.
* **Motors and gears from evidence.** Gear ratios, angular resolution and
  step rates are calculated from verified values; motor candidates are
  compared on published data. **V2 uses the owned motors** (the owner's
  decision of 2026-12-08, REQ-CHAT-20261208-001: "the same motors that we're
  using now - the nema 17 size instead of the smaller 14 ones"). The concept
  is drawn with the motor as measured, its shaft not shortened; the gear
  pair is the highest single-stage reduction that keeps that motor in front
  of the toy, and the generated calculations fail if it does not fit. The
  motor mounts stay modular: each motor is carried by a cartridge that
  leaves downward, and a smaller motor fits the same bay on a carrier of its
  own. The first concept (2026-12-07) was drawn for a NEMA 14 motor; that
  drawing is superseded.
* **A kickstand that cannot open too far** (the owner, 2026-12-08: "the
  kickstand needs to be thicker and sturdier. It also needs a way to ensure
  it doesn't swing too wide open"). The stand's opening is limited by a
  positive stop that is part of the body: a face of the stand meets a face
  of the chassis, and the stand cannot pass it. Friction, a detent or a
  magnet alone is not the limit. The stand carries the machine on a metal
  pin held in more than two places, and it is held in both its stowed and
  its open position. The model reports the display angle, the load on the
  foot and what the stop holds; these are calculations on assumed masses
  until the machine is weighed.
* **What V2 changes in the V1 requirements.** By the owner's brief, adopting
  V2 supersedes SOT-MECH-002 (the toy lies flat: V2 adds a kickstand),
  SOT-MECH-004 (switch and jack in the front face, no outside USB access: V2
  has the power button and USB on the left side, the barrel jack on the right
  and no front connectors) and SOT-MECH-007 (two printed screw clamps with no
  metal: V2 investigates a perimeter collar and permits metal pins, bolts and
  inserts). The revision 3 concept of SOT-MECH-010 is an input to the V2
  exterior. These requirements stay in force for V1 until the owner adopts
  V2; they are then amended explicitly in the same change.
* **Kinds of validation kept apart.** CAD checks, calculations and simulation,
  printed fit tests and physical operating tests are reported separately;
  nothing is called physically validated that was not tried on the parts.

*Verification:* `python3 hardware/cad_v2/build_v2.py check`, test suite
`sot_cad_v2` (status tags; V1-mirrored values equal to V1; firmware-tagged
values equal to the firmware sources; the calculations of
`documentation/gear_calculations.md` regenerated with no failed row; the
reference geometry renders without a warning; every scene of the concept
model builds and each of its interference checks is empty; the list of
the concept's bodies is readable and no printable export exists but the
concept STL files it names; the V1 frozen parts unchanged);
`python3 hardware/cad_v2/build_v2.py stl` (every listed body exports as a
solid without a warning);
`python3 hardware/cad/build.py check`; the audit and the measurement list are
reviewed by the owner.

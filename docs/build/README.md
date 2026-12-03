# Sketch-O-Tron build guide

`index.html` is the step-by-step build guide: an overview with an assembly
animation, the parts that can be salvaged from an old 3D printer, the bill of
materials (printed parts, electronics, fasteners, wire and connectors), the
tools, then twelve steps: test pieces, printing, the motors, the
electronics, the touchscreen, switch/jack/label, the motors in the body,
wiring, the first power-up and firmware, gears and covers, clamps and the
toy, calibration and tests. It ends with the dimensioned drawings, where the
design files are and the open points of the design. Fitting to the toy and
calibration link to the user manual (`docs/manual/`).

It is one self-contained page (no outside resources); open it in a browser
or print it. Its pictures in `img/` are generated from the design files:

```bash
python3 docs/build/build_guide.py              # renders, drawings, wiring diagram, motor drawing
python3 docs/build/build_guide.py --animate    # also the two animations (OpenSCAD, about 5 minutes)
```

* CAD renders and part pictures: `hardware/cad/exports/previews/`
  (`python3 hardware/cad/build.py views`), cropped and compressed;
* dimensioned drawings: `hardware/cad/exports/drawings/`;
* wiring diagram and layout: `hardware/electrical/v3/` (`wiring.py build`);
* motor drawing: `hardware/models/stepper-motor/`;
* `anim-assemble.webp` (explode 1 -> 0 -> 1) and `anim-turntable.webp`,
  rendered from `hardware/cad/main.scad`.

The facts in the guide come from `hardware/cad/documentation/`
(`print_guide.md`, `assembly.md`, `hardware_requirements.md`,
`clamp_system.md`, `design_notes.md`), `hardware/cad/exports/parts_manifest.md`
and `hardware/electrical/` (V3 `README.md`, `connections.md`; the V1
`README.md` for the current limit, coil identification and the regulator).
When the design changes, regenerate the pictures and update the text with it.

# Sketch-O-Tron in pictures

Sketch-O-Tron turns an ordinary Etch A Sketch into a drawing robot. A
printed attachment sits over the toy's two knobs. Two stepper motors turn
the knobs through herringbone gears, and a 2.8-inch ESP32 touchscreen board
(the ESP32-2432S028R, "CYD") does everything else: it converts a picture
into a path the stylus can draw (an Etch A Sketch never lifts its stylus),
shows that path before drawing, and drives the motors. Nothing on the toy
is modified, and the attachment comes off without tools.

Status (2026-12-05): the software is complete and runs on the board and in
the desktop simulator. The first machine is built and drawing: the motors run
through the V3 electronics (`hardware/electrical/v3/`), and the printed body,
clamp screws, feet and knob gears are fitted to the owner's toy. The CAD model is
still marked "concept": its dimensions are partly measured and partly taken
from reference models (`hardware/cad/documentation/dimensions.md`). The CAD
renderings below are of the model, not photographs.

## The attachment (CAD renderings)

Parametric OpenSCAD model in `hardware/cad/` (`hardware/cad/README.md`).
All renderings are produced by `python3 hardware/cad/build.py views`.

![The attachment on the toy](../hardware/cad/exports/previews/assembly.png)

The attachment on the toy: a low body in front of the toy holds the CYD flush
with its top, two motors stand below the knobs under snap-on gear covers, and
two printed screw clamps hold it to the toy's back corners.

| Exploded | Lowered onto the knobs |
|---|---|
| ![exploded](../hardware/cad/exports/previews/exploded.png) | ![installation](../hardware/cad/exports/previews/install.png) |

| Front | Side | Top |
|---|---|---|
| ![front](../hardware/cad/exports/previews/view_front.png) | ![side](../hardware/cad/exports/previews/view_side.png) | ![top](../hardware/cad/exports/previews/view_top.png) |

| Gear drive (cover off) | CYD, flush in the deck | Power switch and jack |
|---|---|---|
| ![gears](../hardware/cad/exports/previews/detail_gear_right.png) | ![CYD](../hardware/cad/exports/previews/detail_cyd.png) | ![power](../hardware/cad/exports/previews/detail_power.png) |

### The screw clamps

Fully printed, no metal hardware: a C-frame with the thread cut into its
riser, a screw with an integral knob, and a foot screwed captive onto the
screw. The jaw's pad bears on the toy's back inside the ridge under it,
directly below the foot. A key under the frame's riser sits in the U of the
body's side rail and holds the body (`hardware/cad/documentation/clamp_system.md`).

| Section | Parts | Installed |
|---|---|---|
| ![clamp section](../hardware/cad/exports/previews/clamp_section.png) | ![clamp exploded](../hardware/cad/exports/previews/clamp_exploded.png) | ![clamp installed](../hardware/cad/exports/previews/clamp_right.png) |

| The frame's key in the rail's U (section along the rail) | Print layout | Both clamps, from behind |
|---|---|---|
| ![frame key in the rail's U](../hardware/cad/exports/previews/clamp_key.png) | ![print layout](../hardware/cad/exports/previews/clamp_print.png) | ![both clamps](../hardware/cad/exports/previews/clamp_installed.png) |

Dimensioned sheets: `hardware/cad/exports/drawings/` (front, side, top; PNG
and SVG).

## The touchscreen

Screenshots of the 320 x 240 touchscreen. They are taken in the desktop
simulator, which runs the same interface code as the board.

### Simple mode (what the device starts in)

A session driven by touch only: the picture, its look, the start point, the
drawing (`docs/KIOSK.md`).

| 1 Picture | 2 Style | 3 Draw |
|---|---|---|
| ![picture](images/kiosk/kiosk-1-picture.png) | ![style](images/kiosk/kiosk-2-style.png) | ![draw](images/kiosk/kiosk-3-draw-ready.png) |

| Start point | Drawing | Finished |
|---|---|---|
| ![start point](images/kiosk/kiosk-3b-start-point.png) | ![drawing](images/kiosk/kiosk-4-drawing.png) | ![finished](images/kiosk/kiosk-5-finished.png) |

The built-in gallery on the memory card (`docs/ART_GALLERY.md`):

| Subjects | A subject's pictures | One picture |
|---|---|---|
| ![subjects](images/kiosk/kiosk-8-gallery-subjects.png) | ![pictures](images/kiosk/kiosk-8-gallery-pictures.png) | ![one picture](images/kiosk/kiosk-8-gallery-picture.png) |

A new picture starts on **Lines** (2 Style above: the line drawing made on the device); the eight other looks,
tapping the picture:

| Photo | Pattern | Halftone | One line |
|---|---|---|---|
| ![photo](images/kiosk/kiosk-look-8.png) | ![pattern](images/kiosk/kiosk-look-1.png) | ![halftone](images/kiosk/kiosk-look-2.png) | ![one line](images/kiosk/kiosk-look-3.png) |

| Crosshatch | Line art | Sketch | Outline + shading |
|---|---|---|---|
| ![crosshatch](images/kiosk/kiosk-look-4.png) | ![line art](images/kiosk/kiosk-look-5.png) | ![sketch](images/kiosk/kiosk-look-6.png) | ![outline and shading](images/kiosk/kiosk-look-7.png) |

| From phone | Picture received | Full mode (gear held) |
|---|---|---|
| ![phone](images/kiosk/kiosk-6-phone-waiting.png) | ![received](images/kiosk/kiosk-6-phone-received.png) | ![unlock](images/kiosk/kiosk-7-unlock-confirm.png) |

### Full mode

| Welcome (first start) | Main screen | Convert: the path to be drawn |
|---|---|---|
| ![welcome](images/cyd/wizard-1.png) | ![main](images/cyd/main-ready.png) | ![convert](images/cyd/convert-path.png) |

| Ready to draw | Manual jog, origin | Drawing |
|---|---|---|
| ![prepare](images/cyd/prepare-ready.png) | ![manual](images/cyd/manual-origin-set.png) | ![drawing](images/cyd/drawing-running.png) |

| Settings | The simulator's virtual Etch A Sketch |
|---|---|
| ![settings](images/cyd/settings.png) | ![workbench](images/cyd/workbench-drawing.png) |

## The browser interface

Optional: the device opens its own Wi-Fi network and serves this interface
(`docs/API.md`). Only one client controls the machine at a time.

| Dashboard | Converter with the drawing path |
|---|---|
| ![dashboard](images/web/web-dashboard.png) | ![converter](images/web/web-converter-path.png) |

| Drawing | Manual |
|---|---|
| ![drawing](images/web/web-drawing.png) | ![manual](images/web/web-manual.png) |

## Making the pictures again

```sh
python3 hardware/cad/build.py views                                    # CAD renderings
build/debug/sketch-o-tron-sim screenshots --out tmp/shots/             # every touchscreen screen
node tests/web/e2e.mjs build/debug/sketch-o-tron-sim tmp/webshots      # browser test, with screenshots
```

The pictures in `docs/images/` are a selection of the last two, copied by
hand.

Sketch-O-Tron V2: the concept model's bodies as STL files
=========================================================

Written by `python3 hardware/cad_v2/build_v2.py stl` (the owner's request of 2026-12-08, REQ-CHAT-20261208-002).
Do not edit these files: change the model (hardware/cad_v2/) and run the command again. The directory is not in git.

WHAT THESE ARE. The shapes of the V2 concept (hardware/cad_v2/documentation/concept_v2.md), one file for each
body, in millimetres. Every file is drawn where the body sits in the machine: load them together and they make
the assembled machine (X across, Y from the front edge toward the drawing window, Z up from the toy's face).

WHAT THESE ARE NOT. Parts released for printing. The model rests on assumed values wherever a measurement is
missing (hardware/cad_v2/documentation/assumptions_v2.md; the first to take are the drawing window, the knob
positions and the motor's mounting holes). No print orientation, split, support or tolerance has been worked
out, nothing has been test-printed, and a body of the group "body" may be more than one printed piece. A print
from these files is a look-and-feel model of the concept; it is not expected to fit the toy or the motors.
The current, printed design is V1 (hardware/cad/).

Every file is a closed surface: the command refuses one with a hole. Where two surfaces of a body touch along
a line the file says so below; OpenSCAD does not export the same triangles on every run, so the counts move a
little from run to run while the shape stays the same.

Shapes a print would be made from (11)
--------------------------------------
  CONCEPT_V2_chassis.stl
      the lower body: bottom plate, side walls, console, kickstand cheeks and stop rib
      250.0 x 179.9 x 52.5 mm, 52598 triangles, 2.63 MB; X -125.0 to 125.0, Y -84.9 to 95.0, Z -23.0 to 29.5
      closed surface; its surfaces touch along 72 edges (a slicer may call them non-manifold)
  CONCEPT_V2_belly_hatch.stl
      the cover of the electronics bay, underneath
      109.4 x 33.4 x 2.4 mm, 492 triangles, 0.02 MB; X -54.7 to 54.7, Y -40.7 to -7.3, Z -10.7 to -8.3
      closed surface
  CONCEPT_V2_dash.stl
      the sloped console top with the display opening
      250.0 x 80.4 x 31.0 mm, 34366 triangles, 1.72 MB; X -125.0 to 125.0, Y -84.9 to -4.5, Z 11.5 to 42.5
      closed surface; its surfaces touch along 84 edges (a slicer may call them non-manifold)
  CONCEPT_V2_hood.stl
      the lift-off cover over the knobs and gears
      250.0 x 54.9 x 28.5 mm, 16650 triangles, 0.83 MB; X -125.0 to 125.0, Y -7.8 to 47.1, Z 14.0 to 42.5
      closed surface
  CONCEPT_V2_kickstand_panel.stl
      the kickstand, stowed
      127.0 x 149.0 x 11.0 mm, 2238 triangles, 0.11 MB; X -63.5 to 63.5, Y -57.5 to 91.5, Z -23.0 to -11.9
      closed surface
  CONCEPT_V2_knob_gear_left.stl
      the left knob's gear with its hubcap (gear ring, cap and dot as one body)
      51.0 x 51.0 x 15.5 mm, 13512 triangles, 0.68 MB; X -120.2 to -69.3, Y -6.9 to 44.0, Z 30.5 to 46.0
      closed surface; its surfaces touch along 98 edges (a slicer may call them non-manifold)
  CONCEPT_V2_knob_gear_right.stl
      the right knob's gear with its hubcap
      51.0 x 51.0 x 15.5 mm, 13512 triangles, 0.68 MB; X 69.3 to 120.2, Y -6.9 to 44.0, Z 30.5 to 46.0
      closed surface; its surfaces touch along 98 edges (a slicer may call them non-manifold)
  CONCEPT_V2_pinion_left.stl
      the left motor's pinion
      39.0 x 39.0 x 17.5 mm, 3468 triangles, 0.17 MB; X -114.2 to -75.3, Y -43.9 to -5.0, Z 20.5 to 38.0
      closed surface
  CONCEPT_V2_pinion_right.stl
      the right motor's pinion
      39.0 x 39.0 x 17.5 mm, 3468 triangles, 0.17 MB; X 75.3 to 114.2, Y -43.9 to -5.0, Z 20.5 to 38.0
      closed surface
  CONCEPT_V2_motor_carrier_left.stl
      the left motor's carrier and the pan that closes its pod (two pieces in one file)
      44.8 x 55.5 x 43.0 mm, 1524 triangles, 0.08 MB; X -115.9 to -71.2, Y -53.5 to 2.0, Z -23.0 to 20.0
      closed surface; its surfaces touch along 2 edges (a slicer may call them non-manifold)
  CONCEPT_V2_motor_carrier_right.stl
      the right motor's carrier and pan
      44.8 x 55.5 x 43.0 mm, 1524 triangles, 0.08 MB; X 71.2 to 115.9, Y -53.5 to 2.0, Z -23.0 to 20.0
      closed surface; its surfaces touch along 2 edges (a slicer may call them non-manifold)

Bright trim (5)
---------------
  CONCEPT_V2_bezel_rings.stl
      the two rings round the hubcaps
      236.7 x 47.2 x 2.9 mm, 11520 triangles, 0.58 MB; X -118.3 to 118.3, Y -5.0 to 42.2, Z 40.8 to 43.6
      closed surface
  CONCEPT_V2_badge.stl
      the badge on the hood
      100.0 x 19.2 x 1.1 mm, 18420 triangles, 0.92 MB; X -50.0 to 50.0, Y 7.2 to 26.4, Z 37.8 to 38.8
      closed surface; its surfaces touch along 1 edges (a slicer may call them non-manifold)
  CONCEPT_V2_hood_locks.stl
      the two quarter-turn locks of the hood
      252.0 x 11.0 x 11.0 mm, 4480 triangles, 0.22 MB; X -126.0 to 126.0, Y 31.5 to 42.5, Z 15.5 to 26.5
      closed surface
  CONCEPT_V2_screen_bezel.stl
      the frame round the display
      70.5 x 53.3 x 18.3 mm, 1112 triangles, 0.06 MB; X -35.2 to 35.2, Y -73.4 to -20.1, Z 18.5 to 36.8
      closed surface
  CONCEPT_V2_belt_trim.stl
      the trim line round the body
      251.6 x 130.0 x 20.6 mm, 5736 triangles, 0.29 MB; X -125.8 to 125.8, Y -85.7 to 44.3, Z 10.2 to 30.8
      closed surface

Felt and rubber (4)
-------------------
  CONCEPT_V2_hood_felt_strips.stl
      the felt under the hood that rests on the toy
      124.0 x 7.0 x 1.0 mm, 12 triangles, 0.00 MB; X -62.0 to 62.0, Y 34.0 to 41.0, Z 29.0 to 30.0
      closed surface
  CONCEPT_V2_feet.stl
      the four feet: two under the body, two on the motor pans
      205.5 x 118.9 x 1.5 mm, 1808 triangles, 0.09 MB; X -102.8 to 102.8, Y -32.4 to 86.5, Z -24.5 to -22.9
      closed surface
  CONCEPT_V2_chin_pads.stl
      the two dome feet the machine stands on with the kickstand open
      128.0 x 8.0 x 8.0 mm, 2040 triangles, 0.10 MB; X -64.0 to 64.0, Y -82.7 to -74.8, Z -9.8 to -1.8
      closed surface
  CONCEPT_V2_kickstand_foot_sleeve.stl
      the rubber sleeve on the kickstand's foot edge
      106.6 x 8.0 x 11.6 mm, 1388 triangles, 0.07 MB; X -53.3 to 53.3, Y -57.8 to -49.8, Z -23.2 to -11.7
      closed surface

Bought parts, drawn for reference (9)
-------------------------------------
  CONCEPT_V2_motor_left.stl
      the left motor as measured, with its boss, shaft and screw heads
      41.8 x 56.0 x 62.9 mm, 2240 triangles, 0.11 MB; X -115.6 to -73.9, Y -53.8 to 2.3, Z -23.4 to 39.5
      closed surface
  CONCEPT_V2_motor_right.stl
      the right motor
      41.8 x 56.0 x 62.9 mm, 2240 triangles, 0.11 MB; X 73.9 to 115.6, Y -53.8 to 2.3, Z -23.4 to 39.5
      closed surface
  CONCEPT_V2_hinge_pin_and_magnets.stl
      the kickstand's steel pin and the eight magnets
      168.0 x 140.9 x 14.9 mm, 1084 triangles, 0.05 MB; X -84.0 to 84.0, Y -50.5 to 90.4, Z -19.5 to -4.5
      closed surface
  CONCEPT_V2_side_panel_left.stl
      the power button and the USB panel socket
      30.2 x 25.7 x 19.4 mm, 4778 triangles, 0.24 MB; X -125.2 to -95.0, Y -73.5 to -47.8, Z -3.9 to 15.5
      closed surface; its surfaces touch along 10 edges (a slicer may call them non-manifold)
  CONCEPT_V2_side_panel_right.stl
      the barrel jack
      27.7 x 14.0 x 16.2 mm, 668 triangles, 0.03 MB; X 95.0 to 122.7, Y -62.3 to -48.3, Z -0.1 to 16.1
      closed surface
  CONCEPT_V2_display_board.stl
      the display board with its connectors, the card and the USB plug
      96.6 x 49.7 x 24.7 mm, 108 triangles, 0.01 MB; X -43.0 to 53.6, Y -70.9 to -21.2, Z 9.6 to 34.3
      closed surface
  CONCEPT_V2_electronics_modules.stl
      the regulator, the expander and the two motor drivers as blocks
      99.3 x 32.0 x 13.0 mm, 404 triangles, 0.02 MB; X -47.0 to 52.3, Y -40.0 to -8.0, Z -5.3 to 7.7
      closed surface
  CONCEPT_V2_cables.stl
      the cable runs, with their two clips
      197.4 x 66.4 x 24.7 mm, 4848 triangles, 0.24 MB; X -101.3 to 96.1, Y -70.5 to -4.1, Z -8.3 to 16.4
      closed surface
  CONCEPT_V2_toy.stl
      the Etch A Sketch as measured and assumed
      227.5 x 186.0 x 39.9 mm, 7540 triangles, 0.38 MB; X -113.8 to 113.8, Y 0.0 to 186.0, Z 0.0 to 39.9
      closed surface

The whole machine in one file (2)
---------------------------------
  CONCEPT_V2_machine.stl
      everything but the toy, in one file
      252.0 x 180.7 x 70.5 mm, 214790 triangles, 10.74 MB; X -126.0 to 126.0, Y -85.7 to 95.0, Z -24.5 to 46.0
      closed surface; its surfaces touch along 648 edges (a slicer may call them non-manifold)
  CONCEPT_V2_machine_on_the_toy.stl
      everything with the toy, in one file
      252.0 x 271.7 x 70.5 mm, 222342 triangles, 11.12 MB; X -126.0 to 126.0, Y -85.7 to 186.0, Z -24.5 to 46.0
      closed surface; its surfaces touch along 648 edges (a slicer may call them non-manifold)

Not exported at all: the seam line between hood and dash and the picture on the screen, which are drawn
for the renders only.

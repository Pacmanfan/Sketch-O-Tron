# Stepper motors — measured dimensions, drawing and model

Two identical stepper motors are available for Sketch-O-Tron (one per knob).
The dimensions below were measured by the owner on 2026-11-24. Nothing else
about the motors is recorded yet: no model number, step angle, current,
voltage or wiring.

| Dimension | Value (mm) | Source |
|---|---|---|
| Body, square cross-section | 41.75 × 41.75 | measured |
| Body length (without boss and shaft) | 37.75 | measured |
| Round boss, centre of the top face | ⌀ about 22, 2 high | measured (diameter approximate) |
| Shaft length above the top of the boss | 20 | measured |
| Shaft diameter | 5 | measured |
| Overall length, back of body to shaft tip | 59.75 | calculated: 37.75 + 2 + 20 |
| Mounting holes | 4 × M3 on a 31 × 31 square | **assumed**, not measured |

The measured values agree with the NEMA 17 frame size (nominal 42.3 mm
square, ⌀ 22 mm boss 2 mm high, ⌀ 5 mm shaft), which is why the mounting
holes are drawn with the NEMA 17 values. Measure the hole spacing and
thread before making a bracket. A body of this length is usually a 1.8°
(200 steps per revolution) motor, but that has not been confirmed for
these two.

## Files

| File | What it is |
|---|---|
| `stepper_motor.pdf`, `.svg`, `.png` | Dimensioned drawing: top and side view. Black = measured, grey dashed = assumed. |
| `stepper_motor.stl` | Simple 3D placeholder (body, boss, shaft; no holes, chamfers or connector). Millimetres; origin at the centre of the mounting face, Z along the shaft. |
| `make_drawing.py` | Generates all of the above from the values at its top (`python3 make_drawing.py`; drawing needs matplotlib). |

Not measured and therefore not drawn: corner chamfers, a flat on the shaft,
the connector or cable exit, a rear shaft.

## Still needed for motor integration

Model number or label text, step angle, rated current and coil resistance,
number of wires, and the driver that will be used (see
`docs/KNOWN_LIMITATIONS.md`, "hardware information needed").

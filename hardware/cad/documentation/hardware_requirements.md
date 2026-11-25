# Hardware inventory

## Printed parts

| Part | Qty | Material | Notes |
|---|---|---|---|
| `main_bridge` | 1 | PETG | 239 mm wide |
| `drive_plate_right`, `drive_plate_left` | 1 + 1 | PETG | mirror images |
| `belt_cover` | 2 | PETG | same part both sides |
| `knob_pulley` | 2 | PETG | (`knob_gear` with the gear option) |
| `knob_cup` | 2 | PETG | replaceable coupler |
| `console_shell` | 1 | PETG | |
| `console_rear_cover` | 1 | PETG | |
| `shoulder_cover` | 2 | PETG | same part both sides |
| `electronics_tray` | 1 | PETG | |
| `contact_pad` / `contact_pad_half` / `stop_cap` | 6 / 2 / 4 | TPU | optional (`use_pads`) |
| `motor_pulley_printed` | 2 | PETG | optional; a purchased pulley is better |
| gear option: `idler_gear`, `motor_pinion` | 2 + 2 | PETG | instead of belt and pulleys |

## Purchased parts the design depends on

| Part | Qty | Specification | Status |
|---|---|---|---|
| Ball bearing 6705-2RS | 2 | 25 x 32 x 4 | design choice |
| GT2 closed belt | 2 | 200 mm (100 teeth), 6 mm wide | design choice (belt option) |
| GT2 pulley | 2 | 20 teeth, 5 mm bore, for a 6 mm belt | design choice; size is a placeholder |
| M5 x 20 screw + lock nut | 2 | idler axle | gear option only |
| Micro-USB cable or adapter | 1 | right-angle plug | required by the layout |

## Not selected (the model has placeholders)

Stepper drivers (2), logic and motor supply regulation, DC barrel jack, on/off
switch (rated for the supply current), DC power supply, wiring and
connectors. There is no battery.

## Fasteners

All M3. The printed holes are pilots for self-tapping screws
(`screw_pilot_d` = 2.7); for heat-set inserts set it to 4.0 and use machine
screws.

| Use | Qty | Screw |
|---|---|---|
| Drive plates to the bridge | 8 | M3 x 10 |
| Belt covers to the drive plates | 6 | M3 x 8 |
| Motors to the drive plates | 8 | M3 x 8 machine screw, washer (placeholder: thread and depth not measured) |
| Console to the bridge (from underneath) | 4 | M3 x 12 |
| Console rear cover | 4 | M3 x 8 |
| Shoulder covers | 4 | M3 x 8 |
| Electronics tray | 4 | M3 x 6 |
| CYD board to the bezel stand-offs | 4 | M3 x 6 |
| Knob cup retaining screws | 2 | M3 x 30, washer |
| Motor pulleys | — | the pulleys' own set screws |

Boards on the tray: M3 or M2.5 self-tapping screws and stand-offs, or cable
ties, as the selected boards require.

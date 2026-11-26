# Hardware inventory (revision 2)

## Printed parts

| Part | Qty | Material | Notes |
|---|---|---|---|
| `main_body` | 1 | PETG | 246 x 108 mm with its ears |
| `base_plate` | 1 | PETG | service panel, electronics carrier |
| `knob_gear` | 2 | PETG | 49 teeth, with the knob socket |
| `motor_pinion` | 2 | PETG | 39 teeth |
| `gear_cover` | 2 | PETG | same part both sides; snaps into the deck |
| `pinion_cap` | 2 | PETG | pressed into the gear cover |

There are no belts, pulleys, bearings or other purchased transmission parts.

## Purchased parts

| Part | Qty | Status |
|---|---|---|
| Stepper motor | 2 | owned, measured |
| CYD ESP32-2432S028 | 1 | owned |
| Push-on/push-off switch, 12.5 mm hole | 1 | chosen by the owner |
| DC barrel jack, 11 mm hole | 1 | chosen by the owner |
| Stepper drivers, regulation, DC supply, wiring | — | not selected |
| micro-USB cable with a right-angle plug | 1 | only for programming in place, with the base plate off |

## Fasteners

All M3. The printed holes are pilots for self-tapping screws
(`screw_pilot_d` = 2.7); for heat-set inserts set it to 4.0.

| Use | Qty | Screw |
|---|---|---|
| Base plate | 4 | countersunk, M3 x 10 |
| CYD board to its mounts | 4 | M3 x 4, into threaded inserts |
| M3 threaded (heat-set) inserts for the board mounts | 4 | SHORT: 3 mm long, hole 4.0 mm (placeholder until the insert is chosen: `cyd_insert_d`, `cyd_insert_len`) |
| Motors to the deck | 8 | countersunk, M3 x 6, into the motor face (assumed thread M3, depth 4 mm: check on the motor) |

The gear covers need no screws.

| Use | Qty | Screw |
|---|---|---|
| Pinion clamping screws | 2 | M3 x 6 set screw or short cap screw, in an M3 threaded (heat-set) insert |
| M3 threaded inserts for the pinion hubs | 2 | hole 4.0 mm, length up to 5 mm (placeholder until the insert is chosen) |

Boards on the base plate: screws, stand-offs or cable ties as the selected
boards require.

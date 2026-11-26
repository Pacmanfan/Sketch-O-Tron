# Hardware inventory (revision 2)

## Printed parts

| Part | Qty | Material | Notes |
|---|---|---|---|
| `main_body` | 1 | PLA or ABS | 252 x 130 mm with its ears and shoe strips |
| `base_plate` | 1 | PLA or ABS | service panel, electronics carrier |
| `knob_gear` | 2 | PLA or ABS | 49 teeth, with the knob socket |
| `motor_pinion` | 2 | PLA or ABS | 39 teeth |
| `gear_cover` | 2 | PLA or ABS | same part both sides; snaps into the deck |
| `pinion_cap` | 2 | PLA or ABS | pressed into the gear cover |
| `clamp_tower` | 2 | PLA or ABS | one as exported, one mirrored in the slicer |
| `swing_arm` | 2 | PLA or ABS | one as exported, one mirrored |
| `cam_plate` | 2 | PLA or ABS | one as exported, one mirrored |
| `lock_lever` | 2 | PLA or ABS | one as exported, one mirrored |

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

## Clamp hardware

Sizes are assumed standard values (`config.scad`, `pivot_*`, `clamp_insert_*`).

| Use | Qty | Part |
|---|---|---|
| Pivot axles | 2 | M4 x 35 hex head bolt, steel (class 8.8 or stainless) |
| Adjusting nuts | 2 | M4 self-locking (nyloc) nut |
| Washers under the nuts | 2 | M4 washer, 9 mm outer diameter |
| Clamp towers to the deck | 4 | countersunk M3 x 8 |
| M3 threaded inserts for those screws | 4 | hole 4.0 mm, up to 5 mm long, pressed into the deck from above |

No TPU, rubber or other soft part is used anywhere.

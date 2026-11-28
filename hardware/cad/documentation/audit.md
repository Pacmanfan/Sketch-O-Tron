# Audit of every fit and placement (2026-11-27)

Request REQ-CHAT-20261127-001. The owner printed the main body and two
clamps. The clamps did not hold the body, and the knob gears did not reach
the knobs. The owner asked for a full audit of all dimensions and placement
before anything else is printed.

How it was done:

* An independent review of the committed model (`727cdae`). It covered every
  interface, computed numerically, and found which parameters feed which
  part by changing each one by a small step and comparing the parts.
* Hashes of the part files: the printed files were exported again from
  their commits and compared byte for byte with today's exports.
* `build.py check` now proves engagement, not only clearance (section 4).

## 1. What is printed, and what is current

| Part | Printed from | Today | Action |
|---|---|---|---|
| main body | `727cdae` (2026-11-27) | identical, **frozen** | keep; never changes again (`frozen_parts.json`) |
| clamp frame, clamp screw | `464bdf8` (2026-11-26) | identical (`727cdae` did not touch them), **frozen** | keep |
| pressure foot | `464bdf8` | retired | replaced by the **lock foot**: print 2 |
| knob gear | `04ffd5c`..`680a40e` (11-25 / 11-26) | socket 2.7 mm too high, and closed at the top | **print 2 new ones**, after measuring (section 6) |
| motor pinion, pinion cap | `04ffd5c` or later | identical file | keep, if printed |
| gear cover | `04ffd5c` or later | same shape (volume and size equal); only moved in the file | keep, if printed |
| base plate | `04ffd5c` (knob spacing 188.88) | 0.62 mm wider now (189.5) | an old one fits, but its screw holes sit 0.31 mm off; reprint only if a screw will not go in |

## 2. The two failures, and why

**The clamps did not hold the body.** The frame's shoulder lay 2.8 mm above
the body's side rail. That was the ridge height plus 0.3, left so the toy
and body could rise over the jaw's pad while the frame slides on. The frame's
front face was 1 mm from the rail's step, and the rail was open behind, so
nothing located the body along the toy's side. The outward location was the
spine, 0.5 mm off the rail. The clamp document described this as "no form
fit". It never said plainly that the body would move. SOT-MECH-007 requires a
form fit. A fixed feature on the frame cannot fix this: until the last
0.8 mm of the frame's travel the toy is raised over the pad, so anything
rigid that reached over the rail would collide. Hence the **lock foot**. It
is lowered by the screw after the toy has dropped onto the pads, and it uses
the notch the printed body already has (`clamp_system.md`).

**The knob gears did not reach the knobs.** The socket was placed 8 mm below
the knob top, and the knob top came from the reference knob height plus the
toy's thickness. When the thickness was corrected from 31.9 to 29.0 mm
(`b71f5ac`, then +0.2 for the jaw pad gap in `464bdf8`), the socket moved
2.7 mm down inside the gear. Gears printed earlier reach about 5.3 mm down
the knob, and their grip ribs touch over 3.5 mm. That falls to 0.7 mm when
the body is lifted by the 2.8 mm the old clamps allowed. Nothing told the
owner that the gear file had changed. Now the socket ends 2 mm above the
toy's face whatever the knob's height, and is open at the top. The new
parts manifest shows when any part's file changes.

## 3. Interfaces (model after this request)

Heights above the table. [R] reference, [P] placeholder, [V] measured.

| Interface | Result | Verified by `check` | Verdict |
|---|---|---|---|
| Knob gear socket on the knob | socket from 2 mm above the face; 8.9 mm down a 10.9 mm [R] knob; ribs wholly on it if the knob stands ≥ 8.8 mm; a knob up to 20.1 mm fits | yes: the grip ribs must touch the knob (a missing contact now fails) | RISK: knob_h, knob_d [R] |
| Knob gear sleeve in the printed bore | 38.0 in 38.8: 0.4 radial | parameter range | OK; measure the printed bore |
| Gear mesh | centre distance 44.0; backlash 0.30; the sleeve play lets it vary −0.10..+0.70; it binds at −0.41 | nominal position only | RISK (precision, not fit) |
| Gear height | the knob gear sits on its thrust ring, held by the cover's boss: −0.15 / +0.35. The pinion height is set by hand on the shaft | no | RISK |
| Pinion on the shaft | 5.20 bore on 5.00, keyed to the ground flat; insert hole 4.0 × 5 [P] | no | RISK: the flat must be full depth 11.4 mm from the shaft end |
| Motor | crush ribs 0.1 on 41.75 [V]; boss 22.0 ("about") in 22.3; 4 × M3 [P] on 31 [P]; 3 mm of thread [P] | crush ribs must touch | RISK: hole pattern and thread depth not measured |
| Gear cover snaps | hook 0.40 radial; strain 1.2 % | clear only | OK |
| CYD in the deck | 0.3 per side; LCD height 3.5 [R]; insert holes 3.1 deep for 3.0 [P] | clear only | RISK: board values |
| Body on the toy | shoes on the face at 37.2, walls on the table at 0: no margin either way | touching faces count as clear | RISK: over-constrained (a thicker toy lifts the body onto its shoes; a thinner one leaves the shoes above the face) |
| Side guides and rails | 0.75 from the toy's side (eas_w [R]) | clear only | OK / RISK |
| Rear wall | 1.0 from the toy's bottom edge | parameter | OK if knob_y [R] ≥ 17.6 |
| Toy held up on the two pads | toy's centre about 19 mm behind the pads; only the body's weight on its shoes keeps the toy from tipping back (by up to 4.3°) | no | RISK, minor |
| Frame on the toy | pad 10.7; ridge 0.2 above the jaw, 0.6 from the ramp | clear | OK (owner: good fit) |
| Screw in the frame's thread | overlap **0.55** (not 0.65: see section 4) | yes, limit now 0.5 | RISK: less margin than designed |
| Foot on the screw head | thread overlap 0.40, play 0.40 | yes: must collide when pulled | OK |
| **Body held by the clamp** | lift 0.5, along the side ±0.25, outward 0.5 to the spine | yes: the body moved 0.2 beyond each gap must collide | OK (new) |
| Frame along the toy | the ear's rear tip reaches 0.06 mm past the frame's front face: the frame stops there | yes: contact required, and the frame tested in that position | OK (documented) |
| Installation | toy flat on the table: the body lands on its walls, knob gears just over the knobs; the clamps lift the toy into the sockets | no | OK; documents corrected |

## 4. Faults in the checks themselves (fixed)

* An intended contact that came out clear was reported **CLEAR** and passed.
  That covered the knob gear's grip ribs and the motor pocket's crush ribs: a
  gear that did not reach the knob would have passed. It now fails as
  **NO CONTACT**.
* Collisions under 0.5 mm³ passed. That was enough to hide a 0.06 mm overlap
  of frame and ear. The threshold is now 0.05 mm³.
* "Thread flank overlap" left out the extra clearance of the frame's thread,
  which is printed lying down. It showed 0.65 mm; the real figure is 0.55,
  below the 0.6 aimed for. The frames are printed, so the value is now
  correct and the limit is 0.5. The note says plainly that the margin is
  smaller than designed.
* A local variable named `knob_d` hid the knob diameter for the whole
  report. "Shoe clear of the knob" showed 6.18; the real figure is 8.26.
* Five "checks" were hard-coded to pass: flat bottom, CYD centred, CYD flat,
  foot thread left-handed, switch and jack on the front wall. They are now
  shown as information, not as passes.
* Nothing protected a printed part from a later change. Most parameters feed
  the main body: the toy, knob, motor, gear, cover and clamp-foot values, and
  even `$fa`/`$fs`. `frozen_parts.json` now records the printed body, frames
  and screws; `check` and `parts` export them and fail if a single byte
  differs.
* Nothing showed which part had changed, and retired parts stayed in the
  export folder. `parts` now writes `exports/parts_manifest.md` with each
  part's plastic volume and file hash, and removes STLs of parts that no
  longer exist (`CONCEPT_pressure_foot.stl` was removed).

## 5. Documents that contradicted the model (fixed)

* `assembly.md` said the body is down "when the shoes rest on the toy", with
  the toy flat on the table. That cannot happen: the toy is 8 mm too low
  until the clamps lift it.
* Several places said "the clamps hold the attachment" while the model left
  2.8 mm of free lift (`clamp_system.scad`, `design_notes.md`,
  `clamp_system.md`).
* `clamp_system.md`: thread engaged with the screw fully back is 7.0 mm, not
  4.2.
* `design_notes.md`: the ears stand 4.05 mm above the face, not 1.35. The
  knob does take side load until the gear's sleeve touches its bore.
* `hardware_requirements.md`, `print_guide.md`: the body is 252.5 × 139.4 mm,
  not 252 × 130. The frame is 57.1 × 42.7 × 24 mm, not 60 × 43 × 24.
* `build.py` said "mirror one" gear cover. The cover is symmetric: the same
  part fits both sides.

## 6. Still unverified, ranked by the risk of wasting a print

1. **knob_h** [R] — knob top above the face. It decides how much of each grip rib is on the knob.
2. **knob_d** [R] — the ribs are 28.09 mm across: a knob under that is not gripped at all.
3. **The bore in the printed body** — 38.8 as modelled; a smaller one binds the gear's sleeve. `gear_sleeve_d` follows a measured bore without touching the body.
4. **The toy's thickness**, measured "about 29.0" — the lock foot keeps 0.5 mm for a toy down to 28.5. If the body's front lifts when a clamp is tightened, the pad has landed.
5. **eas_w** [R] — the gap between spine and rail is 0.50 + (real width − 227.5) / 2.
6. **knob_y** [R]; the drawing screen's position [P]: a shoe overlaps the placeholder screen by about 10 mm², and the cover clears it by 0.14.
7. Motor boss "about 22", hole pattern 31 [P], thread depth 4 [P]; insert sizes [P].
8. CYD: LCD height, outline and hole pattern [R]; insert length [P].
9. Gear mesh: backlash varies with the sleeve's play. Pinion height is set by hand, and the shaft's flat must be full depth for 11.4 mm.
10. The knob gear is pushed up by the knob as it enters the socket. Only the cover's snaps (0.4 mm hooks) and the pinion's mesh hold it down: fit both first.

## 7. What to print now

Two knob gears, after measuring items 1–3. Two lock feet. Nothing else:
the body, frames and screws stay, and pinions, caps and covers printed
since 11-25 are current. Exact files and plastic volumes:
`exports/parts_manifest.md`.

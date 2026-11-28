# Audit of every fit and placement (re-audit, 2026-11-28)

Requests REQ-CHAT-20261127-001 and REQ-CHAT-20261128-001. The owner printed
the main body and two clamps and found three faults:

* the clamps did not hold the body;
* the knob gears did not reach the knobs;
* the gear covers lift off the deck.

The first audit (2026-11-27) answered the clamp fault with a "lock foot",
which the owner rejected. It also missed the covers. This re-audit checked
every dimension again, part by part. All numbers below come from
`config.scad` through `build.py check`; the full tables are in
`clearance_report.md`.

## 1. Mistakes, and whose they are

All of these are mistakes in the model or in how changes were reported, not
in the printing.

* **The knob gears were made too short without the owner being told.** On
  2026-11-26 the toy's thickness was corrected from 31.9 to 29.0 mm
  (`b71f5ac`). The deck stayed at motor height, so the body became 2.9 mm
  deeper over the knobs, and the socket inside the knob gear moved 2.7 mm.
  The owner was told to reprint the body, but not that every gear printed
  before then no longer reached the knobs. Since then, every change lists
  the printed parts it affects. `build.py check` refuses any change to a
  printed part (`frozen_parts.json`), and `exports/parts_manifest.md` shows
  a hash for each part file.
* **The clamps were drawn not to hold the body.** The frame's shoulder was
  2.8 mm above the rail, with nothing along the toy's side. This was written
  up as "no form fit" instead of "the body will move".
* **The gear covers were drawn to fall off.** The deck slots are 1.5 mm wider
  than a tongue on the side away from its barb, and all three tongues had
  that room toward the back. A cover slid back about 1 mm, its barbs (0.4 mm
  under the deck) came free, and it lifted off. Nothing in the checks tested
  that a cover stays on.
* **The previous fix broke the cover's hold on the gear.** REQ-CHAT-20261127-001
  opened the knob gear at the top. The cover's 12 mm boss, which kept the
  gear down, then had nothing to press on.
* **The previous fix made the knob gear's grip weaker.** Making the socket
  deeper lengthened its split fingers from 6.55 to 10.15 mm, about five
  times softer. The owner reports that the fit of the printed gears is fine,
  so the new gear now copies it exactly.
* **The print guide said the body needs no supports.** The stretch of each
  side rail at the clamp starts 4.5 mm above the bed and hangs off the rest
  of the rail. The owner's slicer added supports, and the U printed square.

## 2. What is printed, and what to print now

| Part | Printed | Status | Print now |
|---|---|---|---|
| main body | `727cdae` | frozen; everything else is drawn to fit it | no |
| clamp screw (2) | `464bdf8` | frozen | no |
| pressure foot (2) | `464bdf8` | frozen (the lock foot is withdrawn) | no |
| clamp frame (2) | `464bdf8` | **replaced**: keyed into the rail's U | **2** |
| gear cover (2) | 11-25 or later | **replaced**: tongues located, front barb turned, ring over the gear | **2** |
| knob gear (2) | before 11-26 21:23 | **replaced**: socket from the face, fingers as before | **2**, after measuring the knob's height and the printed bore |
| motor pinion (2), pinion cap (2) | 11-25 or later | unchanged file | no |
| base plate | 11-25 | 0.62 mm narrower than today's; fits, screw holes 0.3 mm off | only if a screw will not go in |

Before printing two covers, print `coupon_snap` and try its cover strip in a
slot of the printed body. Before printing two frames, `coupon_thread` is
still the check of the frame's thread, which has not changed.

## 3. The redesigns

**Clamp frame (the owner's request: fit squarely and firmly into the U).**
A key under the riser fills the U between its posts: 0.15 mm at each post,
0.3 mm above the floor. The riser's underside stands 0.3 mm above the posts.
The spine lies 0.2 mm from the rail's outer face. While the frame slides on,
the toy rides 2.5 mm up over the jaw's pad. So the pad moved inward (outer
ramp at 6.8 mm in from the toy's edge, was 4.6), and the toy is down again
for the last 3.0 mm of travel. Key and shoulders reach only the rail's outer
2.5 mm, so they enter the U after that. The screw axis moved with the pad
(11.5 mm in, was 10) and the jaw now reaches 21 mm. Screws and feet are
unchanged. The frame does not press the body down: more than about 19 N per
side at the rail would tip the body up at the front. The first build of this frame found
a collision of 0.4 mm³: the frame's 1.5 mm fillet in the corner between
shoulder and spine ran into the rail's sharp outer top edge at both posts.
That corner now has a rounded relief (0.8 mm) cut into it instead, and the
pair is clear.

**Gear cover.** Each tongue hangs from the roof and lies 0.05 mm from the
slot edge its barb hooks under. The front tongue's barb now faces inward,
like the rear two, so the three tongues hold the cover in every direction.
Each barb reaches 0.85 mm under the deck with a 45° face: about 19 N to press
on and 33 N to pull off. A ring inside the cover (r 15.5–18.5 mm) sits
0.35 mm over the knob gear's top face. The slots in the body are unchanged.

**Knob gear.** The socket ends 2 mm above the toy's face and is open at the
top. Slots, ribs and interference are the same as on the printed gears (the
fit the owner reports as fine), including the 6.55 mm finger length; above
the slots the socket is a closed ring.

## 4. Fits and play of the major parts

Nominal, in mm. Printed parts can differ by a tenth or two.

| Part | Fit | Value |
|---|---|---|
| knob gear | socket on the knob, radial / grip ribs into the knob | 0.25 / 0.10 (as printed: fine) |
| knob gear | socket's lower end above the toy's face | 2.0 |
| knob gear | length of socket on the knob (reference knob 10.9) | 8.9 (old gears in this body: 5.3) |
| knob gear | knob top to the cover's roof | 9.25 |
| knob gear | sleeve in the body's bore, radial | 0.40 |
| knob gear | thrust ring above the deck / top face to the cover's ring | 0.15 / 0.35 |
| knob gear | teeth to the cover's wall | 1.0 |
| gears | backlash at the pitch circle (centre distance 44.0) | 0.30 |
| pinion | bore on the shaft, radial / teeth above the deck | 0.10 / 0.60 |
| pinion | hub to the cover's cap opening, radial | 2.0 |
| motor | body in its pocket each side (crush ribs 0.1) / boss in its bore | 0.30 / 0.15 |
| gear cover | tongue to the slot edge its barb hooks (was 0.2, with 1.5 behind) | 0.05 |
| gear cover | tongue to the slot's ends, each side (was 0.6) | 0.10 |
| gear cover | barb under the deck (was 0.4) / vertical play when seated | 0.85 / 0 |
| CYD | LCD module in the deck opening, each side | 0.30 |
| main body | shoes on the toy's face / rails to the toy's side / rear wall to the toy | 0 / 0.75 / 1.0 |
| main body | collars, rims, tongues above the toy's face | 4.05 |
| clamp frame | key to each post of the U | 0.15 |
| clamp frame | key above the U's floor, shoulders above the posts (old frame: 2.8) | 0.3 (about 0.45 tightened, 0.8 at a hard twist) |
| clamp frame | spine to the rail's outer face | 0.2 |
| clamp frame | front face to the ear (old frame: 0.06 overlap) | 0.15 |
| clamp frame | toy's ridge above the jaw / to the pad's ramp | 0.2 / 2.8 |
| clamp frame | pad's flat top beyond the screw axis, outward / inward | 2.0 / 6.8 |
| clamp screw | thread in the frame, radial / flank overlap | 0.55 / 0.55 |
| clamp screw | knob to the gear cover, in plan | 0.58 |
| pressure foot | on the head: thread overlap / clearance / free play | 0.4 / 0.4 / 0.4 |
| pressure foot | drawn back: above the toy / under the riser | 2.7 / 0.3 |

## 5. Forces (estimates)

ABS at typical data-sheet values; friction 0.25 in the clamp thread and 0.3
elsewhere. Nothing here is measured.

| Force | Value |
|---|---|
| Clamp: screw force at 0.5 N m on the knob (an ordinary turn, 33 N at the rim) | 150 N |
| Clamp: screw force at 1.5 N m (a firm hand) | 450 N |
| Clamp: pressure of the foot on the toy at those forces | 0.8 / 2.4 MPa |
| Clamp: frame margin at a firm hand, PLA / ABS | 2.3 / 1.61 (the checks require 1.5) |
| Clamp: force on the body when pushed | none until it has moved 0.3 up or 0.15 along; then the frame and the toy take it |
| Body: largest press-down at both clamps before its front lifts (why the frame does not press it) | about 38 N |
| Gear cover: one tongue bent past the deck | 5.9 N (strain 1.2 %) |
| Gear cover: press on / pull off (three tongues) | 19 N / 33 N (old cover: slid off, next to nothing) |

## 6. How it is verified

* `build.py check`: every geometric check, the fit and force tables, and an
  interference test. The test intersects pairs of parts and requires some
  pairs to collide:
  * the body moved 0.2 mm beyond each of the frame's gaps (up, forward,
    back, outward) must hit the frame;
  * the cover moved 0.2 mm beyond its gaps (up, forward, back, left, right)
    must hit the body;
  * the knob gear lifted 0.55 mm must hit the cover;
  * the screw pulled out of the hanging foot must hit the foot;
  * the grip ribs and crush ribs must touch.
* The frame is also tested at six points of its travel as it slides on,
  each with the toy and the body raised as far as the pad lifts them there.
* The printed body, screws and feet are exported and compared byte for
  byte with the files they were printed from.

## 7. Still unverified

1. **Knob height above the face** (reference 10.9). The socket reaches it
   from 2 mm up, but the grip ribs are wholly on the knob only if it stands
   8.8 mm or more above the face.
2. **The bore in the printed body** (model 38.8). A bore smaller than 38.4
   binds the gear's sleeve; `gear_sleeve_d` can follow a measurement.
3. **Toy thickness**, "about 29.0". A toy thicker than 29.3 leaves the key no
   room to slide in over the U's floor. A thinner one only adds play.
4. **The U as printed**: model values. The owner reports it square, printed
   on supports.
5. **Knob torque** has never been measured. The grip that is fine for
   pressing on is unproven against the motor's torque.
6. **Toy width** (spine to rail 0.2 + (real width − 227.5) / 2); **screen
   position** [P]; **motor holes and thread depth** [P]; **CYD values** [R].
7. **Gear mesh**: backlash changes with the sleeve's 0.4 mm play. The
   pinion's height is set by hand.

## 8. Renderings

`exports/previews/`:

* every printable part on its own: `part_*.png`;
* the whole attachment exploded from the front, back, left, right, top and
  below: `exploded_*.png`;
* one clamp exploded from three sides: `clamp_exploded*.png`;
* the frame's key in the rail's U: `clamp_key.png`.

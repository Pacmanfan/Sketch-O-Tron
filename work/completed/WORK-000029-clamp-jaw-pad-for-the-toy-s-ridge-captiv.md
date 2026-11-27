# WORK-000029: Clamp jaw pad for the toy's ridge; captive threaded pressure foot

**Test-Run:** 20261126T214641-4166488
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-26-two-problems-found-by-the-owne-req-chat-20261126-007.md
**Requirements:** SOT-MECH-001, SOT-MECH-002, SOT-MECH-005, SOT-MECH-007
**Evidence:** VER-000030

## Scope

The owner printed the clamp (680a40e) and reported: the foot does not stay on
the screw ("is it supposed to be glued on?"); the toy's back has a ridge
(2.5 high, 1 wide, 3 in from the edge) and the clamp tilts when tightened;
the jaw needs a raised pad to match. Asked how the clamp should then go on,
the owner chose: "make the clamp about ~3mm shorter and add that raised
footer pad. I will print and let you know about fit and tolerances". The
toy's thickness, 29.0 mm with the ridge, is WORK-000028.

## Implementation

- **Foot:** a modelling bug made the exported foot a ~3 mm disc: the dish was
  cut with an unconfined R30 sphere that removed everything above it. Now
  confined to the floor. The side-entry clip (held only by the foot's
  weight) is replaced by a captive short LEFT-hand thread on the screw's head
  and in the foot (pitch 2, depth 0.8, 2.6 / 2.4 long, 0.4 play); loosening
  the right-hand clamp screw turns it the way that screws the foot on.
  `lib/util.scad` `thread()` gained `left`.
- **Ridge and pad:** toy model has the ridge ([V] eas_ridge_h/w/in); each jaw
  has a 2.7 mm pad from 7.3 to 17.3 mm in from the toy's edge with 45° ramps;
  the ridge clears the jaw by 0.2 and the pad by 0.6. The toy rises 2.5 mm
  over the pad when a frame slides on: foot backs off 3.0 (2.7 clear), the
  body's side rail is lowered where the frame crosses it (body play 2.8,
  was 0.3), the rail notch is 2.5 mm deeper.
- **Shorter:** riser no longer held at the deck: frame 57.1 mm (printed
  59.8), knob top 67.1 (69.8). Knob 30 mm (was 36) and clamp_y 62 (was 61)
  so the lower knob clears the gear cover.
- Report: new pad, ridge, captive-thread, knob-vs-cover checks; back-stop
  force now counts the head turning on the foot's thread; foot thread shear
  and hoop checks; build.py: required-hit pairs (screw pulled out of the
  foot must hit it); interference with the toy and body lifted over the pad.
- Docs: clamp_system.md (status, table, toy's shape, foot, loads, fitting,
  departures, not known), assembly.md, print_guide.md, design_notes.md,
  hardware_requirements.md, dimensions.md, CAD README; SOT-MECH-002/-007.

## Tests

- `python3 hardware/cad/build.py all`: check 100 passed, 0 failed; 53 pairs
  clear, 2 intended contacts, 1 of 1 required hits, 0 failures; all parts,
  coupons, previews and drawings rendered.
- t2 run linked below.

## Regression impact and documentation

- Main body changes (rail lowered and notched deeper, shoes/sockets follow
  the measured face): reprint needed. Clamp frame, screw and foot: reprint.
- Not printed or tested: the owner will report fit and tolerances.

## Traceability

REQ-CHAT-20261126-007 -> SOT-MECH-001, SOT-MECH-002, SOT-MECH-005, SOT-MECH-007 -> WORK-000029 -> evidence (pending)

## Transitions

- 2026-11-27T02:23:22.719483+00:00 created in active by agent-dev-20261123212513-b99e01
- 2026-11-27T02:46:49.615147+00:00 active -> completed by agent-dev-20261123212513-b99e01

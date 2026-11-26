# Clamps

Source: `docs/PHYSICAL_DESIGN_SPEC_CLAMP.md` (the owner's text, verbatim),
requirement SOT-MECH-007. Model: `modules/clamp_system.scad`. **Concept
stage: nothing of this has been printed or tried on a toy.** The toy's
width, thickness, side shape and back are reference values or unknown
(`dimensions.md`).

## What it is

One clamp at each side of the toy, behind the gear covers. Each is a small
C-clamp around the toy's side edge:

| Contact | Part | What it does |
|---|---|---|
| Front | **shoe**: the underside of the ear around the knob gear and a 15 x 26 mm strip of thick deck behind it. Part of the main body, fixed | rests on the toy's front frame; does not reach the screen, starts 6 mm outside the knob |
| Side | **side guides**: a lip under each ear (26 x 25 mm) and the inner face of each clamp tower (20 x 26 mm) | bear on the toy's two sides, 0.75 mm clearance each |
| Rear | **hook** on the swing arm: flat, 12 x 22 mm, rounded tip, chamfered edges | reaches under the toy's back and is pulled up toward the shoe |

Per side there are four printed parts and one steel bolt:

* **Swing arm** (`swing_arm`): hub, hook and a thumb tab in one piece. It
  hangs on a vertical **M4 x 35 hex bolt**, the pivot axle. The bolt's head is
  sunk into the hub from below, so bolt and arm turn and rise together.
* **Clamp tower** (`clamp_tower`): screwed onto the deck beside the toy with
  two M3 screws. It guides the bolt in a 13.5 mm long hole, carries the cam
  and is a side guide.
* **Cam plate** (`cam_plate`): lies in a pocket of the tower and cannot turn.
* **Lock lever** (`lock_lever`): a ring with two followers and a handle,
  under a washer and a self-locking nut on the bolt.

## How it locks

Turning the lever about 88 degrees, from pointing outward to pointing to the
rear along the toy's side, runs its two followers up the cam's two ramps.
That lifts the nut, the bolt, the arm and the hook by 1.5 mm, which closes
the gap under the toy and pulls the toy's back toward the shoe. At the top of
the ramp the followers pass a crest 0.15 mm higher than the seat behind it
and drop into the seat: the lever is past centre and stays there. To release,
push the lever back over the crest.

The locked arm cannot swing: a key on its hub runs in a groove under the
tower, and at the closed position the groove has a deeper pocket of the
key's own width. The lifted arm sits in that pocket. This is a form fit, not
friction. It also means an arm that is not fully closed cannot be lifted, so
the lever will not lock on a half-closed arm.

Released, the arm hangs 0.5 mm above the table and swings 105 degrees; the
ends of the groove are its stops.

## Adjustment

The **nut** on the bolt sets the hook's height relative to the shoe: 0.7 mm
per turn. A 7 mm open spanner reaches it from the side of the tower, above
the lever; the bolt cannot turn with it. Tightening is not limited; 1.3 mm of
thread above the nut is the range for letting the hook down.

Everything is rigid, so the force rises quickly with the adjustment. The
report estimates the clamp's stiffness (hook, tower flange and axle bending
in series) and from it the change of force per twelfth of a turn; the toy's
own housing makes the real clamp softer by an unknown amount. Adjust like
this:

1. Release both levers. Loosen the nut until the lever locks with no
   resistance at all and the toy is loose.
2. Tighten by a twelfth of a turn (half a flat) at a time, locking after each
   step, until the toy no longer moves in the clamp.
3. Stop there. The lever must still close with a light push of one finger. If
   it needs force, back the nut off.

Other ways to change the clamping, all parameters in `config.scad`:
`cam_lift` (stroke), `cam_over` (how firmly it holds past centre),
`cam_ramp` (lever travel and effort), `hook_reach`, `hook_w`, and `toy_lift`
with `clamp_ground`, which set the hook's thickness and so its springiness.

## Putting the attachment on

1. Release both levers (pointing outward) and swing both arms open (hooks to
   the rear, beside the toy). Preview `clamp_open`.
2. Lower the attachment straight down onto the toy: knob sockets over the
   knobs, side guides down the toy's sides, until the shoes rest on the toy's
   front frame. Preview `install`.
3. **The toy has to come up off the table by 5 mm**, because the hooks go
   under its back. Lift the toy's near edge (or the toy and attachment
   together) until the attachment's lower edge stands on the table.
4. Swing each arm in until it stops; the hook is now under the toy. Push each
   lever to the rear until it drops into its seat. Previews `clamp_locked`,
   `clamp_lock_right`, `clamp_underside`.

Clamped, the toy is held level by the two clamps, 5 mm above the table at its
near edge; its far edge is not supported by anything but the clamps.

Taking it off: levers outward, arms open, lift the attachment off.

## Where the force goes

hook → hub → bolt head → bolt → nut → washer → lever → cam plate → tower →
tower flange on the deck → shoe → toy → hook. Preview `clamp_section` shows
this loop with the two clamping forces. The loop stays inside the tower and
the thick strip of deck under its flange. The knob gears, the knobs and the
CYD mounting are not part of it.

Checked in the report at an assumed 40 N per side: hook bending stress,
axle bending stress, force on the lever. 40 N is a design figure, not a
measurement.

## Where the model departs from the specification, and why

* **The toy no longer lies on the table.** Hooks under the toy's back need
  room there. The toy's back and the motors' bottoms are now 5 mm above the
  table (`toy_lift`); the body's walls are 5 mm taller and stand on the
  table; the motors hang from their screws. Every height grew by 5 mm. This
  changes SOT-MECH-002. If the real toy's back or side has a step or recess
  that a hook could grip without going under the whole back, this could be
  undone: that needs a measurement of the toy.
* **The clamp towers are separate printed parts**, screwed to the deck,
  where the specification asks for the shoe and the side guide to be
  integrated in the chassis. The shoes and one side guide per side *are*
  part of the main body. The towers are separate for three reasons: built
  in, they would make the main body 264 mm wide (it is 252 mm now); their
  lock slot would need support material inside the body print; and a clamp
  can then be changed and reprinted without reprinting the body. The clamp
  force loop does not rely on the joint beyond pressing the flange onto the
  deck.
* **"Rear" is read as "behind the gear covers, away from the user"**, with
  the hooks at the toy's back. The lock levers are at the sides, below the
  deck top. A lock literally on the toy's back surface would be underneath
  the toy.
* **The lock is a rotary cam with a crest and a seat**, not a toggle
  linkage. The crest is what the specification calls passing over centre.
* **The arms are opened and closed with the toy off the table** (step 3
  above). A hook cannot be swung under a toy that is lying on the table.

## Not known

* Whether the toy's front frame is flat where the shoes sit, and whether the
  knob has a raised base wider than 6 mm beyond the knob.
* The real shape of the toy's sides and back (rounded edges, ribs, labels,
  feet), and its width and thickness.
* The real clamping force, the wear of the cam in PLA and in ABS, and how
  much PLA relaxes under the sustained load. PLA creeps under constant
  stress: release the clamps for storage until this has been tried.
* The insert and bolt sizes are assumed standard values.

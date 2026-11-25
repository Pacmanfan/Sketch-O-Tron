# Request: # SKETCH-O-TRON V1 — MECHANICAL DESIGN REVISION 2
# LOW-PROFILE, ALL-GEAR DRIVE,

**Request ID:** REQ-CHAT-20261124-008
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-24T23:00:24-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # SKETCH-O-TRON V1 — MECHANICAL DESIGN REVISION 2
# LOW-PROFILE, ALL-GEAR DRIVE, FLAT CYD CONFIGURATION

## YOUR TASK

Revise the existing Sketch-O-Tron OpenSCAD design based on the feedback below.

The previous generated model is a useful first attempt, but its mechanical architecture and overall proportions are not what we want.

Do not simply modify the appearance of the existing design. Reconsider the mechanical layout and rebuild the assembly around the requirements in this prompt.

The new design must be significantly shorter, simpler, and more integrated.

The priorities are:

1. Eliminate all belts and pulleys.
2. Use only 3D-printed gears and mechanical components for the drive system.
3. Use gears that slip-fit or press-fit over the original Etch A Sketch knobs.
4. Make the entire assembly as low-profile as reasonably possible.
5. Lay the CYD flat rather than mounting it at a steep angle.
6. Keep the two motors low, with their bottom mounting faces coplanar with the table surface when the Etch A Sketch is lying flat.
7. Center the CYD between the two motors.
8. Make the CYD approximately flush with the surrounding Etch A Sketch assembly height.
9. Put both the power switch and DC barrel jack on the front, facing the user.

The goal is a compact, integrated robotic attachment—not a tall control console sitting on top of the toy.

---

# 1. OVERALL PHYSICAL ORIENTATION

Establish a clear coordinate system before modifying the model.

The Etch A Sketch will be positioned horizontally, lying flat on a table or workbench, with its drawing surface facing upward.

The front of the device is the edge closest to the user.

The entire Sketch-O-Tron assembly must be designed around this orientation.

When installed:

- The Etch A Sketch lies flat on the table.
- The bottom mounting faces of both stepper motors also lie flat on the table.
- Both motors are positioned below their respective original knobs.
- The motors are positioned to the left and right of the central CYD.
- The CYD is centered between the motors.
- The CYD lies flat, with its screen facing upward.
- The CYD should be approximately flush with the surrounding assembly rather than sitting in a tall raised enclosure.
- The power switch and barrel jack face the user at the front of the device.

**The bottom surfaces of the motors and the bottom reference plane of the Etch A Sketch must be coplanar.**

Do not elevate the motors on tall platforms or suspend them above the table.

Do not create a tall central tower.

Do not create an angled touchscreen console.

The assembly should be as low and compact as the actual hardware allows.

---

# 2. ELIMINATE ALL BELTS

The previous model used belts and pulleys.

This is explicitly rejected.

There must be NO:

- Timing belts.
- Rubber belts.
- Belt tensioners.
- Belt pulleys.
- Belt guards.
- Belt adjustment mechanisms.

The complete drive system must use gears.

All custom mechanical transmission parts should be 3D printable.

Use conventional purchased stepper motors and electronic components as necessary, but all custom transmission components should be printed.

---

# 3. ALL-GEAR DRIVE ARCHITECTURE

The preferred design is a simple spur-gear transmission.

Each original Etch A Sketch knob receives a custom 3D-printed gear that slips or presses over the knob.

This gear becomes the driven gear for that axis.

A smaller gear attached to the corresponding stepper motor shaft meshes directly with it.

The arrangement is:

- Left motor pinion drives the left knob gear.
- Right motor pinion drives the right knob gear.

The knob gears should be mounted directly over the original knobs.

The original knobs must remain completely unmodified.

The printed gears should be removable and should not require glue, drilling, or permanent modification.

## 3.1 Knob-mounted gears

Design a dedicated gear for each original knob.

The gear should:

- Fit over the original knob.
- Use a slip-fit or press-fit engagement.
- Transfer torque without slipping.
- Be removable without damaging the knob.
- Have adequate engagement depth.
- Avoid excessive pressure on the original knob.
- Avoid introducing unnecessary axial or radial loads.

The internal geometry must be configurable.

Do not invent the knob dimensions.

Use placeholder geometry until the actual knobs have been measured.

Provide adjustable parameters for:

- Knob diameter.
- Knob profile.
- Knob height.
- Engagement depth.
- Gear outside diameter.
- Gear thickness.
- Hub dimensions.
- Gear tooth count.
- Tooth module.
- Pressure angle.
- Clearance and fit tolerance.

If a simple cylindrical press-fit is unsuitable for the actual knob profile, evaluate a split hub or compliant printed insert.

The gear should be replaceable independently of the rest of the machine.

## 3.2 Motor pinions

Each stepper motor should have a small printed pinion mounted on its shaft.

The pinion meshes directly with the larger gear fitted over the corresponding Etch A Sketch knob.

Use a configurable shaft interface.

Do not assume a particular motor shaft diameter.

The pinion should be replaceable.

Provide configurable gear parameters and center-distance calculations.

## 3.3 Gear geometry

Use proper involute spur gear geometry.

Do not approximate gears using decorative ridges or simple cylinders.

Implement or reuse a reliable parametric involute gear generator if available in the project environment.

Make the following parameters configurable:

- Module.
- Pressure angle.
- Tooth count.
- Gear thickness.
- Backlash.
- Bore diameter.
- Hub dimensions.
- Center distance.

Ensure the two gears mesh correctly.

The center distance must be calculated from the selected gear geometry rather than guessed.

Allow minor positional adjustment of the motor mounting locations to achieve proper mesh.

Avoid unnecessary gear stages.

Start with one pinion and one knob gear per axis.

If a different gear arrangement is necessary because of actual spatial constraints, explain why before implementing it.

## 3.4 Gear protection

Consider a low-profile protective cover over exposed gear teeth.

The cover must not add unnecessary height.

It should be removable for inspection and servicing.

The cover must not interfere with the knob gears or motor pinions.

---

# 4. LOW-PROFILE MOTOR PLACEMENT

The two motors should be mounted as low as possible.

Their mounting faces must be on the same flat reference plane as the bottom of the Etch A Sketch when the complete device is resting on a table.

Do not use elevated motor platforms like those in the previous design.

The motors should be supported by compact, integrated mounting structures.

The motor shafts should be oriented to support direct spur-gear engagement with the knob-mounted gears.

The preferred initial arrangement is parallel motor and knob axes, with the motor pinion meshing with the knob gear.

Verify that this arrangement is physically possible using the actual Etch A Sketch geometry.

Do not assume direct gear engagement is possible without checking the positions and axes.

Provide:

- Motor mounting holes.
- Shaft clearance.
- Gear engagement adjustment.
- Wire exits.
- Motor replacement access.
- Structural reinforcement.

Use compact mounting brackets integrated into the main body.

Avoid large raised plates or unnecessary support structures.

The motors must not rock or shift during operation.

---

# 5. FLAT, CENTERED CYD CONFIGURATION

The previous CYD enclosure was too steep and too tall.

That design is rejected.

The CYD should be mounted horizontally, centered between the two motors.

The screen should face upward.

The display should lie approximately in the same general horizontal plane as the surrounding Etch A Sketch assembly.

The objective is a low-profile touchscreen integrated into the body rather than a raised angled console.

## 5.1 CYD mounting

Design a shallow recessed mounting pocket for the CYD.

The enclosure should include:

- A suitable bezel.
- PCB mounting supports.
- LCD clearance.
- Touchscreen clearance.
- Connector clearance.
- Access to programming connections.

The display should be flush with, or slightly recessed below, the surrounding top surface.

Do not apply pressure directly to the LCD panel.

Do not create a tall display housing.

Do not use a steep viewing angle.

A slight protective recess or minimal bezel is acceptable.

## 5.2 microSD access

For this revision, microSD access is NOT a design requirement.

Do not add a large side opening or elevated access structure solely for the microSD slot.

The microSD slot may be inaccessible once the CYD is installed.

The micro-USB programming connector should remain accessible if this can be accomplished without increasing the overall height substantially.

## 5.3 CYD placement

The CYD must be centered between the two motor assemblies.

Maintain reasonable spacing between the display and motor housings.

Do not let the display overlap the gear assemblies.

Do not position the display above the original drawing area in a way that obstructs visibility or operation.

Make the CYD mounting dimensions configurable until the actual board is measured.

---

# 6. FRONT-FACING POWER SWITCH AND BARREL JACK

Both external controls must be on the front of the machine, facing the user.

This is an explicit requirement.

## 6.1 Power switch

Install the physical on/off switch on the front-facing surface of the main assembly.

It should be easy to reach while the machine is sitting flat on a table.

Do not put it on the top of a raised console.

Do not place it on the rear.

Use a configurable panel opening.

The actual switch dimensions will be supplied later.

## 6.2 DC barrel jack

Install the external DC barrel-jack connector on the front-facing surface, also facing the user.

It should be accessible without lifting or moving the machine.

Provide adequate clearance behind the connector for its body, mounting nut, and wiring.

The barrel jack and switch should be arranged neatly and should not interfere with each other.

The exact barrel-jack size will be determined after the power supply and electronics are selected.

## 6.3 Power architecture

V1 has no battery.

Do not add a battery compartment, battery holder, charging circuit, or battery access panel.

The device is powered by an external DC supply through the front-facing barrel jack.

Reserve internal space for power distribution, regulation, wiring, and motor drivers.

Do not assume that the CYD can supply motor current.

---

# 7. MAIN STRUCTURE AND ENCLOSURE

The complete design should form a compact integrated structure.

The left motor assembly, central CYD mounting area, and right motor assembly should be joined by a low-profile structural body.

The design should avoid the tall stacked arrangement used in the previous model.

Keep the top surfaces as low and continuous as possible.

The overall assembly should have:

- A flat bottom.
- Low-profile motor compartments.
- A shallow central CYD recess.
- Integrated gear mounting features.
- Front-facing power controls.
- Internal electronics space.
- Accessible service panels.

Use a single integrated main body where practical.

Separate components are acceptable for:

- Gear covers.
- Motor pinions.
- Knob gears.
- Retention clips.
- Access panels.
- Electronics mounting plates.

Do not create unnecessary layers of stacked plates.

Avoid tall support posts and elevated brackets.

---

# 8. TABLE CONTACT AND STABILITY

The machine must sit securely on a flat table.

The bottom of the Etch A Sketch and the bottom mounting faces of both motors must share the same reference plane.

Do not allow the motor housings to hang below the intended base plane in a way that causes the toy to rock.

Do not allow the motors to be elevated so that the assembly requires tall supports.

The finished attachment must not rock, wobble, or tip during touchscreen operation or motor movement.

Provide suitable feet or contact pads only if they do not violate the common-plane requirement.

Check the complete assembly in side and front orthographic views to verify the bottom-plane alignment.

---

# 9. REMOVABLE MOUNTING TO THE ORIGINAL TOY

The original Etch A Sketch must remain completely unmodified.

The attachment must be removable.

Use a compact press-fit, clip, or saddle arrangement.

Avoid tall mounting brackets.

The retention structure must not interfere with the gear drive.

The attachment must resist motor torque and touchscreen operating forces without moving.

Use distributed contact surfaces and appropriate compliant pads where necessary.

Do not rely on one small snap tab.

Do not obstruct the drawing screen.

Do not interfere with the original knobs or their rotation.

Do not invent the Etch A Sketch dimensions.

All mounting geometry must remain parametric until the physical toy is measured.

---

# 10. ELECTRONICS AND INTERNAL SPACE

Reserve internal space for:

- CYD controller.
- Two stepper motor drivers.
- Power distribution.
- Voltage regulation.
- Connectors.
- Motor wiring.
- Display wiring.

The electronics must fit within the low-profile design as far as practical.

Do not allow the electronics compartment to force the display into a tall raised position.

If internal volume is insufficient, evaluate placing electronics beneath or alongside the central display, or within the available motor housing volume.

Do not invent the dimensions of the motor drivers or regulators.

Use placeholder models until actual components are selected.

Provide removable access panels.

Provide cable channels and strain relief.

Keep motor wiring organized and separated from sensitive signal wiring where practical.

---

# 11. OPENSCAD IMPLEMENTATION

Revise the existing OpenSCAD project rather than creating an unrelated design.

Preserve useful existing code, but remove the belt-driven architecture entirely.

Create a centralized parameter configuration.

At minimum, provide parameters for:

### Etch A Sketch
- Body width.
- Body depth.
- Body height.
- Knob center spacing.
- Knob position.
- Knob diameter.
- Knob profile.
- Knob height.
- Lower housing geometry.

### Motors
- Motor dimensions.
- Mounting-hole pattern.
- Shaft diameter.
- Shaft length.
- Motor position.
- Motor orientation.
- Gear center distance.

### Gears
- Gear module.
- Pressure angle.
- Tooth count.
- Gear thickness.
- Backlash.
- Hub dimensions.
- Bore dimensions.
- Engagement depth.

### CYD
- PCB dimensions.
- Screen dimensions.
- Mounting-hole positions.
- Bezel dimensions.
- Recess depth.
- Connector locations.

### Power controls
- Barrel-jack dimensions.
- Switch dimensions.
- Front-panel positions.

### Enclosure
- Wall thickness.
- Bottom thickness.
- Motor compartment dimensions.
- Electronics compartment dimensions.
- Cable channels.
- Retention geometry.
- Mounting clearances.

Every placeholder must be clearly identified as provisional.

---

# 12. REQUIRED CAD VIEWS

Generate the following views for review:

1. Complete assembled perspective view.
2. Front view facing the user.
3. Side orthographic view showing the low overall height.
4. Top view showing the centered CYD and two motors.
5. Bottom view showing the flat mounting plane.
6. Exploded assembly view.
7. Left gear-drive detail.
8. Right gear-drive detail.
9. CYD mounting detail.
10. Front power-switch and barrel-jack detail.

The side view is particularly important.

It must clearly demonstrate that:

- The Etch A Sketch lies flat.
- Both motor mounting faces are on the table plane.
- The CYD is flat.
- The central console is not elevated.
- The overall height has been minimized.

Use the actual Etch A Sketch as a reference body, visually distinct from the printable attachment.

Do not include the reference toy body in printable STL exports.

---

# 13. VALIDATION REQUIREMENTS

Before declaring the revision complete, verify:

- No belts or pulleys remain in the model.
- Both axes use printed gears.
- Each knob has a removable gear interface.
- Both motors are positioned below their corresponding knobs.
- Motor mounting faces are coplanar with the table reference plane.
- The CYD is centered.
- The CYD lies flat.
- The CYD is not mounted in a tall angled console.
- The CYD is approximately flush with the surrounding structure.
- The barrel jack faces the user.
- The power switch faces the user.
- The original Etch A Sketch remains unmodified.
- The gear meshes are geometrically correct.
- The gear assemblies have adequate clearance.
- The structure is stable on a flat surface.
- The assembly is printable and serviceable.

Do not claim gear mesh or mechanical fit has been validated if only placeholder dimensions are being used.

---

# 14. IMPLEMENTATION APPROACH

Work in stages.

**Stage 1 — Rework the layout**

Remove the belt system and tall angled display enclosure.

Reposition the motors and CYD around the new flat reference plane.

Produce a basic low-profile assembly.

**Stage 2 — Implement gear transmission**

Create parametric knob gears and motor pinions.

Implement proper involute spur gears.

Verify the center distances and gear mesh.

Use placeholder knob and motor dimensions until measurements are available.

**Stage 3 — Rework the main enclosure**

Create the low-profile integrated body.

Make the CYD mounting area shallow and centered.

Add the front-facing switch and barrel-jack openings.

**Stage 4 — Implement retention and service access**

Create the removable attachment system, gear covers, electronics access, and cable routing.

**Stage 5 — Validate and export**

Generate all required CAD views, individual STL files, and a list of outstanding measurements.

---

# 15. FINAL DESIGN INTENT

The new Sketch-O-Tron should look and function like a compact, low-profile robotic mechanism integrated with an Etch A Sketch.

Think of the design as a flat mechanical assembly with two gear-driven motor modules and a centered touchscreen—not a raised console with motors hanging off the sides.

The motors should sit low.

The gears should be simple and direct.

The CYD should lie flat.

The controls should face the user.

The entire assembly should be stable on a table and as short in height as reasonably possible.

**Do not compromise these requirements to preserve the previous design.**

The previous model is only a starting reference. This revision should represent a meaningful change in mechanical architecture.

Prioritize low height, direct gear engagement, simple 3D-printable mechanisms, and a clean integrated layout.

The result must be a practical machine that can actually be built, not simply a visually appealing CAD model.

---

# ADDENDUM — PRESS-DOWN MOUNTING / SIMPLIFIED ATTACHMENT

This requirement supersedes the previously described clip, saddle, and retention system.

## 1. INSTALLATION METHOD

The complete Sketch-O-Tron assembly must install by being pressed straight down onto the front face of the Etch A Sketch, directly over the two original knobs.

The user should be able to:

1. Align the assembly with the two original knobs.
2. Press the assembly down onto the front of the Etch A Sketch.
3. Have the two printed knob gears slip-fit or press-fit over the original knobs.
4. Have the assembly seated and ready for operation.

Removal should be equally simple: lift the assembly off.

**The two knob engagement points are the primary mounting and locating interfaces.**

## 2. NO ADDITIONAL MOUNTING SYSTEM

Do NOT design:

- Clamping mechanisms around the toy.
- Clips that wrap around the toy housing.
- A saddle that hooks over the edges.
- Rear mounting brackets.
- Straps.
- External mounting screws.
- Complicated retention mechanisms.
- Any permanent modifications to the original Etch A Sketch.

The attachment should not need to grip the outer housing or wrap around the toy.

Do not add elaborate mounting features when the press-fit knob engagement is sufficient.

## 3. KNOB ENGAGEMENT AND STABILITY

Design the two knob-mounted gears to provide accurate alignment and sufficient frictional engagement to hold the assembly in its intended position.

The two engagement points should prevent unwanted lateral movement and rotation during normal operation.

Use appropriate fit tolerances and, if necessary, compliant features in the printed gear hubs.

Do not make the fit so tight that installation or removal becomes difficult or that the original knobs are damaged.

The assembly must remain stable while the motors turn the knobs and while the user operates the touchscreen.

If additional stabilization proves mechanically necessary, propose the smallest possible solution and explain why it is needed before adding it. Do not automatically introduce housing clips or clamps.

## 4. OPENSCAD REQUIREMENTS

Model the complete assembly in its installed position.

Provide an additional installation visualization showing the assembly being lowered vertically onto the two original knobs.

Make the engagement depth, knob spacing, and press-fit tolerances configurable.

The CAD model must clearly demonstrate that the assembly can be installed and removed without modifying or disassembling the original Etch A Sketch.

**DESIGN INTENT: The Sketch-O-Tron is a removable press-down accessory. Align it over the two knobs, press it into place, and lift it off when finished. Keep the mounting mechanism as simple as possible.**

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence low)
  - validation: PASS
  - classifier_reason: no framing in the request statement; body suggests feature: Add, Allow, Create, Design
  - evidence: 'we want' [body]; 'Make ' [body]; 'Make ' [body]; 'create' [body]; 'create' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

_No follow-up yet._

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000009
- Evidence: pending

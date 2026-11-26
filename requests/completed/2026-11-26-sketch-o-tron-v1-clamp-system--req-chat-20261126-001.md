# Request: # SKETCH-O-TRON V1 — CLAMP SYSTEM DESIGN ADDENDUM
## REAR-MOUNTED LOCKING MECHAN

**Request ID:** REQ-CHAT-20261126-001
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-11-26T10:11:27-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # SKETCH-O-TRON V1 — CLAMP SYSTEM DESIGN ADDENDUM
## REAR-MOUNTED LOCKING MECHANISMS / ALL-RIGID 3D-PRINTED CONSTRUCTION

Revise the Sketch-O-Tron mechanical design to incorporate the following finalized clamp requirements.

### 1. REAR-LOCATED LOCKING MECHANISMS

Both clamp locking mechanisms must be located at the rear of the Sketch-O-Tron assembly.

There will be two independent swinging clamp arms:

- Left rear swing arm.
- Right rear swing arm.

Each arm must pivot around the corresponding side of the Etch A Sketch and engage its rear housing surface.

Each arm must have its own positive locking mechanism, positioned toward the rear of the assembly.

The locking mechanisms must not be positioned on the front-facing surface or interfere with the CYD touchscreen, power switch, barrel jack, motor gears, or normal operation.

### 2. THREE-DIRECTIONAL CONTACT

The clamp must provide opposing front and rear forces, with additional side stabilization.

Each side of the attachment should incorporate:

**Front contact:**
- Fixed contact shoe integrated into the main Sketch-O-Tron chassis.
- Broad contact area against the structural front frame of the Etch A Sketch.
- Must not contact the drawing screen or load the original knobs.

**Side contact:**
- Integrated side guide surface.
- Prevents lateral movement and twisting.
- Uses broad, smooth contact geometry.

**Rear contact:**
- Swinging hook arm.
- Captures the rear surface of the Etch A Sketch housing.
- Pulls the rear surface toward the fixed front contact shoe when locked.

The resulting arrangement should securely capture the Etch A Sketch housing between the front shoes and rear hooks.

### 3. SWINGING ARM CONSTRUCTION

Both swinging arms should be 3D printed.

Each arm must include:
- Reinforced pivot area.
- Appropriate structural thickness.
- Rounded hook geometry.
- Rear locking interface.
- Broad rear contact surface.
- Adjustable engagement geometry.

The arms must swing freely between their open and closed positions.

They must not interfere with the knob gears or other moving components.

### 4. METAL PIVOT HARDWARE

The assembly should be almost entirely 3D printed.

The permitted metal hardware is primarily for pivot durability and mechanical fastening.

Use a steel bolt, shoulder bolt, or smooth steel rod as the pivot axle for each swinging arm.

An M4 pivot is a reasonable initial design assumption, but make the dimensions configurable.

Use appropriate washers and retainers to prevent excessive friction and wear.

Do not rely on printed plastic pins as the primary load-bearing pivot axles.

Metal adjustment screws or fasteners may be used where mechanically justified.

Do not introduce unnecessary metal brackets or structural hardware.

### 5. REAR LOCKING MECHANISM

Each swinging arm must have a positive locking mechanism located at the rear.

Preferred design: a 3D-printed over-center cam or toggle linkage.

The locking action should:

1. Allow the arm to swing into its closed position.
2. Engage the rear hook with the Etch A Sketch housing.
3. Pull the rear hook toward the fixed front contact shoe.
4. Pass slightly over center.
5. Remain mechanically locked until deliberately released.

The mechanism must not depend solely on friction at the pivot.

Provide a deliberate release action.

Make the locking geometry adjustable so that clamping pressure can be tuned after testing.

Avoid excessive clamping force.

### 6. ALL-RIGID 3D-PRINTED CONSTRUCTION

TPU and flexible filament are explicitly prohibited.

Do not use TPU pads, flexible inserts, rubber pads, or other soft materials.

All custom mechanical components must be printable using either PLA or ABS.

This includes:
- Main chassis.
- Front contact shoes.
- Side guide surfaces.
- Swinging arms.
- Rear hooks.
- Locking levers.
- Toggle linkages.
- Cam mechanisms.
- Gear components.
- Contact surfaces.

Design the contact surfaces with generous width, smooth finishes, rounded edges, and radiused transitions.

Avoid sharp edges and small concentrated contact points that could damage the original Etch A Sketch housing.

Account for the different stiffness and wear characteristics of PLA and ABS.

Make the design printable in either material where practical.

### 7. ADJUSTMENT AND TOLERANCE

Because the contact surfaces are rigid, clamping pressure must be carefully controlled.

Provide one or more of the following:
- Adjustable rear hook engagement.
- Captive adjustment screw.
- Interchangeable rigid hook inserts.
- Configurable over-center linkage geometry.

Do not require the user to force the locking levers closed.

The clamps must secure the assembly firmly enough to allow the complete Etch A Sketch and Sketch-O-Tron to be picked up and handled together.

They must not crush, distort, scratch, or permanently damage the original toy.

### 8. STRUCTURAL INDEPENDENCE

The clamp system must carry the attachment retention loads independently.

The original knob gears must only transmit rotational motion.

Do not use the gears or knobs as structural clamps or primary attachment points.

Do not use the CYD enclosure as a load-bearing part of the clamp mechanism.

Transmit clamping forces through reinforced sections of the main Sketch-O-Tron chassis.

### 9. REQUIRED CAD PRESENTATION

Generate dedicated views showing:

- Both rear locking mechanisms.
- Both arms in the open position.
- Both arms in the closed and locked position.
- Pivot hardware and assembly.
- Front contact shoes.
- Side guide surfaces.
- Rear hook engagement.
- A side cross-section showing the front-to-rear clamping force.
- An exploded view of one complete clamp assembly.

Clearly demonstrate how the user installs the Sketch-O-Tron, swings both arms into position, locks them, and releases them.

### FINAL DESIGN INTENT

The Sketch-O-Tron must have two rear-mounted, independently locking swing-arm clamps.

The clamps capture the Etch A Sketch through opposing front and rear contact, with side contact providing additional stability.

The complete custom mechanical system must be designed for rigid 3D printing in PLA or ABS.

Metal is permitted for pivot axles, bolts, washers, and mechanically justified fasteners.

No TPU, rubber, or flexible contact materials are permitted.

show the rendering after done

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence low)
  - validation: PASS
  - classifier_reason: no framing in the request statement; body suggests feature: Allow, Configurable, Design, Generate
  - evidence: 'must provide' [body]; 'must include' [body]; 'make the dimensions configurable' [body]; 'introduce' [body]; 'Allow' [body]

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
- Work: WORK-000021
- Evidence: pending

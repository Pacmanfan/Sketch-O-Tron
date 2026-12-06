# Request: # SKETCH-O-TRON — V2 COMPLETE MECHANICAL REDESIGN
## 1950s Atomic-Age Industrial

**Request ID:** REQ-CHAT-20261205-023
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-12-05T23:05:32-05:00
**Status:** needs-review
**Attachments:** - none

## Original User Statement

> # SKETCH-O-TRON — V2 COMPLETE MECHANICAL REDESIGN
## 1950s Atomic-Age Industrial Design, Improved Clamping, Motor/Gear Optimization, and Cable Integration

### Project Mission

Redesign the existing Sketch-O-Tron prototype into a slimmer, more rounded, mechanically robust, and visually cohesive machine.

The new design should evoke **1950s American automotive styling and atomic-age industrial design**: rounded bodywork, flowing transitions, compact proportions, carefully integrated details, and a deliberate sense of mechanical craftsmanship.

This is not simply a cosmetic enclosure revision. The redesign must improve:

- Mechanical attachment to the Etch-A-Sketch.
- Motor placement and gear reduction.
- Structural rigidity.
- Assembly and disassembly.
- Cable routing and connector access.
- Electronics accessibility.
- Display positioning.
- Portability and presentation.

The overall objective is to make the machine look and feel like a purpose-built product rather than an Etch-A-Sketch with a collection of attachments.

**Important: Begin with an audit of the existing implementation. Do not immediately replace working designs or make assumptions about dimensions, interfaces, or hardware.**

---

# 1. REQUIRED DESIGN CONSTRAINTS

Preserve these existing project requirements unless a change is explicitly authorized below.

- The Etch-A-Sketch must not be permanently modified.
- All custom structural and enclosure components must remain 3D printable.
- Permitted printed materials: PLA or ABS.
- Do not use TPU.
- Gear-only mechanical transmission. No belts.
- Preserve the press-fit knob gear interface where practical.
- Retain the existing ESP32-2432S028 CYD display/controller unless the audit identifies a genuine incompatibility.
- Preserve the MCP23017-based motor-control architecture.
- Maintain the existing drawing, image-processing, and control functionality.
- The device must continue to operate from external barrel-jack power.
- Preserve serviceability: motors, electronics, wiring, and the Etch-A-Sketch must remain accessible.
- Do not introduce unnecessary permanent modifications to the Etch-A-Sketch.

The existing prototype is functional. Treat its proven mechanical and electrical behavior as valuable baseline evidence.

Do not sacrifice existing functionality for cosmetic improvements.

---

# 2. PHASE ONE — AUDIT THE EXISTING PROTOTYPE

Before making changes, inspect the complete project.

Identify:

1. Existing CAD models and their source files.
2. Current enclosure dimensions and component locations.
3. Existing Etch-A-Sketch mounting and clamping geometry.
4. Current motor type, dimensions, mounting pattern, shaft dimensions, and orientation.
5. Current gear dimensions, tooth counts, module or pitch, center distances, and gear ratios.
6. Press-fit gear interfaces and their tolerances.
7. CYD board dimensions, mounting points, connector locations, and SD card access.
8. MCP23017 wiring and motor-control implementation.
9. Power input, switch, and USB connector arrangements.
10. Existing kickstand or support geometry, if any.
11. Known problems or limitations identified during the first prototype.

Establish the existing mechanical baseline.

Where possible, compare the actual printed prototype against the CAD model. Identify discrepancies, interference, weak points, and areas where tolerances need adjustment.

Create a short audit report containing:

- Existing component inventory.
- Current mechanical layout.
- Existing gear ratios.
- Known dimensional constraints.
- Existing successful design decisions.
- Problems that this redesign must address.

Do not guess missing measurements. Mark them as measurements required and identify how they should be obtained.

---

# 3. PHASE TWO — NEW EXTERIOR DESIGN

## 3.1 Industrial Design Direction

Establish a complete new exterior silhouette before engineering individual removable components.

Stylistic direction:

**1950s American automobile meets atomic-age industrial appliance.**

Desired characteristics:

- Rounded corners and continuous curves.
- Slimmer overall body.
- A lower, wider visual stance.
- Smooth transitions between the display housing and lower chassis.
- Sculpted rather than box-like surfaces.
- Subtle horizontal trim lines reminiscent of automotive beltlines.
- Integrated circular knob bezels.
- Recessed details rather than protruding hardware.
- Carefully controlled surface transitions.
- Optional contrasting trim elements that can be printed separately.

Avoid:
- Sharp, unnecessarily angular corners.
- Excessively thick front fascia.
- Exposed fasteners where they can be concealed.
- Randomly added decorative features.
- A generic rectangular electronics enclosure appearance.

The design should be visually cohesive from every viewing angle, including the sides, rear, bottom, and deployed kickstand.

## 3.2 Slim the Front Fascia

The existing front frame above and around the knobs is too thick.

Redesign this area to be substantially slimmer while maintaining adequate rigidity.

Requirements:

- Reduce unnecessary material around the knobs.
- Integrate the knob surrounds into the overall body styling.
- Avoid large flat vertical surfaces.
- Use curved transitions and sculpted surfaces.
- Maintain sufficient clearance for knob rotation.
- Preserve access to the Etch-A-Sketch controls.
- Ensure the front housing does not interfere with the drawing window.

Do not simply scale down the existing fascia. Rework its cross-section and supporting structure.

## 3.3 Overall Enclosure Proportions

The new enclosure should be slimmer and more rounded than the existing prototype.

Investigate:
- A crowned or gently curved upper housing.
- Rounded side profiles.
- A slimmer lower chassis.
- Integrated feet.
- Concealed structural seams.
- A clean transition between the display housing and the Etch-A-Sketch mounting area.

Structural requirements take priority over cosmetic thinness. Do not weaken motor mounts, clamp structures, or the main chassis to achieve a thinner appearance.

---

# 4. PHASE THREE — REDESIGN THE ETCH-A-SKETCH CLAMPING SYSTEM

This is one of the most important mechanical improvements.

## 4.1 Clamping Objective

The device must capture and securely clamp the Etch-A-Sketch over as much of its available external housing as possible.

The clamping region begins at the **front edge of the Etch-A-Sketch and extends rearward toward the beginning of the drawing window**.

The clamp must stop at the drawing-window boundary.

It must not:
- Cover the screen.
- Intrude into the usable drawing area.
- Interfere with the knobs or their shafts.
- Apply clamping loads to the knob shafts.
- Damage or permanently modify the original Etch-A-Sketch.

The goal is to secure the Etch-A-Sketch as a substantial structural component of the assembly rather than relying on a few small attachment points.

## 4.2 Preferred Structural Concept

Investigate an integrated perimeter clamping collar.

The preferred starting concept consists of:

**Bottom structural plate**
- Supports the front portion of the Etch-A-Sketch.
- Provides a broad, stable bearing surface.
- Includes locating features and structural shoulders.
- Integrates with the lower chassis.

**Side retaining walls**
- Capture the sides of the Etch-A-Sketch housing.
- Prevent lateral movement.
- Provide structural alignment.
- Blend into the exterior enclosure.

**Upper retaining section**
- Closes over the Etch-A-Sketch housing.
- Provides distributed clamping pressure.
- Must not obstruct the screen or controls.
- Should appear as an intentional part of the exterior styling.

**Rear boundary**
- Terminates at the beginning of the drawing-window area.
- Uses a carefully designed stop or shoulder.
- Must not intrude into the drawing window.

The result should resemble an integrated structural collar surrounding the front portion of the original machine.

## 4.3 Locking Mechanism

Investigate a hybrid locking design using:

- Bottom locating plate.
- Side rails or channels.
- Upper locating lip.
- Two or more captive locking mechanisms.

Evaluate these alternatives:

**A. Captive swing hooks**

- Thick printed hooks.
- Metal pivot pins or bolts.
- Captive threaded fasteners.
- Printed hand knobs.
- Controlled clamping force.

**B. Eccentric cam locks**

- Oval or offset rotating cam surfaces.
- Approximately quarter-turn locking action.
- Positive locked and unlocked positions.
- Visually integrated into the side styling.

**C. Sliding rail retention**

- Structural dovetails or guided rails.
- Captive tightening screws.
- Positive mechanical stops.
- No dependence on friction alone.

A hybrid solution is encouraged.

The locking hardware should be:
- Accessible for assembly and removal.
- Resistant to vibration and loosening.
- Strong enough to maintain alignment during motor operation.
- Designed to distribute loads rather than concentrate pressure at a few small points.
- Integrated into the exterior appearance.

Use metal threaded inserts, bolts, or pivot hardware where they materially improve durability.

Do not use the Etch-A-Sketch housing as a surface to be crushed by excessive clamp force. Establish positive locating surfaces and controlled mechanical stops.

## 4.4 Clamp Validation

Design the clamp around measured dimensions of the actual Etch-A-Sketch.

Verify:
- Insertion and removal.
- Repeatable positioning.
- No screen obstruction.
- No knob interference.
- No housing damage.
- No unwanted movement during rapid direction reversals.
- No deformation of the printed chassis under clamp preload.

The Etch-A-Sketch should be removable without dismantling the electronics or motor assemblies.

---

# 5. PHASE FOUR — MOTOR REPOSITIONING AND GEAR REDUCTION

## 5.1 Design Objective

Investigate smaller NEMA 14 stepper motors as an alternative to the current motors.

The purpose is not simply to reduce motor size.

**The primary objective is to move each motor closer to its corresponding Etch-A-Sketch knob, allowing a more favorable gear layout and potentially a higher reduction ratio.**

The smaller motor may provide additional space for:
- Smaller motor pinions.
- Larger knob-side gears.
- Greater gear reduction.
- More compact motor housings.
- A slimmer overall enclosure.

## 5.2 Motor Evaluation

Compare the existing motor against suitable NEMA 14 alternatives.

Evaluate:

- Physical dimensions.
- Mounting-hole pattern.
- Motor depth.
- Shaft diameter and length.
- Holding torque.
- Operating torque at the intended speed.
- Rated current.
- Thermal characteristics.
- Step angle.
- Rotor inertia.
- Available compatible drivers.

Do not select a motor based solely on its nominal holding torque or physical size.

Determine the actual torque requirements of the existing mechanism.

Measure or estimate:
- Normal drawing torque.
- Peak torque during direction reversal.
- Breakaway torque.
- Acceleration requirements.
- Mechanical friction.
- Gear-train losses.

Use these measurements to establish an appropriate safety margin.

## 5.3 Gear-Train Redesign

Recalculate the gear train around the proposed motor positions.

The design should investigate:

- Smaller motor pinions.
- Larger knob-side gears.
- Increased reduction ratios.
- Alternative center distances.
- One-stage versus compound reduction.
- Tooth engagement and backlash.
- Gear strength.
- Print orientation and material considerations.

For a simple gear pair:

Reduction ratio = driven gear tooth count / driving gear tooth count.

For compound stages, calculate the overall ratio as the product of the individual stage ratios.

Analyze how the new ratio affects:

- Effective angular resolution at the Etch-A-Sketch knob.
- Available output torque.
- Maximum drawing speed.
- Reversal response.
- Backlash.
- Motor step frequency.

Do not assume that a larger reduction ratio is automatically better.

The desired result is a balance of:
- Fine control.
- Adequate torque.
- Acceptable drawing speed.
- Low backlash.
- Reliable operation.

Preserve the gear-only transmission. No belts.

Preserve the existing press-fit knob gear interface where possible. Any change to that interface must be justified by measurable mechanical benefits.

## 5.4 Modular Motor Mounts

Design the motor mounting system so that different motor sizes can be tested without redesigning the complete enclosure.

Where practical:
- Separate motor brackets from the main chassis.
- Maintain common mounting references.
- Allow replacement between the current motor and NEMA 14.
- Keep the gear alignment geometry controlled.
- Make motor replacement possible without removing the Etch-A-Sketch clamp.

If NEMA 14 motors cannot meet the required torque or reliability targets, retain the existing motor option.

Do not commit the project to a smaller motor before validating the mechanical performance.

---

# 6. PHASE FIVE — ELECTRONICS, CONNECTORS, AND CABLE ROUTING

All external connections must be deliberately incorporated into the new enclosure.

There must be no front-facing power or USB plugs.

## 6.1 Left-Side Layout

The **left side of the device** must contain:

1. Power on/off button.
2. USB connection immediately adjacent to the power button.

The USB connector must exit through the left side of the enclosure.

The power button and USB connection should be positioned forward of the motors where practical, without interfering with the motor assemblies or clamping mechanism.

The side should have a clean, integrated appearance.

Do not place the USB connector on the front face.

## 6.2 Right-Side Layout

The external barrel-jack power input must exit through the **right side of the device**.

Do not place the power input on the front face.

Provide:
- Connector clearance.
- Plug insertion clearance.
- Cable bend radius.
- Internal strain relief.
- Adequate wall thickness around the connector.
- Access without removing the enclosure.

## 6.3 USB Cable Routing

The existing design does not adequately account for USB routing. This must be corrected as part of the enclosure architecture.

Inspect the actual CYD USB connector position and orientation.

Model:
- USB connector opening.
- Actual plug-body dimensions.
- Insertion and removal clearance.
- Cable exit direction.
- Cable bend radius.
- Internal routing channel.
- Strain relief.
- Cable access for service.

The cable must not:
- Contact moving gears.
- Interfere with motor movement or brackets.
- Be pinched by enclosure sections.
- Interfere with the Etch-A-Sketch clamp.
- Be forced into a sharp bend.
- Place mechanical stress on the CYD USB connector.

Provide a deliberate cable path from the CYD to the left-side opening.

Where necessary, use a removable cable guide or internal strain-relief bracket.

The USB cable must be installable and removable without dismantling the main mechanical assembly.

## 6.4 CYD Connector Clearance

Do not design the enclosure around the nominal dimensions of the CYD alone.

Account for the actual plugs and cables connected to it.

Provide sufficient room for:
- USB cable connection.
- Connector insertion and removal.
- Cable bend radius.
- Finger access.
- SD card insertion and removal.
- Internal wiring.
- Service access.

Create a dedicated connector-clearance envelope in the CAD model.

The CYD should not be pressed tightly against the enclosure merely to achieve a slimmer exterior.

## 6.5 SD Card Access

The SD card opening should be more recessed than in the original prototype.

Requirements:
- Protect the SD card from accidental contact.
- Prevent it from protruding unnecessarily.
- Preserve easy insertion and removal.
- Avoid requiring enclosure disassembly.
- Ensure the recessed opening does not interfere with the card or user's fingers.

A small recessed access pocket or sculpted side opening is preferred.

## 6.6 Preserve Electronics Architecture

Preserve the existing:
- ESP32-2432S028 CYD.
- MCP23017 motor-control architecture.
- Existing motor-driver arrangement.
- Power regulation.
- Firmware functionality.

Do not redesign working electronics unnecessarily.

If the new cable routing requires changes to wiring or PCB placement, document them and make the smallest necessary modifications.

---

# 7. PHASE SIX — KICKSTAND

Add an integrated kickstand that allows the machine to be propped up for display and demonstration.

The preferred starting concept is a wide folding rear support.

Requirements:
- Positive deployed position.
- Positive stowed position.
- Stable support.
- No accidental collapse during use.
- No interference with the USB or power cables.
- No obstruction of service panels or SD access.
- No interference with the motor housings.
- Must be printable using PLA or ABS, with metal hardware permitted where appropriate.

Investigate:
- Wide folding support.
- Printed articulated support.
- Metal-wire-style support using appropriate mechanical pivots.

The deployed stand must support the complete machine without excessive stress on the hinge or mounting points.

The device must remain stable when the knobs are operating.

The kickstand should look integrated into the enclosure, not like an afterthought.

---

# 8. PHASE SEVEN — STRUCTURAL AND ASSEMBLY ENGINEERING

The new design must remain practical to manufacture, assemble, and service.

Requirements:

- Minimize unnecessary part count.
- Avoid unsupported thin walls.
- Use sensible wall thicknesses and structural ribs.
- Avoid excessive material around the front fascia.
- Maintain adequate rigidity around motor mounts.
- Ensure printed gear geometry is manufacturable.
- Account for material shrinkage and print tolerances.
- Use captive hardware where practical.
- Avoid inaccessible nuts and screws.
- Ensure removable panels can be removed without damaging printed features.

Consider using metal fasteners and inserts at high-stress locations.

Do not use metal components where printed parts are sufficient, but do not compromise durability to avoid inexpensive hardware.

Provide:
- Assembly sequence.
- Disassembly sequence.
- Fastener inventory.
- Printed part inventory.
- Recommended print orientation.
- Critical tolerances.
- Areas requiring physical fit testing.

---

# 9. PHASE EIGHT — CAD ORGANIZATION AND IMPLEMENTATION

Keep the CAD architecture maintainable.

Where possible, organize the model into logical assemblies:

1. Main lower chassis.
2. Upper enclosure.
3. Etch-A-Sketch clamping collar.
4. Removable upper clamp section.
5. Left-side connector and switch assembly.
6. Right-side power input assembly.
7. Motor brackets.
8. Gear assemblies.
9. CYD mounting assembly.
10. Cable guides and strain relief.
11. Kickstand.
12. Decorative trim and knob bezels.

Use shared parameters for important dimensions.

Avoid hardcoding the same dimension in multiple unrelated files.

Establish reference geometry for:
- Etch-A-Sketch position.
- Drawing-window boundary.
- Knob shaft locations.
- Motor shaft locations.
- CYD mounting.
- External connector positions.
- Clamp contact surfaces.

The complete assembly should be editable without manually adjusting dozens of unrelated dimensions.

Preserve the original prototype CAD and make the V2 redesign a distinct, clearly identified revision.

Do not overwrite the only known-good version.

---

# 10. PHASE NINE — VALIDATION AND TESTING

The redesign must be validated before being considered complete.

## Mechanical Fit

Verify:
- Etch-A-Sketch fits correctly.
- Clamp engages securely.
- No screen obstruction.
- No knob interference.
- Motor brackets align.
- Gears mesh correctly.
- Enclosure halves close without interference.
- Kickstand deploys and retracts.
- All external connectors are accessible.

## Cable and Connector Validation

Verify:
- USB plug can be inserted and removed.
- USB cable exits on the left next to the power button.
- Barrel-jack power exits on the right.
- No plugs are present on the front face.
- Cables have appropriate bend radii.
- No cable contacts gears or moving parts.
- SD card can be accessed.
- CYD connector clearance is sufficient.

## Motor and Gear Validation

Verify:
- Motor torque is sufficient.
- No missed steps under normal operating load.
- Direction reversals are reliable.
- Gear backlash is acceptable.
- Gear teeth do not skip.
- Motors remain within acceptable operating temperature.
- Drawing speed remains practical.

Compare the NEMA 14 configuration against the existing motor configuration.

## Structural Validation

Verify:
- Clamp maintains alignment.
- No excessive deformation occurs.
- Fasteners remain secure.
- No printed component cracks during normal operation.
- Kickstand remains stable.
- Device does not rock or slide during operation.

## Functional Validation

Run the existing software and drawing workflows.

Confirm that:
- Existing drawing functionality is preserved.
- Motor control remains operational.
- Start/stop functionality remains operational.
- Existing image rendering modes remain available.
- Power switching functions correctly.
- USB connectivity works through the new left-side routing.

Do not claim a physical fit or mechanical test has passed unless it has actually been performed.

Clearly distinguish:
- CAD validation.
- Simulation.
- Printed-part fit testing.
- Physical operational testing.

---

# 11. DEVELOPMENT PROCESS AND DELIVERABLES

Use an audit-first, evidence-driven development process.

Work in the following order:

**Milestone 1 — Existing Design Audit**
- Inspect existing CAD, firmware, and mechanical documentation.
- Establish the current dimensions and baseline.
- Identify missing measurements.

**Milestone 2 — New Industrial Design and Packaging**
- Establish the complete exterior silhouette.
- Establish the main assembly layout.
- Position motors, CYD, connectors, and kickstand.
- Define the Etch-A-Sketch clamping envelope.

**Milestone 3 — Clamp and Structural Design**
- Implement the perimeter clamping collar.
- Implement locating features and locking mechanisms.
- Validate access and clearance.

**Milestone 4 — Motor and Gear Redesign**
- Evaluate NEMA 14 options.
- Recalculate gear ratios.
- Create modular motor mounts.
- Compare performance against the existing configuration.

**Milestone 5 — Electronics and Cable Integration**
- Relocate power switch and USB to the left side.
- Relocate barrel-jack power input to the right side.
- Implement USB routing and strain relief.
- Improve SD access.
- Validate CYD connector clearance.

**Milestone 6 — Kickstand and Exterior Refinement**
- Implement the integrated kickstand.
- Complete rounded exterior surfaces.
- Add intentional trim and detailing.

**Milestone 7 — Final Assembly and Validation**
- Check clearances.
- Validate gear engagement.
- Check assembly and disassembly.
- Run existing software tests.
- Document physical tests still required.

## Required Deliverables

Produce:

1. Updated CAD source files.
2. Complete V2 assembly model.
3. Individual printable component files.
4. Updated mechanical drawings.
5. Exploded assembly view.
6. Assembly and disassembly instructions.
7. Fastener and hardware list.
8. Updated motor and gear calculations.
9. Motor comparison report.
10. USB and power cable routing documentation.
11. Clamp mechanism documentation.
12. Kickstand documentation.
13. Validation report.
14. List of measurements or physical tests still required.

Include clear screenshots or rendered views of:

- Front.
- Rear.
- Left side.
- Right side.
- Top.
- Bottom.
- Three-quarter perspective.
- Etch-A-Sketch clamping interface.
- Clamp cross-section.
- Motor and gear arrangement.
- CYD and cable routing.
- Kickstand deployed and stowed.

---

# 12. IMPORTANT DESIGN DECISIONS — DO NOT CHANGE WITHOUT JUSTIFICATION

The following are explicit design requirements:

| Feature | Required direction |
|---|---|
| Overall appearance | Rounded 1950s atomic-age / automotive styling |
| Front fascia | Slimmer |
| Enclosure | Slimmer and more rounded |
| Etch-A-Sketch attachment | Broad perimeter clamping |
| Clamp extent | Front edge to beginning of drawing window |
| Screen | Must remain completely unobstructed |
| Motors | Investigate NEMA 14 |
| Motor placement | Move closer to knobs where feasible |
| Gear transmission | Gear-only |
| Gear ratio | Optimize for torque and effective resolution |
| Motor mounting | Modular where practical |
| Power button | Left side, forward of motors |
| USB connector | Left side, immediately next to power button |
| USB cable | Routed internally to left-side exit |
| Power input | Right side |
| Front-facing connectors | None |
| SD card | More recessed, accessible |
| CYD | Preserve existing board and allow connector clearance |
| Kickstand | Integrated folding rear support |
| Printed materials | PLA or ABS |
| Permanent Etch-A-Sketch modifications | None |

---

# 13. ENGINEERING PRINCIPLES

Throughout implementation:

- Preserve working behavior.
- Measure before modifying.
- Prefer root-cause solutions over cosmetic workarounds.
- Avoid unnecessary architectural changes.
- Keep mechanical and electrical interfaces explicit.
- Use modularity where it reduces future redesign effort.
- Do not hide unresolved interference behind cosmetic geometry.
- Do not claim physical validation based on CAD alone.
- Maintain a clear distinction between implemented, simulated, and physically verified features.

If a design decision cannot be made confidently without physical measurements, stop and document the required measurement rather than inventing a value.

If a proposed change threatens an existing working capability, identify the risk and provide an alternative.

**The final result should be a coherent V2 product design: a compact, rounded, atomic-age drawing machine with a secure integrated Etch-A-Sketch clamp, optimized motor gearing, clean side-mounted connections, proper cable management, and an integrated display kickstand.**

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
  - evidence: 'objective' [body]; 'wiring' [body]; 'introduce' [body]; 'wiring' [body]; 'Create' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: start the V2 mechanical redesign the owner specified (kept verbatim as docs/PHYSICAL_DESIGN_SPEC_V2.md). This run does Milestone 1, the audit of the existing prototype (hardware/cad_v2/documentation/audit_v1_baseline.md), and the list of measurements required with how to take each (measurements_required.md); then as much of Milestones 2 and 4 as needs no new measurement: motor and gear calculations from verified values, a NEMA 14 comparison from published data framed as candidates, and a V2 parameter / reference-geometry skeleton in hardware/cad_v2/. V1 (hardware/cad/) and its frozen printed parts are not changed; no printable V2 part is exported. Requirement: SOT-MECH-011 (new). Milestones 2-7 wait for the owner's measurements: the request goes to needs-review with that list, not to completed.
Conversational context: Owner pasted the V2 mechanical redesign brief in chat; saved verbatim at tmp/v2-brief.md. Audit first (Milestone 1); later milestones need the owner's measurements.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context

## Follow-up Context

Owner pasted the V2 mechanical redesign brief in chat; saved verbatim at tmp/v2-brief.md. Audit first (Milestone 1); later milestones need the owner's measurements.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000105
- Evidence: pending

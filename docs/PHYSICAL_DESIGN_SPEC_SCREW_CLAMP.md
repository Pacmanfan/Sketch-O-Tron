# Sketch-O-Tron – Mechanical Redesign: Screw-Actuated Clamp Mechanism

## Objective

Redesign the existing Sketch-O-Tron mechanical mounting and retention mechanism to replace the current swinging-arm/lever locking mechanism with a fully 3D-printed screw-actuated clamp.

The existing mechanism has proven too fragile. Several components are too thin and have insufficient structural strength when manufactured in PLA. We are abandoning the lever-based locking approach.

The new design must use a mechanically robust, 3D-printed screw clamp.

**This is a mechanical redesign, not a cosmetic modification.**

The goal is a reliable, repeatable, easy-to-operate clamping system that can withstand repeated installation, removal, tightening, and adjustment without breaking.

## 1. Non-Negotiable Design Requirements

- All mechanical components must be 3D printable.
- Permitted materials: PLA and ABS.
- NO TPU.
- NO metal screws, bolts, threaded inserts, springs, or other metal structural hardware.
- No fragile snap-fit mechanisms for primary structural retention.
- No thin living hinges.
- No small unsupported lever arms.
- No reliance on friction from a small contact area to maintain structural retention.
- All primary clamping forces must be carried through substantial printed structural components.
- The mechanism must be serviceable and replaceable.
- The design must be printable on a conventional FDM printer without exotic supports or specialized processes.

The existing two rear locking positions must be retained.

## 2. New Screw Clamp Architecture

Replace the existing lever assemblies with screw-actuated clamps.

The preferred architecture consists of:

1. A substantial fixed clamp body.
2. A captive, vertically or horizontally oriented threaded screw, depending on the available geometry.
3. An integrated oversized hand knob.
4. A broad pressure pad at the end of the screw.
5. A reinforced opposing contact surface.
6. A positive mechanical stop preventing accidental over-tightening or screw disengagement.

The clamp should apply controlled pressure without requiring excessive hand force.

### Threaded mechanism

Design a coarse-pitch printed thread.

Initial design targets:

- Thread diameter: approximately 10–14 mm.
- Thread pitch: approximately 2–3 mm.
- Generous thread root radius.
- Broad thread engagement.
- Minimum engagement length: approximately 1.5 times the nominal screw diameter, preferably more.
- Rounded thread transitions to reduce stress concentrations.

Use a robust thread profile optimized for FDM printing rather than a fine conventional machine thread.

Consider a modified trapezoidal or buttress-style profile.

The screw must operate smoothly without binding, excessive backlash, or requiring excessive force.

### Hand knob

The knob must be integrated into the printed screw or securely attached through a printed mechanical interface.

Requirements:

- Large enough to turn comfortably with fingers.
- Deep finger grooves or a scalloped perimeter.
- Substantial connection between knob and threaded shaft.
- No thin spokes or delicate projections.
- Easy to grip without tools.

The knob should provide enough mechanical advantage to achieve secure retention without encouraging excessive clamping force.

### Pressure pad

The screw must terminate in a broad pressure pad.

Requirements:

- Larger contact area than the screw shaft.
- Rounded edges to prevent damage to the clamped surface.
- Reinforced connection to the screw.
- Preferably a pivoting or self-aligning printed pad if geometry permits.
- No small ball-and-socket features that introduce fragile necks.

The pad should distribute clamping force rather than concentrate it at a single point.

## 3. Fixed Clamp Body

Redesign the clamp body to eliminate the fragile geometry present in the previous swinging-arm mechanism.

Requirements:

- Thick structural walls.
- Generous fillets at all internal corners.
- Reinforced threaded boss.
- Large load-bearing contact surfaces.
- No narrow necks or unsupported cantilevers.
- Sufficient material around the threaded bore.
- Geometry that minimizes layer-separation forces.

The clamp body must be designed around the actual expected force path.

Do not simply enlarge the existing lever mechanism. Design a new structural arrangement.

## 4. Preserve Existing Mounting Geometry

Maintain the existing Sketch-O-Tron mounting architecture wherever practical.

Important requirements:

- Preserve the combined front and side contact arrangement previously agreed upon.
- Preserve both rear locking positions.
- Maintain the existing swinging-arm mechanism's intended retention function, but replace its fragile locking action entirely.
- Preserve clearance around the Etch A Sketch knobs and screen.
- Do not interfere with the knob-turning mechanisms.
- Maintain the existing enclosure and overall dimensional constraints unless a change is mechanically necessary.

Before changing any mounting dimensions, inspect the existing CAD source and identify the actual contact surfaces and load-bearing geometry.

Do not invent dimensions.

## 5. Mechanical Strength and Printability

Design specifically for FDM printing.

Pay particular attention to:

- Thread orientation.
- Layer adhesion.
- Thread root strength.
- Clamp-body wall thickness.
- Pressure-pad strength.
- Stress concentration around the threaded boss.
- Resistance to repeated tightening cycles.

Prefer orienting the screw and clamp body so that operational forces do not unnecessarily pull apart printed layers.

Use generous fillets and chamfers.

Avoid sharp internal corners.

Avoid long bridges and support-dependent internal geometry.

The threaded components must be printable with reasonable tolerances and should not require extensive post-processing.

Include appropriate clearance between mating printed threads. Make this clearance configurable for PLA and ABS if practical.

## 6. Over-Tightening Protection

The mechanism must not be easy to destroy through normal hand operation.

Implement one or more of the following:

- A positive travel stop.
- A mechanical limit on screw advancement.
- A sufficiently large pressure pad that distributes force.
- A knob geometry that limits excessive torque through reasonable hand ergonomics.

Do not rely on a fragile sacrificial feature.

The screw must remain captive and must not accidentally come completely out during normal operation.

## 7. CAD Deliverables

Update the existing OpenSCAD source files.

Deliver:

1. Updated OpenSCAD source for the new clamp assembly.
2. Separate printable STL files for each component.
3. An assembled mechanical preview.
4. An exploded assembly preview.
5. A cross-sectional view showing the screw, threaded boss, pressure pad, and opposing contact surface.
6. A preview showing both rear clamps installed in their actual positions.
7. A print-orientation recommendation for each component.

Keep the CAD parametric.

Important dimensions such as screw diameter, pitch, engagement length, knob diameter, pressure-pad diameter, and wall thickness should be defined as named parameters.

Avoid duplicating dimensional constants across files.

## 8. Validation

Before declaring the redesign complete:

- Render every component.
- Check for OpenSCAD errors.
- Verify thread engagement and clearances.
- Verify that the screw cannot unintentionally disengage.
- Check the assembled mechanism for interference.
- Verify that both rear clamps can be operated independently.
- Verify that the clamp does not interfere with the front/side contact arrangement.
- Confirm that all components can be printed in PLA or ABS.

If possible, produce a simplified mechanical load analysis identifying the weakest regions.

Do not claim that a mechanism is mechanically validated simply because it renders successfully.

## 9. Implementation Approach

Follow this sequence:

1. Inspect the existing CAD source and current assembly.
2. Identify the existing lever mechanism's mounting points and contact surfaces.
3. Document the existing dimensions that must be preserved.
4. Design the replacement screw clamp.
5. Integrate both rear clamps into the existing assembly.
6. Generate all updated CAD and STL files.
7. Render assembled, exploded, and cross-sectional previews.
8. Run geometry and interference checks.
9. Document any necessary dimensional changes.

Do not modify unrelated Sketch-O-Tron components.

Do not redesign the front/side contact arrangement unless absolutely necessary.

Do not introduce additional hardware or materials.

## 10. Design Philosophy

Prioritize:

1. Mechanical durability.
2. Reliable retention.
3. Ease of operation.
4. Printability.
5. Ease of assembly and maintenance.
6. Appearance.

We would rather have a slightly oversized, robust clamp than an elegant but fragile mechanism.

**The final design must look and feel like a substantial mechanical clamp, not a delicate 3D-printed toy mechanism.**

Do not stop after producing a concept or rendering. Implement the complete replacement in the existing CAD project and provide the actual printable files.

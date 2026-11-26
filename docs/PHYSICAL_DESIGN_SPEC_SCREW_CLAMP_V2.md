# Sketch-O-Tron – Screw Clamp V2: Compact Low-Profile Redesign

## Objective

The current screw clamp design is mechanically promising, but it contains unnecessary bulk and excessive vertical height.

We want to retain the screw-actuated clamping concept while substantially simplifying and slimming the overall assembly.

This is a targeted mechanical redesign of the existing screw clamp. Do not start over with an unrelated mechanism.

The primary objectives are:

1. Reduce the overall height and bulk of the clamp.
2. Reduce the height of the threaded nut housing.
3. Eliminate the bottom L-shaped structural block entirely.
4. Replace the L-shaped block with a compact removable pressure foot that clips directly onto the bottom of the screw.
5. Have the new pressure foot contact and clamp directly against the Etch A Sketch case.

The resulting assembly should be compact, strong, simple, and easy to print.

All components must remain 3D printable in PLA or ABS. No TPU and no metal hardware.

---

## 1. Reduce Top Riser Height

The existing top riser block is unnecessarily tall.

Redesign it to be substantially shorter.

Requirements:

- Reduce the vertical height as much as mechanically possible.
- Preserve the necessary structural connection to the mounting assembly.
- Maintain sufficient clearance for the screw and hand knob.
- Eliminate excess material that does not contribute to structural strength.
- Avoid unnecessary vertical extensions.
- Preserve the existing horizontal positioning and mounting geometry.

The riser should provide only the height necessary to position the screw correctly.

Do not retain excess height simply because it exists in the current CAD design.

**Target: Achieve a noticeably lower-profile assembly.**

---

## 2. Reduce Threaded Nut Housing

The current threaded section, which acts as the nut for the adjustment screw, is much taller than necessary.

Reduce its height substantially.

Initial target:

- Approximately 25% of the current threaded housing height.

However, this is a target rather than an absolute requirement.

The developer must calculate or evaluate the minimum practical thread engagement based on:

- Screw diameter.
- Thread pitch.
- Material.
- Printing orientation.
- Expected clamping force.
- Repeated tightening and loosening cycles.

Requirements:

- Maintain adequate thread engagement.
- Preserve enough material around the threaded bore.
- Avoid cracking or splitting the housing.
- Maintain smooth screw operation.
- Retain the existing screw diameter unless a change is justified.

The new nut housing should be compact and integrated into the shortened riser structure.

Do not compensate for reduced housing height by introducing unnecessary external reinforcement.

---

## 3. Eliminate the Bottom L-Shaped Block

The current design has an L-shaped block at the bottom of the screw assembly.

Remove this component entirely.

It is unnecessarily bulky and introduces an additional structural element that we no longer need.

Do not simply shrink the L-shaped block.

Remove it from the design and eliminate its associated geometry and mounting interfaces where they are no longer needed.

The screw should extend directly toward the case.

---

## 4. New Clip-On Pressure Foot

Replace the L-shaped block with a compact pressure foot that attaches directly to the bottom end of the screw.

This is a central feature of the redesign.

### Concept

The screw terminates in a small attachment interface.

A separate 3D-printed pressure foot clips onto this interface.

The pressure foot becomes the actual contact surface against the Etch A Sketch case.

The screw transfers clamping force directly through the pressure foot to the case.

There should be no intervening L-shaped bracket, arm, or support block.

### Attachment mechanism

Design a mechanically secure, removable clip-on connection.

Consider:

- A snap-over collar.
- A captive socket.
- A keyed clip interface.
- A printed retaining lip.
- A shallow mushroom-head attachment on the screw with a matching pressure-foot socket.

The preferred design is a captive connection that allows the pressure foot to be removed and replaced without disassembling the entire clamp.

Important:

- Do not use fragile thin snap tabs.
- Avoid sharp internal corners.
- Provide adequate material around the attachment interface.
- Account for PLA and ABS dimensional tolerances.
- Ensure the foot cannot accidentally detach during normal operation.

The attachment must be strong enough to withstand repeated clamping cycles.

### Pressure foot geometry

The pressure foot should:

- Be compact.
- Have a broad, flat contact surface.
- Have rounded contact edges.
- Distribute clamping pressure across the case.
- Avoid scratching or damaging the case.
- Remain securely attached during screw operation.

If practical, use a shallow self-aligning or pivoting interface so the pressure foot can sit flat against the case even if the screw is not perfectly perpendicular to the contact surface.

Do not make the pressure foot unnecessarily large or complicated.

---

## 5. Direct Clamping Against the Case

The new assembly must operate as follows:

1. The screw is rotated through the shortened threaded nut housing.
2. The screw advances toward the case.
3. The clip-on pressure foot contacts the case directly.
4. Continued adjustment applies clamping force.
5. The pressure foot distributes that force across its contact surface.

The pressure foot must be positioned to contact the intended case surface directly.

Preserve the existing clamping location and overall mounting arrangement.

Do not introduce new contact points that could interfere with the existing combined front and side contact geometry.

---

## 6. Preserve Existing Mechanical Architecture

Do not disturb unrelated Sketch-O-Tron components.

Preserve:

- The two rear clamp positions.
- Existing mounting locations.
- The combined front and side contact arrangement.
- Existing Etch A Sketch clearance.
- Existing knob-turning mechanisms.
- Existing enclosure dimensions wherever possible.

Both rear clamps must continue to operate independently.

If the redesigned clamp requires minor positional adjustments, document the changes and explain why they are necessary.

---

## 7. Structural and Printability Requirements

The compact design must remain mechanically robust.

Pay particular attention to:

- Reduced thread engagement.
- Stress concentration around the nut housing.
- Screw-to-pressure-foot attachment strength.
- Layer orientation.
- Pressure-foot retention.
- Clamp-body bending.
- Repeated tightening cycles.

Use generous fillets and appropriate wall thickness.

Avoid thin unsupported sections.

The clip-on foot must be designed around FDM manufacturing tolerances.

Provide configurable clearance parameters for PLA and ABS.

Do not sacrifice structural reliability simply to achieve the smallest possible dimensions.

---

## 8. Parametric CAD Requirements

Update the existing OpenSCAD source.

Create named parameters for:

- Riser height.
- Nut housing height.
- Screw diameter.
- Thread pitch.
- Thread engagement length.
- Pressure-foot dimensions.
- Pressure-foot attachment dimensions.
- Clip retention geometry.
- Material clearances.

Avoid duplicated hardcoded dimensions.

The existing design should remain easy to adjust.

---

## 9. Required Deliverables

Generate:

1. Updated OpenSCAD source files.
2. Updated STL files for all modified components.
3. Assembled preview of the compact clamp.
4. Exploded view showing the screw and removable pressure foot.
5. Cross-sectional view showing thread engagement and pressure-foot attachment.
6. Full assembly preview showing both rear clamps installed.
7. Print orientation recommendations.
8. A short comparison of the original and redesigned dimensions.

Include the previous design dimensions and new dimensions wherever possible so we can quantify the reduction in bulk.

---

## 10. Validation

Before considering the redesign complete:

- Verify that the screw turns freely.
- Verify adequate thread engagement.
- Verify that the pressure foot attaches securely.
- Verify that the pressure foot cannot accidentally detach under normal operation.
- Verify that the pressure foot contacts the case directly.
- Verify that the old L-shaped block has been completely removed.
- Verify that both rear clamps fit their original positions.
- Verify that the new assembly does not interfere with other components.
- Render every modified component.
- Check for OpenSCAD errors.
- Verify that all components remain printable in PLA or ABS.

Do not claim mechanical validation based solely on successful CAD rendering.

---

## 11. Design Philosophy

The new design should be:

- Lower profile.
- Slimmer.
- Mechanically simpler.
- Less material intensive.
- Easier to print.
- Easier to assemble.
- Easier to maintain.

We want to eliminate unnecessary structural bulk while retaining strength where it matters.

**The guiding principle: The screw should do the clamping, and the clip-on pressure foot should make direct contact with the case. Nothing else should be in the way.**

Implement the complete CAD redesign rather than producing only a concept or visual mockup.

Do not modify unrelated components or redesign the overall Sketch-O-Tron assembly.

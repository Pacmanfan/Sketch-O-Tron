# SKETCH-O-TRON — GUI UX AUDIT AND KIOSK-FIRST REDESIGN ASSESSMENT

## Mission

Conduct a comprehensive audit of the existing Sketch-O-Tron graphical user interface and recommend a transition to a kiosk-first, appliance-style user experience.

The existing GUI is visually attractive. Do not mistake this assignment for a request to replace its visual identity or discard its capabilities.

The problem is information architecture and interaction complexity.

The current interface exposes too many technical features and choices to ordinary users.

We want a simple default experience that guides users through creating a drawing while preserving all existing advanced functionality.

## 1. Audit the existing implementation

Inspect the actual source code, screens, navigation, widgets, state management, rendering pipeline and existing features.

Document:

- Every existing screen.
- Every navigation destination.
- All visible controls and settings.
- All rendering algorithms and parameters.
- Image selection and import workflows.
- Wi-Fi upload functionality.
- Preview and conversion workflow.
- Drawing preparation and execution.
- Manual motor controls.
- Calibration and diagnostic functionality.
- Settings and configuration persistence.
- Existing interactions that can be simplified or consolidated.

Identify:
- Features that ordinary users should not encounter.
- Duplicate functionality.
- Excessive navigation depth.
- Unnecessary configuration steps.
- Confusing terminology.
- Controls that could become contextual.
- Opportunities to automate technical decisions.

Do not modify code during the audit.

## 2. Evaluate the proposed kiosk architecture

The new default workflow should have three primary stages.

### Stage 1: Choose an image

Offer two obvious choices:

1. Built-in artwork library.
2. Upload an image using the optional Wi-Fi interface.

Make image selection visual rather than text-heavy.

Use large artwork thumbnails.

Provide a clear selected-image state.

Keep image storage and processing independent of the presentation layer.

### Stage 2: Customize the artwork

The selected image becomes the primary interaction surface.

Tapping the image cycles through the available rendering styles.

Each tap should:
- Select the next rendering style.
- Generate or retrieve an updated preview.
- Update the contextual settings panel.
- Clearly indicate the selected rendering style.

The right-hand panel displays settings relevant to the currently selected style.

For example:

Floyd–Steinberg:
- Detail
- Contrast
- Brightness
- Threshold or tonal controls as supported

Bayer:
- Pattern density
- Matrix selection
- Contrast

Halftone:
- Dot size
- Density
- Contrast

Stippling:
- Dot density
- Distribution
- Detail

Crosshatching:
- Line density
- Angle
- Direction
- Shading intensity

Contour:
- Edge sensitivity
- Line density
- Detail

Raster:
- Resolution
- Line spacing
- Scan direction

Continuous line:
- Path complexity
- Detail
- Simplification

Sketch:
- Stroke density
- Shading
- Detail

Outline and shading:
- Outline sensitivity
- Shading intensity
- Detail

These are illustrative contextual controls. Inspect the actual implementation and use supported parameters rather than inventing settings.

The default interface should offer sensible presets and avoid exposing raw algorithm parameters unless necessary.

### Stage 3: Draw

Provide a straightforward drawing preparation and execution screen.

Show:
- Final artwork preview.
- Drawing area and fit.
- Start drawing.
- Pause/resume.
- Stop.
- Drawing progress.
- Estimated completion time only if a reliable estimate exists.

Hide technical motor and path controls from the default experience.

## 3. Advanced functionality

Recommend a clean Advanced interface accessible through a discreet settings/advanced entry point.

It must preserve access to:

- All rendering algorithms.
- All available rendering parameters.
- Image manipulation.
- Path optimization.
- Drawing configuration.
- Manual jogging.
- Motor configuration.
- Calibration.
- Diagnostics.
- System settings.
- Wi-Fi configuration and upload management.

Advanced functionality must not leak into the default kiosk workflow.

Do not create two separate implementations of the same rendering functionality.

The kiosk and advanced interfaces must share the same underlying application services and state.

## 4. Technical considerations

Audit the existing CYD hardware constraints.

The display has limited screen area, and touch targets must be appropriate for physical touchscreen interaction.

Evaluate:
- Screen dimensions and orientation.
- Touch responsiveness.
- Memory consumption.
- Image preview generation costs.
- Rendering latency.
- Background processing.
- UI responsiveness.
- State persistence.
- Offline operation.

The machine must remain fully functional without Wi-Fi.

Wi-Fi is optional and primarily supports image uploads and advanced management.

## 5. Deliverables

Produce a detailed audit report containing:

1. Current GUI inventory.
2. Existing navigation map.
3. Current feature exposure assessment.
4. Proposed kiosk navigation architecture.
5. Proposed screen-by-screen layout.
6. Contextual rendering controls matrix.
7. Advanced functionality preservation matrix.
8. Recommended interaction model.
9. Identified technical risks.
10. Proposed implementation sequence.
11. Regression testing plan.

Include concrete recommendations tied to actual source files and existing implementations.

## 6. Constraints

- Do not delete existing capabilities.
- Do not rewrite working rendering algorithms.
- Do not change motor-control behavior.
- Do not break offline operation.
- Do not require Wi-Fi for normal use.
- Do not introduce unnecessary new dependencies.
- Preserve the existing visual identity where possible.
- Avoid duplicating application state or processing logic.

## Final objective

Transform Sketch-O-Tron from a feature-heavy technical interface into a simple, welcoming, dedicated drawing appliance.

An ordinary user should be able to operate it without understanding the underlying engineering.

An advanced user should still be able to access every existing capability.

Finish the audit with your recommended implementation plan and identify the exact source files that will need modification.

Do not begin implementation until the audit and recommendations have been presented.

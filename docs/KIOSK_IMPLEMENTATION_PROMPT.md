# IMPLEMENTATION PROMPT — SKETCH-O-TRON KIOSK EXPERIENCE
## Picture → Style → Draw
### Comprehensive UX Correction, Architecture, Core Implementation, and Device-Ready Verification

**Project:** Sketch-O-Tron  
**Reference audit:** `docs/ux/KIOSK_UX_AUDIT.md`  
**Audit request:** `REQ-CHAT-20261128-003`  
**Audit work:** `WORK-000036`  
**Audit commit:** `c58b128`

---

# 1. MISSION

Implement the complete kiosk-first touchscreen experience for Sketch-O-Tron.

The existing touchscreen interface is technically capable but exposes too much complexity to ordinary users. It behaves like an engineering workshop console rather than a finished appliance.

We are changing the default user experience to a simple, visually driven, three-stage interaction:

1. **PICTURE** — Choose artwork.
2. **STYLE** — Explore rendering treatments and adjust a few intuitive controls.
3. **DRAW** — Confirm the drawing area, prepare the physical screen, and start.

The kiosk must feel like a dedicated drawing appliance. A person unfamiliar with image processing, rendering algorithms, motor control, or coordinate systems should be able to operate it without instruction.

The existing Advanced interface must remain available, fully functional, and capable of everything it can do today.

This is a presentation and workflow transformation, not a replacement of the existing image-processing, path-planning, application, storage, or motion architecture.

**The implementation must preserve the existing engineering foundation.**

Do not stop after producing an implementation plan or design document. Complete the implementation, tests, simulator verification, firmware build, and documentation.

---

# 2. OWNER-APPROVED PRODUCT DECISIONS

These decisions are authoritative. Do not reopen them for approval.

| Decision | Required behavior |
|---|---|
| Startup experience | Kiosk mode by default |
| First-time startup | Existing setup wizard, then kiosk |
| Default rendering looks | Eight curated looks |
| Rendering look order | Photo, Pattern, Halftone, One line, Crosshatch, Line art, Sketch, Outline + shading |
| Advanced access | Hold gear icon for 2 seconds |
| Advanced PIN | None |
| Return to kiosk | Simple mode action in Advanced |
| Settings | Persistent option to start in Simple mode |
| Job retention | Automatically manage kiosk-generated jobs so the job limit never blocks a kiosk drawing |
| Existing Advanced functionality | Preserve completely |
| Network requirement | None for normal operation |
| Upload | Optional, through existing device Wi-Fi upload system |

The default operating mode is kiosk. Advanced mode is an intentional secondary experience.

Do not introduce a startup mode-selection screen.

---

# 3. FIRST: RECONCILE THE AUDIT BEFORE CODING

Use `docs/ux/KIOSK_UX_AUDIT.md` as the starting point.

The audit is strong, but it contains several inconsistencies that must be corrected in the implementation specification.

Create or update the implementation specification as:

`docs/ux/KIOSK_UX_AUDIT_SPEC.md`

This document becomes the authoritative implementation specification for the kiosk.

Preserve `docs/SOFTWARE_SPEC.md` verbatim. Do not silently rewrite the project's foundational software specification.

## 3.1 Resolve the touch-target inconsistency

The audit specifies:

- 46 px minimum touch target.
- 48 px primary actions.
- 4 px minimum separation.

However, its proposed Cancel control is only 40 px high, and one section allows smaller targets.

Correct this.

Hard acceptance requirements:

- Every actionable kiosk control must be at least 46 px high.
- Primary actions must be at least 48 px high.
- Primary actions must be at least 154 px wide.
- Minimum 4 px separation between independent targets.
- No exceptions for Cancel, secondary actions, or navigation.
- Noninteractive visual indicators do not count as targets.

## 3.2 Resolve the interactive-target-count inconsistency

The Style screen must accommodate:

- One large interactive preview.
- Up to three contextual adjustment controls.
- Back.
- Next.

That is potentially six interactive regions.

The audit's five-target limit must not cause controls to be removed or made difficult to use.

Treat the five-target limit as a design preference, not a hard constraint. The actual hard requirements are usable target sizes, adequate spacing, clear hierarchy, and no overlapping touch regions.

## 3.3 Resolve the upload/Wi-Fi contradiction

The audit automatically transitions to Style when an upload arrives, but also requires a Done button to turn Wi-Fi off.

These behaviors conflict.

Implement the following exact interaction:

1. User selects From Phone.
2. Device enables its existing Wi-Fi access point.
3. Device displays its actual SSID and network address.
4. User uploads an image using the existing browser upload functionality.
5. Device detects the new artwork.
6. Phone screen displays a clear Picture Received confirmation.
7. User presses Continue.
8. Device disables Wi-Fi.
9. Device confirms that Wi-Fi is off before beginning full-resolution style processing.
10. Device selects the newly uploaded image and transitions to Style.

The screen must also have a Back/Cancel action that disables Wi-Fi before returning to Picture.

If upload fails, show an understandable explanation and a way to retry or cancel.

Never leave Wi-Fi enabled accidentally after leaving the upload screen.

If the user navigates away unexpectedly, ensure kiosk-managed upload mode is cleaned up safely.

Do not change the existing upload API or browser protocol.

## 3.4 Resolve start-point and erase sequencing

The mechanical sequence is mandatory:

1. Return the stylus to the drawing start point, if required.
2. Confirm the physical screen has been shaken/erased.
3. Start drawing.

Returning to the start point moves the stylus while it remains in contact with the screen. This may create a line across the screen.

Therefore, the erase acknowledgement must come AFTER returning to the start point.

The device cannot physically detect whether the user has erased the screen. The acknowledgement is an operator confirmation, not a hardware measurement.

Never imply that the machine has verified a clean screen.

## 3.5 Resolve retention requirements

The 64-job limit must never block normal kiosk operation.

However, automatic retention must never destroy protected Advanced jobs.

Establish a deterministic policy:

- Kiosk-generated jobs are explicitly identifiable as kiosk-managed.
- Repeated kiosk drawings for the same artwork replace the previous managed job where appropriate.
- Old kiosk-managed jobs may be pruned according to a documented retention policy.
- Advanced-created jobs are protected.
- Favorited jobs are protected.
- Jobs explicitly protected by existing user actions are protected.
- Deletion must be deterministic and testable.
- The system must never silently delete a protected job.
- If capacity cannot be recovered safely, report the problem rather than deleting protected data.

Do not alter the serialized job format unless absolutely necessary. Prefer existing metadata or a narrowly scoped compatible extension. Document and test any required format change.

## 3.6 Resolve look-control and presentation inconsistencies

The default Style screen contains:

- The tappable preview, which advances the rendering look.
- A universal Detail control.
- Up to two look-specific controls.
- Back and Next.

Controls must remain consistently positioned and visually recognizable.

Some looks need only two contextual controls. Do not invent a third control simply to fill space.

The eight-look sequence must be fixed in the default kiosk experience.

The Advanced interface retains all existing algorithms, styles, parameters, and profiles.

---

# 4. ARCHITECTURAL REQUIREMENTS

Implement a new kiosk presentation layer that uses the existing Application and processing services.

Expected new files:

- `ui/cyd/ui_kiosk.cpp`
- `core/image/looks.h`
- `core/image/looks.cpp`
- `tests/unit/test_looks.cpp`

Modify existing files only as necessary:

- `ui/cyd/ui.h`
- `ui/cyd/ui.cpp`
- `ui/cyd/ui_settings.cpp`
- `core/configuration/settings.h`
- `core/configuration/settings.cpp`
- `core/application/app.h`
- `core/application/app.cpp`
- `core/storage/library.h`
- `core/storage/library.cpp`, if required
- Relevant simulator and test files.

Use the project's existing build-system conventions. Do not modify CMake or PlatformIO configuration merely to register files if the existing build system discovers them automatically.

## 4.1 One application, two presentations

The kiosk and Advanced modes must share:

- One Application instance.
- One artwork library.
- One active workspace.
- One rendering settings model.
- One image conversion pipeline.
- One path planner.
- One job library.
- One motion-control service.
- One position/origin system.
- One network service.
- One set of authoritative readiness checks.

The kiosk must not create parallel implementations of these services.

All kiosk actions must go through existing Application methods or narrowly scoped new application-level methods.

Examples include:

- `selectArtwork()`
- `setWorkingSettings()`
- `startProcessing()`
- `cancelProcessing()`
- `jog()`
- `setOrigin()`
- `goToOrigin()`
- `startDrawing()`
- `pauseDrawing()`
- `resumeDrawing()`
- `stopDrawing()`
- `setNetworkEnabled()`

Verify the actual signatures before use.

Do not duplicate business logic in UI code.

## 4.2 Preserve Advanced mode

The existing 14 touchscreen screens must remain accessible and functional:

1. Main
2. Browser
3. Detail
4. Convert
5. Params
6. Prepare
7. Manual
8. Drawing
9. Jobs
10. Import
11. Settings
12. SettingsPage
13. Diagnostics
14. Wizard

Do not remove controls, parameters, algorithms, profiles, or storage operations.

Do not redesign the Advanced interface as part of the core kiosk implementation.

Advanced mode must be reachable by holding the gear icon for two seconds from any kiosk screen, subject to safe drawing-state restrictions.

The gear must have:

- A recognizable but discreet visual treatment.
- A genuine two-second hold requirement.
- No action on a short tap.
- No accidental triggering during ordinary touchscreen use.

The Advanced Main screen must have an obvious Simple mode action.

System settings must include a persistent Start in Simple Mode option.

During an active drawing, switching presentation modes must not interrupt or alter motion execution. The drawing screen remains authoritative until the drawing is safely paused or stopped according to existing rules.

---

# 5. STARTUP AND MODE PERSISTENCE

Add:

`SystemSettings.kiosk`

Default: `true`.

Required behavior:

- First startup still uses the existing setup wizard.
- Wizard completion routes to Kiosk when kiosk mode is enabled.
- Subsequent boots enter Kiosk by default.
- If kiosk mode is disabled in System settings, subsequent boots enter Advanced Main.
- Entering Advanced manually does not automatically change the persistent startup preference.
- Choosing Simple mode returns to Kiosk.
- Existing settings files without the new key must continue to load correctly.
- Invalid settings must follow existing configuration-validation behavior.

The audit indicates that the existing settings reader supports missing keys with defaults. Verify this rather than assuming it.

Add tests for:

1. New settings default.
2. Settings serialization and deserialization.
3. Old settings files without the new key.
4. Invalid kiosk values.
5. Startup routing.
6. Wizard completion routing.
7. Changing the startup preference.

Only bump the settings version if the existing compatibility mechanism requires it.

---

# 6. RENDERING LOOK LIBRARY

Create a presentation-independent look library in:

`core/image/looks.h`
`core/image/looks.cpp`

The look library describes user-facing rendering treatments using existing algorithms, drawing styles, presets, and parameter values.

It must not implement image conversion.

It must not contain LVGL code.

It must not duplicate the existing parameter table.

## 6.1 Eight required looks

Implement this exact order:

| Index | User-facing name | Algorithm | Drawing style |
|---|---|---|---|
| 0 | Photo | Floyd-Steinberg | Raster |
| 1 | Pattern | Bayer | Raster |
| 2 | Halftone | Halftone | Connected |
| 3 | One line | Stippling | Connected |
| 4 | Crosshatch | Grayscale | Crosshatch |
| 5 | Line art | Contour | Outline |
| 6 | Sketch | Contour | Sketch |
| 7 | Outline + shading | Grayscale | Outline + shading |

Use the existing preset definitions identified in the audit wherever appropriate.

For new look presets, use existing parameter structures and values only.

Do not invent algorithms.

Do not alter the rendering engine.

## 6.2 Contextual controls

Implement the following proposed controls, verifying every parameter identifier, valid range, compatibility, and preset value against the actual source.

### Photo

- Contrast: Soft 0 / Normal 10 / Strong 30.
- Lines: Wide 4 / Normal 3 / Fine 2.

### Pattern

- Pattern: Coarse 2×2 / Medium 4×4 / Fine 8×8.
- Contrast: Soft 0 / Normal 10 / Strong 30.

### Halftone

- Dots: Large 8 / Medium 5 / Small 3.
- Dot size: Small 70 / Normal 100 / Large 130%.

### One line

- Points: Few 20 / Normal 40 / Many 70%.
- Spread: Tonal / Even.

### Crosshatch

- Layers: 2 / 3 / 4.
- Lines: Wide 6 / Normal 4 / Close 3.

### Line art

- Edges: Few 40 / Normal 28 / Many 16.
- Smooth: Off 0 / Normal 1 / Strong 3.

### Sketch

- Strokes: 1 / 2 / 3.
- Shading: None 0 / Light 30 / Dark 60%.

### Outline + shading

- Outline: Few 50 / Normal 70 / Many 90%.
- Shading: Light 30 / Normal 50 / Dark 70%.

The middle value of each control must match the associated preset's intended baseline.

If a proposed value is incompatible with the actual parameter range or parameter semantics, do not silently substitute an unrelated parameter. Document the discrepancy and choose the nearest valid value supported by the existing implementation.

All controls must be data-driven.

## 6.3 Universal Detail control

Every look has one universal Detail control:

| Display name | Detail level | Expected working width |
|---|---:|---:|
| Low | 3 | 112 px |
| Normal | 4 | 136 px |
| High | 5 | 160 px |

Verify these values against `ResourceLimits::embedded()` and actual processing behavior.

The kiosk must never offer levels 6–10 when they provide no additional device resolution.

When Wi-Fi is active, the actual working-width cap is lower. The UI must explain the limitation honestly.

High is the initial Detail selection unless the existing artwork has a deliberately saved compatible preference.

Do not silently change an existing Advanced user's conversion settings when switching modes.

## 6.4 Preserve artwork framing

Changing looks must preserve the artwork's existing framing and image adjustments:

- Crop.
- Rotation.
- Scale.
- Brightness.
- Invert.
- Other compatible image-level adjustments.

Applying a look must not reset these values.

Implement a carefully tested `applyLook()` operation that changes only the intended look-specific parameters and preserves the remaining workspace state.

## 6.5 Validate the look library

Before finalizing values, run the image-regression tool:

`sketch-o-tron-sim convert`

Use all four built-in samples:

- Sphere.
- Mountains.
- Rings.
- Sketch-O-Tron.

Check every look and its control extremes.

Inspect actual generated paths, not just grayscale conversion images.

Record any treatments that do not produce meaningfully different results.

The eight looks must be visually distinguishable enough to justify their presence.

If two treatments are effectively indistinguishable because of existing engine limitations, document that fact. Do not modify the engine to force differentiation within this task.

---

# 7. KIOSK USER INTERFACE

Implement the kiosk screens in:

`ui/cyd/ui_kiosk.cpp`

The physical display is 320 × 240 landscape.

Use the existing LVGL 9.2 implementation, fonts, theme, and drawing conventions.

Use the existing graphite-and-amber visual identity.

The kiosk should look intentional, polished, and appliance-like.

Do not introduce new fonts or external UI dependencies.

## 7.1 Shared kiosk navigation

Use a compact three-stage indicator:

`1 Picture · 2 Style · 3 Draw`

Visual behavior:

- Current stage highlighted in amber.
- Completed stages display a checkmark.
- Future stages appear subdued.
- Gear icon remains discreetly available for the two-second Advanced hold.
- The stage indicator must not interfere with touch targets.

Use consistent navigation:

- Back always bottom-left.
- Primary Next/Start always bottom-right.
- Primary action uses amber.
- Notices appear in the content area, never over the header or controls.

Avoid menus, keyboards, pagers, technical terminology, and numeric steppers in the default kiosk workflow.

## 7.2 Stage 1 — Picture

Purpose: choose the artwork.

Display:

- One large artwork preview.
- Previous and Next arrows.
- Artwork name.
- Position indicator, e.g. 2 / 5.
- From Phone button when networking is supported.
- Next: Style.

Behavior:

- Previous/Next cycles through available artwork.
- Wrap around at the ends.
- Newest artwork first.
- Include built-in and user-uploaded artwork.
- Selecting a picture must update the shared Application workspace.
- The currently selected workspace artwork should be visually identifiable.
- Tapping the main preview may advance to the next picture, but must not create an accidental selection/start action.
- Preserve Advanced artwork management and filters.

Use the stored full-resolution artwork for the large preview, not the 64 × 48 thumbnail.

Load one image at a time. Release unnecessary buffers when changing stages.

If the artwork library is empty, show an understandable empty state and a way to access the built-in samples or upload workflow.

## 7.3 Stage 1b — From Phone

Purpose: upload an image using the existing Wi-Fi access point and browser.

Display:

- Actual network name.
- Actual device address.
- Waiting/receiving status.
- Picture Received confirmation.
- Continue.
- Back/Cancel.

Do not hardcode an example address.

Use existing network status and upload revision information.

Follow the exact Wi-Fi cleanup sequence defined in section 3.3.

The upload workflow must not require Internet access.

Do not add a new API route or redesign the phone browser interface in this implementation.

A future phone-friendly landing page may be considered separately.

## 7.4 Stage 2 — Style

This is the centerpiece of the kiosk experience.

Display:

- Large actual drawing preview.
- Current look name.
- Visual look-position indicator.
- Universal Detail control.
- Up to two contextual controls.
- Back: Picture.
- Next: Draw.

Interaction:

**Tap the preview to advance to the next rendering look.**

The preview must show the actual planned drawing path, not a misleading toned source image.

Each contextual control cycles through its predefined values when tapped.

Controls should display both the friendly label and current value.

Use consistent placement across all eight looks.

The preview itself must be a genuine interactive target. Ensure the preview's touch region does not overlap the adjacent controls.

### Processing behavior

When the user changes a look or control:

1. Update the shared working settings.
2. Cancel obsolete processing if necessary.
3. Start background processing through the existing Application pipeline.
4. Immediately display the selected look name and processing indication.
5. Keep the previous valid preview visible until the new result is ready.
6. Replace it with the newly generated actual path preview.
7. Handle cancellation, processing errors, and stale results safely.

Never block the UI thread.

Prevent an older processing result from replacing a newer selection.

Do not start duplicate conversions unnecessarily.

When the user presses Next: Draw, ensure the current settings and path are fully processed and valid before advancing.

### Preview performance

The audit identifies:

- Existing preview buffer: 168 × 120 L8.
- Conversion: approximately 0.45–0.61 seconds.
- Conversion plus path generation: approximately 1–5 seconds.
- Limited available heap.
- Smaller working width when Wi-Fi is active.

Reuse the existing preview buffer.

Do not add a large persistent image cache.

Release the Stage 1 full-size preview buffer when entering processing.

Measure actual performance rather than assuming the simulator represents the physical device.

---

# 8. STAGE 3 — DRAW

Purpose: make the machine ready and begin drawing.

Display:

- Final actual path preview.
- Drawing-area boundary.
- Fit status.
- Start point status.
- Erase acknowledgement.
- Estimated time only when reliable.
- Start Drawing.
- Back: Style.

The user should not see:

- Job identifiers.
- Movement counts.
- Internal units.
- Path simplification values.
- Origin terminology.
- Algorithm names.
- Motor counters.

Translate technical state into plain language.

Examples:

| Internal condition | Kiosk wording |
|---|---|
| Within travel limits | Fits the drawing area |
| Exceeds travel limits | Too big for the drawing area |
| Origin invalid | Set the start point |
| Stylus not at origin | Return to start |
| Not ready | Explain the specific action needed |

## 8.1 Start-point workflow

Only show this step when required by the existing position/readiness state.

Do not duplicate or weaken `startBlocker()`.

The kiosk must use the same authoritative readiness checks as Advanced mode.

Start point screen:

- Four large directional buttons.
- Tap = one validated 10-unit jog.
- Hold = repeated validated jogging while held.
- Stop button.
- Start Here.
- Cancel.

Use the existing motion APIs and safety checks.

The illustration should show the drawing origin at the top-left, with Y increasing downwards.

Do not invent a new origin model.

If the machine has no valid position or is uncalibrated, explain the limitation accurately.

## 8.2 Erase acknowledgement

After the start point has been established:

Display a simple visual instruction to shake/erase the physical Etch A Sketch screen.

The user explicitly acknowledges completion.

This acknowledgement is guidance only.

Never imply that the machine has detected or verified erasure.

If the user returns to change the start point, invalidate the previous erase acknowledgement because the stylus may have drawn a new line.

## 8.3 Fit validation

Use the existing travel-fit calculation.

If the path does not fit:

- Explain why in plain language.
- Offer an appropriate corrective action.
- Do not start a drawing that the existing readiness system would reject.

Do not silently scale or distort the image unless an existing explicit operation performs that behavior.

## 8.4 Time estimates

Show an approximate duration only when the estimate is meaningful.

Allowed:

- Simulated motors using the established simulation model.
- Real motors with valid calibration.

Do not display a fabricated or misleading estimate with uncalibrated real hardware.

When unreliable, omit the estimate rather than displaying zero or a guessed duration.

## 8.5 Start

Start Drawing must call the existing authoritative drawing operation.

It must not bypass:

- `startBlocker()`.
- `makeReady()`.
- Job persistence.
- Travel validation.
- Motion initialization.
- Position checks.
- Existing safety behavior.

Disable Start while readiness checks fail and display the reason in understandable language.

---

# 9. DRAWING SCREEN

During active drawing, the kiosk is locked to the Drawing presentation.

Display:

- Actual planned path or appropriate drawing preview.
- Progress percentage.
- Progress bar.
- Current state.
- Approximate remaining time only when reliable.
- Pause/Resume.
- Stop.

Use the existing drawing operations.

Stop must retain the existing confirmation behavior:

"The drawing ends here and cannot be continued."

Do not invent resume-after-power-loss functionality.

If the machine restarts during a drawing:

- Detect the interrupted state using the existing startup logic.
- Never resume automatically.
- Show an explanation.
- Require the user to establish the start point again.
- Require a fresh erase acknowledgement.

## 9.1 Finished state

After successful completion, show:

- A clear Finished message.
- Draw It Again.
- New Picture.

Draw It Again returns to the Draw stage and requires the appropriate start-point and erase sequence.

New Picture returns to Stage 1.

Do not leave the kiosk stuck in a technical job-complete state.

Stopped, interrupted, and faulted drawings must have distinct, honest messages and appropriate recovery actions.

---

# 10. JOB RETENTION IMPLEMENTATION

The job-retention policy is a core requirement, not optional polish.

Implement it at the appropriate application/storage layer.

Do not put retention logic in the kiosk UI.

Requirements:

1. Identify kiosk-managed jobs.
2. Replace previous kiosk-managed jobs for the same artwork where appropriate.
3. Preserve Advanced-created jobs.
4. Preserve favorited jobs.
5. Preserve explicitly protected jobs.
6. Prune only eligible kiosk-managed jobs.
7. Use deterministic oldest-first pruning when pruning is required.
8. Ensure a new kiosk drawing can be saved without unexpected user maintenance.
9. Preserve existing library consistency and storage integrity.
10. Do not silently corrupt or discard job files.

Add unit tests for:

- Replacing an existing kiosk job.
- Retaining a different artwork's kiosk job.
- Pruning oldest eligible jobs.
- Preserving Advanced jobs.
- Preserving favorited jobs.
- Mixed kiosk and Advanced libraries.
- Library at capacity.
- Failure when no safe retention action exists.
- Repeated save operations.
- Interrupted save behavior.

If the existing job model lacks a safe way to distinguish kiosk jobs, design the smallest compatible solution and document it in an ADR.

---

# 11. ADVANCED MODE PRESERVATION AND MINOR CORRECTIONS

The core implementation must not redesign Advanced mode.

However, correct any direct regressions caused by kiosk integration.

Preserve:

- All existing screens.
- All seven algorithms.
- All six drawing styles.
- All 43 parameters.
- All built-in profiles.
- User profiles.
- Image manipulation.
- Framing.
- Path optimization.
- Manual jogging.
- Settings.
- Calibration.
- Diagnostics.
- Jobs.
- Browser and API behavior.
- Existing safety behavior.

The audit identified several existing Advanced UI defects:

- Toasts cover the header and Back button.
- Some labels are truncated.
- Parameter increments are too coarse.
- Threshold is displayed for algorithms where it has no effect.
- Detail is silently capped on device.
- Some After previews are misleading.

These may be corrected only where the changes are demonstrably low-risk and do not expand the implementation into an unrelated redesign.

At minimum:

- Ensure kiosk integration does not worsen these defects.
- Keep all existing Advanced functionality accessible.
- Do not silently alter existing parameter behavior.
- Record remaining Advanced polish in a separate follow-up work item if necessary.

---

# 12. VISUAL DESIGN REQUIREMENTS

The kiosk should look like a finished consumer appliance.

Use:

- Existing graphite background.
- Existing amber accent.
- Existing typography.
- Large, legible labels.
- Consistent positioning.
- Large touch regions.
- Clear visual hierarchy.
- Minimal technical language.
- Simple confirmation and error states.

Avoid:

- Dense information.
- Tiny icons.
- Tiny text.
- Technical parameter names.
- Unnecessary status indicators.
- Unnecessary menus.
- Unnecessary animations.
- Flashing or distracting progress effects.

The image is the primary interface.

The Style stage should make the user want to experiment.

The Draw stage should make the user confident that the machine is ready.

Do not compromise usability to fit decorative elements.

---

# 13. PERFORMANCE AND RESOURCE SAFETY

This device has constrained memory and flash.

The audit reports:

- ESP32-CYD hardware.
- No PSRAM.
- 2 MB application partition.
- Approximately 277 KB free flash.
- Approximately 178 KB free heap with Wi-Fi off.
- Approximately 108 KB free heap with Wi-Fi on.
- Conversion low-water heap approximately 53 KB with Wi-Fi off and 28.5 KB with Wi-Fi on.
- LVGL memory pool approximately 28 KB.

Treat these as audit measurements to verify against the actual implementation and hardware.

Requirements:

- No large persistent image caches.
- Reuse existing preview buffers.
- Avoid unnecessary LVGL object creation.
- Release screen-specific buffers when leaving screens.
- Avoid retaining the Stage 1 image while processing.
- Cancel obsolete processing.
- Avoid heap fragmentation through repeated screen transitions.
- Avoid memory leaks when changing looks rapidly.
- Avoid synchronous processing on the UI thread.
- Do not add new libraries without a demonstrated need.
- Do not introduce QR generation in this implementation.

Measure:

- Minimum free heap.
- LVGL pool peak.
- Processing latency for all eight looks.
- Flash usage.
- Screen-transition memory behavior.
- Repeated look-cycling memory behavior.
- Wi-Fi upload and cleanup behavior.

The kiosk must remain stable through repeated operation, not just a single demonstration.

---

# 14. TESTING REQUIREMENTS

Testing is a completion gate.

Use the existing project test infrastructure and workflow.

Run the relevant existing suites, including:

- `sot_unit`
- `sot_integration`
- `sot_simulator`
- `sot_image_regression`
- `sot_web`

Run:

`scripts/run_tests.py --tier t2`

Also run the PlatformIO firmware build.

Do not weaken or delete existing tests to make the kiosk pass.

## 14.1 Core look tests

Verify:

- All eight look definitions exist.
- Look ordering is exact.
- Every algorithm/style pair is compatible.
- All values are within existing parameter ranges.
- Middle control values match presets.
- Detail limits are respected.
- Framing survives look changes.
- Existing workspace settings remain intact.
- Each look produces a valid path.

## 14.2 Settings tests

Verify:

- Default kiosk enabled.
- Serialization and deserialization.
- Existing settings files without the key.
- Invalid values.
- Startup routing.
- Wizard routing.
- Persistent Advanced preference.

## 14.3 Retention tests

Verify every retention requirement in section 10.

## 14.4 Simulator workflow tests

Test complete interactions, not just individual screens.

At minimum:

1. First boot → Wizard → Kiosk.
2. Normal boot → Kiosk.
3. Boot with kiosk disabled → Advanced Main.
4. Picture selection.
5. Previous/Next artwork.
6. Built-in artwork.
7. User-uploaded artwork.
8. Empty library.
9. Enter From Phone.
10. Enable Wi-Fi.
11. Upload image.
12. Confirm receipt.
13. Continue and disable Wi-Fi.
14. Enter Style.
15. Cycle through all eight looks.
16. Cycle every contextual control.
17. Change Detail.
18. Rapidly cycle looks while processing.
19. Cancel obsolete processing.
20. Verify newest result is displayed.
21. Verify path preview is genuine.
22. Enter Draw.
23. Start-point required.
24. Jog.
25. Set start point.
26. Erase acknowledgement.
27. Change start point and verify erase acknowledgement resets.
28. Travel-limit rejection.
29. Successful drawing with simulated motors.
30. Pause and resume.
31. Confirmed stop.
32. Finished state.
33. Draw Again.
34. New Picture.
35. Interrupted drawing recovery.
36. Hold gear for Advanced.
37. Short gear tap does nothing.
38. Advanced → Simple mode.
39. Change persistent startup preference.
40. Verify kiosk does not alter the Advanced workspace unexpectedly.

## 14.5 Touch geometry tests

Automate checks for:

- Every actionable control at least 46 px high.
- Primary actions at least 48 px high.
- Primary actions at least 154 px wide.
- Minimum 4 px clearance between independent targets.
- No overlapping touch regions.
- No clipping.
- No text overflow.
- All screens fit within 320 × 240.

If the simulator can inspect LVGL object geometry, use it rather than relying solely on screenshot inspection.

## 14.6 Full-session simulator demonstration

This is mandatory.

Demonstrate a complete touch-driven session at the actual 320 × 240 resolution:

Picture → Style → Draw → Start → Drawing → Finished → New Picture.

Include a second demonstration that exercises the upload flow and a third that enters Advanced mode.

Capture screenshots of all kiosk screens and important states.

The screenshots must be actual simulator output, not mockups or manually reconstructed graphics.

## 14.7 Hardware verification

The physical motor hardware is not yet integrated.

Do not claim real motor verification.

Build the firmware and verify actual device behavior where possible:

- Startup.
- Touch responsiveness.
- Display layout.
- Memory.
- LVGL pool.
- Processing latency.
- Wi-Fi activation and cleanup.
- Upload handling.
- Screen transitions.

Clearly separate simulator-verified motion behavior from future real-hardware commissioning.

---

# 15. DOCUMENTATION AND ENGINEERING RECORDS

Follow existing repository conventions.

Create or update:

- `docs/ux/KIOSK_UX_AUDIT_SPEC.md`
- Requirements SOT-UI-010 through SOT-UI-01x.
- Relevant existing UI requirements.
- An ADR documenting the kiosk architecture, look library, settings flag, and retention policy.
- User-facing kiosk documentation.
- Screenshots in the existing documentation image structure.
- Performance measurements.
- Known limitations, if any.

Preserve the original audit report as historical evidence. Do not overwrite it with implementation claims.

The implementation specification must reflect the corrected behavior in this prompt.

Every requirement must trace to:

- An implementation location.
- A verification method.
- A test or explicit hardware verification item.

---

# 16. IMPLEMENTATION SEQUENCE

Implement in the following order.

### Phase 1 — Requirements and architecture

- Reconcile the original audit.
- Write the corrected kiosk specification.
- Record requirements.
- Create the ADR.
- Confirm exact Application APIs and data ownership.
- Confirm job-retention design.
- Confirm screen-state architecture.

Do not spend time producing another broad audit. The supplied audit is the baseline.

### Phase 2 — Core functionality

- Implement the data-driven look library.
- Implement safe look application/merging.
- Add kiosk settings.
- Implement protected kiosk-job retention.
- Add core unit tests.
- Validate all look definitions against the actual image engine.

### Phase 3 — Kiosk presentation

- Implement Picture.
- Implement From Phone.
- Implement Style.
- Implement Draw.
- Implement Start Point.
- Implement Drawing.
- Implement Finished.
- Integrate Advanced entry and Simple mode.
- Implement boot routing.
- Implement wizard routing.
- Integrate upload cleanup and job retention.

### Phase 4 — Simulator and device verification

- Add full simulator workflow tests.
- Add touch geometry checks.
- Capture actual screen output.
- Run image regression.
- Run full t2 tests.
- Build firmware.
- Measure resource usage and processing latency.
- Fix issues discovered during testing.

### Phase 5 — Documentation and completion

- Complete requirements traceability.
- Complete ADR.
- Complete user documentation.
- Record performance measurements.
- Record remaining limitations.
- Provide final implementation report.

Do not expand this request into a phone-browser redesign or unrelated Advanced UI redesign. Those can be separate follow-up requests.

---

# 17. STRICT SCOPE PROTECTION

Do not modify these subsystems unless a specific implementation blocker is demonstrated and documented:

- Core image conversion algorithms.
- Existing drawing algorithms.
- Path planner.
- Motion execution.
- Motor HAL.
- Position model.
- Calibration model.
- Existing API formats.
- Browser upload protocol.
- Existing job semantics beyond the narrowly scoped retention requirement.
- Existing machine configuration.

Do not:

- Duplicate the Application layer.
- Introduce a second workspace.
- Implement a second image-processing pipeline.
- Invent hardware capabilities.
- Pretend the machine can sense screen erasure.
- Pretend uncalibrated real-motor estimates are accurate.
- Add new dependencies unnecessarily.
- Remove Advanced functionality.
- Weaken safety checks.
- Silently delete protected jobs.
- Claim real hardware testing where only simulation was performed.

If a necessary change exceeds scope, document the evidence and propose the smallest possible change.

---

# 18. DEFINITION OF DONE

This request is complete only when:

1. Kiosk is the default startup experience.
2. First-time setup still works.
3. The complete Picture → Style → Draw workflow works.
4. All eight looks are implemented and verified.
5. Contextual controls work.
6. Detail control respects real device limits.
7. Upload works and Wi-Fi is disabled before full-resolution processing.
8. The path preview shows the actual planned drawing.
9. Start-point and erase sequencing is mechanically correct.
10. Existing readiness and safety checks remain authoritative.
11. Kiosk job retention cannot silently destroy protected jobs.
12. Drawing, pause, resume, stop, finish, and recovery work.
13. Advanced mode remains fully functional.
14. Advanced mode can be entered using the two-second gear hold.
15. Simple mode works.
16. Startup preference persists.
17. All existing test suites pass.
18. New unit and simulator tests pass.
19. The actual 320 × 240 simulator workflow is demonstrated.
20. Firmware builds successfully.
21. Memory and performance measurements are recorded.
22. Documentation and requirements traceability are complete.

A screenshot-only implementation is not acceptable.

A simulator-only implementation is not acceptable if the firmware does not build.

A firmware build without functional simulator coverage is not acceptable.

---

# 19. COMPLETION REPORT

At completion, provide a concise but technically complete report containing:

**Implementation**
- Features completed.
- Files created.
- Files modified.
- Architectural decisions.
- Any deviations from this prompt.

**Verification**
- Test commands executed.
- Test results.
- Simulator workflow results.
- Image regression results.
- Firmware build results.
- Device measurements, if available.

**Preservation**
- Confirmation that all Advanced screens and existing capabilities remain available.
- Confirmation that existing browser/API behavior remains intact.
- Confirmation that protected jobs cannot be silently removed.

**Outstanding**
- Known limitations.
- Hardware verification still required.
- Follow-up work that should be separated from this implementation.

**Repository**
- Commit identifier.
- Work/request identifiers.
- Evidence/documentation locations.

Follow the repository's existing claim, work-item, commit, and push procedures. Do not bypass project governance.

Do not mark the work complete until the definition-of-done criteria have been satisfied.

---

# FINAL PRODUCT PRINCIPLE

Sketch-O-Tron should feel like a simple drawing toy on the outside and a sophisticated engineering instrument on the inside.

The ordinary user should only have to answer three questions:

**What do you want to draw?**

**How do you want it to look?**

**Are you ready to draw it?**

Everything else belongs behind Advanced mode.

Make the experience beautiful, obvious, forgiving, and reliable.

Preserve the engineering underneath it.

Implement it.

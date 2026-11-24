# Request: # PROJECT: SKETCH-O-TRON
## Comprehensive V1 Software Implementation Specificati

**Request ID:** REQ-CHAT-20261123-001
**Source:** chat
**Type:** FEATURE
**Priority:** HIGH
**Created:** 2026-11-23T21:25:08-05:00
**Status:** completed
**Attachments:** - none

## Original User Statement

> # PROJECT: SKETCH-O-TRON
## Comprehensive V1 Software Implementation Specification

**Project:** Sketch-O-Tron  
**Release:** V1.0  
**Hardware target:** ESP32-2432S028 CYD (2.8-inch touchscreen, micro-USB variant)  
**Firmware:** C++ / PlatformIO / Arduino framework  
**UI:** LVGL  
**Web interface:** HTML, CSS, JavaScript  
**Desktop development:** Native C++ simulator and test environment  
**License:** To be determined separately  
**Development approach:** Incremental implementation, test-driven where practical, hardware-independent core.

---

# 1. YOUR ROLE AND OBJECTIVE

You are the lead embedded software architect and developer for Sketch-O-Tron.

Your task is to design and implement the V1 software for a self-contained, automated Etch A Sketch drawing machine.

The physical machine will use two stepper motors to turn the original Etch A Sketch knobs, controlling the horizontal and vertical stylus movements.

The hardware has not yet been finalized. We will inventory available motors, drivers, electronics, and other components before designing the mechanical assembly.

**Do not make hardware purchasing decisions or invent hardware configurations.**

Your immediate objective is to implement the software foundation, user interface, image-processing system, drawing pipeline, and desktop simulator. Establish clean hardware interfaces so that physical motor integration can happen later without major architectural changes.

The finished software should feel like a polished consumer device, not an experimental development board.

The project is called Sketch-O-Tron. Use that name consistently throughout the UI, source code, documentation, and project configuration.

---

# 2. PRODUCT PHILOSOPHY

There are several fundamental product requirements.

## 2.1 Fully self-contained operation

Sketch-O-Tron must be completely usable without Wi-Fi, a phone, a computer, internet access, or cloud services.

The device must be capable of:

- Starting up independently.
- Browsing artwork stored internally.
- Selecting an existing image.
- Configuring image conversion.
- Previewing artwork.
- Preparing drawing jobs.
- Manually jogging the drawing mechanism.
- Establishing a drawing origin.
- Starting, pausing, and stopping drawings.
- Managing settings.
- Accessing diagnostics.

The CYD touchscreen is the primary user interface.

Wi-Fi is an optional convenience feature.

**The machine must never depend on the browser interface for normal operation.**

## 2.2 Optional Wi-Fi

The device should be capable of hosting its own local Wi-Fi access point.

Requirements:

- Open access point, no password.
- No cloud dependency.
- No internet connection required.
- Browser-based artwork upload.
- Artwork library management.
- Detailed image conversion controls.
- Drawing preview and simulation.
- Optional remote machine controls.
- Local status reporting.

Wi-Fi should be independently configurable and disableable.

When Wi-Fi is disabled, every standalone device function must continue working.

The browser must not be responsible for generating or directly executing motor commands.

## 2.3 Hardware independence

The software must not assume that the final motor, driver, power supply, battery, or mechanical transmission has been selected.

Use hardware abstraction interfaces.

Do not hardcode GPIO assignments.

Do not assume that the CYD has sufficient free GPIO pins for every proposed peripheral.

Do not assume an accelerometer, microSD card, limit switches, or external motor controller will be installed.

## 2.4 Restart behavior

Automatic recovery of interrupted drawings is NOT required.

If power is lost or the machine restarts during a drawing:

- Stop execution.
- Initialize the software safely.
- Mark the previous execution as interrupted.
- Invalidate the previous physical position.
- Return to the main screen.
- Preserve saved artwork and committed drawing jobs.
- Require the user to manually erase, reposition, establish a new origin, and start again.

Never automatically resume an interrupted drawing.

---

# 3. TECHNOLOGY STACK

Use the following baseline unless a specific compatibility issue makes a change necessary. Document any proposed deviation and its reasoning.

| Component | Technology |
|---|---|
| Firmware language | C++ |
| Embedded build | PlatformIO |
| Embedded framework | Arduino |
| Embedded UI | LVGL |
| Primary hardware | ESP32-2432S028 CYD |
| Web server | ESP32-compatible HTTP server |
| Browser communication | HTTP API and WebSocket |
| Browser UI | HTML, CSS, JavaScript |
| Image processing | Portable C++ |
| Desktop simulator | Native C++ application |
| Desktop build | CMake |
| Persistent storage | Internal flash filesystem, preferably LittleFS |
| Automated testing | Native unit and integration tests |

Use compatible, maintained libraries.

Pin dependency versions rather than relying on unspecified latest versions.

The firmware should be designed around the actual CYD board configuration. Verify the display controller, touch controller, board revision, available flash, and existing GPIO assignments before implementation.

Do not assume all CYD revisions have identical pin assignments.

---

# 4. SOFTWARE ARCHITECTURE

Implement a modular architecture with a portable application core.

The same image-processing, drawing-job, path-planning, and position-management code should be usable by:

1. The ESP32 firmware.
2. The desktop simulator.
3. Automated unit tests.

The UI and hardware-specific code should be separate from the portable core.

## 4.1 Required subsystems

### A. Application Manager

Responsible for:

- Application initialization.
- Startup sequence.
- Application state.
- Screen navigation.
- Configuration loading.
- Subsystem coordination.
- Error reporting.

### B. UI Manager

Responsible for:

- CYD touchscreen interface.
- LVGL initialization.
- Screen creation.
- Touch interactions.
- Navigation.
- Status updates.
- User notifications.

### C. Network Manager

Responsible for:

- Wi-Fi access point.
- HTTP server.
- Browser API.
- WebSocket communication.
- Connection status.
- Upload handling.
- Network enable/disable.

### D. Image Processing Engine

Responsible for:

- Image loading.
- Image normalization.
- Grayscale conversion.
- Image adjustments.
- Dithering.
- Halftone generation.
- Stippling.
- Contour extraction.
- Crosshatching.
- Other supported image styles.

### E. Drawing Style Engine

Responsible for converting processed image information into drawable strokes and paths.

This must be separate from image conversion.

### F. Path Planner and Optimizer

Responsible for:

- Path generation.
- Segment ordering.
- Path simplification.
- Stroke continuity.
- Direction changes.
- Movement optimization.
- Drawing-time estimation.

### G. Drawing Job Manager

Responsible for:

- Job creation.
- Job validation.
- Job persistence.
- Job state.
- Execution coordination.
- Progress reporting.
- Job history.

### H. Position Manager

Responsible for:

- Physical step counters.
- Logical drawing coordinates.
- Drawing origin.
- Position validity.
- Travel boundaries.
- Coordinate conversion.

### I. Motion Engine

Responsible for:

- Executing coordinated X/Y movement commands.
- Motion timing.
- Speed profiles.
- Acceleration and deceleration.
- Pause and stop behavior.
- Driver abstraction.

Initially, the motion engine must support a simulated implementation.

### J. Storage Manager

Responsible for:

- Artwork library.
- Original images.
- Processed previews.
- Drawing jobs.
- Settings.
- Conversion profiles.
- History.
- Storage capacity reporting.

### K. Diagnostics Manager

Responsible for:

- System status.
- Error logging.
- Memory reporting.
- Storage reporting.
- Network status.
- Motion status.
- Job diagnostics.

---

# 5. HARDWARE ABSTRACTION

Create explicit interfaces for hardware that has not yet been selected.

At minimum:

- Display interface.
- Touch input interface.
- Stepper motor interface.
- Motion execution interface.
- Power monitoring interface.
- Storage interface.
- Optional sensor interface.

Implement desktop simulation versions where appropriate.

For the physical motor interface, define operations such as:

- Initialize.
- Enable.
- Disable.
- Set direction.
- Move or execute coordinated motion.
- Stop.
- Query execution state.

Do not implement a speculative GPIO mapping.

Do not generate step pulses from the UI, web server, or image-processing code.

Use a deterministic motion execution subsystem with appropriate timing mechanisms. The eventual ESP32 implementation should use suitable hardware timers, RMT, or another verified timing method rather than timing-critical work in ordinary web or UI callbacks.

The motion engine must support coordinated X/Y movement.

Both axes must be capable of moving simultaneously to draw diagonal lines and curves.

The desktop implementation must provide a virtual motor interface that follows the same command contract.

---

# 6. USER INTERFACE DESIGN

The UI should be polished, intuitive, consistent, and optimized for the 2.8-inch CYD display.

Use a landscape-first layout.

Use large touch targets and readable typography.

Avoid tiny controls, excessive menus, unnecessary animations, and dense information displays.

The browser UI may provide more advanced controls than the touchscreen, but both interfaces must share the same application state and job model.

Establish a consistent visual design system:

- Dark charcoal or graphite background.
- High-contrast text.
- Warm orange or amber accent.
- Clear status indicators.
- Consistent icons.
- Rounded but restrained controls.
- Simple, understandable navigation.

Avoid a generic development-board appearance.

## 6.1 Main screen

The main screen is the default startup screen.

Include:

- Sketch-O-Tron branding.
- Wi-Fi status.
- Machine status.
- Current selected artwork.
- Artwork thumbnail.
- Current job status.
- Position validity indicator.
- Storage status when useful.

Primary actions:

1. Browse Artwork.
2. New Image / Import.
3. Manual Control.
4. Drawing / Current Job.
5. Settings.

Provide a prominent Start Drawing action when a valid, prepared job exists and the machine is ready.

Do not allow drawing to start when the position is invalid, the job has not been validated, or the machine is in a fault state.

## 6.2 Artwork browser

Implement a local artwork browser.

Display a grid of thumbnails where practical.

Each artwork entry should support:

- Thumbnail.
- Name.
- Date added.
- Original or processed status.
- Conversion algorithm.
- Associated drawing job.
- Favorite status.

Filtering:

- All artwork.
- Recently added.
- Favorites.
- Previously drawn.

Actions:

- Select.
- Preview.
- Edit.
- Rename.
- Duplicate.
- Delete.
- View details.

Deletion must require confirmation.

The library must work entirely from internal storage.

## 6.3 Artwork detail screen

Show:

- Artwork preview.
- Original image when available.
- Conversion method.
- Conversion profile.
- Drawing dimensions.
- Estimated drawing time.
- Associated saved jobs.

Actions:

- Edit Conversion.
- Reprocess.
- Prepare Drawing.
- Save as New Version.
- Return to Library.

## 6.4 Image conversion workstation

Provide a full image-conversion interface.

The browser version should offer advanced controls.

The CYD version should offer practical controls suitable for the smaller display.

Common adjustments:

- Brightness.
- Contrast.
- Gamma.
- Threshold.
- Invert.
- Crop.
- Scale.
- Rotation.
- Detail level.
- Algorithm-specific settings.

The user must be able to see the result of adjustments before creating a drawing job.

Provide before/after preview functionality.

Provide a preview of the actual generated drawing path, not merely the converted bitmap.

## 6.5 Drawing preparation screen

Show:

- Converted artwork.
- Actual connected-path preview.
- Drawing width and height.
- Estimated movement count.
- Estimated drawing time.
- Selected drawing style.
- Selected speed profile.
- Path optimization settings.
- Travel-boundary validation.

Actions:

- Edit.
- Recalculate.
- Save Job.
- Manual Position.
- Set Origin.
- Ready to Draw.

Do not allow preparation of a job that exceeds configured travel boundaries.

## 6.6 Manual control screen

Implement manual jog controls.

Directional controls:

- Up.
- Down.
- Left.
- Right.

Movement increments:

- Fine.
- Medium.
- Coarse.

Provide adjustable movement speed.

Show:

- Logical X coordinate.
- Logical Y coordinate.
- Physical X counter.
- Physical Y counter.
- Origin status.
- Position validity.
- Travel boundaries.

Provide:

- Set Drawing Origin.
- Clear Logical Origin.
- Return to Drawing Preparation.

The software must distinguish physical motor counters from logical drawing coordinates.

Setting a new logical origin must not reset physical counters.

Never silently reset physical position counters.

## 6.7 Drawing execution screen

Create a dedicated screen for active drawing jobs.

Show:

- Artwork thumbnail.
- Job name.
- Progress percentage.
- Elapsed time.
- Estimated remaining time.
- Current speed.
- Current X/Y coordinates.
- Machine status.

Controls:

- Pause.
- Resume.
- Stop.

Stopping must safely terminate motion.

Stopping or pausing must not leave the system in an ambiguous execution state.

If position becomes uncertain, invalidate it and require manual reinitialization.

## 6.8 Settings screen

Implement a dedicated settings interface organized into categories.

### Machine Settings

- Drawing width.
- Drawing height.
- X travel limits.
- Y travel limits.
- Axis direction.
- Axis calibration.
- Logical origin behavior.
- Machine profile selection.

### Motors and Motion

- Maximum speed.
- Default speed.
- Acceleration.
- Deceleration.
- Movement smoothing.
- Backlash compensation.
- Step configuration.
- Motor enable behavior.

Settings that require physical calibration must be clearly marked as uncalibrated or unavailable until hardware is configured.

### Drawing Settings

- Default conversion algorithm.
- Default drawing style.
- Default quality.
- Default path optimization.
- Default speed profile.
- Default image dimensions.
- Default drawing presets.

### Display

- Brightness.
- Screen timeout.
- Theme.
- Interface preferences.
- Touch calibration where supported.

### Wi-Fi and Network

- Access point enabled/disabled.
- Access point name.
- Network status.
- Device address.
- Connected client status.

The access point must not require a password in V1.

### Storage

- Total storage.
- Used storage.
- Free storage.
- Artwork count.
- Job count.
- Import/export where supported.
- Delete artwork.
- Clear temporary files.

### Power

Provide a hardware-independent power status interface.

Prepare for:

- Battery level.
- Charging status.
- Low battery warnings.
- Idle behavior.
- Safe shutdown.

Do not display fabricated battery readings.

### System

- Firmware version.
- Software version.
- Hardware profile.
- Diagnostics.
- System information.
- Restart.
- Factory reset.

Factory reset must require confirmation.

Do not expose nonfunctional controls as if they are operational. Clearly label deferred or unavailable settings.

## 6.9 First-run setup wizard

Create a first-run setup wizard.

It should guide the user through:

1. Welcome.
2. Device information.
3. Initial machine profile.
4. Network configuration (optional).
5. Storage check.
6. Motion calibration status.
7. Test drawing in simulator or demonstration mode.
8. Completion.

Do not require Wi-Fi setup to complete initial configuration.

The machine must remain usable without network configuration.

---

# 7. IMAGE PROCESSING ENGINE

This is a major component of the product.

Implement a modular image-processing pipeline.

Do not tightly couple image-processing algorithms to the UI or motor control.

All algorithms should produce reproducible results for identical input images and settings.

Support these image formats for import:

- PNG.
- JPEG.
- BMP.

Validate uploaded images before processing.

Reject malformed files and unsupported formats gracefully.

Normalize image orientation, dimensions, and color representation.

Support grayscale conversion and image adjustments.

## 7.1 Required algorithms

Implement the following algorithms as independent modules.

### A. Floyd–Steinberg dithering

- Error diffusion.
- Adjustable threshold behavior.
- Contrast adjustment.
- Detail controls.

### B. Ordered / Bayer dithering

- Multiple matrix sizes.
- Adjustable pattern characteristics.
- Threshold and contrast controls.

### C. Halftone

- Variable dot size.
- Adjustable dot spacing.
- Adjustable density.
- Multiple halftone pattern options where practical.

### D. Stippling

- Adjustable point density.
- Adjustable minimum spacing.
- Adjustable distribution.
- Deterministic random seed for reproducible output.

### E. Contour tracing

- Edge detection.
- Threshold control.
- Noise reduction.
- Contour simplification.
- Configurable detail.

### F. Raster / serpentine drawing

- Horizontal or vertical raster direction.
- Alternating direction between passes.
- Adjustable line spacing.
- Adjustable density.
- Path continuity.

### G. Continuous-line drawing

- Generate connected paths from image information.
- Minimize unnecessary travel.
- Preserve significant visual features.
- Support configurable detail and complexity.

### H. Crosshatching

- Adjustable line angles.
- Multiple directional layers.
- Adjustable spacing.
- Adjustable density.
- Tonal control.
- Optional adaptive crosshatching based on image brightness.

### I. Artistic sketch effect

- Generate hand-drawn-looking paths.
- Support variable stroke density.
- Preserve major image features.
- Allow configurable irregularity.

### J. Outline plus shading

- Extract principal outlines.
- Add optional shading.
- Allow separate controls for outline and shading density.

Do not treat every algorithm as an interchangeable bitmap filter. Some are image-processing algorithms; others are drawing styles or path-generation methods.

The system must allow compatible algorithms and styles to be combined.

Examples:

- Photograph + Floyd–Steinberg + serpentine raster.
- Portrait + halftone + connected paths.
- Landscape + contour tracing + artistic paths.
- Logo + threshold + outline tracing.
- Portrait + grayscale + crosshatching.

## 7.2 Conversion profiles

Implement built-in presets:

- Photograph.
- Portrait.
- Landscape.
- High Contrast.
- Fine Detail.
- Line Art.
- Logo.
- Halftone Portrait.
- Crosshatched Sketch.

Allow users to modify presets and save custom profiles.

Preserve the original built-in presets.

## 7.3 Image preview

Provide:

- Original image preview.
- Converted image preview.
- Actual generated drawing-path preview.
- Before/after comparison.
- Zoom where practical.
- Fit-to-screen.
- Processing progress.

The final path preview is essential.

The user must see connecting lines and actual movement paths before drawing.

Do not show an idealized image as if it represents the actual physical drawing.

---

# 8. THE ETCH A SKETCH DRAWING CONSTRAINT

This is a critical engineering consideration.

An Etch A Sketch has no pen-up mechanism.

The stylus is always in contact with the drawing surface.

Any movement creates a line.

There is no independent travel movement that leaves the screen untouched.

Therefore, conventional plotter assumptions do not apply.

The drawing engine must understand that movement between image features creates visible connecting lines.

## 8.1 Drawing continuity strategies

Support at least these strategies:

### Continuous

Connect features using practical paths while attempting to minimize unnecessary travel.

### Raster / serpentine

Use alternating scan directions to minimize non-drawing return travel.

### Artistic

Prefer visually attractive connections between features, even when they are not the absolute shortest paths.

### Crosshatching

Use intersecting directional strokes to produce shading.

The system must show the actual resulting connected path in the preview.

## 8.2 Path optimization

Implement:

- Adjacent collinear segment merging.
- Redundant point removal.
- Configurable simplification.
- Stroke ordering.
- Travel minimization.
- Direction-change reduction.
- Path continuity.
- Coordinate quantization.
- Boundary validation.

Do not simplify paths beyond the selected quality tolerance.

Avoid optimizing away important image features.

## 8.3 Quality and speed profiles

Provide:

- Maximum Quality.
- Balanced.
- Fastest Drawing.

Provide a path simplification control.

Provide a drawing detail control.

Show how settings affect estimated movement count and drawing time.

---

# 9. DRAWING JOB FORMAT

Create a documented, versioned, hardware-independent drawing-job format.

The job must contain enough information to reproduce the drawing independently of the original image-processing session.

Include:

- Job format version.
- Job identifier.
- Job name.
- Creation timestamp.
- Source artwork reference.
- Conversion algorithm.
- Conversion settings.
- Drawing style.
- Drawing dimensions.
- Coordinate system.
- Path data.
- Movement metadata.
- Estimated movement count.
- Estimated drawing time.
- Optimization settings.
- Validation status.

Use efficient storage.

Avoid excessive memory allocation.

Support versioning so that future firmware can identify older job formats.

Validate every job before execution.

Reject jobs containing:

- Invalid coordinates.
- Out-of-bounds movements.
- Invalid command sequences.
- Unsupported format versions.
- Corrupted data.

Design the format so that jobs can eventually be exported and imported between Sketch-O-Tron devices.

---

# 10. POSITION MANAGEMENT

Implement position management as an independent subsystem.

Maintain separate values for:

1. Physical X motor step count.
2. Physical Y motor step count.
3. Logical X coordinate.
4. Logical Y coordinate.
5. Logical drawing origin.
6. Position validity.

The physical counter must not be reset simply because the user establishes a logical origin.

## 10.1 User positioning workflow

The intended workflow is:

1. User manually shakes the Etch A Sketch to erase it.
2. User manually jogs the stylus to the desired starting position.
3. User selects Set Drawing Origin.
4. Software establishes the logical drawing origin.
5. The user selects and starts the drawing.

The system must not assume that shaking has been detected.

No accelerometer is required for V1.

The software should support a manual erase workflow without requiring any special sensor.

## 10.2 Travel boundaries

Provide configurable software travel limits.

Prevent movements beyond the configured limits.

All movement commands must be validated before execution.

If the position becomes uncertain, invalidate it.

Never pretend to know the physical position after an untracked interruption.

---

# 11. MOTION ENGINE

Implement a deterministic motion engine with a simulated backend first.

The engine must support:

- Coordinated X/Y movement.
- Diagonal movements.
- Speed control.
- Acceleration.
- Deceleration.
- Pause.
- Resume.
- Stop.
- Job progress.
- Position tracking.

Use appropriate motion-planning techniques.

Do not implement timing-critical motor control inside:

- LVGL callbacks.
- HTTP request handlers.
- WebSocket handlers.
- Image-processing loops.

Use a queued command architecture.

The motion engine should consume validated drawing commands independently of the UI.

The desktop simulator must execute the same motion commands using the same application-level interfaces.

---

# 12. DRAWING SIMULATOR

The desktop simulator is a required V1 deliverable.

Do not treat it as a temporary debugging tool.

It is a permanent development and testing component.

Create a virtual Etch A Sketch drawing surface.

It should provide:

- Configurable virtual drawing dimensions.
- X/Y movement visualization.
- Real-time drawing.
- Drawing-path rendering.
- Adjustable simulation speed.
- Pause.
- Resume.
- Stop.
- Step forward.
- Reset simulation.
- Logical origin display.
- Configurable travel limits.
- Position display.
- Movement history.

The simulator must show the actual path produced by the drawing engine.

It must display connecting lines between features.

It should allow the user to load artwork, select a conversion algorithm, generate a drawing job, and watch the result being drawn.

Add a command inspection/debug view.

The simulator should be useful for evaluating image quality, path efficiency, and drawing time before physical hardware is connected.

---

# 13. DRAWING JOB STATE MACHINE

Implement a formal job-state machine.

Required states:

- Empty.
- Importing.
- Processing.
- Prepared.
- Ready.
- Running.
- Paused.
- Completed.
- Stopped.
- Fault.
- Interrupted.

Define valid transitions.

Prevent invalid transitions.

Examples:

- A job cannot start before validation.
- A job cannot resume after being invalidated.
- A stopped job cannot silently continue.
- A fault must be resolved before motion can restart.

## 13.1 Interruption behavior

Automatic resume is not required.

On restart:

- Detect that a previous execution was interrupted if possible.
- Mark the job as interrupted.
- Invalidate physical position.
- Initialize the motion subsystem safely.
- Disable motor outputs until initialization is complete.
- Return to the main screen.

Preserve saved artwork and committed jobs.

Require manual reinitialization and a new origin before executing another drawing.

The browser must not need to remain connected during drawing.

Once a job begins, the device owns execution.

---

# 14. STORAGE SYSTEM

V1 uses internal storage only.

Do not require microSD.

Implement a storage abstraction that allows microSD support to be added later without rewriting the application.

Use the available internal flash filesystem.

Verify actual CYD flash capacity and partition configuration before deciding storage limits.

Store:

- Original artwork.
- Normalized artwork.
- Processed previews.
- Drawing jobs.
- Conversion profiles.
- Machine settings.
- Application settings.
- Job history.

Provide:

- Storage usage.
- Free space.
- Artwork count.
- Job count.
- Delete functionality.
- Temporary-file cleanup.
- Safe file writes.
- File integrity validation.

Use atomic or recoverable file-writing practices where practical.

Avoid excessive flash writes.

Do not repeatedly save temporary processing buffers.

## 14.1 Resource management

The ESP32 has constrained RAM.

Do not assume that an arbitrarily large image can be loaded into memory.

Implement:

- Upload-size limits.
- Image-dimension limits.
- Memory-aware processing.
- Streaming or tiled processing where appropriate.
- Temporary buffer management.
- Processing cancellation.
- Allocation failure handling.

Provide clear error messages when images exceed device capabilities.

Where practical, keep desktop and embedded image-processing behavior consistent.

---

# 15. WI-FI AND BROWSER INTERFACE

Implement an optional local web application.

The ESP32 hosts an open access point with no password.

Provide a predictable local device address and document it.

The browser interface should provide:

### Dashboard

- Device status.
- Current artwork.
- Current job.
- Storage information.
- Network status.

### Artwork

- Upload.
- Browse.
- Preview.
- Rename.
- Delete.
- Favorites.
- Organize.

### Converter

- Upload image.
- Select algorithm.
- Configure parameters.
- Preview conversion.
- Generate drawing path.
- Preview actual connected drawing.
- Save job.

### Drawing

- Current job.
- Job details.
- Estimated time.
- Start.
- Pause.
- Resume.
- Stop.
- Progress.

### Manual

- Directional jog.
- Movement increments.
- Speed.
- Position.
- Set origin.

### Settings

- Machine configuration.
- Drawing settings.
- Display settings.
- Wi-Fi.
- Storage.
- Diagnostics.

## 15.1 API requirements

Create a documented local API.

Use HTTP for operations and WebSocket for live status where appropriate.

Provide endpoints or equivalent documented operations for:

- Device information.
- System status.
- Artwork listing.
- Artwork upload.
- Artwork retrieval.
- Artwork deletion.
- Artwork metadata.
- Conversion configuration.
- Conversion execution.
- Preview generation.
- Job listing.
- Job creation.
- Job validation.
- Job execution.
- Pause.
- Resume.
- Stop.
- Manual jog.
- Position status.
- Set origin.
- Settings retrieval.
- Settings updates.
- Diagnostics.

Define request and response schemas.

Validate all input.

Reject invalid commands.

Use clear error codes and messages.

The browser must never directly manipulate motor GPIO.

## 15.2 Network independence

If Wi-Fi disconnects:

- The device continues operating.
- An active drawing continues.
- The job remains owned by the device.
- The browser can reconnect and retrieve current status.

The device must never require an active WebSocket connection to continue execution.

Only one controller should have authority to issue motion commands at a time.

Since the V1 access point is open, clearly document the security implications. Provide an optional local control-session mechanism if needed to prevent accidental competing commands. Do not claim that the open network is secure.

---

# 16. SETTINGS AND CONFIGURATION STORAGE

Create persistent configuration models.

Settings must survive restarts.

Separate:

- System settings.
- Machine profiles.
- Motion settings.
- Image conversion defaults.
- User conversion profiles.
- Network settings.
- Display settings.

Use a versioned configuration format.

Implement safe defaults.

Validate configuration when loading.

If configuration is corrupt, fall back to safe defaults and report the problem.

Do not silently discard configuration.

Allow factory reset with confirmation.

Do not allow invalid machine settings to authorize movement.

---

# 17. DIAGNOSTICS

Create a diagnostics screen on the CYD and a more detailed diagnostics page in the browser.

Show:

- Firmware version.
- Hardware profile.
- Available memory.
- Storage capacity.
- Storage used.
- Wi-Fi status.
- Active job.
- Job state.
- Position validity.
- Motion subsystem status.
- Error count.
- Recent diagnostic messages.

Implement structured logging.

Include timestamps where practical.

Do not flood flash with diagnostic writes.

Allow diagnostics to be retrieved through the browser API.

---

# 18. POWER MANAGEMENT INTERFACE

Prepare a power-management subsystem without assuming the battery hardware.

Provide interfaces for:

- Battery level.
- Charging state.
- Input power state.
- Low battery status.
- Sleep behavior.
- Shutdown.

Do not fabricate readings.

Do not enter deep sleep during an active drawing.

Allow the display to dim or turn off independently of drawing execution when supported.

The motion subsystem must remain operational when the display is dimmed.

Actual battery integration will be implemented after the power hardware is selected.

---

# 19. SECURITY AND SAFETY

Although V1 uses an open Wi-Fi access point, implement input validation and safe command handling.

Requirements:

- Validate uploads.
- Validate file paths.
- Prevent path traversal.
- Reject malformed API requests.
- Restrict motion commands to validated states.
- Enforce travel limits.
- Prevent concurrent conflicting motion commands.
- Protect critical settings from malformed input.
- Confirm destructive actions.
- Ensure safe motor initialization.
- Disable motion on startup until the subsystem is initialized.
- Provide a clear fault state.

Do not expose arbitrary filesystem access through the API.

Do not permit arbitrary command execution.

Do not allow browser input to bypass the job manager or motion validation.

---

# 20. PROJECT STRUCTURE

Create a clean and maintainable repository.

Use an architecture similar to the following, adjusting where necessary and documenting deviations.

    Sketch-O-Tron/
    |
    +-- README.md
    +-- AGENTS.md
    +-- platformio.ini
    +-- CMakeLists.txt
    +-- docs/
    |   +-- ARCHITECTURE.md
    |   +-- SOFTWARE_SPEC.md
    |   +-- API.md
    |   +-- DRAWING_JOB_FORMAT.md
    |   +-- IMAGE_PROCESSING.md
    |   +-- HARDWARE_ABSTRACTION.md
    |   +-- BUILD_AND_TEST.md
    |
    +-- firmware/
    |   +-- src/
    |   +-- include/
    |   +-- platformio.ini
    |   +-- data/
    |
    +-- core/
    |   +-- application/
    |   +-- image/
    |   +-- drawing/
    |   +-- motion/
    |   +-- position/
    |   +-- jobs/
    |   +-- storage/
    |   +-- configuration/
    |   +-- diagnostics/
    |
    +-- ui/
    |   +-- cyd/
    |   +-- web/
    |
    +-- simulator/
    |   +-- src/
    |   +-- include/
    |
    +-- tests/
    |   +-- unit/
    |   +-- integration/
    |   +-- image_regression/
    |   +-- simulator/
    |
    +-- scripts/
    |
    +-- examples/
        +-- artwork/
        +-- conversion_profiles/
        +-- drawing_jobs/

Keep the portable core independent of ESP32-specific headers.

Avoid circular dependencies.

Use clear interfaces and dependency injection where appropriate.

---

# 21. DESKTOP DEVELOPMENT AND TESTING

The project must compile and run on a normal Linux desktop development machine.

The desktop application should provide:

- Artwork import.
- Image conversion.
- Conversion previews.
- Drawing-path generation.
- Drawing simulation.
- Job management.
- Position management.
- Settings.
- Diagnostics.

The desktop simulator should exercise the same core code as the ESP32 firmware.

Do not create a separate simplified implementation of the image-processing or path-planning systems just for the simulator.

Use the desktop environment for intensive image-processing tests and regression tests.

The CYD implementation should be a deployment target for the shared application core.

---

# 22. AUTOMATED TESTING

Implement meaningful automated tests.

At minimum:

## Image tests

- Grayscale conversion.
- Brightness and contrast.
- Gamma.
- Threshold.
- Floyd–Steinberg.
- Bayer dithering.
- Halftone.
- Stippling.
- Contour tracing.
- Crosshatching.
- Reproducibility.

## Drawing tests

- Path generation.
- Path simplification.
- Segment merging.
- Movement ordering.
- Connected-path behavior.
- Coordinate conversion.
- Boundary checking.
- Diagonal movement.
- Movement estimation.

## Position tests

- Physical counters.
- Logical coordinates.
- Origin changes.
- Position invalidation.
- Travel limits.
- No accidental counter reset.

## Job tests

- Job creation.
- Job validation.
- Serialization.
- Deserialization.
- Version compatibility.
- Invalid command rejection.
- State transitions.
- Pause/resume.
- Stop.
- Interrupted execution.

## Storage tests

- Save artwork.
- Load artwork.
- Delete artwork.
- Save jobs.
- Recover from incomplete writes.
- Handle storage exhaustion.
- Validate corrupted files.

## Network tests

- Upload validation.
- API input validation.
- Client disconnection.
- Reconnection.
- Conflicting command rejection.
- Network-disabled standalone operation.

## Safety tests

- No movement outside configured limits.
- No motion with invalid position.
- No movement before initialization.
- No automatic resume after restart.
- Stop prevents further motion.
- Invalid jobs cannot execute.

---

# 23. IMAGE REGRESSION SUITE

Create a set of test images for consistent algorithm evaluation.

Include:

- Portrait.
- Landscape.
- High-detail photograph.
- Logo.
- Line drawing.
- Geometric pattern.
- High-contrast image.
- Low-contrast image.
- Fine texture.

Run all relevant algorithms against these images.

Save representative reference outputs.

Ensure identical settings produce reproducible output.

Create a way to compare:

- Output image.
- Drawing path.
- Movement count.
- Total path length.
- Estimated drawing time.
- Processing time.
- Memory consumption.

This is important for determining which algorithms actually produce good Etch A Sketch results.

---

# 24. PERFORMANCE REQUIREMENTS

Measure actual performance rather than inventing arbitrary capabilities.

Report:

- Firmware memory usage.
- Available heap.
- Largest practical image dimensions.
- Conversion time.
- Path-generation time.
- Job storage size.
- Maximum practical command count.
- Simulator performance.
- Browser upload performance.
- Flash storage usage.

The CYD is a constrained embedded platform.

Prioritize predictable memory use and responsiveness.

Avoid unnecessary dynamic allocation.

Avoid blocking UI operations.

Long-running processing tasks must report progress and support cancellation where practical.

Do not allow image processing to prevent the UI or safety subsystem from responding.

---

# 25. DEVELOPMENT MILESTONES

Implement incrementally.

Do not attempt to build everything in one unverified step.

Each milestone must produce a working, buildable result.

## MILESTONE 1 — Project foundation

- Repository structure.
- Build system.
- Portable C++ core.
- Desktop build.
- PlatformIO firmware target.
- CYD display initialization.
- LVGL integration.
- Basic logging.
- Initial documentation.

Acceptance:

Both desktop and embedded targets build successfully, subject to verified board support.

## MILESTONE 2 — UI framework

Implement:

- Main screen.
- Navigation.
- Artwork browser.
- Artwork details.
- Settings.
- Manual control.
- Drawing screen.
- Diagnostics.

Use placeholder data where hardware is unavailable.

Acceptance:

The touchscreen application is navigable and usable without Wi-Fi or motor hardware.

## MILESTONE 3 — Storage and artwork library

Implement:

- Internal filesystem.
- Artwork import.
- Artwork metadata.
- Thumbnails.
- Library management.
- Conversion profiles.
- Configuration persistence.

Acceptance:

The device can save, browse, retrieve, and delete artwork independently.

## MILESTONE 4 — Image-processing engine

Implement all required conversion algorithms.

Implement adjustment controls and profiles.

Implement browser and touchscreen previews.

Acceptance:

Test images can be processed reproducibly, and conversion results can be saved.

## MILESTONE 5 — Drawing pipeline

Implement:

- Drawing styles.
- Path generation.
- Continuous-path planning.
- Crosshatching.
- Path optimization.
- Job format.
- Job validation.
- Time estimation.

Acceptance:

A converted image can produce a valid, saved, hardware-independent drawing job.

## MILESTONE 6 — Motion and desktop simulator

Implement:

- Motion abstraction.
- Simulated motors.
- Position manager.
- Logical origin.
- Travel limits.
- Job execution.
- Pause/resume/stop.
- Virtual Etch A Sketch.

Acceptance:

A saved job can be executed and visualized in the simulator, including all connecting paths.

## MILESTONE 7 — Optional browser interface

Implement:

- Open Wi-Fi access point.
- HTTP API.
- WebSocket.
- Artwork upload.
- Browser artwork library.
- Conversion workstation.
- Drawing preview.
- Remote controls.
- Connection handling.

Acceptance:

The browser can manage artwork and jobs, but the device remains fully functional with Wi-Fi disabled.

## MILESTONE 8 — Integration and hardening

- Complete automated tests.
- Performance measurements.
- Memory optimization.
- Storage reliability.
- Error handling.
- Diagnostics.
- Documentation.
- Clean release build.

Acceptance:

The project meets the V1 acceptance criteria below.

---

# 26. V1 ACCEPTANCE CRITERIA

V1 is not complete until the following end-to-end workflow works:

1. Start Sketch-O-Tron.
2. Use the touchscreen without Wi-Fi.
3. Browse the internal artwork library.
4. Select an existing image.
5. Configure its image-processing algorithm.
6. Preview the converted image.
7. Generate the actual drawing paths.
8. Inspect the connected-path preview.
9. Save the drawing job.
10. Enter manual positioning mode.
11. Jog the simulated mechanism.
12. Establish a logical drawing origin.
13. Validate the drawing against travel limits.
14. Start the drawing.
15. Watch the virtual Etch A Sketch render the image.
16. Pause, resume, and stop the drawing.
17. Restart the application.
18. Verify that artwork, settings, and saved jobs remain available.
19. Verify that interrupted physical position is considered invalid.
20. Disable Wi-Fi and verify that the entire standalone workflow still works.

Also demonstrate the optional browser workflow:

1. Enable the open access point.
2. Connect a browser.
3. Upload an image.
4. Convert it.
5. Preview the actual drawing path.
6. Save the job.
7. Disconnect the browser.
8. Verify that the device can independently execute the saved job.

---

# 27. EXPLICITLY DEFERRED FEATURES

Do not make these dependencies of V1:

- Physical motor GPIO assignments.
- Final stepper driver selection.
- Final mechanical calibration.
- Battery charging hardware.
- Battery monitoring hardware.
- Accelerometer.
- Automatic shake detection.
- Automatic homing hardware.
- Limit switches.
- MicroSD.
- OTA updates.
- Cloud services.
- Mobile application.
- Internet dependency.
- Automatic recovery of interrupted drawings.

However, where appropriate, establish clean interfaces that permit these features to be added later.

---

# 28. DEVELOPMENT RULES

Follow these rules throughout implementation.

1. Inspect the repository and existing files before changing anything.
2. Do not overwrite existing work without understanding it.
3. Establish the actual CYD hardware configuration before configuring the embedded display and touch drivers.
4. Keep the core portable.
5. Use minimal, maintainable dependencies.
6. Avoid unnecessary abstractions, but maintain clear subsystem boundaries.
7. Do not invent hardware pin assignments.
8. Do not fabricate hardware status.
9. Do not implement fake functionality that appears operational.
10. Document incomplete features.
11. Build and test after each milestone.
12. Fix compiler warnings and test failures rather than hiding them.
13. Maintain reproducible builds.
14. Keep configuration and job formats versioned.
15. Provide useful diagnostics.
16. Do not block the UI during lengthy processing.
17. Never bypass motion validation.
18. Never automatically resume an interrupted drawing.
19. Never assume Wi-Fi is available.
20. Keep the device usable without external connectivity.

Before making significant architectural changes, explain the reasoning and expected impact.

When a requirement cannot be implemented on the CYD because of resource limitations, quantify the limitation and propose a practical solution rather than silently removing the feature.

---

# 29. REQUIRED DELIVERABLES

At the end of V1 implementation, provide:

- Complete source code.
- PlatformIO project.
- Desktop simulator.
- CMake build configuration.
- CYD firmware build.
- Browser interface.
- Image-processing modules.
- Drawing-path generation.
- Drawing-job format.
- Storage manager.
- Position manager.
- Motion abstraction.
- Automated tests.
- Test results.
- Performance report.
- Architecture documentation.
- API documentation.
- Build instructions.
- Flashing instructions.
- CYD configuration documentation.
- Known limitations.
- Deferred hardware integration requirements.

Provide a concise summary of what works, what has been tested, what remains incomplete, and what hardware information will be required next.

---

# 30. FIRST ACTION

Do not immediately generate the entire project in one large unverified code dump.

Start by:

1. Auditing the existing repository and development environment.
2. Confirming the target CYD board configuration and identifying any missing hardware documentation.
3. Proposing the final repository structure.
4. Establishing the portable core and desktop build.
5. Defining subsystem interfaces and data models.
6. Producing a milestone implementation plan with testable acceptance criteria.

Then begin Milestone 1.

Continue through milestones in order, maintaining a working build at each stage.

Do not stop after producing architecture documents or mockups. The goal is a working implementation.

**The ultimate objective is a polished, completely self-contained Sketch-O-Tron drawing machine whose software is ready to integrate with the physical motors once we select and characterize the hardware.**

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: HIGH
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: FEATURE (confidence medium)
  - validation: PASS
  - classifier_reason: request statement is framed as feature: framework
  - evidence: 'framework' [head]; 'design and implement' [body]; 'objective' [body]; 'implement' [body]; 'integration' [body]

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
- Work: WORK-000001
- Evidence: pending

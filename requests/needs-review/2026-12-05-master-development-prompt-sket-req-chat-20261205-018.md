# Request: # MASTER DEVELOPMENT PROMPT — SKETCH-O-TRON
# RESOURCE-EFFICIENT PROCESSING, BOU

**Request ID:** REQ-CHAT-20261205-018
**Source:** chat
**Type:** FEATURE
**Priority:** NORMAL
**Created:** 2026-12-05T13:46:57-05:00
**Status:** needs-review
**Attachments:** - none

## Original User Statement

> # MASTER DEVELOPMENT PROMPT — SKETCH-O-TRON
# RESOURCE-EFFICIENT PROCESSING, BOUNDED MEMORY & INCREMENTAL DRAWING ARCHITECTURE

**Initiative:** Memory Architecture and Processing Pipeline Modernization  
**Project:** Sketch-O-Tron  
**Target Hardware:** ESP32-2432S032C (ESP32-WROOM-32, 4 MB Flash, no PSRAM)  
**Display:** ST7789, 240 × 320  
**Storage:** MicroSD  
**Motor Platform:** Existing dual-stepper drawing system  
**Development Priority:** Reliability, predictable memory consumption, drawing quality, and responsiveness.

---

# 1. MISSION

Undertake a comprehensive architectural modernization of Sketch-O-Tron's image-processing, path-generation, motion-planning, and drawing-execution systems.

The current implementation experiences memory pressure and allocation failures during operations including:

- Image uploading.
- Image decoding.
- Image conversion.
- Dithering.
- Edge detection.
- Path extraction.
- Contour generation.
- Path optimization.
- Motion planning.
- Drawing execution.

These problems must be addressed systematically.

The objective is not merely to reduce the memory consumption of individual functions.

The objective is to establish a fundamentally more efficient processing architecture in which the device can process images and produce complex drawings using predictable, bounded working memory.

**Core architectural principle:**

Every processing stage must operate with a defined resource budget, explicit memory ownership, and a predictable working-memory requirement.

The system must be capable of processing images and drawing jobs that exceed the available RAM through incremental computation, streaming, compact intermediate representations, and selective use of external storage.

We must preserve existing drawing quality wherever possible.

Do not solve memory problems by indiscriminately reducing image resolution, removing details, limiting drawing complexity, or disabling existing algorithms.

Prefer better algorithms and more efficient representations.

---

# 2. DEVELOPMENT METHODOLOGY — AUDIT FIRST

Before changing code, conduct a thorough examination of the existing repository.

Do not immediately begin rewriting image-processing algorithms.

Document the current implementation of:

1. Image upload and reception.
2. Image file storage.
3. Image decoding.
4. Image normalization and scaling.
5. Grayscale conversion.
6. Thresholding.
7. Ordered dithering.
8. Error-diffusion dithering.
9. Atkinson dithering.
10. Stippling.
11. Halftoning.
12. Crosshatching.
13. Edge detection.
14. Contour extraction.
15. Path generation.
16. Path optimization.
17. Motion planning.
18. Stepper command generation.
19. Drawing execution.
20. Preview generation.
21. Cancellation and restart behavior.
22. SD-card access and temporary storage.

Identify:

- Every major memory allocation.
- Every full-image buffer.
- Every intermediate image representation.
- Every dynamically growing collection.
- Every vector, string, and container that may expand.
- Every place where data is copied unnecessarily.
- Every operation that retains data longer than necessary.
- Every potential memory leak.
- Every potential fragmentation source.
- Every large stack allocation.
- Every task and its stack allocation.
- Every filesystem buffer.
- Every queue that can grow without a strict bound.

Determine actual memory consumption, including the effects of the display driver, touch interface, filesystem, communications, FreeRTOS tasks, and motor-control subsystem.

Inspect the existing build configuration and determine which ESP32 memory capabilities are actually available.

Do not assume PSRAM exists.

Produce a written audit report containing:

- Existing pipeline architecture.
- Major memory consumers.
- Known failure points.
- Potential fragmentation sources.
- Existing algorithm characteristics.
- Opportunities for incremental processing.
- Risks associated with proposed changes.
- Recommended implementation sequence.

**Important:** Distinguish verified findings from suspected problems. Do not invent memory usage figures.

---

# 3. ESTABLISH A FORMAL RESOURCE MANAGEMENT SYSTEM

Introduce a centralized resource-management layer for major processing subsystems.

This should provide a consistent way to manage:

- RAM.
- Reusable working buffers.
- Temporary storage.
- Processing state.
- Cancellation.
- Progress.
- Resource diagnostics.

The implementation must remain lightweight and appropriate for the ESP32.

Do not introduce an elaborate general-purpose memory-management framework.

## 3.1 Memory accounting

Implement memory diagnostics that can report:

- Total heap.
- Free heap.
- Minimum-ever-free heap.
- Largest contiguous free block.
- Internal RAM availability.
- Allocated buffer-pool memory.
- Active processing allocations.
- Task stack high-water marks.
- Allocation failures.
- Allocation sizes.
- Peak memory consumption.

Use the ESP-IDF heap capabilities APIs where appropriate.

Where possible, distinguish internal 8-bit-capable heap from other memory regions.

Record memory statistics before and after each major processing operation.

Identify fragmentation independently from total memory consumption.

## 3.2 Memory reservations

Introduce a lightweight resource reservation interface.

Processing stages should declare their working-memory requirements before execution.

A request should either:

- Receive an appropriate working buffer.
- Receive a smaller supported processing configuration.
- Switch to a disk-backed strategy.
- Fail gracefully with a useful error.

Do not allow subsystems to assume that memory will be available simply because a previous allocation succeeded.

## 3.3 Buffer pools

Introduce reusable buffers for common operations.

Examples:

- Image row buffers.
- Grayscale buffers.
- Dithering error buffers.
- Neighborhood-processing buffers.
- Contour working buffers.
- Path serialization buffers.
- Motion command buffers.

Buffers should have explicit ownership and lifetimes.

Prefer deterministic allocation during initialization or at processing-stage boundaries.

Avoid repeated allocation and deallocation inside pixel-processing and motion-generation loops.

Do not retain unnecessary copies of data.

## 3.4 Allocation discipline

Establish coding rules:

- Avoid unbounded dynamic allocation.
- Avoid repeated std::vector growth in critical processing paths.
- Avoid repeated Arduino String concatenation for large datasets.
- Avoid allocating large objects on task stacks.
- Avoid unnecessary image copies.
- Avoid hidden allocations inside processing loops.
- Avoid memory allocation from motor timing-critical contexts.
- Validate all allocation sizes before allocation.
- Handle allocation failure explicitly.

Use fixed-capacity containers where practical.

Where dynamic allocation remains necessary, it must have a defined maximum or an explicit resource budget.

---

# 4. INTRODUCE A STANDARD INCREMENTAL PROCESSING INTERFACE

Major processing operations should support incremental execution.

Establish a common processing interface with capabilities conceptually similar to:

```cpp
class ProcessingOperation {
public:
    virtual bool begin(const ProcessingConfig& config) = 0;

    virtual ProcessingStatus processNextChunk(
        uint32_t workBudget
    ) = 0;

    virtual float progress() const = 0;

    virtual void cancel() = 0;

    virtual bool isComplete() const = 0;

    virtual ProcessingResult result() const = 0;

    virtual ~ProcessingOperation() = default;
};
```

Adapt this design to the existing architecture rather than introducing unnecessary virtual dispatch or allocations.

The interface should support:

- Initialization.
- Incremental execution.
- Progress reporting.
- Cancellation.
- Completion.
- Error reporting.
- Resource accounting.
- Optional checkpointing.

The work budget should permit cooperative execution without monopolizing the CPU.

A chunk can represent a row, tile, group of pixels, group of contours, or group of paths.

The implementation must allow each algorithm to select an appropriate processing unit.

---

# 5. INCREMENTAL IMAGE INGESTION AND NORMALIZATION

Modernize image uploading and decoding.

## 5.1 Upload handling

Avoid holding an entire uploaded image in RAM.

Where supported by the existing upload mechanism:

1. Receive data in bounded chunks.
2. Write directly to a temporary SD-card file.
3. Track received byte count.
4. Validate the expected file size.
5. Validate the completed file.
6. Finalize the upload only after validation succeeds.

Support cancellation and interrupted-upload recovery where practical.

A partially received image must never be mistaken for a valid completed image.

Preserve the existing upload interface and user experience.

## 5.2 Image decoding

Investigate incremental decoding capabilities of the existing image libraries.

Prefer row-based or tile-based decoding.

Do not assume every image format supports efficient sequential decoding.

Document the supported processing modes for each format.

Where an existing decoder requires full-image allocation, investigate alternatives before replacing it.

## 5.3 Image normalization

Establish a normalized image-access interface.

It should provide consistent access to:

- Pixel dimensions.
- Orientation.
- Aspect ratio.
- Pixel values.
- Image bounds.
- Color or grayscale information.

The normalized representation should not require a complete decoded image to reside in RAM.

Where possible, expose pixel rows or small tiles through a reusable buffer.

Maintain consistent coordinate mapping between source images, previews, and the physical drawing area.

---

# 6. INCREMENTAL IMAGE CONVERSION AND DITHERING

Modernize the existing conversion algorithms without changing their intended visual behavior.

Each algorithm must declare:

- Required input representation.
- Required working buffers.
- Processing unit.
- Neighboring-pixel requirements.
- Cross-row dependencies.
- Whether processing can be resumed.
- Whether tile processing is supported.
- Whether intermediate data must be persisted.

## 6.1 Thresholding

Implement direct pixel processing.

Thresholding should require constant working memory beyond its input/output buffers.

## 6.2 Ordered Bayer dithering

Use coordinate-based matrix lookup.

The algorithm must preserve global image coordinates.

Tile boundaries must not restart the Bayer pattern.

## 6.3 Floyd-Steinberg

Implement row-based error diffusion.

Use rolling error buffers rather than a full-image error map.

Preserve error propagation across row boundaries.

Verify that the incremental implementation produces equivalent output to the existing implementation.

## 6.4 Atkinson dithering

Use bounded neighboring-row error buffers.

Preserve the algorithm's original error-distribution behavior.

## 6.5 Stippling

Investigate incremental and tile-based approaches.

Preserve global density characteristics.

Avoid independently processing tiles in a way that creates visible discontinuities or uneven point distributions.

Where a multipass strategy is necessary, use a compact intermediate representation or external temporary storage.

## 6.6 Halftoning

Use bounded neighborhood processing or tile-based generation.

Preserve halftone phase and pattern alignment across tile boundaries.

## 6.7 Crosshatching

Generate hatch lines incrementally.

Avoid creating an unnecessarily large collection of individual line objects.

## 6.8 Edge detection

Investigate rolling row buffers for Sobel and other neighborhood-based operators.

Preserve neighboring-row context.

Do not introduce seams at processing boundaries.

## 6.9 Quality preservation

Create comparison tests between existing and modernized algorithms.

Use representative images including:

- Smooth gradients.
- Portraits.
- Fine fur.
- Dense foliage.
- Mechanical details.
- High-contrast logos.
- Fine geometric patterns.

Any intentional visual difference must be documented.

---

# 7. ESTABLISH A COMMON DRAWING INTERMEDIATE REPRESENTATION

This is a major architectural requirement.

Introduce a machine-independent drawing intermediate representation (Drawing IR).

The purpose is to separate:

1. Image conversion.
2. Geometric path extraction.
3. Path optimization.
4. Machine-specific motion planning.
5. Physical motor execution.

The Drawing IR must be compact, serializable, and suitable for incremental production and consumption.

It should support primitives such as:

- Points.
- Line segments.
- Polylines.
- Closed contours.
- Arcs where supported.
- Drawing paths.
- Travel movements.
- Path metadata.

Do not introduce unnecessary object hierarchies or heavyweight polymorphic structures.

Use compact coordinate representations appropriate for the drawing resolution.

Consider fixed-width integer coordinates.

For example:

```cpp
struct Point {
    int16_t x;
    int16_t y;
};
```

Validate coordinate limits and arithmetic.

## 7.1 Compact path storage

Investigate:

- Absolute coordinate encoding.
- Delta encoding.
- Run-length encoding.
- Compact path headers.
- Binary serialization.
- Optional compression.

Choose representations based on actual storage and processing costs.

Do not optimize for file size at the expense of excessive CPU or RAM consumption.

## 7.2 Path ownership

Define explicit ownership of generated geometry.

Once a path is serialized or transferred to the next processing stage, release the previous stage's working memory where appropriate.

Do not retain redundant copies of paths.

## 7.3 Serialization

Create a versioned binary Drawing IR format.

Include:

- Format version.
- Coordinate-system information.
- Drawing dimensions.
- Path count or completion metadata where available.
- Integrity checking.
- Optional checksums.
- Explicit completion status.

The format must support partial generation and validation.

---

# 8. INCREMENTAL PATH EXTRACTION

Modernize contour and path generation.

This is likely to be one of the most important sources of memory savings.

## 8.1 Run-length encoding

Investigate representing horizontal runs of pixels rather than individual black pixels.

Example:

```text
Row 0: 10-24, 38-52, 100-140
Row 1: 11-25, 37-54, 101-139
Row 2: 12-26, 36-55, 102-138
```

Use this representation where beneficial for:

- Logos.
- Silhouettes.
- Text.
- Thresholded images.
- Line drawings.

Do not force run-length encoding onto every image type.

## 8.2 Incremental contour extraction

Investigate row-based contour extraction with bounded active-contour state.

Maintain:

- Active contour identifiers.
- Current endpoints.
- Necessary neighboring-row context.
- Completed contours awaiting serialization.

Completed contours should be written to temporary storage or transferred downstream rather than retained indefinitely.

Handle contours that remain open across processing regions.

## 8.3 Connected components

Investigate memory-efficient connected-component labeling.

Use techniques such as:

- Row-based labeling.
- Label equivalence tracking.
- Bounded active-label tables.
- External storage for large intermediate datasets.

Account for worst-case images containing many disconnected regions.

Do not assume natural photographs represent worst-case behavior.

## 8.4 Path simplification

Introduce configurable geometric simplification where appropriate.

Possible techniques:

- Collinear-point removal.
- Duplicate-point removal.
- Short-segment filtering.
- Douglas-Peucker simplification.
- Curve approximation.

Simplification must respect the physical drawing resolution and configurable detail level.

Never silently discard meaningful geometry.

---

# 9. INCREMENTAL PATH OPTIMIZATION

Path ordering can have global dependencies.

Do not simply divide paths into arbitrary batches and optimize each batch independently without considering the consequences.

Investigate a hybrid strategy.

Recommended architecture:

1. Generate compact path metadata.
2. Store path endpoints and bounding boxes.
3. Perform lightweight global ordering using metadata.
4. Optimize local groups of paths.
5. Apply limited lookahead across group boundaries.
6. Serialize the final ordered drawing plan.

Separate path geometry from path-order metadata.

Avoid retaining duplicate copies of detailed geometry during optimization.

Provide an option to prioritize:

- Minimum travel distance.
- Reduced pen-up movement.
- Reduced excessive direction changes.
- Preservation of path grouping.
- Drawing order where required.

Preserve existing optimization capabilities where possible.

Measure actual travel-distance improvements against the existing implementation.

---

# 10. MOTION PLANNING AND EXECUTION

The motor-control subsystem must remain reliable and deterministic.

Memory optimization must never compromise step timing.

## 10.1 Bounded producer/consumer queues

Implement a fixed-capacity command queue between motion planning and execution.

The producer must stop when the queue is full.

The consumer must operate independently of image-processing workloads.

The queue must never grow without bounds.

## 10.2 Backpressure

Introduce backpressure throughout the pipeline.

If downstream processing cannot consume data quickly enough, upstream processing must pause.

Do not allow path generation or motion planning to accumulate unlimited work.

## 10.3 Motor timing isolation

Image processing, SD-card access, and display updates must never block critical step-generation timing.

Audit existing task priorities, interrupt behavior, and timing dependencies.

Ensure that motor execution does not depend on a low-priority task being scheduled at a particular moment.

Avoid dynamic allocation in timing-critical contexts.

## 10.4 Motion plan storage

Where appropriate, store the drawing plan externally and load bounded groups of commands into memory.

Do not require the entire motion command sequence to reside in RAM.

Preserve the existing start, stop, and restart semantics.

---

# 11. COOPERATIVE PROCESSING SCHEDULER

Introduce cooperative processing for lengthy operations.

The system must be able to perform bounded amounts of work and return control to the main application.

Support:

- Progress reporting.
- Cancellation.
- User-interface responsiveness.
- Watchdog servicing.
- Resource monitoring.
- Processing-stage transitions.

Do not let long-running operations monopolize the processor.

Do not make motor execution dependent on the image-processing scheduler.

Establish appropriate task priorities.

Use actual hardware measurements to select processing chunk sizes and execution budgets.

---

# 12. PREVIEW AND FINAL DRAWING SEPARATION

Introduce a clear distinction between preview generation and final drawing preparation.

## Preview

- Optimized for the 240 × 320 display.
- Small memory footprint.
- Fast to generate.
- Disposable.
- Does not require full path extraction.
- Does not require full motion planning.

## Final drawing representation

- Uses the actual machine drawing dimensions.
- Preserves required detail.
- Generated when the user requests drawing preparation.
- Uses compact Drawing IR.
- Can be stored externally.
- Can be processed incrementally.

Previewing a gallery image must not trigger unnecessary full-resolution path generation.

Changing preview settings should not retain obsolete intermediate representations.

---

# 13. SD CARD WORKSPACE AND TEMPORARY STORAGE

Introduce a lightweight temporary workspace abstraction.

Potential workspace contents:

```text
/tmp/
    upload.tmp
    normalized.tmp
    binary.tmp
    contours.tmp
    paths.tmp
    drawing.plan
    checkpoint.dat
```

These are conceptual intermediate artifacts. Do not create every file unnecessarily.

Use the SD card selectively as external working storage.

## Requirements

- Buffered reads and writes.
- Sequential access where possible.
- Appropriate block alignment.
- Compact binary representations.
- Explicit file lifecycle.
- Temporary-file cleanup.
- Validation before accepting completed artifacts.
- Recovery after interrupted processing.
- Detection of insufficient storage.
- Handling of missing or removed SD cards.

Consider write endurance and variable SD-card latency.

Avoid excessive small writes and unnecessary repeated rewriting of large datasets.

Keep original user images separate from temporary processing files.

---

# 14. CHECKPOINTING AND RESUMABLE PROCESSING

Introduce checkpoint support at meaningful processing boundaries.

Operations that should be evaluated for resumability:

- Image upload.
- Image normalization.
- Dithering.
- Edge detection.
- Contour extraction.
- Path generation.
- Path optimization.
- Motion-plan generation.

A checkpoint should record sufficient state to resume safely.

Possible information:

- Processing stage.
- Source-image identity.
- Source-image checksum.
- Algorithm and configuration.
- Completed row or tile.
- Intermediate-file offsets.
- Current contour state where necessary.
- Drawing IR format version.
- Checkpoint integrity information.

Do not checkpoint every pixel or movement.

Checkpoint at logical boundaries to limit SD-card wear.

Use transactional finalization:

1. Write intermediate data.
2. Flush where necessary.
3. Validate integrity.
4. Update checkpoint metadata.
5. Mark completed stages explicitly.
6. Finalize output only after successful validation.

Partially written files must never be interpreted as completed processing results.

## Physical drawing recovery

Treat physical drawing recovery as a separate problem.

After power interruption, the system must not assume the motors retained their previous position.

Recovery may require:

- Homing.
- Re-establishing the drawing origin.
- Verifying machine position.
- Validating the drawing plan.
- Requiring explicit user confirmation.

Do not automatically resume movement based solely on the last saved software coordinates.

---

# 15. DRAWING COMPLEXITY MANAGEMENT

Introduce a drawing-complexity estimation subsystem.

Before committing to expensive path generation or motion planning, estimate:

- Expected number of paths.
- Expected number of path segments.
- Expected total drawing distance.
- Expected travel distance.
- Expected processing time.
- Expected temporary storage requirements.
- Expected drawing time.

Use lightweight estimation techniques.

The estimate does not need to be perfectly accurate.

Its purpose is to identify unusually expensive images before the device exhausts its resources.

## Graceful complexity management

When an image is exceptionally complex, offer controlled alternatives:

- Reduce source resolution.
- Increase minimum point spacing.
- Simplify contours.
- Remove insignificant short paths.
- Reduce drawing detail.
- Select a different conversion mode.

These must be deliberate quality settings.

Never silently modify drawing quality to conceal a memory-management defect.

Where possible, present an estimated trade-off to the user.

---

# 16. PATHOLOGICAL INPUT HANDLING

Implement robust validation for all imported images.

Test and protect against:

- Extremely large image dimensions.
- Integer overflow.
- Corrupt image headers.
- Invalid compression data.
- Unsupported formats.
- Malformed SVG.
- Unusual aspect ratios.
- Very noisy images.
- Checkerboard patterns.
- Thousands of disconnected regions.
- Excessive contour counts.
- Degenerate paths.
- Zero-length segments.
- Coordinates outside machine bounds.

Calculate image sizes using overflow-safe arithmetic.

Validate dimensions before allocation.

Never trust metadata from uploaded files without validation.

Provide useful error messages rather than allowing crashes or memory exhaustion.

---

# 17. MEMORY OWNERSHIP AND CONCURRENCY

Define explicit ownership for each major working buffer and intermediate dataset.

Suggested responsibilities:

| Component | Ownership |
|---|---|
| Image loader | Input and decode buffers |
| Conversion engine | Reusable conversion buffers |
| Path generator | Active contour state |
| Motion planner | Bounded optimization workspace |
| Motor controller | Fixed command queue |
| Display subsystem | Preview and display buffers |
| Storage manager | Filesystem and scratch buffers |

Avoid multiple components independently retaining large copies of the same data.

Prefer explicit ownership transfer.

Audit all cross-task access.

Protect shared resources appropriately without introducing excessive locking.

Avoid blocking filesystem operations inside timing-critical motor-control paths.

Check stack usage independently from heap usage.

---

# 18. RESOURCE-AWARE PROCESSING MANAGER

Create a lightweight Processing Manager coordinating the major processing subsystems.

Responsibilities:

- Resource reservation.
- Buffer-pool access.
- Processing-stage coordination.
- Progress tracking.
- Cancellation.
- Temporary-storage allocation.
- Memory diagnostics.
- Error propagation.
- Checkpoint coordination.

It should not become a monolithic controller that owns every processing algorithm.

Subsystems should remain independently testable.

The Processing Manager should provide shared infrastructure, not replace specialized processing logic.

---

# 19. BUILT-IN MEMORY AND PERFORMANCE DIAGNOSTICS

Add an engineering diagnostics facility.

It should expose:

### System information
- Free heap.
- Minimum free heap.
- Largest contiguous block.
- Available internal RAM.
- Task stack high-water marks.
- SD-card free space.

### Per-stage information
- Processing duration.
- Memory before and after.
- Peak memory.
- Buffer-pool utilization.
- Temporary storage consumption.
- Input dimensions.
- Output size.
- Number of generated paths.
- Number of generated segments.
- Allocation failures.

### Reliability information
- Processing cancellations.
- Failed allocations.
- Filesystem errors.
- Invalid inputs.
- Checkpoint recovery events.
- Processing failures.

Make this information accessible through the existing development diagnostics mechanisms.

Avoid overwhelming the normal kiosk interface.

---

# 20. TESTING STRATEGY

Create a dedicated memory, performance, and reliability test suite.

## 20.1 Reference-image suite

Include:

- Smooth grayscale gradient.
- Human portrait.
- Wolf fur.
- Dense foliage.
- Mechanical pocket watch.
- High-contrast logo.
- Fine geometric pattern.
- Mountain landscape.
- Dense architectural illustration.

## 20.2 Pathological-image suite

Include:

- Completely black image.
- Completely white image.
- Single-pixel pattern.
- Checkerboard.
- Random noise.
- Alternating horizontal lines.
- Alternating vertical lines.
- Thousands of isolated dots.
- Extremely dense connected regions.
- Very thin contours.
- Extremely long continuous contours.

## 20.3 Lifecycle tests

Test:

- Repeated image conversions.
- Repeated algorithm changes.
- Repeated preview generation.
- Repeated uploads.
- Cancellation during every major processing stage.
- SD-card removal.
- Low storage.
- Interrupted upload.
- Interrupted conversion.
- Interrupted path generation.
- Power interruption during checkpoint writing.
- Repeated drawing-plan loading.

## 20.4 Memory acceptance criteria

Establish measured hardware-specific limits.

The implementation must demonstrate:

1. No progressive memory leak across repeated conversions.
2. No unbounded growth in path collections.
3. No unbounded queue growth.
4. No uncontrolled fragmentation.
5. Graceful handling of allocation failure.
6. No motor timing degradation caused by image processing.
7. No unnecessary full-resolution intermediate image copies.
8. Correct cleanup after cancellation.
9. Correct recovery from interrupted processing.
10. Predictable memory consumption for each supported algorithm.

Compare memory consumption against the original implementation.

Do not claim bounded memory based solely on successful processing of a few small images.

Demonstrate behavior using increasingly large and increasingly complex test images.

---

# 21. PERFORMANCE AND QUALITY REQUIREMENTS

Memory optimization must not introduce unnecessary processing delays.

Measure:

- Upload throughput.
- Decode throughput.
- Conversion throughput.
- Path-generation throughput.
- Optimization time.
- Drawing-plan loading time.
- Preview generation time.
- Overall time to first drawing command.

Evaluate the trade-offs between:

- RAM consumption.
- SD-card traffic.
- CPU utilization.
- Processing latency.
- Output quality.

Maintain existing algorithm behavior unless a deliberate improvement is documented.

Where incremental processing produces different results from the original algorithm, investigate whether the difference is an implementation error or an intentional change.

Do not sacrifice visual quality merely to achieve a smaller working set.

---

# 22. IMPLEMENTATION PHASES

Implement this initiative incrementally.

Do not attempt a complete rewrite in one change.

## Phase 1 — Forensic Audit and Baseline

Deliver:

- Complete pipeline architecture report.
- Memory allocation inventory.
- Heap and fragmentation measurements.
- Stack usage measurements.
- Processing performance baseline.
- Identified failure points.
- Prioritized modernization plan.

No major architectural changes until the baseline is established.

## Phase 2 — Resource Management Foundation

Implement:

- Memory diagnostics.
- Buffer pools.
- Resource accounting.
- Processing cancellation.
- Temporary storage abstraction.
- Processing status reporting.

Validate that this foundation does not regress existing behavior.

## Phase 3 — Incremental Image Processing

Modernize:

- Image uploading.
- Decoding where supported.
- Normalization.
- Grayscale conversion.
- Thresholding.
- Bayer dithering.
- Floyd-Steinberg.
- Atkinson.
- Edge detection.
- Halftoning.
- Crosshatching.
- Stippling where practical.

Verify output equivalence and memory improvements.

## Phase 4 — Drawing IR and Path Generation

Implement:

- Compact Drawing IR.
- Binary serialization.
- Incremental run generation.
- Incremental contour extraction.
- Connected-component handling.
- Compact coordinate storage.
- Path simplification.
- Temporary path storage.

## Phase 5 — Path Optimization and Motion Pipeline

Implement:

- Compact path metadata.
- Global lightweight path ordering.
- Local path optimization.
- Bounded lookahead.
- Fixed-capacity motion queues.
- Producer/consumer coordination.
- Motion-plan serialization.

Validate that motor timing remains reliable.

## Phase 6 — Resumability and Fault Tolerance

Implement:

- Checkpoint metadata.
- Processing recovery.
- Temporary-file validation.
- Interrupted-operation handling.
- Drawing-plan recovery.
- Physical position recovery workflow.

## Phase 7 — Stress Testing and Acceptance

Complete:

- Pathological-image testing.
- Long-duration tests.
- Repeated-conversion tests.
- Memory-leak tests.
- SD-card failure tests.
- Hardware validation.
- Performance comparisons.
- Documentation.

---

# 23. NON-NEGOTIABLE CONSTRAINTS

Throughout implementation:

1. Preserve existing functionality.
2. Preserve the current kiosk interaction model.
3. Preserve the existing motor-control architecture unless changes are demonstrably necessary.
4. Do not assume PSRAM.
5. Do not introduce unnecessary dependencies.
6. Do not silently reduce image quality.
7. Do not allow unbounded dynamic memory growth.
8. Do not allow image processing to interfere with deterministic motor execution.
9. Do not retain unnecessary copies of intermediate data.
10. Do not assume that SD-card writes are instantaneous.
11. Do not treat software coordinates as proof of physical machine position after interruption.
12. Do not replace working algorithms without comparison testing.
13. Do not conceal resource failures.
14. Do not declare completion without actual hardware validation.

All changes must be compatible with the actual ESP32-2432S032C target.

---

# 24. FINAL DELIVERABLES

Produce:

1. Architecture and memory audit.
2. Baseline performance report.
3. Resource-management subsystem.
4. Reusable buffer-pool implementation.
5. Incremental processing framework.
6. Incremental image-conversion implementations.
7. Compact Drawing IR.
8. Incremental path-generation implementation.
9. Optimized path-planning implementation.
10. Bounded motion command queue.
11. Temporary storage abstraction.
12. Checkpoint and recovery infrastructure.
13. Processing complexity estimator.
14. Memory and performance diagnostics.
15. Automated regression tests.
16. Pathological-image test suite.
17. Hardware validation report.
18. Updated architecture documentation.

Provide a clear summary of:

- What changed.
- Why it changed.
- Memory improvements measured.
- Processing-time changes.
- Drawing-quality comparisons.
- Remaining limitations.
- Known risks.
- Recommended next steps.

---

# 25. DEFINITION OF SUCCESS

Sketch-O-Tron should ultimately be able to:

1. Accept images without requiring the complete upload to reside in RAM.
2. Decode and process images incrementally where supported.
3. Run dithering algorithms with bounded working memory.
4. Generate drawing geometry without retaining every intermediate pixel or contour in RAM.
5. Optimize large drawing jobs without loading all detailed geometry into memory.
6. Feed the motor controller through bounded queues.
7. Maintain a responsive interface during lengthy operations.
8. Cancel operations safely.
9. Recover from interrupted processing.
10. Detect pathological input before resource exhaustion.
11. Provide measurable resource statistics.
12. Maintain drawing quality.
13. Run reliably through repeated large-image workloads without requiring a reboot.

**The ultimate goal is to make image complexity primarily a question of processing time and available storage, rather than a question of whether the ESP32 has enough RAM to hold every intermediate representation simultaneously.**

---

# ARCHITECTURAL DESIGN PHILOSOPHY

Sketch-O-Tron is a small embedded drawing machine, but it should be engineered with the same discipline used in larger industrial processing systems.

We should think in terms of:

- Data streams rather than giant buffers.
- Compact representations rather than heavyweight objects.
- Explicit resource budgets rather than optimistic allocations.
- Incremental computation rather than monolithic operations.
- Bounded queues rather than unlimited accumulation.
- Persistent intermediate jobs rather than fragile in-memory state.
- Measured performance rather than assumptions.

The drawing job should become a first-class object, independent of its original image and independent of the physical motor controller.

The system should be able to transform artwork into a compact, validated drawing plan, store that plan, and execute it incrementally.

**Most importantly: Do not optimize individual functions in isolation. Modernize the complete data lifecycle, from the moment an image arrives until the final motor movement is executed.**

This is a foundational architecture initiative intended to make future Sketch-O-Tron capabilities possible without repeatedly encountering the same memory limitations.

## Classification

- Type: FEATURE (final; validated by `scripts/request_classification.py`, REQ-DEVOPS-045)
- Priority: NORMAL
- Source: chat
- classification:
  - proposed_type: FEATURE (override)
  - final_type: FEATURE
  - heuristic_type: CRASH (confidence high)
  - validation: PASS
  - classifier_reason: override FEATURE accepted (text alone suggests CRASH: reported fatal runtime failure: crashes)
  - evidence: 'objective' [head]; 'objective' [head]; 'implementation of' [body]; 'capabilities' [body]; 'Produce' [body]

## Inferred Intent (agent interpretation — not user statement)

Intent: implement requested capability per classification; derive requirement, implement, test, verify.
Conversational context: Pasted by the owner on 2026-12-05 while REQ-CHAT-20261205-016 (SVG gallery) was in progress; the owner asked to claim it as a parallel task. Phase 1 (audit and baseline) comes first: no major architectural change before the baseline. Related: REQ-CHAT-20261205-017 (porting the PC vectorizer to the firmware) overlaps phases 4-5; streamed uploads (5.1) would also lift the 64 KB SVG upload limit found in REQ-016.

## Observed / Unknown

- Observed: see original statement above.
- Unknown: exact scope — agent to derive
- Follow-ups will be appended under ## Follow-up Context


### Follow-up 2026-12-06T02:40:06.641071+00:00

> run a full memory optimization pass on the application, reclaim as many byte as possible from all areas of the program. run a full code analysis, determine if you can re-use buffers for multiple purposes / get creative with memory conservation



### Follow-up 2026-12-06T01:55:15.902713+00:00

> Waive all three (the owner's answer, 2026-12-05, to: three work records can't close because an old linked test run failed only on the README length and a racy panel test, both fixed; their tests pass on the current code; waive, change the gate, or leave them open?)



### Follow-up 2026-12-05T19:23:19.854916+00:00

> the board that we have been using is the one we will continue to use - ignore the prompts' board id - it is inaccurate. go with other recommendations. Do what you need to do to make room and to optimize for memory. I very much want the more accurate drawings and the supporting algorithm on the board.


## Follow-up Context

Pasted by the owner on 2026-12-05 while REQ-CHAT-20261205-016 (SVG gallery) was in progress; the owner asked to claim it as a parallel task. Phase 1 (audit and baseline) comes first: no major architectural change before the baseline. Related: REQ-CHAT-20261205-017 (porting the PC vectorizer to the firmware) overlaps phases 4-5; streamed uploads (5.1) would also lift the 64 KB SVG upload limit found in REQ-016.

## Processing Notes

- This is the canonical persistent request artifact. Conversation history is contextual evidence; this file is authoritative.
- After intake, workflow is `requests/inbox -> processing -> intent -> requirement -> work -> implementation -> test -> verification -> documentation -> complete` per `docs/process/state-model.md` and `docs/process/autonomous-operating-model.md`.
- Next: agent claims via `scripts/claim.py`, then `scripts/preflight.py`, then requirement/work linkage.

## Traceability

- Intent: pending (created from this request)
- Requirement: pending
- Work: WORK-000080, WORK-000084, WORK-000085, WORK-000086, WORK-000088, WORK-000089, WORK-000101, WORK-000103, WORK-000104, WORK-000115, WORK-000123, WORK-000126
- Evidence: pending

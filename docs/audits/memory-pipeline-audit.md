# Memory and Processing Pipeline Audit — Phase 1 Baseline

**Request:** REQ-CHAT-20261205-018 ("Master development prompt: resource-efficient
processing, bounded memory and incremental drawing architecture"). This file
delivers only **Phase 1, Forensic Audit and Baseline**. Phases 2–7 wait for
the owner's go-ahead and for board time.
**Work:** WORK-000080. **Evidence:** VER-000082 (the test run, the host
measurement harness and its output).
**Requirements touched:** none changed. The baseline relates to SOT-STO-003
(resource limits) and SOT-PERF-001 (performance is measured).
**Code basis:** commit `673fa25`, read in a clean worktree. All `file:line`
references point to that commit.
**Date:** 2026-12-05. §16 (2026-12-06) records the memory optimization pass
that followed (WORK-000101 and later); its code basis is `d9e9888` and later.

> **Status of this document.** It is an audit and a plan, not a requirement.
> It does not change any behaviour or limit. Where it recommends a change,
> that change needs its own request, work record and (for architecture) ADR.

### Reading this report

Every finding carries one of four labels:

| Label | Meaning |
|---|---|
| **Verified (code)** | Read in the code at the cited line. |
| **Verified (host)** | Measured on the development PC with the device's limits (`ResourceLimits::embedded()`), by this audit or by an existing test. Host figures count the bytes requested. Pointers and container headers are twice the device's size on a 64-bit host, and the ESP32 heap adds a few bytes per block (its block header and the canaries of light heap poisoning), which the host figures leave out. |
| **Verified (board, recorded)** | Measured on the real board in an earlier request. The source is cited. This audit did not use the board (see "Constraints"). |
| **Reported (REQ-016)** | Measured by the agent working on REQ-CHAT-20261205-016 on its SVG code before it was committed (as `c9e093d`), and passed to this audit. Not re-measured here. |
| **Suspected** | Follows from the code or from indirect evidence, but has not been measured. Each one names the measurement that would settle it. |

No memory figure in this report was invented. A figure that does not exist
yet is listed under "Pending hardware measurements" (§6.5), with the command
that will produce it.

**Constraints of this audit.**

* The board was not opened, flashed or read. The owner was using the
  machine, and REQ-CHAT-20261205-016 will flash it later.
* While this audit was made, REQ-CHAT-20261205-016's SVG work was in
  progress in the main worktree. It was committed afterwards as `c9e093d`.
  That work adds:
  * an SVG reader that streams the file (`core/drawing/svg.*`);
  * an `Algorithm::Vector` with a "lines" look;
  * SVG artworks in the library;
  * streamed originals.

  This audit is based on `673fa25`, which comes before that commit. The SVG
  work is mentioned only where it changes a recommendation.

---

## 1. Summary

### 1.1 The ten most important findings

| # | Finding | Label |
|---|---|---|
| F1 | **The heap budget is small and is spent mostly outside the pipeline.** <ul><li>Static RAM is 82,676 B, including the LVGL pool (28 KB) and the 2 KB step ring.</li><li>The last recorded `ready:` line shows 124,564 B free, largest block 69,620 B, on a build with the 16 KB loop stack (VER-000081).</li><li>The Wi-Fi access point takes about 70 KB.</li><li>A mounted memory card takes 24–26 KB.</li><li>The lowest free heap recorded during the dense sweep is 8.7–14.2 KB with Wi-Fi on (`docs/PERFORMANCE.md`).</li></ul> | Verified (build output; board, recorded) |
| F2 | **Image decoding is the largest single peak, and it is not budgeted.** On the host, at the device's limits, `decodeImage` needs, above the encoded file: <ul><li>36.9 KB for a 160×114 grey PNG;</li><li>82.8 KB for a 160×160 baseline JPEG;</li><li>159.6 KB for a 160×160 progressive JPEG;</li><li>154.7 KB for a 160×160 RGB PNG (largest block 76,960 B);</li><li>206.2 KB for a 160×160 RGBA PNG (largest block 102,560 B).</li></ul> The last three cannot fit on the device at all, and the JPEG case barely fits with Wi-Fi on. The code checks only the file size and the pixel count, not the decoder's working memory (`core/image/decode.cpp:136-196`). | Verified (host); consistent with incidents H and I (§5) |
| F3 | **An upload is held twice in RAM before it is decoded.** `onBody` allocates one block of the full body size (`firmware/src/web_server.cpp:50`). `onRequest` copies that block into `req.body` before freeing it (`web_server.cpp:132-133`). The peak is therefore 2 × N in two contiguous blocks, and N stays live during the decode. Note: SOT-STO-003 says "the upload buffer is released before the decode". That is true of the first copy only. | Verified (code) |
| F4 | **The pipeline already streams its largest outputs.** <ul><li>Strokes spill to `/tmp/strokes-<n>.scratch` beyond 2 KB.</li><li>The planned path spills to `/tmp/path.scratch` beyond 8 KB.</li><li>Jobs are validated, previewed, executed and downloaded as streams.</li><li>Working structures are sized from the free heap.</li></ul> What is **not** incremental: the working canvas, the mask, the edge and outline copies, and the decoder. Each is one full W×H image. With the dense settings the pipeline's peak on the host is 36–91 KB at 160 px and 27–58 KB at 112 px (§6.1). | Verified (code, host) |
| F5 | **Several stages hold three to five full images at once.** At 160×114 one image is 18,240 B. The worst cases: <ul><li>contour + sketch or outline + shading keeps tone, mask, the edge mask `em` and the tracing copy `work` together (`core/drawing/styles.cpp:640-650, 498-503`);</li><li>halftone keeps 25.7 KB of `dots` through stroke generation and planning even for the raster style, which never reads them (`core/image/convert.cpp:242`; `core/application/pipeline.cpp:77-110`).</li></ul> | Verified (code, host) |
| F6 | **The heap measurably fragments.** <ul><li>After 16 PNG decodes at start-up: free 124,664 B, largest block 47,092 B (VER-000080).</li><li>After the access point has been on once, free heap stays at about 91 KB instead of 127 KB, so every later conversion runs at 112 px (`docs/PERFORMANCE.md`, simple-mode section).</li></ul> Sources in the code: <ul><li>a 12 KB task stack created and freed for every conversion;</li><li>24–26 KB of card driver mounted and unmounted around each conversion;</li><li>`std::string`/`std::vector` growth by doubling;</li><li>a `std::deque` in the motion queue;</li><li>a JSON tree rebuilt four times a second (§7).</li></ul> | Verified (board, recorded; code). The cause of the 91 KB is suspected. |
| F7 | **The test suite's memory checks cannot see the image buffers.** `tests/support/alloc_track.h` replaces `operator new` only. `GrayImage` pixels (`malloc`, `core/image/image.cpp:88`) and stb_image (`malloc`) are not counted. So `memory_every_style_at_its_densest_converts_within_the_device_heap` (56 KiB cap) leaves out the largest blocks. The harness of this audit counts both (§6.1). | Verified (code, host) |
| F8 | **Stack high-water marks are measured only for the loop task.** <ul><li>Loop task: 3,888 B of 16,384 never used at the lowest, during PNG imports at start.</li><li>`sot-process` (12 KB), `sot-motion` (4 KB), `sot-step` (4 KB) and `async_tcp` (16 KB): never measured, and the firmware has no command that reports them.</li></ul> The framework is built with `CONFIG_FREERTOS_USE_TRACE_FACILITY=y`, so all tasks can be listed at run time. | Verified (code, sdkconfig; board, recorded) |
| F9 | **Feeding the motor depends on the low-priority loop task.** <ul><li>The motion queue (32 blocks, `core/motion/motion_engine.h:51`) is refilled only from `Application::tick()` in the Arduino loop task (`core/application/app.cpp:1197`), at priority 1, under `appLock`.</li><li>An HTTP request holds `appLock` for its whole handling (`web_server.cpp:138-141`), and an upload decodes inside it.</li><li>The look-ahead always plans to come to rest at the end of the queue (`motion_engine.cpp:123`), so a queue that runs dry slows the stylus down rather than losing steps, but the drawing stalls.</li><li>The queue is a `std::deque`: it allocates chunks in `enqueue()` on the loop task (`motion_engine.cpp:100`) and frees them in `advance()` on the motion task (`:233`).</li></ul> | Verified (code). The stall is suspected; it needs a queue-depth measurement. |
| F10 | **The app partition is nearly full: about 40 KB are left with the SVG work.** <ul><li>At `673fa25`: `firmware.bin` is 2,009,616 B in the 2,097,152 B factory partition (`firmware/partitions.csv`), 95.8 % full, 87,536 B left. Env `cyd-i2c100`. The same figure was measured independently by REQ-016 in its own clean worktree.</li><li>With REQ-016's SVG support (measured by REQ-016 just before it was committed as `c9e093d`): 2,056,512 B, 98.1 % full, **40,640 B left**; static RAM 82,740 B (+64 B).</li></ul> Phases 2–7 and REQ-017's port of the PC vectorizer must fit in about 40 KB, or the plan must first make room. Options: trim code, or take space for a larger app partition from LittleFS, which holds the conversion's scratch files and the settings. A new partition table erases the internal LittleFS store: a destructive migration, which needs the owner and an ADR. | Verified (build) at `673fa25`; Reported (REQ-016) with SVG |

### 1.2 What the request assumes and the code does not have

| Request item | State in the code |
|---|---|
| Target "ESP32-2432S032C, ST7789" | **Conflict** (§2.1). The code targets the resistive ESP32-2432S028R with an ILI9341 panel. GT911 capacitive boards (such as the 032C) get display and touch, but **no motor output**. |
| 9. Atkinson dithering | **Does not exist.** Algorithms: Threshold, Floyd-Steinberg, Bayer, Halftone, Stipple, Contour, Grayscale (`core/image/settings.h:18`). REQ-016 adds Vector. |
| 8.3 Connected-component labelling | **Does not exist.** Outlines are traced by an 8-connected walk over a full mask (`styles.cpp:245-320`). |
| 13. MicroSD as working storage | **Deliberately not used.** Scratch files are always on the internal LittleFS (`app.cpp:23-26, 403-406`), because a mounted card costs 24–26 KB of heap (incident E). Only artwork, jobs and history live on the card. |
| 7. A machine-independent Drawing IR | **Partly exists.** <ul><li>The job file is a versioned, CRC-checked, delta/varint-encoded, streamed path (`core/jobs/job.h:1-20`): the *ordered machine path*, at about 2 bytes per movement.</li><li>The pre-ordering geometry is the `StrokeStore` record format: uncompressed `float` points, 8 B each (`core/drawing/stroke_store.h:11-14`; `Pt` in `core/drawing/geometry.h:14-16`). It has no version, no checksum and no completion flag.</li></ul> |
| 10.1 A fixed-capacity command queue | **Exists**, with two stages: `MotionEngine` (32 blocks, bounded, but a `std::deque`), then `StepExecutor` (a 256-event fixed ring, backlog limit 64). |
| 3.1 Memory diagnostics | **Partly exists.** <ul><li>free / min / largest (8-bit) through the API and the console;</li><li>the loop-stack high-water mark;</li><li>per-stage heap lines at Debug level (`app.cpp:495-499`).</li></ul> Missing: other tasks' stacks, allocation failures, peaks per stage, internal RAM versus the 32-bit region. |
| 14. Checkpointing and resumable processing | **Does not exist.** <ul><li>A conversion is all-or-nothing.</li><li>Writes are atomic (`.tmp` plus rename, `core/storage/filesystem.h:109-126`).</li><li>Physical drawings are never resumed, by rule (SOT-PROD-004; `app.cpp:156-165`).</li></ul> |
| 15. A complexity estimator | **Partly exists.** <ul><li>Raster sets count their points before planning and refuse an oversized drawing (`core/drawing/planner.cpp:505-510`).</li><li>The drawing time is estimated in the same pass.</li><li>Stippling reports its reductions.</li></ul> Missing: an estimate before the stroke stage for the other styles. |

### 1.3 Recommended order

The plan is in §12. The order:

1. **Phase 2:** the flash budget (about 40 KB left after REQ-016) and measurement and diagnostics first, then the two cheap memory fixes (upload copy, decode budget).
2. **Phase 3:** a row-streamed image path: ingest → canvas → mask without full intermediate copies, and a streamed upload to a file (this also lifts REQ-016's 64 KB SVG limit).
3. **Phases 4–5:** together with REQ-CHAT-20261205-017. A versioned stroke IR with integer coordinates, then metadata-based ordering. The motion side needs only small changes.
4. **Phase 6:** checkpoints only at the stroke-file and path-file boundaries.
5. **Phase 7:** acceptance on the board.

Two decisions belong to the owner first (§13): the target board and the flash partition.

---

## 2. Target hardware and memory as built

### 2.1 Target board conflict (recorded, not resolved here)

**What the request says.** "Target Hardware: ESP32-2432S032C (ESP32-WROOM-32, 4 MB Flash, no PSRAM). Display: ST7789, 240 × 320". Constraint 23.14: "All changes must be compatible with the actual ESP32-2432S032C target."

**What the code and records say.**

* `AGENTS.md` (Deployment): the deliverable is the firmware for the **ESP32-2432S028R**.
* `platformio.ini`:
  * the default environment `cyd` is the resistive board with an ILI9341 panel (`SOT_PANEL=1`);
  * `cyd-st7789` is an ST7789 variant of the *resistive* board, marked "not verified on hardware";
  * `cyd-i2c100` is "the owner's board while V3 is brought up". It is the environment built for this audit and recorded in the latest flash records.
* `firmware/include/board.h:1-20` and `docs/CYD_CONFIGURATION.md:1-23`:
  * one image supports both variants, detected at start-up;
  * resistive: ESP32-2432S028R, XPT2046;
  * capacitive: GT911 boards, "e.g. the ESP32-2432S032C", with an ST7789 panel assumed because its registers read back 0.
* The development board (MAC …39:1f:60) is resistive with an ILI9341-type panel. A capacitive board was flashed once, by mistake.
* **The V3 motor bus does not exist on the capacitive variant.** The MCP23017 is on IO21/IO22, and on GT911 boards IO21 is the touch interrupt: "The capacitive variant (IO21 = touch interrupt) never gets the bus" (`board.h:38-47`; `mcpMotorBegin()` returns `nullptr` when `!cydBoard().motorBus`, `firmware/src/esp_mcp.cpp:283`).

**What it means for memory.** Both boards use the same ESP32 module class: 4 MB flash, no PSRAM, and the same partition table and heap. Measured on the development board: no PSRAM, about 237 KB of heap before the application (`docs/CYD_CONFIGURATION.md:29-31`). This audit's memory findings therefore apply to both boards. The motion findings (F9, §4.6) apply only where the motor bus exists, which today is the 028R.

**What it means for the request.** The two documents disagree about the target. Following AGENTS.md ("If requirements, architecture, tests, or code conflict"), the conflict is recorded here and in the work record, and the target is **not** changed. Options for the owner are in §13.

### 2.2 Memory capabilities of the build (verified, build of `673fa25`, `cyd-i2c100`)

| Item | Value | Source |
|---|---|---|
| Static data + bss (DRAM) | 25,556 + 57,120 = **82,676 B** | `xtensa-esp32-elf-size -A firmware.elf`; PlatformIO "RAM: 82676" |
| Largest static objects | <ul><li>LVGL pool `work_mem_int` 28,672 B</li><li>`port_IntStack` 4,192 B</li><li>`g_cnxMgr` (Wi-Fi) 4,040 B</li><li>`exec` (StepExecutor and its 256-event ring) 2,280 B</li><li>crc32 table 1,024 B</li></ul> | `xtensa-esp32-elf-nm -S --size-sort` |
| LVGL pool | 28 KB static; recorded peak 13,884 B (simple mode) and 14,784 B (full mode) | `ui/cyd/lv_conf.h:17`; `docs/PERFORMANCE.md` |
| Display draw buffer | 320 × 15 × 2 = **9,600 B**, DMA-capable heap, single buffer, partial mode | `firmware/src/cyd_display.cpp:23, 304-306` |
| PSRAM | The precompiled Arduino libraries are built with `CONFIG_SPIRAM=y, CONFIG_SPIRAM_USE_MALLOC=y`, so support is compiled in. The board has none, so every allocation is internal. The code makes no PSRAM assumption. | `framework-arduinoespressif32-libs/esp32/sdkconfig`; CYD_CONFIGURATION.md:31 |
| Heap figures: two bases | <ul><li>Boot and 60 s lines: `ESP.getFreeHeap()` / `getMaxAllocHeap()`, which include a 32-bit-only (IRAM) region.</li><li>API and console `heap`: `heap_caps_*(MALLOC_CAP_8BIT)`, what `malloc` can actually use.</li></ul> The two are not comparable. | `firmware/src/main.cpp:215, 272-274, 300-305`; `esp_platform.cpp:288-296`; `docs/PERFORMANCE.md:416-418` |
| Flash, app partition | `firmware.bin` 2,009,616 B of 2,097,152 B (**95.8 %**, 87,536 B left). With REQ-016's SVG support (`c9e093d`): 2,056,512 B (**98.1 %**, 40,640 B left; reported by REQ-016) | `firmware/partitions.csv`; build output; REQ-016 (`pio run -e cyd-i2c100`, 2026-12-05) |
| Flash, LittleFS | 0x1F0000 = 2,031,616 B (scratch files, settings; artwork and jobs when no card is present) | `partitions.csv`; CYD_CONFIGURATION.md |
| Task watchdog | 5 s | sdkconfig `CONFIG_ESP_TASK_WDT_TIMEOUT_S=5` |
| Wi-Fi buffers | static RX 8, dynamic RX 32, dynamic TX 32 (about 1.6 KB each when in use) | sdkconfig |
| Heap poisoning | light (canary per block) | sdkconfig `CONFIG_HEAP_POISONING_LIGHT=y` |
| Stack overflow check | canary | sdkconfig |
| FreeRTOS trace facility / run-time stats | on: `uxTaskGetSystemState()` can report every task's stack high-water mark | sdkconfig |
| FAT long file names | buffer on the **calling task's stack** (`CONFIG_FATFS_LFN_STACK=y`, 255 characters, about 512 B) | sdkconfig |
| LittleFS cache | 512 B, lookahead 128 | sdkconfig |

### 2.3 Resident heap consumers (outside a conversion)

| Consumer | Size | Label | Source |
|---|---|---|---|
| Wi-Fi access point running | about 70 KB | Verified (board, recorded) | PERFORMANCE.md (178 → 108 KB free) |
| Memory card mounted | 24–26 KB (SPI driver, FAT, and buffers for up to `SOT_SD_MAX_FILES` 4 open files; the split between them is not measured) | Verified (board, recorded) | mounted at `esp_platform.cpp:170`; incident E |
| Loop-task stack (heap-allocated at start) | 16,384 B (was 8 KB) | Verified (code) | `main.cpp:34-35` |
| `async_tcp` task stack | 16,384 B | Verified (build flag) | `platformio.ini` `CONFIG_ASYNC_TCP_STACK_SIZE` |
| `sot-motion`, `sot-step` stacks | 4,096 B each | Verified (code) | `main.cpp:271`; `esp_mcp.cpp:291` |
| `Application` object | 3,096 B (sizeof on the target), plus the members below | Verified (target compiler) | |
| `Library`: artworks | `ArtworkMeta` 360 B × up to 64 = 23,040 B in **one** vector block, plus name strings over 15 characters | Verified (target sizeof; code) | `core/storage/library.h:32, 180` |
| `Library`: jobs | `JobSummary` 168 B × up to 64 = 10,752 B | Verified (target sizeof) | `library.h:33, 181` |
| `Library`: history | `HistoryEntry` 96 B × 30 | Verified | `library.h:34` |
| `Library`: thumbnail cache | one 64×48 = 3,072 B | Verified (code) | `library.cpp:354-372` |
| Logger ring | 48 × `LogEntry` (72 B) plus tag and message strings up to 160 characters | Verified (code) | `app.cpp:59`; `logger.cpp:7-27` |
| UI preview | `GrayImage` 168 × 120 = **20,160 B**, kept while the full-mode Convert screen exists | Verified (code) | `ui/cyd/ui.h:200`; `ui_work.cpp:52-79` |
| UI thumbnails | one `GrayImage` (3,072 B) plus a descriptor per card on the shown page | Verified (code) | `ui.cpp:490, 587`; `ui_work.cpp:419` |
| Workspace after a conversion | tone and mask (2 × 18,240 B at 160 px), `dots`, and the path (≤ 8 KB in memory, else on file) | Verified (code) | `app.h:91-105`; `app.cpp:520-552` |
| Gallery index | 16 B per picture (≤ 256) plus categories | Verified (code comment) | `core/storage/gallery.h:21-25` |
| Motion queue | ≤ 32 `Block`s in a `std::deque` (allocated in chunks) | Verified (code) | `motion_engine.h:51, 111` |

---

## 3. The pipeline as it is (request items 1–22)

The order of a conversion is `startProcessing` (loop or HTTP task) →
`runProcessing` on the `sot-process` task → `runConversionPipeline` (frame →
convert → strokes → plan) → `finishProcessing` in `tick()`. Here W×H is the
working image: 160×114 at 160 px (Wi-Fi off), 112×80 at 112 px (low memory).

| # | Item | Implementation (file:line) | Memory | Incremental today? |
|---|---|---|---|---|
| 1 | Upload reception | <ul><li>ESPAsyncWebServer `onBody` mallocs `sizeof(Body) + total` once (`web_server.cpp:47-59`), limit `maxBodyFor` = 64 KB for `/artworks` (`core/network/api.cpp:181-187`).</li><li>`onRequest` copies the body into `req.body` and frees the block (`web_server.cpp:129-135`).</li><li>`Api::handle` runs under `appLock` (`:138-141`) → `importArtwork` (`app.cpp:192`) → `Library::importImage` (`library.cpp:323`).</li></ul> | 2 × N transient; N during the decode | No. The whole body is held in RAM. |
| 2 | Image file storage | `Library::storeImage` (`library.cpp:280-321`), on the content store (the card if present): <ul><li>`.gray` (SOTG: 8 B header + w·h + CRC), written in pieces without a copy (`library.cpp:19-25`);</li><li>`.thumb` 64×48;</li><li>`.orig` (the upload, optional);</li><li>`.meta` (sealed JSON).</li></ul> Atomic `.tmp` plus rename. | w·h for the stored image, 3 KB thumbnail | Writes are streamed; reads go straight into the pixel buffer (`library.cpp:28-60`). |
| 3 | Decoding | stb_image 2.30 from memory, PNG/JPEG/BMP; 1 channel, or 2 when there is alpha; the result is copied into a `GrayImage`; EXIF orientation is applied with a rotated copy (`decode.cpp:159-196, 112-133`). OOM is detected through the allocator hooks (`decode.cpp:10-25`). | See F2 and §6.1: 37–206 KB above the file | No. stb decodes the whole image. |
| 4 | Normalization and scaling | <ul><li>`fitWithin` (area averaging) only above 160 px (`library.cpp:285-290`; `image.cpp:187-199`).</li><li>At conversion, `frameImage` resamples crop, rotation and scale straight from the stored artwork into the W×H canvas, with no intermediate image (`convert.cpp:30-113`).</li></ul> | 1 × W×H (plus the source until it is framed, then freed: `pipeline.cpp:74`) | Row loop, but it needs random access to the source and writes a full canvas. |
| 5 | Grayscale | <ul><li>Luma during the decode (stb), alpha composited over white (`decode.cpp:164-189`).</li><li>Brightness, contrast, gamma and invert by a 256-entry LUT, in place (`convert.cpp:115-133`).</li></ul> | constant | Per pixel. |
| 6 | Thresholding | `thresholdImage` (`convert.cpp:142-148`) | full mask (W×H) | Per pixel; the output is a full image. |
| 7 | Ordered dithering | `bayerDither` 2/4/8 matrix indexed by *global* coordinates (`convert.cpp:184-208`) | full mask | Per pixel; already tile-safe. |
| 8 | Error diffusion | `floydSteinberg`: serpentine, **two rolling integer error rows** of W+2 (`convert.cpp:150-182`) | full mask + 2 × (W+2) × 4 B | Rows already (the request's 6.3 rolling-buffer design); the output is a full image. |
| 9 | Atkinson | **does not exist** | — | — |
| 10 | Stippling | Rejection sampling at random positions over the whole image. The occupancy grid is dense or a compact hash. The point count is capped by the work budget (`work·¾/20`) and a reduction is reported (`convert.cpp:263-365, 466-482`). | full mask + `dots` (12 B per dot on the target) + grid | No. Random access over the whole image. |
| 11 | Halftoning | Cells of `spacing`; mean darkness per cell; a disc per dot drawn into the mask plus `dots`; pattern "lines" (`convert.cpp:210-261`) | full mask + `dots` (25.7 KB at the densest setting, 160 px) | Cell rows (bounded neighbourhood); the output is a full image. |
| 12 | Crosshatching | A *style*: per layer and per line, samples the tone bilinearly along the line, collects `segs`, writes them to a `StrokeStore` (`styles.cpp:523-570`) | per line only | Yes, line by line. Needs random access to the tone. |
| 13 | Edge detection | `detectEdges`: optional box blur on a full **copy** (in place, two row buffers), Sobel with **three rolling rows** of magnitude and direction, non-maximum suppression (`convert.cpp:367-438`) | blurred copy (when blur > 0) + full mask + 6 × W | Rows (rolling); the input and output are full images. |
| 14 | Contour extraction | `traceOutlines` plus `traceChains`: <ul><li>copies the mask (`work = mask`, `styles.cpp:500`) or builds a boundary image (`:503-508`);</li><li>walks 8-connected chains destructively;</li><li>splits chains at `strokeCap` (64–4096 points) (`styles.cpp:245-320, 494-521`).</li></ul> | + 1 × W×H; one stroke of up to 32 KB | No. The walk follows chains across arbitrary rows. |
| 15 | Path generation | `generateStrokes` (`styles.cpp:611-731`): <ul><li>raster = a *generator* (one scan line at a time, never stored, `styles.cpp:22-77`);</li><li>connected = a banded nearest-neighbour tour (bands of `work/16` marks);</li><li>outline, crosshatch and sketch go to a `StrokeStore` (2 KB in RAM, then a scratch file).</li></ul> | bounded by the work budget | Mostly yes. |
| 16 | Path optimization | <ul><li>RDP simplification per stroke (`styles.cpp:328-356`);</li><li>greedy nearest-end order over a 24 B `StrokeInfo` index, in batches of `work/2/24` (`planner.cpp:566-604`);</li><li>joins routed over ink by A* on a ≤ 48×36 grid (`planner.cpp:108-276`, 7–26 KB);</li><li>a pre-pass reads every stored stroke once to mark the ink (`planner.cpp:474-489`);</li><li>2-opt in a window for the connected tour;</li><li>collinear merge in `PathWriter`.</li></ul> | bounded | Batches **without** lookahead across batch or band boundaries (see §9). |
| 17 | Motion planning | `MotionEngine` trapezoid look-ahead over ≤ 32 queued blocks (`motion_engine.cpp:111-134`); the time estimate in a 96-point window (`planner.h:92-105`) | constant | Yes. |
| 18 | Stepper commands | `MotionEngine::advance` (`motion_engine.cpp:152-235`) → `IStepperDriver::stepTimed` → `McpStepperDriver` → `StepExecutor` ring of 256 events (`core/motion/step_executor.h:69,120`) → task `sot-step` (core 1, priority 5, hardware-timer alarm) writes the MCP23017 over I2C (`esp_mcp.cpp:120-140`) | fixed | Yes, bounded at both stages. |
| 19 | Drawing execution | <ul><li>`startDrawing` validates the whole job file as a stream, then opens a `JobPathReader` (256 B buffer) (`app.cpp:780-841`).</li><li>`feedMotion` in `tick()` tops up the queue (`app.cpp:843-866, 1197`).</li></ul> | constant | Yes. Depends on the loop task (F9). |
| 20 | Preview generation | <ul><li>UI: fixed 168×120 `preview_`; "before"/"after" are resized from tone or mask into a temporary; "path" is drawn from the path store or the job stream (`ui_work.cpp:52-79`).</li><li>API: BMP strings at 1, 4 or 8 bpp (`api.cpp:414-421, 478`); `path.bin` streamed (`api.cpp:480-484`).</li></ul> | 20 KB resident + 20 KB transient (+ up to 25.6 KB when the stored artwork is shown) | Path previews stream; image previews do not. Previews use the full conversion (no separate preview pipeline, §12). |
| 21 | Cancellation and restart | <ul><li>`Progress::cancel`, checked per row, every 1024 stipple attempts, per stroke and per band; `breathe()` gives up a tick every 250 ms for the watchdog (`core/image/image.h:54-71`; `esp_platform.cpp:344-352`).</li><li>On cancel or failure the result and the scratch files are dropped (`app.cpp:512-532`).</li><li>`/tmp` is emptied at start (`library.cpp:127`).</li><li>An interrupted drawing is never resumed: run marker → interrupted, position invalid (`app.cpp:156-165`).</li></ul> | — | A conversion restarts from the beginning. |
| 22 | SD card and temporary storage | <ul><li>`SdCardFileSystem` is mounted on demand and unmounted by `relax()` before each conversion and after 3 s idle (`esp_platform.cpp:162-280`).</li><li>Scratch files are always on internal LittleFS `/tmp` (`app.cpp:23-26`).</li><li>Atomic writes and sealed files; `removeTempFiles` at start.</li><li>Every `writeFile`/`appendFile` first asks `totalBytes() - usedBytes()` (`esp_platform.cpp:62, 76`).</li></ul> | card 24–26 KB while mounted | Writes: 2 KB chunks with open, append and close each time (`path_store.cpp:76-88`; `stroke_store.cpp:28-41`). |

---

## 4. Memory allocation inventory

### 4.1 Full-image buffers (one W×H byte block each; 18,240 B at 160×114, 8,960 B at 112×80)

| Buffer | Created | Lifetime | Label |
|---|---|---|---|
| stb_image output (w·h·channels) + zlib or JPEG work buffers | `decode.cpp:172` | inside `decodeImage` | Verified (code, host) |
| decoded `GrayImage` | `decode.cpp:175-183` (copy of the stb output) | until stored | Verified (code) |
| rotated copy for EXIF orientation | `decode.cpp:127-130` | inside `decodeImage` | Verified (code) |
| reduced copy (`fitWithin`, only above 160 px) | `library.cpp:287` | inside `storeImage` | Verified (code) |
| conversion source (stored artwork, ≤ 160×160) | `app.cpp:401` | until framed (`pipeline.cpp:74`) | Verified (code) |
| working canvas = `Converted::tone` | `convert.cpp:91-92`, moved at `convert.cpp:452` | until the next conversion (the "before" preview) | Verified (code) |
| mask = `Converted::mask` | each algorithm | until the next conversion (the "after" preview) | Verified (code) |
| blurred copy (EdgeBlur > 0) | `convert.cpp:375` | inside `detectEdges` | Verified (code) |
| `em` (edge mask for Sketch / Outline + shading) | `styles.cpp:641-647` | inside `edgeSet` | Verified (code) |
| tracing copy `work` | `styles.cpp:500` or `:503` | inside `traceOutlines` | Verified (code) |
| copy in `convertImage(const GrayImage&)` | `convert.cpp:442` (tools; the device uses the move form) | inside the call | Verified (code) |
| UI `preview_` 168×120, plus a resize temporary, plus the stored artwork (up to 25.6 KB) when nothing is converted yet | `ui_work.cpp:54, 66-73` | `preview_` resident | Verified (code) |
| API preview BMP (`encodePreviewBmp`, 1/4/8 bpp of the tone or mask) | `image.cpp:269-310`; `api.cpp:414-421, 478` | until sent | Verified (code) |

**Most full images held at once** (verified by code; host peaks in §6.1):

* contour + sketch, or outline + shading: tone + mask + `em` + `work` = 4 × W×H (+1 when EdgeBlur > 0);
* decode of an upload: file (N) + stb buffers + output + copy (+ rotation).

### 4.2 Containers that grow, and their bounds

| Container | Bound | Growth | Label |
|---|---|---|---|
| `Converted::dots` (halftone, stipple) | halftone: cells (`reserve` once, `convert.cpp:242`); stipple: `work·¾/20` and ≤ `maxMarkPoints` 20,000 (`convert.cpp:475`) | one `reserve` | Verified |
| `PathStore::buf_` | `pathMemoryBytes` 8,192, then a 2 KB write buffer | **doubling `std::string`**: capacity reaches 15,360 B before it spills (host: largest block 15,361 B, §6.1) | Verified (code, host) |
| `StrokeStore::buf_` | `strokeMemoryBytes` 2,048, then the write buffer | doubling `std::string` (about 2× the allowance transiently) | Verified (code); size suspected |
| stroke in `traceChains` | `strokeCap` = `work/96`, clamped to 64–4096 points (8 B each) | `push_back` | Verified (code) |
| `crosshatch` `segs` per line | the segments of one line | `push_back` | Verified (code) |
| planner `batch` (`StrokeInfo`, 24 B) | `orderBatch` = `work/2/24` | `push_back` up to the batch size | Verified (code) |
| InkGrid `open_` (A*) | `2·cells + 64` (≤ 3,520 × 4 B) | `push_back` (heap) | Verified (code) |
| RDP `keep` + `stack` | per stroke | per call | Verified (code) |
| `Library::artworks_` / `jobs_` | 64 / 64 | doubling `std::vector` of 360 B / 168 B elements: the 33rd artwork reallocates 11.5 KB → 23 KB contiguous | Verified (target sizeof, code) |
| Gallery index | 256 pictures × 16 B | at `open()` | Verified (comment) |
| API list bodies | `reserve(16 + n·320)`, written as text | one block | Verified (code, `api.cpp:24-36`) |
| `statusJson()` | about 1.6 KB as text; built as a **`Json` tree** every 250 ms while a browser is connected | many small blocks each time | Verified (code, `api.cpp:879`; `web_server.cpp:213-231`) |
| `Logger` ring | 48 entries | fixed ring; strings reallocated | Verified |
| `Ui::handlers_`, `images_`, `dscs_` | per screen build | cleared on rebuild | Suspected (not traced in full) |

### 4.3 Unnecessary copies and data kept too long

1. **Upload body**: `Body` → `req.body` (`web_server.cpp:132`). Peak 2 × N. *Verified (code).*
2. **stb output → `GrayImage`** (`decode.cpp:175-183`). The 1-channel case could take over stb's buffer (it is `malloc`'d, as `GrayImage` is). *Verified (code).*
3. **The mask copied for tracing** (`styles.cpp:500`, `em = c.mask` at `:643`, then `traceOutlines` copies again): up to two copies of the mask, beyond the mask itself. *Verified (code).*
4. **`dots` kept through strokes and planning** for styles that never read them (halftone + raster: host +25 KB during the plan stage, §6.1). *Verified (code, host).*
5. **Tone and mask kept after the path is ready**, for the Before/After previews. After a large conversion with Wi-Fi on: 64 KB free, largest block 30 KB (PERFORMANCE.md, memory table). *Verified (board, recorded).* This is a design choice: the previews need them.
6. **Status push**: the tree, then `dump()` to a string, then a copy into a `std::vector<uint8_t>` shared buffer (`web_server.cpp:218-221`). *Verified (code).*
7. **Thumbnail cache**: `loadThumb` copies twice, into `thumb_` and into the caller's image (`library.cpp:357-369`). Small (3 KB). *Verified (code).*
8. **Two reads of the stroke file** when joins are routed: once to mark the ink, once to draw (`planner.cpp:474-489`). This costs I/O, not RAM. *Verified (code).*

### 4.4 Possible leaks

* No leak was found in the core. Ownership is RAII throughout (`GrayImage`, `unique_ptr`, `shared_ptr<StrokeStore>`, stores removing their scratch files in `clear()`/the destructor).
* `new Application/Api/Ui` in `setup()` are never freed; they are meant to live as long as the device.
* **Suspected:** the heap does not come back after Wi-Fi is switched off: 91 KB versus 127 KB, with the card mounted (`docs/PERFORMANCE.md`, simple-mode section). The cause could be retention in the Wi-Fi/lwIP driver, fragmentation, or the card. To settle it, record `cmd heap` (free *and* largest) before Wi-Fi on, after Wi-Fi off, and after `sd` unmount, over three cycles.

### 4.5 Stack-heavy frames

| Frame | Stack | Task | Label |
|---|---|---|---|
| stb_image PNG (`stbi__zbuf` on the stack, `third_party/stb/stb_image.h:4522-4586`) plus palette | about 7.9 KB; the whole import path used about 11.8 KB | loop (start-up, before gallery format 2) or `async_tcp` (upload) | Verified (board, recorded: WORK-000079, VER-000081) |
| FAT long file name buffer | about 512 B per FS call | every task touching the card | Verified (sdkconfig) |
| `api.cpp:959` buffer | 1,024 B | `async_tcp` / loop | Verified (code) |
| `job.cpp:218` buffer | 512 B | caller | Verified (code) |
| initializer-list tables of looks and presets | overflowed the 8 KB loop stack (incident F, fixed) | loop | Verified (board, recorded) |
| the pipeline's own frames (styles, planner, A*) | unknown | `sot-process` (12 KB) | **Pending measurement** |

### 4.6 Tasks

| Task | Stack | Priority | Core | High-water recorded? | Source |
|---|---|---|---|---|---|
| loopTask (LVGL, UI, `tick()`, `start()`, serial console, card `poll`) | 16,384 | 1 | 1 | yes: 12,032 never used at ready; 3,888 at its lowest (16 PNG imports at start) | `main.cpp:34-35, 272-274`; VER-000080/81 |
| sot-motion (1 ms, `MotionEngine::advance`) | 4,096 | 3 | 1 | **no** | `main.cpp:56-65, 271` |
| sot-step (V3 step output, hardware-timer alarm, spins ≤ 250 µs) | 4,096 | 5 | 1 | **no** | `esp_mcp.cpp:110-140, 291` |
| sot-process (one per conversion, created and deleted each time) | 12,288 | 1 | 0 | **no** | `esp_platform.cpp:337-365` |
| sot-mcptest (console test only) | 4,096 | 2 | 0 | no | `esp_mcp.cpp:576` |
| async_tcp (HTTP/WebSocket; runs `Api::handle` under `appLock`) | 16,384 | 10 (library default, per the comment) | 0 | **no** | `platformio.ini` build flags |
| ESP-IDF system tasks (Wi-Fi, tcpip 4,096, esp_timer 8,192, event 2,048, ipc 2,048, idle 1,024 ×2) | as listed | system | — | no | sdkconfig |

Note: `sot-process` and the Wi-Fi/lwIP tasks share core 0. The motion and step tasks run on core 1 with the loop task.

### 4.7 Filesystem buffers

* **LittleFS:** cache 512 B, lookahead 128, read and write 128.
* **FAT (card):** SPI driver, FAT and file buffers for up to `SOT_SD_MAX_FILES` 4 open files: 24–26 KB measured while mounted. How that splits is suspected, not measured; lowering `SOT_SD_MAX_FILES` is a cheap experiment for Phase 2. SPI at 20 MHz (`board.h:127-131`).
* **Job reading:** `JobPathReader` 256 B (`job.h:103`).
* **Stroke store reader:** 64 B skip buffer (`stroke_store.cpp:99`).
* **Path and stroke writes:** 2 KB chunks.
* `ArduinoFileSystem::readFile` refuses a file above 4 KB when the largest block is smaller than the file plus 2 KB (`esp_platform.cpp:49`). It is the only allocation in the code checked against the *largest block* before it is made.

### 4.8 Queues

| Queue | Bound | Label |
|---|---|---|
| `MotionEngine` | 32 blocks; `enqueue` returns Busy when full (`motion_engine.cpp:66`); a `std::deque` (allocates in chunks on `push_back`, frees on `pop_front` in the motion task) | Verified (code) |
| `StepExecutor` | 256 events, fixed array; backlog limit 64 (`step_executor.h:69, 120`; `mcp_stepper.h:13-16`) | Verified (code) |
| WebSocket send queue | `WS_MAX_QUEUED_MESSAGES=4`, ≤ 2 clients, status sent only to idle clients (`platformio.ini`; `web_server.cpp:26-28, 213-231`) | Verified (code) |
| HTTP requests in flight | **no explicit limit.** Each body is one `malloc` of up to 64 KB, so two simultaneous uploads need 2 × 64 KB. When `malloc` fails the request is answered 507 (`web_server.cpp:51, 109-116`). Bounded only by allocation failure. | Verified (code); the effect is suspected |
| AsyncTCP event queue | library default (not set in `platformio.ini`) | Suspected bounded |
| Access point stations | 4 (`esp_platform.cpp:308`) | Verified |
| Scratch files | path: half of free storage minus 32 KB (`app.cpp:427-434`); strokes: only the filesystem's own "full" check (`len + 8192`, `esp_platform.cpp:62, 76`). The densest stroke file measured on the host is 145 KB (IMAGE_PROCESSING.md). | Verified (code) |

No in-RAM queue in the committed code can grow without a bound.

---

## 5. Known failure points (history)

All of the following are recorded in the repository. The letters match the
evidence summary in the work record. Two recorded figures disagree with
their own logs; they are flagged.

| | Date / request | Symptom (verbatim where recorded) | Recorded cause | Fix | Source |
|---|---|---|---|---|---|
| A | 2026-11-23/24, REQ-CHAT-20261123-001 (6eb54da) | "every conversion failing for lack of memory, the browser's profile list failing with Wi-Fi on, and the parameter list screen exhausting LVGL's pool" | — | pipeline, API responses and list screens changed | `docs/PERFORMANCE.md:503-507` |
| B | 2026-11-24, REQ-CHAT-20261124-007 (8d7dd94, WORK-000007, VER-000009) | "hitting a max of 4000 point" | the path was a vector on the heap | `PathStore` writes to a scratch file | `evidence/device/long-path-scratch-storage-2026-11-24.txt` |
| C | 2026-11-24/25, REQ-CHAT-20261124-009 (dcbce51, WORK-000010, VER-000013) | `ERROR out_of_memory: Not enough memory for this conversion; lower the detail level or the density`; 23 of 42 failed before the fix | one vector per stroke; points held several times over | `StrokeStore`, banded tour, batched order, compact stipple grid, work memory = free − 20 KB | `evidence/device/dense-conversions-memory-2026-11-24.txt:13-48`. **Discrepancy:** the docs say the heap fell "to 1 KB"; this log's lowest is 7,284 B. The 1,548 B figure is incident E's. |
| D | same work, uncommitted build | the connected-path tour "ran long enough to trip the 5 s task watchdog and restarted the device" | long computation without yielding | `breathe()` every 250 ms | `docs/PERFORMANCE.md:645-648` (no serial log) |
| E | 2026-11-25, REQ-CHAT-20261125-003 (3a0ace0, WORK-000015, VER-000018) | `ERROR out_of_memory`, min free 1,548 B, card always mounted with Wi-Fi on | the card costs 24–26 KB | card mounted on demand; scratch files internal | `evidence/device/memory-card-2026-11-25.txt:71-89`. **Discrepancy:** the docs say "15 of 51"; the log lists 17. |
| F | 2026-11-28, REQ-CHAT-20261128-004 (ce1413b) | `Stack canary watchpoint triggered (loopTask)` | initializer-list tables on the 8 KB loop stack | tables built one entry at a time | `docs/PERFORMANCE.md:92-98` |
| G | 2026-12-04/05, REQ-CHAT-20261205-005 (7fa9040) | `The step queue to the MCP23017 overflowed` | the step task was held up by Wi-Fi and AsyncTCP | backlog limit 64, `stepRoom()`, AsyncTCP pinned to core 0 | VER-000072, VER-000073; WORK-000070, WORK-000071 |
| H | same request | "Not enough memory to receive this request"; min free 1,332 B, largest 25,588 B, Wi-Fi on | WebSocket statuses queued for a phone that stopped reading (about 51 KB); uploads held twice; PNG up to 192 KB decoded at 2 B per pixel (about 154 KB) | WS queue 4 and 2 sockets; upload ≤ 64 KB and 160×160; decode at 1 B per pixel; JPEG reduced in the browser | `requests/completed/2026-12-05-i-m-getting-some-errors-on-the-req-chat-20261205-005.md:41` (device log quoted there; WORK-000070) |
| I | 2026-12-05, REQ-CHAT-20261205-015 (5e05399, VER-000080) | `Starter picture … was not added: … Not enough memory to decode the image`; `507 … Not enough memory to serve this request` (GET /artworks with 28 artworks) | a 160×160 PNG decode needs several large blocks; the list built as one JSON tree | gallery format 2 (raw `.gray`, no decode); lists written as text; decode OOM reported as such | `evidence/VER-000080/*.log`; ADR-000212 |
| J | 2026-12-05, REQ-CHAT-20261205-014 (673fa25, VER-000081) | `Guru Meditation Error: Core 1 panic'ed (LoadProhibited)`, `rst:0x8 (TG1WDT_SYS_RESET)` boot loop | stb PNG decode at start used about 11.8 KB of the 8 KB loop stack and corrupted the heap | 16 KB loop stack | `evidence/VER-000081/board-boot-loop-ed9de0f-serial.log` |

**What the incidents have in common:**

* **Decoding** (H, I, J). The decoder has no budget and needs both stack and contiguous blocks.
* **Whole collections in memory** (B, C, I-list). These have mostly been fixed by streaming.
* **Wi-Fi as a second heap consumer that is not budgeted** (C, E, H).
* **Stacks sized by trial** (F, J).

---

## 6. Measurements (baseline)

### 6.1 Host, at the device's limits (this audit; Verified (host))

**Method.**

* A harness (kept with the evidence, VER-000082) links the unchanged `libsot_core.a` of `673fa25`.
* It wraps `malloc/free/realloc/calloc` at link time and routes `operator new/delete` through them, so **image buffers and stb_image are counted**, unlike the test suite (F7).
* It reports the peak of requested bytes above the starting point, and the largest single block.
* Sources: the four built-in samples, 240×172 reduced to 160×115, as in `tests/unit/test_memory.cpp`. Every compatible algorithm × style at the densest settings, with `ResourceLimits::embedded()` (work memory 24 KB, unless stated).

**Decode (`decodeImage`, device limits), peak above the encoded file:**

| File | Size | Peak | Largest block | Kept |
|---|---:|---:|---:|---:|
| 160×114 grey PNG | 3–12 KB | 36,914 B | 18,568 B | 18,240 B |
| 160×114 baseline JPEG | 3–7 KB | 67,737 B | 20,495 B | 18,240 B |
| 160×160 grey PNG | 16 KB | 51,680 B | 25,760 B | 25,600 B |
| 160×160 baseline JPEG (q95) | 13 KB | 82,777 B | 25,615 B | 25,600 B |
| 160×160 progressive JPEG | 8 KB | 159,622 B | 51,215 B | 25,600 B |
| 160×160 RGB PNG | 30 KB | 154,720 B | 76,960 B | 25,600 B |
| 160×160 RGBA PNG | 30 KB | 206,240 B | 102,560 B | 25,600 B |
| 160×160 RGB PNG / BMP of noise | 77 KB | refused before decoding (above 64 KB) | — | — |

**Reading the decode table.**

* An upload adds the file itself, twice for a moment (F3).
* The device has 124.5 KB free at ready (boot-line basis, Wi-Fi off), and the API recorded 87–108 KB with the access point on.
* An RGB or RGBA PNG at the allowed 160×160, or a progressive JPEG, **cannot be decoded on the device in any state**.
* A baseline JPEG decodes only while the access point leaves enough contiguous heap. The browser normally sends one, but the API also accepts PNG.
* This matches incidents H and I.

**Pipeline, densest settings, 68 runs per setting (all succeed):**

| Setting | Peak (min–max), mean | Worst case | Largest block |
|---|---|---|---|
| 160 px, work 24 KB (Wi-Fi off, as the defaults) | 36.6–91.4 KB, mean 65.7 KB | halftone + connected 91.4 KB; halftone + raster 88.0 KB; contour + sketch 86.2 KB | 18,240 B (the image); 25,740 B (halftone `dots`) |
| 112 px, work 12 KB (as with Wi-Fi on) | 27.4–58.2 KB, mean 38.5 KB | halftone + connected 58.2 KB | 15,361 B (`PathStore` string grown by doubling) |

* **Live heap at the start of each stage** (example: Rings, 160 px). In KiB, where tone + mask make up 35 KiB:
  * `frame 17 → convert 17 → strokes 35 → plan 35–36 → done 37–43`;
  * halftone: `strokes 60` (the `dots`).
* **Cross-check with the board.** The movement counts equal the board's dense sweep. For example, Rings floyd + raster: 23,639 points on the host; 23,638 movements on the board (`docs/PERFORMANCE.md`, dense sweep). The host runs the same algorithms.
* `SOT_MEMLAB=1 build/debug/sot_unit_tests memory_lab` (operator new only, 64-bit) gives a stage peak of at most 53 KB (halftone + connected) and does not include the images. Its output is kept with the evidence.

### 6.2 Board, recorded (Verified (board, recorded))

| Situation | Free / largest / min | Basis | Source |
|---|---|---|---|
| Before the application (ed9de0f) | 238,664 / 110,580 | boot line | VER-000081 log :47 |
| `ready:` 138e5cd (8 KB loop stack) | 148,304 free | boot line | VER-000077 |
| `ready:` dev build of the 16 KB stack (≈ 673fa25) | 124,564 / 69,620 / 115,180; loop stack 12,032 of 16,384 never used | boot line | VER-000081 `board-boot-16k-loop-stack.log:28` |
| `ready:` after 16 PNG starter imports (dev build) | 124,664 / **47,092** / 68,896; loop stack 3,888 never used | boot line | VER-000080 `board-boot-per-id-seeding.log:45` |
| After start, Wi-Fi off / access point on | 178 KB / 110 KB; 108 KB / 94 KB | 8-bit | PERFORMANCE.md memory table (6eb54da) |
| While drawing, Wi-Fi off | 146 KB / 94 KB | 8-bit | idem |
| After a large conversion, Wi-Fi on (results held) | 64 KB / 30 KB | 8-bit | idem |
| Lowest during the dense sweep, Wi-Fi on / off | 14.2 KB / 17.2 KB (no card); 8.7 KB / 16.8 KB (card on demand) | 8-bit | idem |
| Lowest in simple mode, Wi-Fi on | 11.8 KB (8.6 KB in the One-line stipple stage) | 8-bit | PERFORMANCE.md simple-mode section |
| Free heap after the access point has been on once (card mounted) | 91 KB (below the 110 KB threshold, so 112 px until restart) | 8-bit | idem |
| LVGL pool peak | 13,884 of 26.6 KB (simple mode); 14,784 (full mode) | — | idem |

No board figure exists yet for the committed `673fa25` (the REQ-CHAT-20261205-012 flash record is still open).

### 6.3 Stack usage

* Only the loop task's high-water mark is recorded (above).
* All other task stacks: **pending** (§6.5). Today the firmware has no way to report them.

### 6.4 Processing time, recorded on the board (`docs/PERFORMANCE.md`)

| Workload | 160 px (Wi-Fi off) | 112 px (Wi-Fi on) |
|---|---|---|
| Built-in profiles, convert / path (dcbce51) | 449–609 ms / 22–3,991 ms | 262–359 ms / 22–1,689 ms |
| Simple-mode looks, tap to preview (Sphere) | 0.9–2.7 s | 0.7–1.4 s |
| Dense sweep, longest single conversion | 13.4 s (contour + sketch) | 9.1 s |
| Long paths (8d7dd94): path 1.1–4.1 s; save as job 1.3–3.0 s | up to 23,638 movements, 48,404 B | |
| PNG starter import at start (dev build) | about 0.8–1.1 s each | |

Upload throughput, decode throughput, drawing-plan loading time and time to
the first motor command have **not been measured** on the board.

### 6.5 Pending hardware measurements (to run when the board is available, after the coordinated flash of REQ-016)

All of these use `firmware/devtool.py` on `/dev/ttyUSB0`.

| What | Command | Notes |
|---|---|---|
| Boot baseline of the committed build | `python3 firmware/devtool.py boot` | `ready:` line: free, largest, min, loop stack never used |
| 8-bit heap and LVGL pool, idle | `python3 firmware/devtool.py cmd heap`; `… cmd lvmem`; `… cmd diag` | Run once with Wi-Fi off, once on, once after off again (F6, §4.4) |
| Profile benchmark, both Wi-Fi states | `python3 firmware/devtool.py bench` | Prints time and min heap per profile |
| Worst case per algorithm × style | `python3 firmware/devtool.py dense nowifi` and `… dense wifi` | Keep the full serial log: the `pipeline` Debug lines (`app.cpp:495-499`) give free and largest block **at the start of each stage** |
| Repeated-conversion drift (leak and fragmentation) | `python3 firmware/devtool.py bench` three times without a reset, then `… cmd heap` | Compare free and **largest** between rounds |
| Upload decode on the board | With the access point on, from the host: `curl --data-binary @photo160x160_q95.jpg -H 'Content-Type: application/octet-stream' 'http://192.168.4.1/api/v1/artworks?name=t'`, then `devtool.py cmd heap` | Also the progressive JPEG and the RGB PNG of §6.1, expected to fail with "Not enough memory to decode" |
| Stack high-water of `sot-process`, `sot-motion`, `sot-step`, `async_tcp` | **No command exists.** Phase 2, step 2.1 adds one (`uxTaskGetSystemState`) | The trace facility is enabled in the build |
| Lowest motion-queue depth while an upload is handled during a drawing (F9) | **No command exists.** Phase 2, step 2.1 | |

---

## 7. Fragmentation sources

Each source is verified in the code. Its effect on the board is a suspicion
until the drift measurement of §6.5 is made, except where noted.

1. **One task per conversion.** `xTaskCreatePinnedToCore(…, 12288, …)` allocates a 12 KB stack and a TCB, and `vTaskDelete(nullptr)` frees them later in the idle task (`esp_platform.cpp:337-365`). It needs a contiguous 12 KB block each time.
2. **Card mount and unmount.** 24–26 KB are allocated and freed around every conversion (`relax()`, `app.cpp:406`) and after 3 s idle (`main.cpp:290`).
3. **The decoder.** Several large blocks at once, and stb's PNG `idata` grows by `realloc` doubling (`stb_image.h:5083`). This is the recorded case: free 124,664 B, largest 47,092 B after 16 imports (VER-000080).
4. **Doubling strings and vectors**: the `PathStore` and `StrokeStore` buffers (§4.2), `Library::artworks_` (up to 23 KB contiguous), stroke vectors in tracing.
5. **The upload pair** of blocks of N (≤ 64 KB) (F3).
6. **The motion `std::deque`**: chunks allocated on the loop task and freed on the motion task, under the engine's mutex (F9).
7. **The status JSON tree** rebuilt every 250 ms while a browser is connected; logger strings; the Wi-Fi driver's dynamic buffers.
8. **Wi-Fi start and stop.** Recorded: 91 KB free afterwards instead of 127 KB (cause unknown, §4.4).

LVGL uses its own static pool (28 KB), so the UI's allocations do not
fragment the system heap. `lvmem` reports that pool's own fragmentation
(1 % recorded).

---

## 8. Characteristics of the existing algorithms

The request (§6) asks each algorithm to declare these properties. This is
the baseline declaration. "Full image" means one W×H byte buffer.

| Algorithm / style | Input | Working buffers | Unit | Neighbourhood | Cross-row dependency | Tiles / rows possible | Must persist |
|---|---|---|---|---|---|---|---|
| Threshold | tone | none | pixel | none | none | yes, any order | no |
| Bayer | tone | none (matrix ≤ 64 B static) | pixel | none | global coordinates only (`convert.cpp:202`) | yes; tiles keep the pattern if they keep global coordinates | no |
| Floyd-Steinberg | tone | 2 × (W+2) int | row, serpentine | right, below-left, below, below-right | yes: the error row (sequential, top to bottom) | rows yes, tiles no (the order matters) | no |
| Atkinson (requested) | — | would need 3 error rows (6/8 of the error to 6 neighbours over 2 rows) | row | 2 rows below | yes | rows | no |
| Halftone | tone | `dots` (12 B each) | cell row (`spacing` rows) | a cell (≤ 64×64) | per cell row | cell rows yes; the phase is global | `dots` only if a dot style needs them |
| Stipple | tone | `dots` + occupancy grid (dense or hash) | random sample | spacing radius | **global** (rejection sampling over the whole image, a seeded random sequence) | **no** without changing the output; a band version needs a different algorithm (for example blue-noise or Poisson-disc in bands with a carry-over border) | the points, when there are many |
| Contour (Sobel + NMS) | tone (+ blurred copy) | 6 × W rolling | row | 3×3 (+3×3 blur per pass) | 1 row above and below, per blur pass | rows yes (rolling); the blur needs `passes` extra rows | no |
| Grayscale | tone | none | — | — | — | — | — |
| Raster style | mask or tone | none (generator) | scan line | `spacing` rows | none | yes | no |
| Connected style | mask pixels or `dots` | per band: order (2 or 4 B per mark) + bucket grid | band of rows | nearest neighbour | band to band through the cursor only | bands already | the tour, per band |
| Outline | mask (copied) | stroke ≤ `strokeCap` | chain | 8-connected | **unbounded** (a chain may cross every row) | not as it is; a row-based tracer with active-chain state is needed | strokes (already `StrokeStore`) |
| Crosshatch | tone | one line's segments | hatch line | bilinear 2×2 | none | yes (line by line; random access to the tone) | strokes (already) |
| Sketch / Outline + shading | tone (+ mask) | `em` + `work` + stroke stores | chain / line | as above | as above | as above | strokes (already) |
| Planner | stroke stores | `StrokeInfo` batch, InkGrid ≤ 26 KB, A* ≤ 14 KB | stroke | nearest end in the batch | batch to batch via the cursor | batches already (no lookahead across them) | path (already `PathStore`) |

---

## 9. Opportunities for incremental processing

Ordered by memory gained per unit of risk:

1. **Upload straight to a file** (5.1).
   * Today: two blocks of N, and the file still in RAM during the decode.
   * With a streamed write to a `.part` file on the content store, renamed when complete, RAM drops to the chunk size.
   * This also lifts REQ-016's 64 KB limit on SVG uploads, because the SVG reader already streams.
   * Constraint: ESPAsyncWebServer calls `onBody` on the `async_tcp` task. Writing to the card there needs the card lock and a mount (24–26 KB), so the write buffer must be small and the card mounted for the upload's duration.
2. **Decode budget before decoding** (cheap).
   * Today only the file size and pixel count are checked.
   * Compute stb's need from the header (format, channels, interlace or progressive, dimensions).
   * Compare it with `heap_caps_get_largest_free_block` and the free heap, and refuse clearly *before* allocating.
   * This removes the OOM-in-the-middle path (incidents H, I, J).
3. **Row-streamed decode for JPEG and PNG** (5.2). stb_image cannot stream. Options:
   * a scanline JPEG decoder (for example TJpgDec, which is in ESP-IDF's ROM on the ESP32, `esp_rom_tjpgd`) with a block-row output;
   * a streaming PNG decoder (for example PNGdec, or a row callback over zlib);
   * either one decodes into a row ring that is resampled straight into the 160 px stored image.
   * This needs an evaluation and a dependency decision (ADR). The request says "investigate alternatives before replacing it".
4. **Fuse framing, adjustment and the algorithms on rows** for Threshold, Bayer, Floyd-Steinberg, Halftone and Contour.
   * The canvas would be produced row by row from the stored image (random access to the stored image only).
   * The mask would be written out row by row.
   * The gain is one W×H buffer (tone), but the "before" preview and the tone-driven styles (crosshatch, raster over tone, the stipple sampling) still need the tone. In practice the bigger win is items 5 and 6.
5. **Release what a style does not use.**
   * Free `dots` when the style is not dot-based.
   * Move the mask into `traceOutlines` instead of copying it, when the preview can be rebuilt (or a 1-bit packed mask is kept for the preview).
   * Gain: up to 25 KB and 18 KB. Low risk, and testable with the image regression suite (outputs must be bit-identical).
6. **Pack the masks at 1 bit per pixel.** A mask is 0/255. 1 bpp turns 18,240 B into 2,280 B. It affects every reader of `mask` (styles, previews, the API BMP is already 1 bpp for black and white).
7. **Row-based outline tracing with active-chain state** (8.2).
   * Replaces the destructive walk over a full copy. It is a different algorithm: the chain order changes, so the stroke order and the planner's result change, and the references must be reviewed.
   * Overlaps with REQ-017's centre-line tracing.
8. **Integer stroke IR.** `StrokeStore` keeps `float` points (8 B). Working-pixel coordinates fit in `int16` at ¼ or ⅛ pixel (4 B), and delta varints (as the job format uses) would bring them to about 2–3 B.
   * Halves the scratch file and the reads, and lets the batch index carry more strokes.
   * It is the natural "Drawing IR" of §7 of the request, with version, CRC and a completion flag added.
9. **Stippling in bands** would change the output; it needs a deliberate new variant with comparison images, not a silent replacement.

---

## 10. Gaps against the request, summarized

| Request section | Exists | Missing |
|---|---|---|
| 3 Resource management | <ul><li>`ResourceLimits` (`image.h:15-52`) with `workBudget()` = min(free − 20 KB, largest block), floor 6 KB (`app.cpp:437-445`);</li><li>the low-memory width;</li><li>reductions reported.</li></ul> | <ul><li>reservations;</li><li>buffer pools;</li><li>allocation-failure counters;</li><li>a per-stage peak on the device;</li><li>the decoder budget.</li></ul> |
| 4 Incremental processing interface | Progress and cancel, `breathe()`, generators | a common `processNextChunk`-style interface; resumable state |
| 5 Ingestion | size and pixel limits; 1 B per pixel decode | streamed upload; streamed decode; a decode budget |
| 6 Conversion | rolling FS and Sobel buffers; global-coordinate Bayer | Atkinson; 1-bit masks; release of unused data |
| 7 Drawing IR | job format (ordered path) | versioned, checksummed pre-order stroke IR |
| 8 Path extraction | stroke spill, split chains | RLE runs; row tracer; connected components |
| 9 Optimization | batched greedy, ink routing, banded tour | lookahead across batches and bands; metadata-only global order; travel comparison report |
| 10 Motion | bounded two-stage queue; backpressure into the planner (`stepRoom`) | feeding independent of the loop task; a fixed ring instead of a deque |
| 11 Scheduler | `breathe()` every 250 ms | chunk budgets measured on the board |
| 12 Preview vs final | (the same pipeline serves both) | a cheap preview path |
| 13 Workspace | `/tmp` on LittleFS, atomic writes, cleanup at start | a workspace abstraction; card scratch (by design not, see §1.2) |
| 14 Checkpoints | — | all |
| 15 Complexity estimate | raster point count; time estimate | estimate before strokes for the other styles |
| 16 Pathological input | magic, size and dimension checks; overflow-safe `size_t` products; stb limit 16384 | <ul><li>decode-memory check;</li><li>a pathological-image suite (checkerboard, noise, thousands of dots);</li><li>the SVG checks are REQ-016's.</li></ul> |
| 19 Diagnostics | `heap`, `lvmem`, `diag`, the stage trace | task stacks; failure counters; per-stage peak |
| 20 Tests | `test_memory.cpp` (operator new only), image regression (stored references), dense sweep tool | malloc-inclusive accounting (F7); pathological images; lifecycle (repeat, cancel, card removal) |

---

## 11. Risks of the proposed changes

1. **Flash space** (F10). After REQ-016 the app partition has about **40,640 B** left (reported by REQ-016: 2,056,512 of 2,097,152 B). That is likely too little for all of phases 2–7 *and* REQ-017's vectorizer port. A streaming JPEG decoder alone would be a noticeable part of it, unless the ROM TJpgDec is used. **Mitigation:**
   * record `firmware.bin` in every step's evidence, with a budget per phase;
   * decide early (step 2.0 in §12) whether to make room. Options: trimming (for example LVGL fonts and widgets not used, `-Os` for the cold parts, removing the `sot-mcptest` console test from release builds) or a larger app partition.
   * A partition change is a destructive migration of LittleFS (settings, the scratch files, and artwork when there is no card). It needs the owner, an ADR, and a migration that saves and restores the settings.
2. **Output drift.** The image regression suite fixes today's outputs. Changes to tracing, stippling, banding or the stroke IR's precision change drawings. **Mitigation:** each step names whether it must be bit-identical (5, 6, 8 at ⅛ px) or is a deliberate change with reviewed references (7, 9; AGENTS.md "Real Test Data").
3. **Motor timing.** Moving the feeding of the motion queue off the loop task touches the motion context (SOT-HAL-002, "steps come from one place"). Feeding must stay outside `advance()`. **Mitigation:** a separate feeder task or a larger fixed ring, with the V3 step tests and the board's timing check (`docs/PERFORMANCE.md`, V3 motion output).
4. **Card contention.** Streaming uploads to the card keeps it mounted (24–26 KB) while the access point is on, which is the combination of incident E. **Mitigation:** upload into internal LittleFS `/tmp`, then copy, or forbid a conversion during an upload.
5. **New decoders** are a dependency and security decision (file parsing). They need an ADR and fuzz-style tests on malformed files.
6. **The measurement gap.** Without device stack and stage figures, chunk sizes would be guesses. Phase 2 must come first.
7. **Concurrent work.** REQ-016 (SVG) and REQ-017 (vectorizer port) touch the same files (`pipeline`, `styles`, `planner`, `library`, `api`). The phases must be sequenced against them (§12.2).
8. **Target ambiguity.** If the target becomes the 032C, the motor bus needs a new pin plan (hardware) before any of the motion work can be validated.

---

## 12. Recommended implementation sequence (phases 2–7)

Each step is one reviewable change, with its own work record, tests and evidence. Steps marked **(board)** need board time.

### Phase 2 — Measurement and resource foundation

| Step | Change | Size | Verify |
|---|---|---|---|
| 2.0 | **Flash budget first.** Measure `firmware.bin` on the current master, which includes REQ-016 (`c9e093d`) (reported: 2,056,512 B, 40,640 B left). Give every phase and REQ-017 a byte budget, and decide (owner, §13 item 2) between trimming and a larger app partition *before* any code-heavy step (3.4–3.5, 4.2, REQ-017). If the partition is chosen, it is its own request and ADR, with a settings migration, and it goes before phase 3. | small (measure, decide) | `pio run -e cyd-i2c100` size in the evidence |
| 2.1 | **Diagnostics.** <ul><li>A console `tasks` command: every task's stack high-water mark through `uxTaskGetSystemState`.</li><li>`heap` extended with internal versus 8-bit figures.</li><li>`sot-process` reports its own high-water mark before it ends.</li><li>The pipeline stage trace extended with the *minimum* free and the largest block during the stage (`heap_caps_get_minimum_free_size` reset per stage via `heap_caps_monitor_local_minimum_free_size_start` in IDF 5).</li><li>A counter of allocation failures (`heap_caps_register_failed_alloc_callback`).</li><li>The motion queue's lowest depth during a run.</li><li>The same figures in `GET /diagnostics`.</li></ul> | small; firmware + `api.cpp` | **(board)** the §6.5 measurements; record a new baseline in `docs/PERFORMANCE.md` |
| 2.2 | **Malloc-inclusive host accounting.** Count `malloc` in the test runner (wrap or replace), so the densest-style test caps the images too. Make the harness of VER-000082 a registered tool or a test. | small; tests only | t2 |
| 2.3 | **Decode budget.** Estimate stb's need from the header and refuse when free or largest is short, before allocating. | small; `decode.cpp` | unit tests with the §6.1 files; **(board)** the upload test |
| 2.4 | **Upload held once.** Move the body into the request instead of copying (for example `std::string` with a custom buffer, or hand `Body*` to the API as a span). | small; `web_server.cpp`, `api.h` | t2; **(board)** heap during an upload |
| 2.5 | **Workspace abstraction.** Name and own the `/tmp` files (scratch path, strokes, upload `.part`), with cleanup and a storage-full check. Extract it from `app.cpp` and `library.cpp`; no behaviour change. | medium | t2 |

### Phase 3 — Incremental image processing

| Step | Change | Size | Verify |
|---|---|---|---|
| 3.1 | Free `dots` when the style is not dot-based; move the mask into tracing where the preview allows it | small | image regression **bit-identical**; host harness peaks |
| 3.2 | 1-bit masks (a `BitImage` beside `GrayImage`) for every algorithm that produces 0/255 | medium | bit-identical paths; previews unchanged |
| 3.3 | Streamed upload to a `.part` file, then the decode from the file (stb's callback reader still needs the full image, but the file is no longer in RAM). Lifts REQ-016's 64 KB SVG limit. | medium; `web_server.cpp`, `api`, `library` | t2; **(board)** upload with Wi-Fi on |
| 3.4 | Decoder evaluation (TJpgDec in ROM, PNGdec): memory, speed, quality against stb, on the §6.1 files; **ADR** | investigation | report + ADR |
| 3.5 | Row-streamed decode into the stored image, if 3.4 is accepted | medium–large | decode equivalence within ±1 level; **(board)** |
| 3.6 | Atkinson dithering (new algorithm; rows; three error rows) | small–medium | new reference images; SOT-IMG-003 extended |
| 3.7 | Fused row pipeline for Threshold, Bayer, FS, Halftone, Contour, only if 2.1 shows the tone buffer still matters | medium | bit-identical |

### Phases 4–5 — Drawing IR, path generation and ordering (coordinate with REQ-CHAT-20261205-017)

REQ-017 ports the PC vectorizer (centre-line tracing, hatching, least-paper
routing) to the firmware. It produces strokes and orders them, which is
exactly the work of phases 4–5. **Recommendation:** define the stroke IR (4.1)
first, and make REQ-017's port its first producer. Do not build a second
tracer and a second ordering beside it.

| Step | Change | Size | Verify |
|---|---|---|---|
| 4.1 | **Stroke IR v1**: integer (¼ or ⅛ px) delta-varint records, version, header with dimensions, CRC and a completion record; `StrokeStore` writes it. **ADR** (a format) | medium | round trip; scratch size halved (host); paths identical at ⅛ px or reviewed |
| 4.2 | Row-based outline tracer with bounded active-chain state (or REQ-017's centre-line tracer on the same interface) | large | reviewed references; pathological images (checkerboard, thousands of dots) |
| 4.3 | RLE runs for threshold-like masks (logos, text), only where 2.1 shows it pays | medium | identical strokes |
| 5.1 | Ordering on metadata only: endpoints and bounding boxes in a compact index, a global coarse order (grid or space-filling curve), local greedy with lookahead across batch and band seams | medium–large | travel length against today (`connectorLength`), on the regression images |
| 5.2 | Motion feed independent of the loop task: a feeder in its own task (or the motion task reading a fixed ring filled from the job file), and `std::deque` replaced by a fixed array | medium; motion context (SOT-HAL-002) | V3 step tests; **(board)** queue depth with an upload during a drawing |

### Phase 6 — Resumability and fault tolerance

| Step | Change | Size | Verify |
|---|---|---|---|
| 6.1 | Checkpoints at the stroke-file and path-file boundaries: a completed IR file plus its settings hash lets a conversion restart at planning. No checkpoints inside stages. | medium | power-cut tests with `MemFileSystem::failWriteAfter` |
| 6.2 | Upload `.part` recovery (resume or discard) | small | interrupted-upload tests |
| 6.3 | Physical recovery stays as it is: never resume, position invalid (SOT-PROD-004). Only the *plan* is recoverable. | none | existing tests |

### Phase 7 — Acceptance

* Pathological-image suite (§20.2 of the request) in `tests/image_regression/` (synthetic, generated by `make_images.py`).
* Repeated-conversion drift test: **(board)** `bench` × N.
* Lifecycle tests: cancel at every stage, card removed, storage full.
* **(board)** the full §6.5 set again, compared with this baseline.
* Documentation updated.

### 12.2 Order against the requests in progress

* REQ-CHAT-20261205-016 (SVG) is committed (`c9e093d`) and will flash the board in one coordinated trip. Phase 2's new baseline (step 2.1) should be measured on that build, so that it includes the SVG code size and the streamed SVG reader.
* REQ-CHAT-20261205-017 is best done *inside* phases 4–5, on the stroke IR of step 4.1.
* Both depend on step 2.0: with about 40 KB of application flash left after REQ-016, the vectorizer port and the code-heavy steps cannot all fit unless room is made first.

---

## 13. Decisions needed from the owner

1. **Target board.**
   * (A) The deliverable stays the ESP32-2432S028R (AGENTS.md, the current board, the V3 motor bus); the request's "ESP32-2432S032C, ST7789" is read as the same ESP32 module class. This changes nothing.
   * (B) The target becomes the 032C. Then the V3 motor bus needs other pins (IO21 is the GT911 interrupt there), and that is a hardware decision with its own request and ADR before phases 5–7.
   * The memory work is the same in both cases.
2. **Flash space.** About 40,640 B remain after REQ-016 (reported by REQ-016). Allow a partition-table change, taking space for the app partition from LittleFS? It erases the internal store. Otherwise every later phase and REQ-017 must stay within those 40 KB, after whatever trimming is possible.
3. **Go-ahead for Phase 2**, and board time for the §6.5 measurements.
4. **Allowed output changes.** May stippling, outline tracing and ordering change their drawings (with reviewed references), or must every step be bit-identical?
5. **New dependencies.** May a streaming JPEG or PNG decoder be added (step 3.4, with an ADR)?

---

## 14. Reproducing this baseline

* Host harness: source and output with VER-000082 (`heap_baseline.cpp`). Build:
  ```bash
  g++ -std=c++17 -O1 -I core -I simulator/include -I third_party heap_baseline.cpp \
      build/debug/libsot_core.a build/debug/libsot_desktop.a build/debug/libsot_core.a \
      -Wl,--wrap=malloc,--wrap=free,--wrap=realloc,--wrap=calloc -lpthread
  ```
  Run with `<scratch dir> [image files]`. `SOT_LOW=1 SOT_WORK=12288` gives the Wi-Fi-on limits.
* Operator-new peaks: `SOT_MEMLAB=1 build/debug/sot_unit_tests memory_lab`.
* Static memory: `pio run -e cyd-i2c100`, then `xtensa-esp32-elf-size -A build/pio/cyd-i2c100/firmware.elf` and `xtensa-esp32-elf-nm -S --size-sort -C …`.
* Target structure sizes: `target_sizeof.cpp` (VER-000082), compiled with `xtensa-esp32-elf-g++ -std=gnu++17 -I core -S`. Static memory and the largest objects are in `firmware-size.txt` (VER-000082). The ESP32 figures quoted are ArtworkMeta 360, JobSummary 168, ConversionSettings 200, StrokeInfo 24, Dot 12, LogEntry 72, Workspace 552, Application 3,096, `std::string` 24.
* Board: §6.5.

---

## 15. Documentation discrepancies found (not changed here)

These belong to the documents' owners. Several of the documents are being
edited by REQ-CHAT-20261205-016 right now, so this audit did not touch them.
Line numbers are at `673fa25`.

| Document | Says | Measured or current |
|---|---|---|
| `docs/IMAGE_PROCESSING.md:503`, `docs/CYD_CONFIGURATION.md:223-224` | about 157 KB free with Wi-Fi off, 87 KB with the access point | `docs/PERFORMANCE.md` memory table: 178 / 108 KB (8-bit basis, 6eb54da). The two documents may use different heap bases, and neither says which. |
| `docs/API.md:343-348` | the low-memory note reads "128 px wide, at most 5000 movements" | `ResourceLimits::embedded()`: 112 px (`lowMemoryWorkingWidth`), no 5000-point limit (`core/image/image.cpp:30-59`) |
| `docs/KNOWN_LIMITATIONS.md:105` | the firmware uses 1.71 MB of the 2 MB partition | 2,009,616 B at `673fa25`; 2,056,512 B with REQ-016 (reported) |
| `docs/PERFORMANCE.md:466-468` (incident C) | the free heap fell "to 1 KB" | lowest in that log: 7,284 B (`evidence/device/dense-conversions-memory-2026-11-24.txt:47`) |
| `docs/PERFORMANCE.md:449`, `docs/CYD_CONFIGURATION.md:170` (incident E) | "15 of the first 51" failed | the log lists 17 failures (`evidence/device/memory-card-2026-11-25.txt:71-72`) |
| `core/storage/filesystem.h:1-4` (comment) | a microSD implementation "can be added later" | `SdCardFileSystem` exists (`firmware/src/esp_platform.cpp:162-280`) |

---

## 16. Memory optimization pass (follow-up of 2026-12-06)

The owner asked for a full memory pass: reclaim as many bytes as possible from
every area, find buffers that can serve several purposes, and be creative.
The target flow is a phone upload over the access point, then Lines made on
the device. Work records WORK-000101 and later. The conversion pipeline's
own memory (the workspace between conversions, the scratch arena, the looks
removal) belongs to REQ-CHAT-20261205-017 (WORK-000099, WORK-000100); this
section covers everything else and the sharing between the two.

### 16.1 Board baseline at `d9e9888` (Verified (board, recorded by the coordinator))

Script `tmp/memtest/memtest.py`, log `tmp/memtest/before-d9e9888.log`; the
owner's run `tmp/pagoda/repro-d9e9888.log`. "Internal" is the `ready:` line's
basis (`ESP.getFreeHeap()`, which includes the 32-bit-only IRAM region);
"8-bit" is what `malloc` can use (console `heap`, `GET /diagnostics`).

| State | Free | Largest block | Notes |
|---|---|---|---|
| Wi-Fi off, `ready:` (internal) | 116,040 | 61,428 | loop stack never used 11,584 of 16,384 |
| Wi-Fi off, idle (8-bit) | 79,644 | 61,428 | the difference, 36,396 B, is the IRAM region (§16.2) |
| Access point on after a reset, `ready:` (internal) | 63,120 | 34,804 | |
| Access point on, idle (8-bit) | **8,500** | **7,412** | every API call answers 507; the access point cannot be switched off remotely |
| After the failed calls | 32,392 | | lowest 1,720 |
| Owner's run, after a few conversions (8-bit) | about 76,000 | 20,468 | four failed allocations of 25,600 B (the 160 × 160 picture) |

Stack never used, lowest since start (bytes, Wi-Fi off): loopTask 10,884 of
16,384; sot-step 2,768 of 4,096; sot-motion 3,164 of 4,096; tiT (lwIP)
3,688 of 4,096; async_tcp 15,820 of 16,384 (no upload was made); sys_evt
3,244. Five of eleven conversions of the pagoda were refused (507, failed
allocations of 25,600 and 22,792 B); Lines reached only tier 3 or 4 with
18–29 KB free at the line stage, in 10–26 s.

**Reading.** The access point and its server take about 71 KB of the 8-bit
heap (79,644 → 8,500). That, not the pipeline, is why the owner's flow
cannot work: an upload, a conversion or even a settings change has no room
left. With Wi-Fi off the total is enough, but the largest block falls from
61 KB to 20 KB after a few conversions (fragmentation, §7).

### 16.2 Static RAM at `d9e9888` (Verified (build), `pio run -e cyd-i2c100`)

`.dram0.data` 25,732 B + `.dram0.bss` 57,272 B = **83,004 B**. IRAM:
`.iram0.text` 93,163 B + vectors 1,028 B of the 128 KB IRAM; the rest,
about 36.9 KB, is given to the heap as a **32-bit-only** region
(`MALLOC_CAP_32BIT | MALLOC_CAP_EXEC`, word access only: a byte or 16-bit
access raises LoadStoreError). That region is the 36,396 B difference
between the two bases above, and no code of ours uses it today.

Every RAM object of 512 B or more (`xtensa-esp32-elf-nm -S --size-sort`,
DRAM addresses only; flash constants such as fonts are not RAM):

| Object | Bytes | Owner | Can it shrink? |
|---|---|---|---|
| `work_mem_int` (LVGL pool) | 28,672 | LVGL, `ui/cyd/lv_conf.h` | recorded peak 15 KB (§2.2); a smaller pool needs the board's `lvmem` after every screen (§16.6, L1). Not to be made smaller: the Jobs screen ran it out on b8bb25d (§16.9) |
| `port_IntStack` | 4,192 | FreeRTOS interrupt stack | no (framework) |
| `g_cnxMgr` | 4,040 | Wi-Fi driver (libnet80211) | no (precompiled) |
| `exec` (StepExecutor and its 256-event ring) | 2,280 | `firmware/src/esp_mcp.cpp` | timing-critical; left alone |
| `s_wifi_nvs` | 1,356 | Wi-Fi driver | no |
| `bus` | 1,064 | Arduino I2C (`esp32-hal-i2c-ng`) | no |
| `crc32` table | 1,024 | `core/common/util.cpp` | **moved to flash (WORK-000101)** |
| `TxRxCxt` | 972 | Wi-Fi (libpp) | no |
| `gWpaSm` | 828 | WPA supplicant | no |
| `g_ic` | 712 | Wi-Fi | no |
| `pins` | 640 | Arduino peripheral manager | no |
| `gChmCxt`, `s_reg_dump`, `s_dp`, `g_pm` | 592, 588, 548, 544 | Wi-Fi, PHY | no |

By library: LVGL 28,672; libnet80211 9,681; libfreertos 5,308; libspi_flash
4,758; libbt 4,532 (static data of the Bluetooth stack: the controller's
memory is released at start, its static data is not); libpp 4,183; libphy
3,491; liblwip 3,466; Arduino core 2,770; `esp_mcp.cpp` 2,730; `util.cpp`
1,025 (now 1). Our own code holds little static RAM: the LVGL pool is the
only large object.

### 16.3 Dynamic allocations of 512 B or more

| Owner | Bytes (device) | Lifetime | Label / source |
|---|---|---|---|
| Wi-Fi access point and its server | about 71,000 | from the first start; most stays after it is switched off (§16.1, F6) | Verified (board, recorded) |
| Memory card mounted | 24–26 KB: FATFS window 4 KB, a 4 KB buffer for each of the 4 files that may be open (`CONFIG_FATFS_PER_FILE_CACHE=y`, sector 4,096), card and SPI | mounted on demand, released before a conversion and after 3 s idle | Verified (board, recorded); split Verified (sdkconfig) |
| Loop task stack | 16,384 | permanent (created before `setup()`) | Verified (code); 10,884 never used |
| async_tcp stack | 16,384 | from the first server start, never freed (the library cannot stop its task) | Verified (build flag, library source) |
| sot-process stack | 12,288 | each conversion | Verified (code) |
| Display draw buffer | 9,600 (DMA-capable) | permanent | Verified (code) |
| esp_timer task stack | 8,192 | permanent | sdkconfig |
| tcpip (tiT), arduino_events, sys_evt stacks | 4,096 + 4,096 + 2,048 | from the first Wi-Fi start, never freed | sdkconfig, Arduino source |
| sot-motion, sot-step stacks | 4,096 each | permanent | Verified (code) |
| Library: artworks | 360 × N in one vector (64 at most: 23,040; capacity doubles) | permanent | Verified (target sizeof, §14) |
| Library: jobs | 168 × N (≤ 10,752) | permanent | Verified (target sizeof) |
| Library: history | 96 × 30 = 2,880 | permanent | Verified |
| Library: thumbnail cache | 3,072 | permanent | Verified (code) |
| Logger ring | 48 × 72 = 3,456 plus messages over 15 characters | permanent | Verified (code) |
| Gallery index | 16 × pictures (≤ 4,096) | permanent | Verified (code comment) |
| Built-in profiles | about 200 × profiles, made at first use | permanent | Verified (target sizeof); REQ-017 is removing looks |
| UI preview picture | 20,160 (168 × 120) | while the full-mode Convert screen exists | Verified (code) |
| Workspace after a conversion | pictures and path, REQ-017's | between conversions | REQ-017 (WORK-000099) |
| Upload body | ≤ 65,536 | one request | Verified (code); held once since step 2.4 |
| Picture decode | 37–206 KB above the file at the device's limits | one import | Verified (host, step 2.3) |
| Status document | tree 15,744, text 1,736 (host) | four times a second while a browser is connected | **Verified (host), WORK-000101** |
| Motion queue | deque: 512 B chunk + map when idle, about 3.1 KB full, allocated and freed while drawing; ring: 2,568 inside the engine | while drawing / permanent | Verified (code, computed: `Block` is 80 B on the ESP32) |

### 16.4 Where the heap goes between boot and `ready:`

The boot line's "free heap 229,132" and the `ready:` line's 111–116 KB are both
on the internal basis. The loop task's 16 KB is taken before the boot line.
From WORK-000101 the firmware prints one line after each start-up step:

```
boot heap: boot      free <8-bit> largest <8-bit> | internal free <internal>
boot heap: display   ...   (draw buffer 9,600 B)
boot heap: littlefs  ...
boot heap: card | no card
boot heap: app made  ...   (Application, MotionEngine with its ring)
boot heap: start | start+AP ... (settings, library and gallery index, Wi-Fi when enabled)
boot heap: api       ...
boot heap: ui        ...   (screens: LVGL is in its own pool; preview and thumbnails are heap)
boot heap: motion    ...   (sot-motion stack)
```

The differences between consecutive lines are the breakdown. **Board
measurement pending** (§16.7).

### 16.5 Which buffers can share

* **One scratch arena, lent in turn** (REQ-017's `core/common/arena.*`,
  WORK-000099). An upload with its decode, a conversion, a thumbnail and the
  previews never need their large blocks at the same time. Images
  (`GrayImage`, `BitImage`) and the line route already take their memory from
  the arena when the calling thread holds it. The upload body, stb_image's
  buffers and the thumbnail of an import join it once its API is committed.
* **Cannot share:** the card's FAT buffers and the Wi-Fi driver's buffers
  (the drivers own them), task stacks while their task lives, the display
  draw buffer (DMA, used by every refresh), the LVGL pool (all screens).
* **The 32-bit-only IRAM region (about 36 KB)** can hold buffers that are
  only ever read and written as 32-bit words: bit sets of `uint32_t`,
  `int32_t` or `float` arrays (the line route's nodes), never through
  `memset`/`memcpy` (byte stores at the edges). These are REQ-017's buffers;
  the offer has been made to its agent. RTC slow memory (8 KB, both cores)
  is free for small long-lived tables.

### 16.6 Items, by bytes

Status: done (with its work record), proposed (needs a board figure or an
owner decision) or rejected (with the reason). Device figures marked
"expected" are not measured yet.

| # | Item | Host | Device | Status |
|---|---|---|---|---|
| A1 | Live status written as text instead of a tree (`Api::statusText`, `JsonWriter`), also for `GET /status`, the WebSocket greeting and the console | peak 15,744 → 1,736 B per status | expected about 9 KB → 1.7 KB, four times a second while a browser is connected | done, WORK-000101 |
| A2 | crc32 table made by the compiler (flash) | — | −1,024 B static (83,004 → 81,980) | done, WORK-000101 |
| A3 | Motion queue as a fixed ring inside the engine | no allocation while drawing (test) | +2.0 KB resident against an idle deque, −0.5 KB at a full queue; no chunk allocated on the loop task and freed on the motion task during a drawing | done, WORK-000101 |
| A4 | Heap line after each boot step | — | measurement | done, WORK-000101 |
| B1 | Browser requests run on the main loop's task; the web server's task only moves bytes. Its stack 16 KB → 8 KB | — | expected −8,192 B, kept from the first access point on | done, WORK-000103 |
| B2 | The access point on ESP-IDF directly: Arduino's network event task (4,096 B stack and a 32-entry queue) is never created | — | expected about −4.5 KB, kept from the first access point on | done, WORK-000103 |
| B3 | The default event loop, when the access point made it, is deleted when it is switched off | — | expected about −2.5 KB after an access-point cycle | done, WORK-000103 |
| B4 | The radio set up for one phone: static receive buffers 4 → 3, dynamic receive and send buffers at most 10 each (32 each before), no frame aggregation (reorder buffers), management short buffers 32 → 10, nothing kept in flash | — | expected −1.6 KB and the aggregation buffers while on; the peak under load bounded at about 16 KB each way instead of about 51 KB | done, WORK-000103 |
| B5 | At most 2 stations instead of 4 | — | per-station state; small | done, WORK-000103 |
| B6 | The web server's task (it never ends) is made before the radio's buffers, so they come back in one piece when the access point goes off | — | the largest block after an access-point cycle; to be measured | done, WORK-000103 |
| B7 | Switching the access point off from the serial console (`wifi off`), when the browser cannot be served | — | recovery without rewriting `/cfg/settings` | done, WORK-000103 |
| B8 | The socket greeting is written on the main loop with the next push, not on the web server's task | — | no status and no wait on the web server's task | done, WORK-000103 |
| B9 | `updateSettings` stops the access point before it writes the settings file (with 8.5 KB free, `PUT /settings` failed before anything was switched off) | — | the off request needs no memory beyond its parse | done in ecdab20 (REQ-CHAT-20261205-017, `Application::updateSettings`); tested by `app_access_point_stops_before_the_settings_are_saved` (WORK-000115) |
| C1 | The memory card mounted with 3 file slots instead of 4: the FAT driver's one block (22,792 B with 4, board) shrinks by a 4 KB sector buffer and a file object; the `sd` command shows the most read streams open at once | — | expected about −4.5 KB per mount, in the one block a mount needs | done, WORK-000104 |
| — | Arduino's Wi-Fi and network layer is no longer linked | — | image −44,768 B (2,143,520 → 2,098,752), static RAM −336 B | WORK-000103 |

Proposed, needing board figures (`tasks` with the access point on and after
a few uploads):

* The radio's task stack (ESP-IDF's default 6,656 B, sized for WPA3, which an
  open access point does not use): lower it to the figure used plus 1.5 KB.
* The web server's task: 8 KB → 6 KB if more than 5 KB is never used after
  uploads and page loads.
* Static receive buffers 3 → 2 (the minimum) if uploads stay fast.

### 16.7 Board steps for the coordinator

After flashing a build with WORK-000101 (`pio run -e cyd-i2c100 -t upload`,
then `firmware/devtool.py boot`):

1. Wi-Fi off (`ap_enabled` false), reset: copy every `boot heap:` line and
   the `ready:` line. The differences are §16.4's breakdown.
2. Console `heap` and `tasks` at idle.
3. Access point on (`api PUT /settings {"network":{"ap_enabled":true}}` on
   the console), a phone connected to the status page: console `heap` every
   few seconds for a minute. With A1 the status no longer costs a tree four
   times a second; the lowest free heap should stop falling while the page
   is open.
4. A drawing of a few hundred moves: `GET /diagnostics` → `motion`
   (`queue_low_water`, `queue_near_underruns`) as before; the heap's lowest
   point during the drawing no longer moves with the queue.

With WORK-000103 (the access point):

5. Wi-Fi off after a reset: `boot heap:` lines, `ready:`, `heap`, `tasks`
   (no `async_tcp`, `tiT`, `sys_evt` or `wifi` task yet).
6. `wifi on` on the console: the `wifi heap: before on` and `on` lines, then
   `heap` and `tasks`. Expected: about 30 KB less used than the d9e9888
   baseline's 71 KB (B1–B5); `async_tcp` with an 8 KB stack.
7. The phone joins, opens the page, uploads a photo, makes Lines (the
   memtest flow): `heap` during it, then `tasks`: the never-used figures of
   `loopTask` (the decode now runs there; it must stay above 2 KB),
   `async_tcp` and `wifi`.
8. `PUT /settings {"network":{"ap_enabled":false}}` from the browser (or
   `wifi off` on the console): the `wifi heap: before off` and `off` lines,
   then `heap`. Expected: free and largest block back to step 5's figures
   less about 12.5 KB (the IP stack's task and the web server's task, which
   ESP-IDF and the library cannot end).
9. `wifi on` / `wifi off` three more times: the `off` line must not fall
   after the first cycle.

With WORK-000104 (the card):

10. `heap`, then `sd` (it mounts the card if needed), then `heap` again
    within 3 s: the difference is the mount (expected about 18.3 KB). After
    a drawing, a browser download and a gallery copy, `sd` shows `most at
    once`. If it never passes 1, 2 slots would save another 4.5 KB.
11. For the LVGL pool (`work_mem_int`, 28,672 B static): `lvmem` after
    `screen N` for every screen (and with a modal open). The largest
    "max used" plus 4 KB is the size to propose.

### 16.8 Proposed, not done (needs an owner decision, a board figure or another request's files)

Ordered by the bytes they would give. Figures are estimates from the code
and the build configuration, not measurements.

| Proposal | Estimate | Why it is not done here |
|---|---|---|
| **Rebuild the framework libraries with a project sdkconfig** (pioarduino `custom_sdkconfig`). Items: FAT with 512-byte sectors and no per-file cache (`CONFIG_WL_SECTOR_SIZE_512`, `CONFIG_FATFS_PER_FILE_CACHE=n`); Bluetooth off (`CONFIG_BT_ENABLED=n`, its 4.5 KB of static data); smaller lwIP windows (`TCP_SND_BUF`/`TCP_WND` 5,744 → 2,920); fewer sockets; the esp_timer and event task stacks sized to their measured use | card mount 22.8 KB → about 3 KB; −4.5 KB static; up to −11 KB per busy connection; a few KB of stacks | Changes the build of every library and the build time, and needs network access the first time. Needs an ADR and the owner. **The owner decided on 2026-12-06 to do it now, as its own request: REQ-CHAT-20261206-007 (§16.9).** |
| **Streaming JPEG decode** (ChaN's TJpgDec, portable C, about 3.1 KB of work area) writing luma straight into the gray output. stb stays as the fallback for progressive files. | a phone picture at 160 × 160: peak about 82 KB → about 29 KB (plus the upload) | `core/image/decode.*` belongs to REQ-CHAT-20261205-017; proposed to it. |
| **The browser always re-encodes for the device.** `fitForDevice` sends a PNG of up to 160 px and 64 KB unchanged, and stb then inflates 160 × 160 × 4 = 102 KB. | −70 KB peak for such an upload | `ui/web/app.js`; proposed to REQ-CHAT-20261205-017. |
| **LVGL pool** (`LV_MEM_SIZE`, 28,672 B static): the largest `max used` over all screens plus 4 KB | about −8 to −12 KB static, if the recorded 15 KB peak holds | Needs `lvmem` on every screen on the board (§16.7 step 11). Too small a pool restarts the device. **Contradicted by the board run of b8bb25d: the Jobs screen restarted the board at the present size (§16.9, REQ-CRASH-20261206-002). Not to be done.** |
| **The radio's task stack** (ESP-IDF's 6,656 B, sized for WPA3, which an open access point does not use) | about −2 KB while the access point is on | Needs `tasks` with the access point on (§16.7 step 7). **Read on 097e104 (§16.9): at most 1,792 B used. Not done.** |
| **async_tcp 8 → 6 KB; static receive buffers 3 → 2** | −2 KB kept; −1.6 KB while on | Needs §16.7 step 7. **Read on 097e104 (§16.9): the task used at most 2,100 B. Not done; the receive buffers are not measured.** |
| **Card file slots 3 → 2** | −4.5 KB per mount | Needs `sd`'s `most at once` (§16.7 step 10). **It is 2 after a start alone on b8bb25d (§16.9): not done.** |
| **Preview drawn in strips** into the display's draw buffer instead of a 168 × 120 picture | −20,160 B while the full-mode Convert screen exists | `ui/cyd/ui_work.cpp` was offered by REQ-CHAT-20261205-017 after its commit; not started. |
| **Library entries without their full conversion settings** (`ArtworkMeta` keeps a 200 B `ConversionSettings`; read from the file when needed) | 200 B per picture (12.8 KB at the 64-picture maximum) | A change across the library, the API and the UI; worth it only with many pictures. |
| **sot-process stack made once** (static or at boot) | removes the need for one free 12 KB block per conversion, but costs 12 KB at all times | Rejected for now: REQ-CHAT-20261205-017 starts the task before it reserves its arena, which serves the same end without the idle cost. |
| **The 32-bit-only IRAM region** (about 36 KB, unused) | up to 36 KB for word-only buffers | No current buffer qualifies: REQ-CHAT-20261205-017's arrays use `memcpy` and byte rows. ESP-IDF's "IRAM as 8-bit" option is unsafe and needs the rebuild above. |

### 16.9 After the board runs of 2026-12-06 (WORK-000115, WORK-000123, WORK-000126)

Three rounds of board runs, all made by the coordinator on 2026-12-06: the
runs of firmware 44e3399 to 88cbcf7 in the morning (WORK-000115), one run
of firmware b8bb25d in the afternoon with the script written for the steps
the morning left open (WORK-000123), and the runs of firmware 097e104 in
the evening, which made the three steps over Wi-Fi that the afternoon's run
had missed (WORK-000126). The state of every step after the three is in
the table at the end of this section.

#### The runs of 44e3399 to 88cbcf7 (WORK-000115)

The coordinator's board runs of 2026-12-06 (firmware 44e3399 to 88cbcf7,
all after WORK-000101, -103 and -104; logs in `tmp/memtest/`, not
committed; figures as recorded there) against §16.7's steps. "8-bit" is
what `malloc` can use, as in §16.1. The "Status" column is the state after
these runs only.

| Step | Covered by | Figures | Status |
|---|---|---|---|
| 1 | `boot-44e3399.log`, `boot-5f30ed6.log` (every `boot heap:` line); 88cbcf7: `ready:` only (`quick-88cbcf7.log`) | 44e3399, the step's cost (the same on either basis): display −10,208, LittleFS −2,048, card −20,204, application −21,636, start −25,604, API −148, UI −21,600, motion −4,728; `ready:` (internal) 123,876, largest 61,428. 88cbcf7: `ready:` 142,576, largest 61,428 | covered at 44e3399; the lines of the current build are to be copied once (the `ready:` figure rose by 18.7 KB since) |
| 2 | `apmap-88cbcf7.log`, `apcycle-88cbcf7.log` (`heap`) | idle, Wi-Fi off: 8-bit free 106,336-106,428, largest 61,428 | `heap` covered; `tasks` not run since d9e9888 |
| 3 | — | — | not covered (no run held the status page open) |
| 4 | — | — | not covered (a drawing moves the machine: the operator's run) |
| 5 | as steps 1 and 2 | | `tasks` not run |
| 6 | `apmap-88cbcf7.log` (through `PUT /settings`, not the console) | access point on: 8-bit free 70,620, largest 47,092 (d9e9888: 8,500 and 7,412); it takes 35,808 bytes of the 106,428 (d9e9888: about 71 KB) | heap covered; the `wifi heap:` lines and `tasks` (async_tcp's 8 KB stack) not captured |
| 7 | `upload-88cbcf7.log`, `apcycle-88cbcf7.log` | the phone's 160 x 114 JPEG uploaded and its Lines made with the access point on: lowest free 14,624 and 13,300, no failed allocation | covered, except `tasks` after it (loopTask, async_tcp, wifi) |
| 8 | `quick`, `upload`, `apmap`, `apcycle-88cbcf7.log` | access point off: free 90,056-90,344, largest 55,284-61,428; 16.1 KB below the idle figure (expected about 12.5 KB) | covered (heap); the `wifi heap:` lines not captured |
| 9 | — | each run made one cycle | not covered |
| 10 | `boot-44e3399.log` (the card's step at start-up) | 20,204 bytes at start-up with 3 file slots (expected about 18.3 KB for the mount) | the mount covered at start-up; `sd`'s `most at once` not run |
| 11 | `tmp/kiosk_device.log` (2026-11-28, the simple mode's screens only) | `lvmem` max used 13,788 of 26,604 | not covered on the current build |

The steps these runs left open (2/5 `tasks`, 3, 6 `wifi heap:` and
`tasks`, 7 `tasks`, 9, 10 `most at once`, 11, and step 1's lines on the
current build) were put into one script, `tmp/memtest/audit167.py <label>`
(system `python3`: pyserial and websocket-client; this PC's `wlo1` joins
the access point as in `frag.py`). It never moves the machine; step 4 and
the gallery copy of step 10 stay manual. Its first run follows.

#### The run of b8bb25d (WORK-000123)

**How the figures were taken.** The coordinator ran
`tmp/memtest/audit167.py b8bb25d` against the real board
(ESP32-2432S028R, firmware b8bb25d) on 2026-12-06 from 17:10 to 17:17
local time. The memory card was in (SDHC, 31,941,722,112 bytes, 23,199,744
used), with 31 pictures and 19 jobs stored. The script uses the board's
serial console through `firmware/devtool.py`'s connection: it restarts the
board once (step 1), then sends `heap`, `tasks`, `sd`, `wifi on`,
`wifi off`, `screen N` and `lvmem` and copies the replies. Every figure
below is copied from its log, `tmp/memtest/audit167-b8bb25d.log` (not
committed there; a copy is kept with the evidence, in
`evidence/VER-000130/`). A figure marked "computed" is the difference of two logged
figures; nothing is estimated. "8-bit" and "internal" are the two bases of
§16.1; "never used" is a task's stack high-water mark; `min` is the lowest
free heap since the start.

**What the run did not do.** Three things limit what follows.

1. **The PC never joined the access point.** `nmcli` answered "No network
   with SSID 'Sketch-O-Tron' found", the script went on, and it ended with
   exit code 0. Steps 3, 7 and 10b therefore ran against nothing: the page
   request got no answer (`000 0`), the status socket timed out with 0
   frames, the upload line is empty, no conversion ran (`sot-process`: 0
   runs), and the download got no answer (`000 0`). The `heap` and `tasks`
   lines the log prints under these steps are readings of an access point
   nobody had joined. They are not figures for these steps.
2. **The board restarted in step 11.** `screen 8` was answered
   (`screen jobs`), then the board printed `Guru Meditation Error: Core 1
   panic'ed (StoreProhibited)` and restarted (`rst:0xc (SW_CPU_RESET)`).
   It is filed as REQ-CRASH-20261206-002. The `lvmem` after Jobs and the
   one after Import have no reply. Everything after that point (the other
   screens, step 10c, the last `heap`) was measured in the new start:
   `max_used`, every `min` and the card's counters begin again there.
3. **Step 4 and the gallery copy** on the touchscreen are operator steps.
   The script does not run them.

**Steps 1 and 5: a start with the Wi-Fi off.** Every `boot heap:` line of
the current build. The cost of a step is the difference to the line before
it (computed; it is the same on either basis).

| Line | 8-bit free | Largest block | Internal free | Cost of the step |
|---|---|---|---|---|
| `boot` | 194,076 | 110,580 | 229,892 | |
| `display` | 183,868 | 110,580 | 219,684 | 10,208 |
| `littlefs` | 181,820 | 110,580 | 217,636 | 2,048 |
| `card` | 161,616 | 110,580 | 197,432 | 20,204 |
| `app made` | 139,476 | 110,580 | 175,292 | 22,140 |
| `start` | 110,424 | 77,812 | 146,240 | 29,052 |
| `api` | 110,276 | 77,812 | 146,092 | 148 |
| `ui` | 108,472 | 57,332 | 144,288 | 1,804 |
| `motion` | 103,744 | 57,332 | 139,560 | 4,728 |

`ready: free heap 139560, largest block 57332, min free 107880, loop stack
never used 11260 of 16384`. From `boot` to `motion` the start takes 90,332
B (computed; 106,176 at 44e3399). Against 44e3399 the UI step fell from
21,600 to 1,804, `start` rose from 25,604 to 29,052 and the application
from 21,636 to 22,140; the other steps are unchanged. Against 88cbcf7 the
`ready:` figure is 3,016 lower (142,576 → 139,560) and the largest block
4,096 lower (61,428 → 57,332). The two bases differ by 35,816 B, the
32-bit-only region (36,396 at d9e9888).

**Steps 2 and 5: idle, Wi-Fi off.** `heap`: 8-bit free 103,424, largest
57,332, `min` 72,112; internal free 139,584, largest 57,332, `min` 107,880;
failed allocations 0. (88cbcf7: 8-bit free 106,336-106,428, largest
61,428.) `tasks` shows no `async_tcp`, `tiT`, `sys_evt` or `wifi` task, as
step 5 expects. Its figures are in the table under step 6.

**Step 10a: the card's mount through `sd`.** `heap` before: free 103,424.
`sd`: `mounted now: 0, mounts since start: 1`, read streams open 0, **most
at once 2**, file slots 3. `heap` within 3 s after: free 103,424. The
difference is 0, and it says nothing about the mount: the `sd` command of
this build prints the card's stored figures without mounting it (the reply
itself says `mounted now: 0`; `firmware/src/main.cpp`), where §16.7 step 10
expected it to mount. The mount's cost on this build is the `card` step of
the start: 20,204 B, as at 44e3399 (expected about 18.3 KB). `most at once`
was already 2 after the start alone, before any drawing, download or copy.

**Step 6: `wifi on` on the console.**

```
wifi heap: before on  free 103704 largest 57332 | internal free 139520
wifi heap: on         free 51208 largest 49140 | internal free 86984
```

Five seconds later `heap`: 8-bit free 67,672, largest 47,092, `min` 44,328;
internal free 103,972, `min` 80,144; failed allocations 0. At rest the
access point takes 35,752 B of the idle 103,424 (computed; 35,808 at
88cbcf7, about 71 KB at d9e9888). At the `on` line 52,496 B are taken, and
the lowest point while it starts is 44,328 free.

`tasks`, never used, with the Wi-Fi off (step 2) and with the access point
on and no phone joined. The stack sizes are the build's: the `ready:` line
(loopTask), §16.3 (sot-step, sot-motion), the build flag (async_tcp), and
the framework's configuration with `esp_task.h`, which adds 512 B to the
configured size and another 2,048 B to the event task because the IP stack
is built with core locking (esp_timer 8,192 + 512; sys_evt 2,048 + 512 +
2,048; tiT 4,096 + 512; the radio's 6,144 + 512, `esp_wifi.h`). §16.3 lists
the configured sizes. "Used at most" is computed.

| Task | Stack | Never used, Wi-Fi off | Never used, access point on | Used at most |
|---|---|---|---|---|
| loopTask | 16,384 | 11,260 | 11,260 | 5,124 |
| esp_timer | 8,704 | 8,208 | 7,892 | 812 |
| async_tcp | 8,192 | not made | 7,628 | 564 |
| wifi | 6,656 | not made | 4,864 | 1,792 |
| tiT | 4,608 | not made | 3,684 | 924 |
| sys_evt | 4,608 | not made | 3,456 | 1,152 |
| Tmr Svc | 4,096 configured | 3,640 | 3,640 | |
| sot-motion | 4,096 | 3,160 | 3,160 | 936 |
| sot-step | 4,096 | 2,784 | 2,708 | 1,388 |
| ipc0, ipc1 | 2,048 configured | 1,492; 1,532 | 1,492; 1,532 | |
| IDLE0, IDLE1 | 1,024 configured | 488; 608 | 488; 608 | |

No phone had joined and no request had been served when these were read,
and no conversion had run (`sot-process`: 0 runs). They are the figures of
an access point at rest, not the ones step 7 asks for.

**Step 3: the status page held open.** Not run (the PC never joined). The
twelve `heap` readings over 61 s that the log prints are all free 67,660,
largest 47,092, `min` 44,328, with 0 status frames: an access point at rest
with nobody on it.

**Step 7: the phone flow.** Not run. Nothing was uploaded and nothing was
converted. The `tasks` list printed after it is the same as step 6's.

**Step 10b: a browser download.** Not run (`GET /jobs/outline/file`: `000
0`). `sd` after it is unchanged.

**Step 8: `wifi off` on the console.**

```
wifi heap: before off free 68092 largest 47092 | internal free 103908
wifi heap: off        free 104840 largest 47092 | internal free 140656
```

`heap` one second later: 8-bit free 84,092, largest 47,092. Six seconds
later: free 87,332, largest 57,332, `min` 44,320; internal free 123,568;
failed allocations 0. After the cycle the free heap is 16,092 B below step
2's idle figure (computed; 16.1 KB at 88cbcf7, expected about 12.5 KB) and
the largest block is back at 57,332. The `off` line reads 17,508 B more
than the heap six seconds later, and more than before the access point was
first switched on. The log does not say what is released at that moment
and taken again; the figure to compare with step 5 is the later one.

**Step 9: three more access point cycles** (`wifi on`, 5 s, `wifi off`, 2
s, `heap`). 8-bit free / largest block.

| Cycle | `before on` | `on` | `before off` | `off` | `heap` after |
|---|---|---|---|---|---|
| 1 (steps 6 and 8) | 103,704 / 57,332 | 51,208 / 49,140 | 68,092 / 47,092 | 104,840 / 47,092 | 87,332 / 57,332 |
| 2 | 87,688 / 57,332 | 51,156 / 49,140 | 68,088 / 45,044 | 104,844 / 45,044 | 87,332 / 57,332 |
| 3 | 87,688 / 57,332 | 51,156 / 49,140 | 68,088 / 45,044 | 104,844 / 45,044 | 87,332 / 57,332 |
| 4 | 87,688 / 57,332 | 51,156 / 49,140 | 68,088 / 45,044 | 104,844 / 45,044 | 87,344 / 57,332 |

The `off` line does not fall after the first cycle (104,840, then 104,844
three times), and neither does the heap after it. `min` is 44,224 after
cycles 2 to 4 (44,320 after the first); failed allocations 0. The first
`on` takes 52,496 B and the later ones 36,532 (computed). The 15,964 B
between them are taken at the first start only, which is close to the
16,092 B that stay after a cycle.

**Step 11: `lvmem` after `screen N`,** read one second after the screen
was shown. No modal was opened. "In use" is total less free (computed);
`max_used` is LVGL's highest since the start.

| Screen | Total | Free | In use | `max_used` |
|---|---|---|---|---|
| main | 26,244 | 15,008 | 11,236 | 12,080 |
| browser | 26,052 | 13,204 | 12,848 | 15,552 |
| detail | 26,916 | 21,376 | 5,540 | 15,552 |
| convert | 26,852 | 20,772 | 6,080 | 15,552 |
| params | 25,836 | 11,272 | 14,564 | 15,552 |
| prepare | 26,788 | 20,196 | 6,592 | 15,552 |
| manual | 25,952 | 12,548 | 13,404 | 15,552 |
| drawing | 26,624 | 18,552 | 8,072 | 15,552 |
| jobs | no reply: the board panicked and restarted | | | |
| import | no reply (restarting) | | | |
| settings | 26,236 | 15,020 | 11,216 | 11,948 (new start) |
| settings_page | 26,028 | 12,980 | 13,048 | 13,676 |
| diagnostics | 26,412 | 16,496 | 9,916 | 13,676 |
| wizard | 26,892 | 21,012 | 5,880 | 13,676 |
| kiosk_picture | 26,540 | 17,824 | 8,716 | 13,676 |
| kiosk_phone | 26,600 | 17,496 | 9,104 | 13,676 |
| kiosk_gallery | 26,200 | 14,608 | 11,592 | 13,676 |
| kiosk_style | 26,880 | 21,012 | 5,868 | 13,676 |
| kiosk_draw | 26,880 | 21,012 | 5,868 | 13,676 |
| kiosk_start | 26,392 | 16,448 | 9,944 | 13,676 |
| kiosk_drawing | 26,804 | 20,216 | 6,588 | 13,676 |
| shapes | 26,164 | 14,288 | 11,876 | 13,676 |

The highest `max_used` read is 15,552, in the first start, and the lowest
free 11,272 (Params). Neither covers the Jobs screen, which has no figure:
it is where the board restarted, with 19 jobs stored. Import was shown
alone later the same day by the coordinator
(`tmp/memtest/screencrash-jobs-b8bb25d.log`): `lvmem total 26716 free 19340
max_used 13676`, 7,376 B in use; its `max_used` is that start's highest,
set by an earlier screen. Step 11 is therefore covered for twenty of the
twenty-two screens, without a modal, and not for Jobs.

**Step 10c: the card at the end** (in the new start). `sd`: `mounted now:
0, mounts since start: 3 (last for: openRead /art/art-0038.gray)`, read
streams open 0, most at once 2 (the script cut the line after that). Last
`heap`: 8-bit free 87,236, largest 57,332, `min` 52,324; internal free
123,472, `min` 88,140; failed allocations 0. This start had its access
point switched on and off once by the simple mode's phone screen (screen
15), which is where its `min` comes from.

**Step 4 and step 10's gallery copy.** Not run (operator steps).

**A gallery refresh at start-up (not one of §16.7's steps).** The same day
at 17:09 the coordinator copied a rebuilt gallery to the card from the PC,
and logged the board's first start after it
(`tmp/memtest/gallery-refresh.log`, copied to `evidence/VER-000130/`; the log begins after the start's first
lines and does not name the firmware; the run above began a minute later
on b8bb25d). In the part logged, the start replaced the line drawings of
18 gallery copies with the gallery's newer ones (the largest: Celtic Knot,
317,866 → 731,998 bytes; Owl, 369,650 → 693,508), between 16.3 s and 43.9
s after power-on, and then reported `Ready: 31 artwork(s), 19 job(s)`. Its
last lines are the same as an ordinary start's in step 1: `start` 110,424
/ 77,812, `api` 110,276, `ui` 108,472 / 57,332, `motion` 103,744 / 57,332,
and `ready: free heap 139560, largest block 57332, min free 107880, loop
stack never used 11100 of 16384`. Replacing the drawings left the free
heap, the largest block and the lowest free heap where a start without it
leaves them; the loop stack's never-used figure is 160 B lower. This is
not step 10's gallery copy (a picture chosen on the touchscreen), and `sd`
was not read after it.

#### The runs of 097e104 (WORK-000126)

**How the figures were taken.** The coordinator ran three scripts against
the real board (ESP32-2432S028R, firmware 097e104, which differs from
b8bb25d by the simple mode's phone screen only) on 2026-12-06 between
19:27 and 19:33 local time, with the memory card in, 31 pictures and 19
jobs stored. All three use the serial console through
`firmware/devtool.py`'s connection and this PC's Wi-Fi (`nmcli`) as the
phone. Every figure below is copied from their logs in `tmp/memtest/`
(not committed there; copies are kept with the evidence, in
`evidence/VER-000131/`). "Computed" marks a difference of two logged
figures; nothing is estimated.

| Log | Script | What it did |
|---|---|---|
| `audit167-w-097e104.log` (19:29) | `audit167w.py` | steps 3, 7 and 10b, without a restart before it: `wifi on`, the PC joins, the status page for 60 s, an upload and its Lines, `tasks`, a download, `sd`, the PC leaves, `wifi off` |
| `audit167-qr-097e104.log` (19:27) | `qrcheck.py` | the simple mode's phone screen (`screen 15`), the PC joining and leaving three times; `lvmem` and `heap` each time |
| `looksnew-097e104.log` (19:31) | `looksnew.py` | after a restart: Pattern and Crosshatch on four pictures, then both again with the access point on |

This time the PC joined: `Device 'wlo1' successfully activated`, and the
page answered `200`.

**Before step 3.** Without a restart, after the phone-screen run: 8-bit
free 87,316, largest 57,332, `min` 52,292; internal free 123,552. `wifi
on`: `before on` 87,684 / 57,332, `on` 51,156 / 49,140 (b8bb25d's cycles
2 to 4: 87,688 and 51,156 / 49,140). Five seconds later, nobody joined:
free 67,604, largest 45,044, `min` 44,252.

**Step 3: the status page held open for 60 s.** `GET /` 200, 1,936 bytes.
Then the status socket (`/ws`) open for 61 s with `heap` every 5 s:

| | 8-bit free | Largest | `min` | Status frames received |
|---|---|---|---|---|
| every one of the 12 readings (+5 s to +61 s) | 62,552 | 45,044 | 44,252 | 1 (1,172 bytes) |

The free heap does not fall while the page is open and `min` does not
move: the step's expectation holds. The open page and its socket hold
5,052 B (67,604 less 62,552, computed). One status frame arrived in the
61 s. The board was idle, so this run does not show a status that changes
(a conversion or a drawing while the page is open).

**Step 7: the phone flow.** `phone-160x114.jpg` (7,557 bytes) was posted
to `/api/v1/artworks` as the browser sends it and stored as `art-0039`
(160 x 114, JPEG original kept).

| | 8-bit free | Largest | `min` | Internal free | Failed allocations |
|---|---|---|---|---|---|
| after the upload | 47,936 | 26,612 | 17,504 | 84,236 | 0 |
| after its Lines | 67,732 | 49,140 | 15,144 | 104,108 | 0 |

Lines with the access point on and the PC joined: finished in 26.1 s,
8,169 movements, with the notice "Memory is low: the picture was read at
122 x 86 px". The firmware's own lines: `Scratch arena: 27896 bytes in 1
block(s)`, `Picture read at 122x86 (room 10776, free heap 25256, largest
block 20468)`. The lowest free heap of the whole flow is 15,144 B, during
the Lines; the upload and its import took it to 17,504.

`tasks` after the upload and its Lines, access point on, PC joined
("used at most" is the stack size less the never-used figure, computed):

| Task | Stack | Never used | Used at most | On b8bb25d, nobody joined |
|---|---|---|---|---|
| `wifi` | 6,656 | 5,184 | 1,472 | 4,864 never used (1,792 used) |
| `async_tcp` | 8,192 | 6,092 | 2,100 | 7,628 (564) |
| `tiT` | 4,608 | 2,920 | 1,688 | 3,684 (924) |
| `sys_evt` | 4,608 | 3,456 | 1,152 | 3,456 (1,152) |
| `esp_timer` | 8,704 | 7,856 | 848 | 7,892 (812) |
| `loopTask` | 16,384 | 10,204 | 6,180 | 11,260 (5,124), Wi-Fi off |
| `sot-step` | 4,096 | 2,672 | 1,424 | 2,708 (1,388) |
| `sot-motion` | 4,096 | 3,160 | 936 | 3,160 (936) |
| `sot-process` (ends with each conversion) | 12,288 | 4,220 | 8,068 | 0 runs |

`loopTask`, where the upload is decoded, keeps 10,204 B: far above the
2 KB the step asks for. The web server's task used 2,100 B at most with a
page, a status socket, an upload and a download served. The radio's task
used less here (1,472) than in b8bb25d's run (1,792), where it had just
been started for the first time after a restart; 1,792 is the most seen.

**Step 10b: a browser download.** `GET /jobs/outline/file` 200, 419 bytes.
`sd` after it: `mounted now: 1, mounts since start: 4 (last for: openRead
/jobs/outline.sotj)`, read streams open 0, most at once 2 (the log cuts
the line at "file slot"). The download did not raise `most at once`.

**After the PC left: `wifi off`.** `before off` 69,316 / 49,140, `off`
106,280 / 69,620; six seconds later free 87,136, largest 51,188, `min`
15,144, failed allocations 0. The free heap is where it was before `wifi
on` less 180 B (87,316, computed). The largest block is 51,188, not the
57,332 of before; b8bb25d's cycles, without an upload, came back to
57,332. The uploaded picture was then deleted (`200`).

**The simple mode's phone screen (not one of §16.7's steps).** `screen 15`
switches the access point on; the PC joined and left three times.

| | `lvmem` free | `max_used` | 8-bit free | Largest |
|---|---|---|---|---|
| Picture screen before, access point off | 17,824 | 11,524 | 103,424 | 57,332 |
| phone screen, nobody joined | 17,292 | 11,524 | 71,048 | 69,620 |
| joined (rounds 1, 2, 3) | 17,488 each | 11,524 | 69,760, 69,768, 69,768 | 65,524 |
| left (rounds 1, 2, 3) | 17,292 each | 11,524 | 70,844 each | 65,524 |
| Picture screen after, access point off | 17,824 | 11,524 | 87,316 | 57,332 |

The screen's pool use is the same in every round (17,292 free with nobody
joined, 17,488 with one station; fragmentation 1 %), and so is the heap:
nothing is lost by a station joining and leaving. The board saw the
station 0.3 s after the PC joined and saw it gone 0.2 to 1.5 s after it
left. Back on the Picture screen the heap is 16,108 B below the figure
before (computed), which is the first access point start's share (§16.9,
step 9 of b8bb25d: 16,092).

**Pattern and Crosshatch (not one of §16.7's steps).** After a restart
(`ready: free heap 139548, largest block 57332, min free 107900, loop
stack never used 11260 of 16384`): Pattern and Crosshatch on Cat, Pagoda,
Celtic Knot and F-1 Jet, then both on F-1 Jet with the access point on.
All ten conversions ended `ok`, in 1.6 to 6.2 s; failed allocations 0.
After each, with the access point off: free 103,328, largest 57,332.
`min` is 18,084 after the first four, 16,036 after all eight, and 14,736
after the two with the access point on (read at 112 px wide: "Memory is
low while Wi-Fi is on"). After `wifi off`: free 87,244, largest 57,332.
`sot-process`: 1,484 of 12,288 B never used at the lowest (Crosshatch on
Pagoda; 5,244 after Pattern on Cat alone). It was 1,732 at 88cbcf7
(`tmp/memtest/xhatch-88cbcf7.log`). It is the smallest margin of any
stack measured here.

**The Jobs screen again.** On 097e104, from a fresh start (`lvmem total
26540 free 17824 max_used 11524`, 8-bit free 103,424), `screen 8` alone
restarted the board the same way (`StoreProhibited`, `lv_memcpy` called
by `lv_draw_label`; `tmp/crash-jobs/`, REQ-CRASH-20261206-002). Step 11's
Jobs figure stays open until that request is fixed.

**Step 4 and step 10's gallery copy.** Not run (operator steps).

#### The state of each step after the three rounds

| Step | State | Open |
|---|---|---|
| 1 | covered on b8bb25d (every `boot heap:` line and `ready:`) | |
| 2 | covered on b8bb25d (`heap` and `tasks`) | |
| 3 | covered on 097e104 with an idle board: the heap does not fall while the page is open | a status that changes while the page is open was not exercised |
| 4 | **not covered** (operator: the machine moves) | the whole step |
| 5 | covered on b8bb25d | |
| 6 | covered on b8bb25d (`wifi heap:` lines, `heap`, `tasks` with no phone joined) | |
| 7 | covered on 097e104 (`heap` after the upload and after its Lines, `tasks` with the PC joined) | |
| 8 | covered on b8bb25d | |
| 9 | covered on b8bb25d: nothing is lost from the second cycle on | |
| 10 | the mount covered at start-up (20,204 B); `most at once` is 2 after a start and after a browser download (097e104); **not covered** after a drawing and a gallery copy | `sd` after a drawing and after a gallery copy on the touchscreen |
| 11 | covered for twenty of twenty-two screens, without a modal; **not covered** for Jobs (the board restarted, again on 097e104) and for Import in the same pass | Jobs after REQ-CRASH-20261206-002's fix, then the pass again; a screen with a modal open |

Open after the three rounds: step 4 (a drawing), step 10 after a drawing
and after a gallery copy on the touchscreen, and step 11 for the Jobs
screen and with a modal open.

The proposals of §16.8 after REQ-CHAT-20261205-017 and after the runs of
b8bb25d and 097e104:

| Proposal | Status |
|---|---|
| Streaming JPEG decode | done by REQ-CHAT-20261205-017 (TJpgDec, ADR-000219): a baseline JPEG at 160 x 160 decodes in about 31 KB |
| The browser always re-encodes for the device | done by REQ-CHAT-20261205-017 (3d4bf56, `fitForDevice`): a small device always gets a baseline JPEG |
| Preview drawn in strips | moot: since 44e3399 the 168 x 120 preview buffer is also the simple mode's Picture screen, and its place is kept free beside conversions (88cbcf7, confirmed on the board); strips would redraw every picture from its file |
| sot-process stack made once | rejected (above); unchanged |
| Rebuild with a project sdkconfig | the owner decided on 2026-12-06 to do it now, as its own request: REQ-CHAT-20261206-007 (with an ADR; the coordinator measures each item on the board before it is kept). It is no longer an open item of this audit. A candidate firmware is built and its settings verified in the build; the image with all seven items has been through one round on the board (about 10.6 KB more free heap, 16.6 KB more with the card mounted, a larger largest block; no failure); it has not drawn and nothing is adopted (§16.10) |
| LVGL pool | **contradicted by the board; not to be done.** §16.8 proposed the highest `max_used` over all screens plus 4 KB. The highest read on b8bb25d is 15,552, which would have given 19,648 B. In the same pass the Jobs screen, with 19 jobs stored, restarted the board at the present 28,672 B. REQ-CRASH-20261206-002 decodes the backtrace to LVGL copying a label's draw descriptor into memory it had asked its pool for and not received. So `max_used` does not show what a screen needs when a request fails, and the pool is too small for one screen as it is. What the Jobs screen needs is REQ-CRASH-20261206-002's to settle; no smaller pool is proposed |
| The radio's task stack | **the figure is in; not done.** The task used at most 1,792 of its 6,656 B (b8bb25d: its first start after a restart, nobody joined) and 1,472 with the PC joined, an upload and a download (097e104; the access point is open, so the PC joins the way a phone does). A 4,608 B stack would keep 2,816 B beyond the most seen (computed) and give 2,048 B while the access point is on. The size is the field `wifi_task_stack_size` of the configuration that `firmware/src/esp_platform.cpp` gives `esp_wifi_init`: no library rebuild is needed. A stack that is too small restarts the board: to be decided with the owner, then measured |
| async_tcp 8 → 6 KB; static receive buffers 3 → 2 | **the stack's figure is in; not done.** The web server's task used at most 2,100 of its 8,192 B with a page, a status socket, an upload and a download served (097e104): 6,144 B would keep 4,044 B beyond that (computed) and give 2,048 B from the first access point start on. `tasks` says nothing about the receive buffers: 3 → 2 needs an upload timed with each setting, which no run has done |
| Card file slots 3 → 2 | not done, and the figure speaks against it: §16.7 step 10 made it depend on `most at once` never passing 1, and it is 2 after a start alone (read twice, before and after the restart). Two read streams beside one operation are the three slots (`firmware/include/board.h`). After a drawing, a download and a gallery copy it is not measured, and it can only be higher |
| Library entries without their full conversion settings | not done (200 bytes a picture). The owner has not been asked |
| The 32-bit-only IRAM region | not done; unchanged: no buffer is accessed only as 32-bit words. The owner has not been asked |

### 16.10 The library rebuild as a candidate (REQ-CHAT-20261206-007, WORK-000128): the image with all seven items measured on the board in one round; adopted as a set by the owner on 2026-12-08 (the end of this section)

§16.8's first proposal, which the owner decided to do now. The firmware's
ESP-IDF libraries are compiled with the project's own settings by
`firmware/sdk_build.py` (ADR-000225, `docs/BUILD_AND_TEST.md` "Candidate
build with a project sdkconfig"), apart from the repository and from the
shared PlatformIO directory. **Nothing here is adopted**: the default
firmware is built as before, and the board runs it. The image with all
seven items has been through one round on the board beside the ordinary
firmware of the same commit ("Results" below); it has not drawn. Every
figure below is read from the build's own files (`report.txt`, copies in
`evidence/VER-000132/`), read from the board's logs (copies in
`evidence/VER-000136/`), or marked as an estimate.

**The images** (firmware sources of 097e104, which are master's; built
2026-12-06):

| Image | Path | Libraries |
|---|---|---|
| stock | `build/sdk/out/097e104/stock/firmware.bin` | the framework's, as shipped (environment `cyd-i2c100`) |
| none | `build/sdk/out/097e104/none/firmware.bin` | compiled again with the framework's own values |
| all | `build/sdk/out/097e104/all/firmware.bin` | compiled again with the seven items |

For the board round both images were built again from 1f7d8ff (the Jobs
screen fix, so that every screen can be shown): the ordinary one
(2,195,136 B) and `build/sdk/out/1f7d8ff/all/firmware.bin` (2,208,608 B,
sha256 `e9e11725…537d`). The RAM figures of the table below are the same
for them to the byte (code in RAM 94,403 → 73,763, static RAM 81,884 →
79,647, the heap begins at 0x3FFD1B40 → 0x3FFC3720); only the code in
flash differs (1,626,431 → 1,603,552).

**Static figures, bytes** (Verified (build): the toolchain's `size -A` on
each `firmware.elf`):

| | stock | none | all |
|---|---:|---:|---:|
| `firmware.bin` (the partition holds 2,621,440) | 2,190,464 | 2,219,696 | 2,203,984 |
| code in flash (`.flash.text`) | 1,623,231 | 1,607,492 | 1,600,404 |
| code in RAM (`.iram0.vectors` + `.iram0.text`) | 94,403 | 78,663 | 73,763 |
| static RAM (`.dram0.data` + `.dram0.bss`) | 81,884 | 81,263 | 79,647 |
| where the static data starts | 0x3FFBDB60 | 0x3FFBDB60 | 0x3FFB0000 |
| where the heap begins | 0x3FFD1B40 | 0x3FFD18D0 | 0x3FFC3720 |
| unwind tables (`.eh_frame`, from the link map) | 73,156 | 134,404 | 133,564 |

The boot loader and the partition table are byte for byte the ordinary
build's. Three things come from the rebuild itself, not from the items
(image `none`): PSRAM support is compiled out (the board has none; it
accounts for the 15,740 B less code in RAM, which enlarges only the region
that holds 32-bit words, §16.2); the libraries' C code carries unwind tables
because the project's `-fexceptions` reaches the library pass (61,248 B of
flash, no RAM); the CPU starts at 240 MHz instead of being switched to it by
Arduino's start-up. A fourth was noticed after the board round: the
rebuilt libraries are configured for a flash frequency of 40 MHz, the
board definition's, where the shipped ones have 80 MHz ("Results", the
plan stage). The list of every option that differs is in each
`report.txt`.

**Each item in the build** (Verified (build): the generated `sdkconfig`, the
`sdkconfig.h` the firmware was compiled with, and the ELF):

| Item | Setting | Seen in the image |
|---|---|---|
| `fat-sector` | `CONFIG_WL_SECTOR_SIZE_512=y` (FatFs: 512-byte sectors only) | `sizeof(FATFS)` 4,152 → 564 |
| `fat-cache` | `CONFIG_FATFS_PER_FILE_CACHE` off | `sizeof(FIL)` 4,136 → 40 (both FAT items together) |
| `bt` | `CONFIG_BT_ENABLED` off | `esp_bt_mem_release` and `btdm_controller_status` are gone; the static data starts at 0x3FFB0000 |
| `lwip-windows` | `CONFIG_LWIP_TCP_SND_BUF_DEFAULT` and `CONFIG_LWIP_TCP_WND_DEFAULT` 5,744 / 5,760 → 2,920 | the constant in `tcp_alloc`: 5,760 → 2,920 |
| `sockets` | `CONFIG_LWIP_MAX_SOCKETS` 16 → 4 | lwIP's socket table 320 → 80 B |
| `timer-stack` | `CONFIG_ESP_TIMER_TASK_STACK_SIZE` 8,192 → 3,584 | the configuration only: the stack is allocated at start |
| `event-stack` | `CONFIG_ESP_SYSTEM_EVENT_TASK_STACK_SIZE` 2,048 → 1,024 | the configuration only |

**What the board should show, and what could go wrong.** The gains are
estimates until the board has said so. "Now" is the ordinary firmware's
figure from §16.9 (b8bb25d and 097e104).

| Item | Expected (Estimate) | Could break; how it would be seen | Read on the board | Now |
|---|---|---|---|---|
| `fat-sector`, `fat-cache` | the card's mount costs about 15.9 KB less (computed from the structure sizes with three file slots: 18,656 → 2,780 B); `fat-sector` alone about 14.3 KB, `fat-cache` alone about 12.3 KB | Open files share the volume's one sector buffer: reading two files in turn, or a file in small pieces, reads sectors again. Seen as longer conversions and store operations, or as a drawing that stutters while its job is read. The card's size and use come from a branch of Arduino's SD library chosen by a definition the tool adds (`_MAX_SS=512`): wrong figures in `sd` would show it. A card that does not mount shows as `storage:` without the card and an empty gallery | the `card` line of `boot heap:` against the line before it; `sd` (mounted, size, used, most at once); the number of pictures and jobs; conversion times; an upload and a download; a drawing | mount 20,204 B; 31 pictures, 19 jobs; `sd`: most at once 2, file slots 3; Lines of the uploaded picture 26.1 s with the access point on; the times of `looksnew-097e104.log` |
| `bt` | free heap about as before (+2.2 KB with all items, the static RAM saved), but in fewer pieces: the 56 KB that Bluetooth reserved below the firmware's data and Arduino handed to the heap at start are part of the main region. The largest free block may be much larger; that is the figure to read | The radio library is linked without the Wi-Fi/Bluetooth coexistence code. Seen as an access point that does not start, or a phone that cannot join or drops | `heap` (free, largest) at idle and with the access point on; `heapmap`; `wifi on`, a join, `wifi off` three times | idle: free 103,424, largest 57,332; access point on, 5 s: 67,604 / 45,044; after `wifi off` + 6 s: 87,136 / 51,188 |
| `lwip-windows` | up to about 5.7 KB less per connection that is sending and receiving at its fullest (computed: the two limits fall by 2,824 and 2,840 B); nothing at idle | Transfers in smaller steps: an upload or a page that takes longer or times out | the upload and the download of `audit167w.py` and `upload.py`: result, time, `min` free | upload of 7,557 B: free 47,936, largest 26,612, `min` 17,504; download 200, 419 B |
| `sockets` | 240 B of static RAM (Verified (build)) | The firmware's web server uses lwIP's callback interface, not sockets (read from the code, not measured): a fifth socket would be refused. Seen as a page, a status connection or an upload failing while others are open | the status page with its connection open during an upload | step 3 and step 7 of `audit167w.py` pass |
| `timer-stack` | 4,608 B more free heap at all times | A stack that is too small restarts the board with `stack overflow in task esp_timer` | `tasks`: esp_timer's unused stack, at idle and after the Wi-Fi steps | unused 8,208 at idle, 7,856 after an upload: at most 848 B used; with 4,096 B that leaves about 3,250 |
| `event-stack` | 1,024 B more free heap while the access point has run | Restart with `stack overflow in task sys_evt` when stations join and leave | `tasks`: sys_evt's unused stack after joins | unused 3,456 of 4,608: 1,152 B used; with 3,584 B that leaves about 2,430 |

**The board steps** (the coordinator; the board restarts when it is
flashed). With `L` the label, for example `097e104-sdk-all`. Steps 1 to 6
have run for `all`, without `quick.py`; steps 7 to 9 have not:

1. On the ordinary firmware, the same day: `python3 tmp/memtest/audit167.py 097e104-stock`
   (it restarts the board; the `boot heap:` lines, `heap`, `tasks`, `sd`,
   `wifi on`), for figures taken the same way.
2. Flash `all` (`docs/BUILD_AND_TEST.md`), then `firmware/devtool.py boot`:
   `storage: LittleFS mounted` and `ready:` must be there, with the card.
3. `python3 tmp/memtest/audit167.py L`: `boot heap:` (the `card` line),
   `heap`, `tasks` (esp_timer), `sd`, `wifi on`, `heapmap`.
4. `python3 tmp/memtest/audit167w.py L`: status page, upload, Lines with
   the access point on, `tasks`, download, `sd`, `wifi off`.
5. `python3 tmp/memtest/qrcheck.py L`: three joins and leaves (sys_evt).
6. `python3 tmp/memtest/looksnew.py L` and `python3 tmp/memtest/quick.py L`:
   conversion times, lowest free heap, failed allocations, restarts.
7. `python3 tmp/memtest/apcycle.py L`: the heap maps with the access point
   on and off (the place of the Picture screen's buffer).
8. A phone, not the PC: join, the page, a photo, Lines.
9. A drawing from a job on the card (the operator): no stutter, no pause.

Read the figures of what `malloc` can use (`heap` on the console, `free` in
the `boot heap:` lines). `internal free` and the start-up lines' `free heap`
also count the region that holds only 32-bit words, which is 15,740 B larger
in `none` and 20,640 B larger in `all` without giving `malloc` anything.

An item is kept when its gain shows and none of these happens: a restart; a
failed allocation; the access point not starting or the PC or a phone not
joining; an upload or download failing or clearly slower; the card not
mounted, with wrong figures or file errors; conversions clearly slower; a
drawing disturbed. If `all` fails a step, the image `none` tells whether the
rebuild itself is the cause, and one image per item
(`sdk_build.py build --items <key>`) tells which item is.

**Results: one round on the board, image `all` beside the ordinary firmware
(2026-12-06, firmware sources of 1f7d8ff).** Measured by the coordinating
session on the real ESP32-2432S028R with the card in (31 pictures, 19
jobs): the ordinary firmware and then `all`, the same evening, each started
with `firmware/devtool.py boot` and followed by `audit167.py`,
`audit167w.py`, `qrcheck.py` and `looksnew.py` in this order
(`tmp/memtest/sdkround.sh`: steps 1 to 6 above without `quick.py`; about
ten minutes each). The candidate was written at 0x10000 only; the board is
back on the ordinary firmware. The author of this section did not touch the
board and read every figure below in the eight logs and two start-up logs
(copies in `evidence/VER-000136/`). Each figure is one run on one board: a
difference of a few hundred bytes, or of a few percent in a time, is not a
finding.

All four scripts ended with exit code 0 on both. On both: no restart, no
failed allocation (`failed allocations 0` in each of the 17 `heap` lines and
at the end of the looks run), the access point started every time, the PC
joined, the page, the upload, the download and every conversion worked, and
step 11 showed all 22 screens (the Jobs screen too, since 1f7d8ff).

Bytes; "free / largest" is what `malloc` can use and its largest free block.

| Read on the board | ordinary | `all` | difference |
|---|---|---|---|
| Start, first `boot heap:` line | 194,076 / 110,580 | 204,688 / 110,580 | +10,612 / 0 |
| The card's mount at start (`littlefs` to `card`) | 20,204 | 3,564 | −16,640 |
| Start finished (`boot heap: motion`) | 103,680 / 57,332 | 114,320 / 81,908 | +10,640 / +24,576 |
| `ready:` free heap, which also counts the 32-bit-only region | 139,496 | 170,776 | +31,280, of which 20,640 are that region |
| Idle, Wi-Fi off (`heap`); lowest since the start | 103,360 / 57,332; 72,112 | 114,012 / 81,908; 92,000 | +10,652 / +24,576; +19,888 |
| Access point on, 5 s | 67,604 / 47,092 | 79,472 / 57,332 | +11,868 / +10,240 |
| Status page open 60 s (first run; second run) | 62,540 / 47,092; 58,716 / 40,948 | 74,416 / 57,332; 70,760 / 51,188 | +11,876 / +10,240; +12,044 / +10,240 |
| After the upload of a photo of 7,557 B, the card mounted (first; second) | 47,660 / 27,636; 43,844 / 15,348 | 76,172 / 61,428; 72,492 / 59,380 | +28,512 / +33,792; +28,648 / +44,032 |
| Lines from that photo, access point on (first; second) | 24.1 s, picture read at 128×91 ("free memory (18 KB)"), 8,205 movements; 42.7 s, read at 106×75 (14 KB), 8,305 | 25.8 s, picture at its full 160×114 (28 KB), 8,222; 26.1 s, full size (24 KB), 8,222; line detail tier 3 of 5 both times | the same drawing twice instead of two from smaller pictures |
| Lowest free heap read in those two runs (`min`: the regions' lowest points added up, at or below the lowest free memory there was, 16.12) | 13,580; 10,452 | 14,568; 14,568 | +988; +4,116 |
| Access point off, 6 s later | 86,820 / 49,140 | 97,500 / 53,236 | +10,680 / +4,096 |
| After three more access-point cycles | 86,820 / 53,236 | 97,500 / 53,236 | +10,680 / 0 |
| Phone screen, nobody joined | 66,912 / 63,476 | 79,008 / 73,716 | +12,096 / +10,240 |
| LVGL pool on the phone screen (nobody; one station) | 17,292; 17,488 | 17,292; 17,488 | 0 |
| Lowest free heap read (`min`, 16.12) after eight Pattern and Crosshatch conversions with Wi-Fi off; after two more with the access point on | 15,996; 7,120 | 21,440; 21,440 | +5,444; +14,320 |
| esp_timer stack never used (idle; access point on; after upload and Lines) | 8,208; 7,892; 7,856 | 3,600; 3,284; 3,248 | used 496, 812, 848 on both (stacks of 8,704 and 4,096 B by the configuration) |
| sys_evt stack never used (access point on; after the PC's join, an upload and Lines, second run) | 3,252; 3,456 | 2,440; 2,440 | used 1,356 and 1,152 of 4,608, against 1,144 of 3,584 |
| Other task stacks never used (tiT, wifi, async_tcp, loopTask, Tmr Svc, sot-step, sot-motion) | | | within 160 B of each other |
| sot-process stack never used, at the lowest | 1,500 of 12,288 | 1,852 of 12,288 | +352; both images are 1f7d8ff, from before ADR-000227 (below) |

What the figures say:

* **About 10.6 KB more free heap from the first line of the start on, and
  16.6 KB more whenever the card is mounted.** The card is mounted at start
  and released again before `ready:`, so the idle figure shows only the
  first part; an upload, a conversion from the card or a drawing has both
  (+28.5 KB after the upload: 11,868 + 16,640 = 28,508, measured 28,512 and
  28,648). Of the 10,652 B at idle, 4,608 are the esp_timer stack and 2,237
  the static RAM (both computed from the build); 3,807 B are not attributed.
* **The largest free block is larger: by 24.6 KB after the start, by
  10.2 KB with the access point on, and by 33.8 and 44.0 KB after the
  upload**, which is what decided the phone's conversion: the ordinary
  firmware read the photo at a reduced size, and at another size in each
  run; the candidate converted it at full size both times.
  After access-point cycles the largest block is 53,236 B on both: the
  candidate does not change where the heap is cut there (the heap maps of
  `apcycle.py` were not taken on it).
* **The conversion task's stack figure of this round predates its fix.**
  Both images were built from 1f7d8ff. f39efa7 (ADR-000227,
  REQ-CHAT-20261206-009) took about 1.8 KB off that task's deepest chain,
  and the board with f39efa7 and the shipped libraries shows 3,268 bytes
  never used at the lowest in the same ten conversions (1,500 here;
  `docs/PERFORMANCE.md`, "The conversion task's stack", VER-000137). The
  candidate's 1,852 is therefore under ADR-000227's floor of 2,048 only
  because it lacks that change; a candidate built from f39efa7 or later
  has not run, and its figure is to be read when one does (the 352 bytes
  between the two images of this round are the only hint: Estimate). For
  the drawing test the candidate is therefore built from the firmware of
  the day (`sdk_build.py build --source <commit> --items all`, with
  `stock` of the same commit beside it), not taken from this round.
* **The stacks that were made smaller have room.** esp_timer used at most
  848 of 4,096 B and sys_evt 1,144 of 3,584 B, through access-point starts,
  the PC's joins, an upload and a conversion (no reading follows the phone
  screen's three joins and leaves: the next script restarts the board). That is
  one evening's use, not a worst case.

**The Crosshatch paths differ between the two firmwares: by design, because
the join order follows the free memory.** The round's ten conversions
(`looksnew.py`; `path_ms` is the board's own time for the plan stage):

| Conversion | Strokes | Movements | Path length | Joins | Plan stage, ms |
|---|---:|---|---|---|---|
| Cat, Pattern | 36 | 2,685 = 2,685 | 30,847.4 = | 342.7 = | 773 → 787 |
| Cat, Crosshatch | 405 | 1,296 → 1,259 | 17,823.8 → 17,581.2 | 7,447.5 → 7,878.4 | 2,368 → 1,718 |
| Pagoda, Pattern | 36 | 4,972 = | 44,090.9 = | 342.7 = | 1,547 → 1,594 |
| Pagoda, Crosshatch | 697 | 2,215 → 2,239 | 41,488.0 → 41,274.3 | 17,984.4 → 18,377.3 | 4,297 → 4,647 |
| Celtic Knot, Pattern | 36 | 7,075 = | 46,483.5 = | 342.7 = | 2,146 → 2,170 |
| Celtic Knot, Crosshatch | 1,081 | 3,225 → 3,348 | 36,303.7 → 37,253.1 | 15,494.1 → 15,680.8 | 4,727 → 7,064 |
| F-1 Jet, Pattern | 36 | 1,960 = | 25,196.8 = | 342.7 = | 586 → 547 |
| F-1 Jet, Crosshatch | 131 | 390 → 371 | 7,113.4 → 7,051.1 | 2,890.1 = | 627 → 379 |
| F-1 Jet, Pattern, access point on | 25 | 1,043 = | 17,080.3 = | 336.2 = | 458 → 423 |
| F-1 Jet, Crosshatch, access point on | 77 | 239 = | 5,575.6 = | 2,767.2 = | 768 → 716 |

The number of strokes is the same in every pair; Pattern is identical to
the last digit; Crosshatch has the same strokes in another order with other
joins (movements −5 % to +4 %, length −1 % to +3 %, estimated drawing time
−1 % to +3 %), except with the access point on, where it is identical. This
is the documented behaviour, not a fault of the candidate
(`docs/IMAGE_PROCESSING.md` "What the working memory changes without a
note …"; `docs/KNOWN_LIMITATIONS.md`, the batches "sized from the memory
that is free when they are needed"): the plan stage asks for its working
memory when it starts and gets the free heap less a 20 KB reserve, at most
the largest free block (`core/application/app.cpp`, `limits.workMemory`),
and sizes three things from it (`core/application/pipeline.cpp`,
`core/drawing/planner.cpp`): how many strokes the nearest-end order looks at
together (`orderBatch`), how coarse the map of the ink is and how far a
search for a way over ink may go (`inkCellFor`, `wayCells`), and how large
a tile of a connected path is (`tileCap`). The candidate has more free
memory at that moment, so the same strokes are joined otherwise. Pattern,
whose 36 strokes come in a fixed order, did not change; why Crosshatch
did not either with the access point on was not looked for. On the host, with the
working memory fixed at 20,000, 32,000 and 48,000 B and nothing else
changed, 49 of the 72 combinations of algorithm and style give another
number of path points (`SOT_MEMLAB=1 SOT_MEMLAB_WORK=<bytes>
sot_unit_tests memory_lab_prints_peaks_when_asked`). Not checked: that the
strokes are the same stroke by stroke; only their number is in the logs.
More memory does not mean a shorter path (Celtic Knot's became 2.6 %
longer). One thing to settle apart from this candidate:
SOT-IMG-004 says "Identical image and settings always give identical
results", and its tests run with fixed limits; on the device the result
also depends on the memory that happens to be free, as these figures and
the two differing phone conversions of the ordinary firmware show. The
requirement's wording and the documents do not agree.

**The plan stage of one conversion took longer on the candidate, and the
cause is not separated.** Celtic Knot Crosshatch: 4,727 → 7,064 ms (+49 %;
the ordinary firmware took 4,862 ms on 097e104, so its figure is stable);
Pagoda +8 %; Cat −27 %, F-1 Jet −40 %; the Pattern conversions within 8 %.
The routes differ (above), so these are not the same work timed twice: a
larger batch and a wider search cost time. Two other things could be in
it, and neither is measured. The plan stage keeps its strokes and its path
in scratch files on the internal store, not on the card
(`firmware/src/main.cpp`: "Settings and scratch files are always
internal"), so `fat-cache` is an unlikely cause; but the rebuilt libraries
are configured for a flash frequency of 40 MHz where the shipped ones have
80 MHz (`CONFIG_ESPTOOLPY_FLASHFREQ`, from the board definition; ADR-000225,
corrected), which may slow the flash driver's reads and writes of those
files. Against it: the Pattern conversions, which write the same kind of
files, took the same time. To separate them: the same conversion on both
firmwares with the working memory fixed, or the image
`build/sdk/out/1f7d8ff/fat-sector+bt+lwip-windows+sockets+timer-stack+event-stack/firmware.bin`
(all items but `fat-cache`; 2,208,880 B, sha256 `6fed2084…ae5f`; an open
file 552 B instead of 40), which is built and has not been on the board. The "15.5 s" of Celtic Knot Crosshatch in the ordinary
firmware's log is the measuring script waiting, not the board.

**Seen in the round, on both firmwares alike:** the page request of
`qrcheck.py` (round 1, the access point started from the phone screen) got
no answer on 1f7d8ff, ordinary and candidate (`GET http://192.168.4.1/ :
000 0`); on 097e104 the same step answered 200 with 1,936 B, and the page
requests of `audit167.py` and `audit167w.py` were answered on both. Not the
candidate's doing, and not explained by a measurement. A reading of the
code that fits all three runs (Estimate): `AsyncServer::begin()` binds port
80 without the address-reuse option and gives up without a retry when the
bind fails, and lwIP refuses the bind while a connection of the last
session is still closing (up to 120 s, `CONFIG_LWIP_TCP_MSL=60000`). The
phone-screen check started its access point within seconds of the last
download and `wifi off` of the run before it; the answered requests came
on a fresh start, or (by the board's time marks, about 150 s) more than
two minutes after the last connection. If that is it, a phone that comes
back to the phone screen within two minutes of its last page gets no
answer; to be checked on the board and handled as a request of its own.
(Since handled as REQ-CHAT-20261206-011, SOT-NET-006. Checked on the board
on 2026-12-06 for a connection that the board closed first, on a firmware
without that change and on feb4f0f with it: the bind refused on both, no
answer without the change, the page answering with it
(`evidence/VER-000150/`, `docs/KNOWN_LIMITATIONS.md`). The round of this
section was not run again.)

**Measured and not measured.**

| | |
|---|---|
| Measured, `all` against the ordinary firmware, one run each | start-up and idle heap; the card's mount; the access point on, off and cycled; the status page; an upload, a download and a Lines conversion with the PC as the phone, twice; the phone screen with three joins and leaves; ten Pattern and Crosshatch conversions; all 22 screens; the task stacks; failed allocations and restarts |
| Not measured | **a drawing** (the job file is read from the card while the motors run, now without a buffer per file: a stutter would show as `queue_low_water` falling and `queue_near_underruns` rising in `api GET /diagnostics`, step 9); a real phone (step 8); anything longer than this ten-minute round; the items one by one (only `all` ran: no image `none`, no single-item image); the heap maps (`apcycle.py`, step 7); `quick.py` and `upload.py`; upload and download times; a transfer large enough to show the smaller TCP windows; other cards |

**The items** (the result table this section was opened for). A board
figure is given for an item only where the round has one of its own; the
rest is the image `all` as a whole, because no item ran alone.

| Item | Board figure, ordinary → `all` | Kept |
|---|---|---|
| `fat-sector`, `fat-cache` (measured together) | the card's mount 20,204 → 3,564 B (16,640 less; the estimate was 15,876). With the card mounted after an upload: free 47,660 → 76,172 and 43,844 → 72,492, largest block 27,636 → 61,428 and 15,348 → 59,380. The card reads the same on both (`sd`: 31,941,722,112 B, 23,199,744 used, at most 2 of 3 file slots in use); the upload was stored, the download answered 200 with 419 B, every conversion from a picture on the card worked. Plan-stage time of the Crosshatch conversions −27 %, +8 %, +49 %, −40 %, cause not separated. **A drawing: not measured** | undecided |
| `bt` | no figure of its own. Largest free block after the start 57,332 → 81,908, with the access point on 47,092 → 57,332, on the phone screen 63,476 → 73,716, after access-point cycles 53,236 on both; the access point started every time and the PC was seen after 0.2 to 0.3 s on both. That this is `bt` follows from what it changes (the heap begins 58,400 B earlier, in one region), not from an image with `bt` alone. **A real phone: not measured** | undecided |
| `lwip-windows` | no figure of its own. The page (1,936 B), the status frames (1,172 and 1,175 B), the upload (7,557 B) and the download (419 B) were answered as on the ordinary firmware. None of them is large enough to show the smaller windows' gain or cost, and no transfer time was taken | undecided |
| `sockets` | no figure of its own; 240 B of static RAM (build). The status connection stayed open for 60 s beside the page; nothing was refused | undecided |
| `timer-stack` | esp_timer's stack never used 3,600 at idle, 3,284 with the access point on, 3,248 after an upload and a conversion, of 4,096 B: at most 848 B used, as on the ordinary firmware (8,208, 7,892, 7,856 of 8,704). 4,608 B of the 10.6 KB | undecided |
| `event-stack` | sys_evt's stack never used 2,440 of 3,584 B after the access point's start and after the PC's join, an upload and a conversion, in both runs: 1,144 B used (ordinary: 1,356 and 1,152 of 4,608). Not read after the phone screen's joins and leaves | undecided |
| all seven and the rebuild itself | free heap +10,612 at the first line of the start, +10,652 at idle, +11,868 with the access point on, +28.5 KB with the card mounted and the access point on; lowest free heap read through the round's conversions (`min`, 16.12) 7,120 → 21,440; the phone's Lines conversion at full size instead of reduced; no restart, no failed allocation, nothing refused | undecided |

"Kept" stayed undecided item by item: the owner decided on the set.
**2026-12-08: the owner adopted all seven** ("adopt",
REQ-CHAT-20261206-007; ADR-000225 "Adoption"), after the owner's own
drawing on the board with this set (Elephant, 10,741 points, completed, on
the image e7822196... of 2026-12-07: the motion queue never below 26 of 32,
no near-underrun, no failed allocation in the 22.3 h since the start) and
the owner's phone tests ("phone tests went well"; no log, and that they ran
on this image is an inference from what the board held). The items were not
judged one by one on the board; the owner was not asked how the drawing
looked. `firmware/device_libraries.txt` names `all`.
How an accepted set becomes the device's build was decided before
(the owner, 2026-12-06: through `firmware/sdk_build.py`, ADR-000225 item 5,
with the firmware naming its libraries in `ready:`, `devtool.py boot`
warning when a board runs another set than `firmware/device_libraries.txt`
names, and `sdk_build.py upload` writing the application only). The default
environment (`pio run`) still builds the shipped libraries: it is the build
check of a change, no longer the device's firmware.

### 16.11 A phone's browser session (REQ-CHAT-20261206-014, WORK-000133, ADR-000229): what it took, what it left, what was changed

The owner's report of 2026-12-06 ("errors on the web page about memory",
"loading the cat", "pinecone doesn't work either") and the coordinator's
board runs of that night. The logs are copied to the evidence of
WORK-000133; firmware f39efa7 (rebuilt libraries: the `all` candidate) and
feb4f0f (shipped libraries; f39efa7 plus the page server's listen fix).
Nothing below was measured on the fixed firmware: that run is with the
coordinator.

**What a session takes while the page opens** (headless Chrome as a phone:
dashboard, the status socket, the artwork list's 32 thumbnails on the
browser's six connections):

| | start (Picture screen) | phone screen, AP on | PC joined | 3.5 s after the page opened | failed allocations then |
| --- | --- | --- | --- | --- | --- |
| shipped libraries, feb4f0f | 103,276 free / 57,332 largest | 70,952 / 69,620 | 69,656 / 65,524 | 14,944 / 4,852, lowest 5,088 | 20 (the last 2,308 B) |
| rebuilt libraries, f39efa7 `all` | 114,012 / 81,908 | 82,848 / 81,908 | 81,560 / 77,812 | 35,184 / 23,540, lowest 16,868 | 0 |

The same requests one after another (`curl`: `GET /`, `/status`) took 6 KB
and left the heap whole on both. So about 46 to 55 KB go to a browser's
parallel requests for a few seconds: the answers held until sent, the
connections' buffers, and on the shipped libraries the card's mount (18,656
B) each time a thumbnail is read.

**What a session left** (largest free block for the rest of the boot):
28,660 B on the shipped libraries (83,760 free, Wi-Fi off), 36,852 B on the
rebuilt ones (94,236 free); the owner's board at 23:00: 30,708 (83,748
free). Read block by block above 3ffe8a3c with the access point off
(shipped libraries):

| block | what it is | how it got there | now |
| --- | --- | --- | --- |
| 3,072 B of 0xFF at 3fff70f4, between the free 23.8 KB and 28.9 KB | `Library::thumb_`, the thumbnail read last | freed and made again by every `loadThumb`; the list reads 32 | one block made at `Library::init()`, written in place |
| 8 B of zeros at 3fff0410 and 12 B `{1, 3fff0418, 0}` at 3fffee44 | a task's C++ exception record and its thread-local entry | made at that task's first exception (the main loop's was to be made in `setup()` since REQ-CHAT-20261205-017, and was not: the fourth part below) | made at the web server's task's first request (an estimate that it is that task's) |
| two of 24 B, `abcd330e e66d1234 0005deec 0000000b` | the C library's `rand()` state, per task | the task's first `rand()` | made in `setup()` and at the web server's task's first request; whose they were is not known |
| 72 B and 92 B strings (rebuilt libraries' run) | `processingStatus_.message`, `notice_.text` | made when the conversion failed | 240 B each from the start, written in place |
| 20,480 B at 3fff13c4 | the Picture screen's buffer | made again after the access point went off, in the first hole that held it: the small blocks below kept it from its old place | unchanged; follows from the others |

**What asked for a picture's size in one block** (25,600 B for 160 x 160):
the five places of ADR-000229's Context. On the board with the heap in
pieces every one of them failed; with the browser joined `GET
/artworks/{id}/image` needed 51.4 KB in three blocks (picture, encoding,
the encoding's copy in `binary()`).

**On the model of the device heap** (`tests/unit/test_memory.cpp`, the
card's mount set to the board's figures with `card:<bytes>`):

| heap | request | shipped libraries (mount 18,656) | rebuilt (mount 2,780) |
| --- | --- | --- | --- |
| the owner's 23:00 heap, Wi-Fi off (75.2 KB in 30,788 / 11,860 / 8,284 / 7,692 / 6,964 / 4,864 / 4,648) | the picture read whole, as f39efa7 | refused (1 refusal, as the board) | - |
| | the picture read to fit | shown 123 px wide of 160, 0 refusals | shown whole |
| | the gallery's copy, file to file, while the picture is shown | made, 0 refusals | - |
| | the picture's SVG lines | "Not enough memory to start preparing the picture. Switch the device off and on, then try again." (the stack has no block beside the mount; 1 refusal) | drawn, 0 refusals |
| a browser joined, the board's state after the session (65.9 KB, largest 27.6 KB) | `GET /artworks/{id}/image` | answered 158 px wide, 0 refusals | the same |
| | the picture's SVG lines | "Not enough memory to plan this drawing. The Wi-Fi takes part of it: ..." (1 refusal; lowest free 4,456) | drawn, 0 refusals (lowest free 12,452) |
| a browser joined, a whole heap (75.2 KB, largest 53.2 KB) | the picture's SVG lines, three runs in a row | failed (an allocation refused), drawn, failed (the lines could not be joined in the memory left); lowest free 6,120 / 5,104 / 4,628; both failures say "Not enough memory to plan this drawing. ..." | drawn three times, 0 refusals (lowest free 21,264 / 21,012 / 21,008) |

The model's card now stays mounted while one of its files is open, as
`SdCardFileSystem::relax()` does on the device; before, an SVG conversion on
the model had the mount's block back for its whole length, 22.8 KB more
than the board's.

**What the rebuilt libraries change here, and what they do not.** They make
the card's mount 2,780 B instead of 18,656 B. That is what an SVG
conversion with the Wi-Fi on lacks on the shipped ones, and it is why the
page's opening left 16.9 KB instead of 5.1 KB. They do not change that a
picture was asked for whole, that its encoding was held twice, that the
thumbnail's block and the texts were made in the middle of the heap, or that
the page asked for everything at once: the candidate's own browser run
failed on those, and they are changed in the code for either library set.

#### Second part (2026-12-07): the board's run of the first, and what was changed for it

The coordinator ran the first part's images with a real browser
(`evidence/VER-000143/board-2026-12-07-*`). Board figures are the
coordinator's; the model's are the host's.

| | rebuilt libraries (two sessions) | shipped libraries (eight sessions) |
| --- | --- | --- |
| failed allocations | 0 | 1 to 5 a session |
| requests that failed | none | `GET /jobs` every time: `507` in five sessions, the connection closed without an answer in three |
| lowest free heap | 13,504 and 11,488 B during the browser's session; 10,628 and 8,592 B by the end, after the line drawing asked for over the serial port with the access point off | 1,248 to 2,892 B |
| thumbnails | 32 of 32 | 32 of 32 |
| Generate drawing path, Cat and Pinecone | planned (11,760 and 8,195 movements, 15.8 s and 11.0 s) | "Not enough memory to load the image" both, every time |
| largest block afterwards, access point off (start: 77,812 / 51,188) | 57,332 and 73,716 | 30,708 to 40,948 in the seven sessions without a restart |
| restart | none | once, in the first session (polled over the serial port with commands that clear its input; no text captured). None in the seven listened to all through |

Read from the logs and the code:

* **The eight requests the page opens with** were under way together. Each
  answer is held until sent, and on the way out in the IP stack's segments
  and one 1,622-byte block of the Wi-Fi driver per frame
  (`esf_buf_alloc_dynamic` from `ieee80211_output_do`; ten such blocks at
  most, `dynamic_tx_buf_num`). That, not the pictures, took the heap to 2
  KB; `GET /jobs` then failed on its answer's 6,097-byte string
  (`Api::jobs`, 320 bytes a job reserved), on a 1,408-byte step of its
  JSON, or, the answer made, on the 4,664-byte buffer it is sent from
  (`AsyncAbstractResponse::_ack`; the library then closes the connection).
* **The conversion's budget with the page open, shipped libraries:** about
  50 KB free before it; the task's stack 12,288; the mount 18,656 because
  the SVG is open; 19,720 left, the largest block 13,812. The view's canvas
  (9 KB at 112 pixels) and picture were asked of that first, and the rule
  that leaves the Wi-Fi 16 KB gave the picture nothing.
* **While an SVG is read** a shape of 500 points was held four times (the
  reader's shape, its copy in the document's frame, the copy in the
  drawing's frame, the cut piece: 4 KB each, each in one block), and the
  strokes' 2,305-byte write buffer grew to 4,609 for that shape's record.
* **`rand()`'s state** is made per task at the first call (24 bytes): the
  TCP library calls it on its own task and, from the IP stack's poll
  callback, on the IP stack's.

Changed (ADR-000229, second part): the page's requests one at a time; the
SVG read first with each stroke moved and stored in the reader's buffer,
the store's record written in pieces, the SVG closed and the card told to
rest before the route is planned, the view last and optional; one
`rand()` without per-task state; no exception record made for the web
server's task; every step of the main loop and every handler catching a
lack of memory, and no status made under 10 KB free.

**On the model of the device heap after the change** (shipped libraries'
mount, access point on, the dense SVG of the model's other cases):

| heap before the conversion | first part | second part |
| --- | --- | --- |
| whole (75.2 KB, largest 53.2 KB), three runs in a row | ended, drawn, ended; lowest free 6,120 / 5,104 / 4,628 | drawn three times, nothing refused; lowest free 27,980 / 29,644 / 29,644 |
| cut after the board's figures with the page open (51.3 KB in 20.5 / 13.8 / 13.0 / 2.0 / 1.3 KB; 13.8 KB the largest block once the stack and the mount are taken), three runs | not run then; on the board every conversion ended | drawn three times, the view 112 pixels wide from a picture read at 79 x 55, 77 x 54 and 91 x 64, nothing refused; lowest free 5,876 / 5,864 / 5,708 (third part: the reader's buffer kept; 5,836 / 5,832 / 5,676 before). As the first conversion of a start on that heap: drawn, nothing refused, lowest free 4,312, the view left out with its note |
| 4 KB less (47.1 KB in 20.5 / 13.0 / 8.2 / 3.1 / 1.8 KB) | - | "Not enough memory to plan this drawing. The Wi-Fi takes part of it: ..." after one refused allocation (4,096 bytes, the reader's shape; largest block 1,536); with the rebuilt libraries' mount on the same heap: drawn, the view left out with its note |

The second row is an estimate of the board's state, cut from two figures of
one log; the model runs no browser and no radio traffic beyond the frames
it always has. The margin in it is small, and the third row is close: the
board's run decides.

In the simulator's session the page sends 19 requests while it opens and 37
by the end of the conversions, never two at once (`tests/web/e2e.mjs`).

#### The board's run of the second part (2026-12-07), and the third part

The coordinator's figures (`evidence/VER-000146/board-*fix2*`), one session
on each library set, the serial port read all through:

| | rebuilt libraries | shipped libraries |
| --- | --- | --- |
| failed allocations | 0 | 15: one of 3,841 B on the main loop (the history's text), twelve of 2,308 B in the radio's driver (received frames), then three for the diagnostics asked over the serial port |
| requests that failed | none | `GET /history` once, 507, 2.6 s after the page opened |
| Generate drawing path, Cat and Pinecone | 11,760 and 8,195 movements, 15.4 s and 12.2 s | the same movements, 15.1 s and 10.9 s; the view 112 pixels wide from a picture read at 139 x 139 |
| lowest free heap | 25,908 B while the page opened and the first picture was planned, 15,732 B during the second planning | 3,244 B while the page opened; 2,764 B by the end |
| an SVG conversion's stages (free / largest block) | - | strokes 20,268 / 9,716; plan 47,332 / 20,468; view 45,436 / 20,468; done 36,728 / 19,444 |
| polled while the SVG was read | - | 9,164 to 20,032 free, largest block 2,164 to 10,228 |
| largest block afterwards, access point off (start 77,812 / 51,188) | 73,716; 77,812 after the Gallery steps | 36,852 |
| steps cut short, restarts | 0, none | 0, none |
| `api GET /diagnostics` over the serial port afterwards | answered | 507 three times (3,841, 15,361 and 7,681 B refused with 17 to 26 KB free in blocks of 3 to 4 KB) |

What these say:

* The card's buffers do come back before the planning: 20 KB free at
  "strokes", 47 KB at "plan".
* One request at a time was not enough for the page's opening on the
  shipped libraries: the thumbnails shared the line with the lists, the
  first one mounted the card (18.7 KB and three small blocks, held 3 s),
  and the history's text had no block.
* The diagnostics as a tree took about 45 KB in small blocks (40 log
  entries, twelve failed allocations with their callers, the tasks), and
  left no block for their own text.
* After the session one exception record of the C++ library (20 and 24
  bytes at 3fff155c and 3fff1574) lay 12.7 KB above 3ffee3dc, where the
  Picture screen's buffer is at a start; the buffer was made behind it
  (3fff1fac) and 36.9 KB stayed whole. With the rebuilt libraries there was
  no such record: nothing there threw.

Changed (ADR-000229, third part): thumbnails last in the page's line, a 507
to a GET asked again by the page; the history and the diagnostics as text
with their room asked once, the diagnostics made to fit the largest free
block; one buffer in the SVG reader for every shape; `tasks` names the
tasks with thread-local values. On the host the diagnostics with a full
failed-allocation log and 40 log entries are 9,502 bytes of text in one
block of 11,320.

#### The board's run of the third part (2026-12-07), and the fourth and fifth part

The coordinator's figures for the third part's image with the shipped
libraries (`evidence/VER-000147/board-*fix3-stock*`): one full session and
four of the browser's part alone, beside the second part's one:

| shipped libraries | second part | third part (five sessions) |
| --- | --- | --- |
| requests that failed | `GET /history` once (507) | none, and none asked again by the page |
| Generate drawing path, Cat and Pinecone | 11,760 and 8,195 movements, 15.1 s and 10.9 s | the same movements, 15.1 to 16.8 s and 10.6 to 11.5 s |
| lowest free heap read while the page opened (the regions' lowest points of that time added up, 16.12) | 3,244 B | 7,120, 10,224, 7,256, 10,100 and 7,104 B |
| lowest free heap read while an SVG was read (stage "strokes", the lower of the two pictures; 16.12) | 4,504 B | 10,336, 4,568, 4,312, 4,316 and 4,752 B |
| failed allocations | 15: the history's text, twelve received frames, three for the diagnostics | 0, 3, 7, 2 and 9, each a received frame of 2,308 B in the radio's driver, while an SVG was read |
| an SVG conversion's stages, first session (free / largest block) | strokes 20,268 / 9,716; plan 47,332 / 20,468; view 45,436 / 20,468; done 36,728 / 19,444 | strokes 11,792 / 8,180; plan 47,156 / 19,444; view 45,244 / 19,444; done 32,080 / 18,420 |
| largest block afterwards, access point just off (start 51,188) | 36,852, and still at the end | 42,996, 38,900, 51,188, 34,804 and 38,900; in the full session 51,188 after the Gallery steps |
| steps cut short, restarts | 0, none | 0, none |
| `api GET /diagnostics` over the serial port afterwards | 507 three times | answered three times (6,897, 7,840 and 9,075 B, no log entry left out) |
| `tasks`: tasks with thread-local values | not in that image | none at the start; the main loop's and the radio's event task after the browser; the main loop's with the access point off |

A sixth session took seven pictures one after another
(`board-*fix3-stock-wide*`; the rebuilt libraries had planned all seven
with nothing refused on the second part's image):

| picture | shipped libraries, third part |
| --- | --- |
| a phone's photo | planned, 4,166 movements, read at 66 x 66 ("free memory (10 KB)"; 104 x 104 with the rebuilt libraries) |
| Gothic Cathedral, Elephant, Celtic Knot, Fern | planned: 10,619, 10,740, 22,809 and 2,565 movements; the page's WebSocket closed and came back once |
| Stone Bridge | "Not enough memory to plan this drawing. The Wi-Fi takes part of it: ..." after 5.0 s: 4,096 B refused in the conversion's task with 7,416 B free, largest block 4,084; 18 received frames refused before it in that session |
| a second photo | chosen, it showed Stone Bridge's message under its own name; its conversion's own result is not in this run (the test took that text for it) |
| the artwork list, asked for while that conversion ran | 507 three times (10,257 B refused on the main loop, 14,792 B free, largest block 8,692), then the notice on the page; lowest free heap of the session 1,144 B |

What these say:

* The page's opening has 3.9 to 7 KB more than before, with the thumbnails
  last and the history as text, and nothing is refused there.
* The reading of an SVG is where the heap is lowest now, and it is where
  it was: 4.3 to 4.8 KB in four sessions of five, with the radio's driver
  refused two to nine received frames. The first session's 10.3 KB was not
  the rule, and the reader's one buffer did not move the figure. What is
  held there with the shipped libraries: the card's mount (18.7 KB and
  three small blocks), the open file (4.1 KB) and the conversion's stack
  (12.3 KB); the rebuilt libraries' mount is 2.8 KB.
* With the shipped libraries a session of several pictures can end one of
  them for want of memory; the message says what to do. The two things
  around it were wrong: a failure shown under the next picture's name, and
  a list refused, and shown as an error, because it was asked for while a
  picture was being prepared.
* The largest block right after the access point goes off depends on
  where the Picture screen's buffer is made at that moment. In the full
  session's map it is at 3fff0734 with 9,044 bytes free below it, where it
  is at a start (3ffee3dc): the screen was made while something of the
  access point was still there. The next time the screen was made the
  buffer lay at its place. No 20 and 24-byte pair in the map.
* **"0 task(s) with thread-local values" at the start** is the finding. The
  main loop's exception record was to be there: `setup()` had
  `(void)std::uncaught_exceptions();` for it since REQ-CHAT-20261205-017.
  In the image `std::uncaught_exceptions` does not exist and `setup()` goes
  from `EspSystem::begin()` to `Serial.begin()`: the library declares the
  function `__attribute__((__pure__))`, and the compiler leaves out a pure
  call whose result is not used. So the record was made at the main loop's
  first exception as before. In the second part's run that was the refused
  history at 2.6 s, with the heap at its tightest, and the record landed
  at 3fff155c. That pair has no 4-byte list head between its two blocks,
  which the library makes only for a task without a list: the task had
  one already, as the main loop's has from the access point's start (the
  radio's event task loses its with the access point, the web server's task
  had none). The third part's heap was whole because nothing was refused.

Changed (ADR-000229, fourth part): `espMakeExceptionRecord()`, first thing
in `setup()`: `__cxa_get_globals()` with its result used, and the start
says so if the task has no such entry afterwards; `tasks` lists every
entry with its key and marks the exception record. Checked in both images:
`setup()` calls `sot::espMakeExceptionRecord()`, which calls
`__cxa_get_globals`. On the board with the shipped libraries
(`evidence/VER-000147/board-*fix4-stock*`, one round): `tasks` right after
the start shows `loopTask` with one entry, key 1, value at 0x3ffb830c,
marked as the task's exception record, in the heap's lowest region
(3ffb8000-3ffb9a20); no warning. After the browser the main loop's task
has a second entry with key 3, as the radio's event task has: the IP
stack's, by all appearance. That session: both pictures planned, nine
received frames refused, lowest free heap 3,736 B (stage "strokes"),
largest block 34,804 with the access point just off (the Picture screen's
buffer 15.6 KB above its place) and 51,188 after the Gallery steps.

Changed (ADR-000229, fifth part): the last conversion's result is cleared
with the workspace (another picture chosen, the chosen one deleted, a job
loaded, the factory reset); the page loads nothing for itself while the
device prepares a picture, from the accepted conversion to the status that
ends it, commands and `GET /status` excepted. **Not run on the board.**


### 16.12 What the lowest free heap is: the regions' lowest points added up, per period (REQ-CHAT-20261206-013, WORK-000140)

Every "lowest free heap" of a board in this audit (`heap`: `min`,
`ready:`: `min free`, `min_free_heap`, the figures of `conversion heap`) is
ESP-IDF's `heap_caps_get_minimum_free_size`: each heap region's own lowest
free amount, added up. The firmware starts the regions' lowest points
again at every mark of a conversion and keeps the lowest of the readings.
What such a figure can and cannot say:

| It can say | It cannot say |
| --- | --- |
| free memory was never below it in the period it was read over | that free memory ever was that low: the regions reach their lowest points at different moments |
| the lowest free memory itself, when only one region moved in the period, or to within what the other regions had free | when in the period it was, or what was allocated then |
| which period it was read in (`heap` names it since this change; `heap watch on` prints the regions of every period) | more than that about the builds before this change, where the time outside the pipeline's own marks was one period from the last mark of one conversion to the first of the next |

Measured on 2026-12-08 on this change's code with the shipped libraries
(10 starts) and the rebuilt ones (5 starts), the access point on, F-1 Jet,
Pattern and Crosshatch (`docs/PERFORMANCE.md`, "What the lowest free heap
is"; the logs are in the evidence of WORK-000140):

| | shipped libraries | `all` |
| --- | --- | --- |
| heap regions | 10 | 4 |
| free memory outside the last region (3ffe4350 to 40000000) at the end of every period (200 and 100 of them), access point on | 116 to 812 B | 112 to 788 B |
| lowest period of a conversion | `read`, 21,096 to 21,240 B | `plan`, 24,172 to 24,200 B (Pattern), 26,096 to 26,168 B (Crosshatch) |
| the time that had no mark before, read as one period as before | 21,016 to 21,164 B, at most 112 B below the lowest of its parts | 29,980 to 31,472 B, at most 44 B |
| `heap` before and after `heap watch on` | the same | the same |
| a reading near 7 KB | none in 20 conversions | none in 10 |

So with the access point on, on this board, the figures quoted in this
audit are the lowest free memory to within 1 KB, on the assumption that
the regions beside the last were as full on the builds they were read on
(they were on 88cbcf7: at most 580 and 360 B outside the last region in
its two heap maps with the access point on). With Wi-Fi off that has not
been measured, and the heap map of 88cbcf7 at idle has 22.6 KB of free
blocks outside the last region: a figure read with Wi-Fi off (15,996 in
16.10; `min` at idle) is a lower bound and may be well below what free
memory ever was. Differences between two such figures carry both
uncertainties.

The statements this corrects: the rows "Lowest free heap" of 16.10 (13,580;
10,452; 14,568; 7,120; 15,996; 21,440), the 7,120 → 21,440 of its summary
row and the rows "lowest free heap" of 16.11 now say what was read. None
of the numbers changes.

The 7,120 itself (1f7d8ff; 7,152 and 7,156 on f39efa7; 3 of 14 starts of
that sequence, always after the Crosshatch that followed a Pattern with
the access point on, shipped libraries) was read in the time without a
mark and is not explained by the adding-up, which accounts for less than
1 KB of it: free memory was between 7.1 and about 8 KB at one moment of
those conversions. What took the 19.4 KB beside the arena is **not
established**. It was **not reproduced** on today's code, and today's runs
do not pass through the old situation (with the shipped libraries the
conversion now has 62.9 KB with the access point on instead of 67.6 KB
and is made without the arena; with the rebuilt ones the arena is placed
without its spacer). The candidate found by reading f39efa7 is the arena's
placement with its spacer (`ScratchArena::addLocked`, `kSpacerKeep` 8 KB):
18,180 B for the moment of the arena's allocation, on a condition that was
near its limit then; by its rule 9.3 KB or more stay free, 2.1 KB more
than was read. Nothing was changed in the conversion. Left for the owner:
whether to look for it on the board with the marks (the period `arena`
shows it if it is the placement), or to make the placement keep the
network's share as well while the Wi-Fi is on.

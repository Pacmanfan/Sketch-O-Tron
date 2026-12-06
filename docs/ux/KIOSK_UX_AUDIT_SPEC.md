# Sketch-O-Tron simple (kiosk) mode — implementation specification

**Status:** implemented (REQ-CHAT-20261128-004, ADR-000207) · **Date:** 2026-11-28

This is the authoritative specification of the simple mode. It reconciles:
* the audit, `docs/ux/KIOSK_UX_AUDIT.md`. That is the historical record of
  REQ-CHAT-20261128-003, kept as it was presented;
* the owner's audit specification, `docs/KIOSK_UX_AUDIT_SPEC.md`;
* the owner's implementation prompt, `docs/KIOSK_IMPLEMENTATION_PROMPT.md`
  (both are kept verbatim).

The requirements are SOT-UI-010..016 in `docs/requirements/sketch_o_tron.md`.
`docs/SOFTWARE_SPEC.md` is unchanged. Where this document and the audit
differ, this document applies.

## 1. Owner decisions (not reopened)

| Decision | Implemented as |
|---|---|
| Kiosk by default, no mode-selection screen | `SystemSettings.kiosk` = true; `Ui::begin()` opens the kiosk |
| First start | the existing wizard, then the kiosk (`buildWizard()` Finish) |
| Eight looks, in this order | Photo, Pattern, Halftone, One line, Crosshatch, Line art, Sketch, Outline + shading (`looks()`) |
| Advanced access | the gear held for 2 s (`kUnlockHoldMs`), then a confirmation; no PIN |
| Return to the kiosk | "Simple mode" on full mode's main screen |
| Persistent startup option | Settings, System, "Start in simple mode" |
| Job retention | kiosk-managed jobs, protected full-mode and favourite jobs (section 8) |
| Network | none needed; Wi-Fi only on the upload screen |

## 2. How the audit's inconsistencies were resolved

* **Touch targets (prompt 3.1).** No exceptions:
  * every actionable control is at least 46 px tall;
  * primary actions are at least 154 × 48 px;
  * targets are at least 4 px apart.

  This covers the audit's 40 px Cancel (now 154 × 46) and the gear, whose
  touch area is 48 × 46 at the top right with a small, dim icon. The shared
  confirmation dialog follows the same sizes. An automated check walks the
  LVGL objects of every kiosk screen and dialog (section 11).
* **Number of targets (3.2).** Style has six targets: preview, two look
  controls, Detail, Back, Next. The five-target figure was a preference;
  sizes and spacing are the hard rule.
* **Upload and Wi-Fi (3.3).** The exact sequence of section 6.2. There is no
  automatic jump to Style; Continue does it after Wi-Fi is off and confirmed
  off.
* **Start point and erase (3.4).** The erase answer is offered only once the
  start point is right. Any stylus movement withdraws it, including Return
  to start, jogging and a new start point. The wording never claims that
  the machine has seen the screen.
* **Retention (3.5).** Kiosk jobs are listed as managed beside the job
  files; the format is unchanged. Full-mode and favourite pictures' jobs are
  protected. When only protected jobs are left, the device reports instead
  of deleting (section 8).
* **Controls (3.6).** Detail is always at the bottom between Back and Next.
  The look's own one or two controls are always at the right, in the same
  two places. Looks with fewer controls show fewer; no filler.

## 3. Architecture

* **Presentation:** `ui/cyd/ui_kiosk.cpp`, six screens in the existing `Ui`
  class:

  | Screen | Builder |
  |---|---|
  | `KioskPicture` | `buildKioskPicture` |
  | `KioskPhone` | `buildKioskPhone` |
  | `KioskStyle` | `buildKioskStyle` |
  | `KioskDraw` | `buildKioskDraw` |
  | `KioskStart` | `buildKioskStart` |
  | `KioskDrawing` | `buildKioskDrawing` |

  They are routed by `Ui::build()` and `tick()` like every screen.
* **Application calls (signatures verified):**
  * `selectArtwork`, `setWorkingSettings`, `startProcessing(true)`,
    `cancelProcessing`, `processing`, `processingStatus`;
  * `jog(dx, dy, speed%, controller)`, `setOrigin`, `goToOrigin`,
    `atOrigin`;
  * `saveJob(name, id, JobSave::Kiosk)`, `startBlocker(true)`,
    `startDrawing`, `pauseDrawing`, `resumeDrawing`, `stopDrawing`,
    `loadJob`, `clearJob`;
  * `setNetworkEnabled`, `networkStatus`, `lastImport`.
* **Kiosk state (presentation only):**
  * the picture shown;
  * a look chosen while a preview is still being prepared;
  * the erase answer and the motor position at which it was given;
  * whether the upload screen switched Wi-Fi on;
  * the last import event seen;
  * a problem text for the current screen.

  Look and choices are derived from the workspace settings by `findLook()`.
* **New core pieces** (presentation-independent, no LVGL):
  * `core/image/looks.*`: the look table, `applyLook`, `findLook`,
    `lookStartChoices`;
  * `SystemSettings.kiosk`;
  * `Library::isManagedJob` / `setManagedJob` / `managedJobs`;
  * `Application::saveJob(…, JobSave)`, `jobRemovableByKiosk`,
    `startBlocker(bool allowUnsavedPath)`, `lastImport`.
* **Unchanged:**
  * conversion, drawing styles, planner, motion, HAL, position and
    calibration;
  * the job format and the API format;
  * the browser.

## 4. Startup and mode

| Condition | Screen at power-on |
|---|---|
| `firstRunDone` false | Wizard; Finish goes to the kiosk (or Main when `kiosk` is off) |
| `kiosk` true (default) | `kioskHome()`: Drawing while a drawing is active or after an interrupted one, else Picture |
| `kiosk` false | full mode, Main |

* The settings reader keeps the default for a missing key, so stored files
  of older firmware load with `kiosk` = true. This was verified (test
  `config_simple_mode_flag_defaults_on_round_trips_and_old_files_load`). A
  present but non-boolean value fails the document, as for every key. No
  version bump.
* **Unlock.** Holding the gear for 2 s opens "Open full mode?" (Cancel /
  Open). Open goes to Main, or to full mode's Drawing screen while a drawing
  runs; the motion is untouched. A short tap or a shorter hold does nothing.
* **Lock.** "Simple mode" on Main goes to `kioskHome()`.
* Opening full mode never changes `kiosk`. Settings, System, "Start in
  simple mode" does, persistently.

## 5. Looks

Every look has **Detail** at the bottom: Low 3, Normal 4, High 5 (start).
These map to working widths of 112, 136 and 160 px. 160 px is
`ResourceLimits::embedded().maxWorkingWidth`, so levels 6–10 are never
offered. With Wi-Fi on, the application converts at 112 px; Style then says
"Wi-Fi is on, so there is less detail."

| # | Look | Algorithm + style | Based on | Control 2 (right, top) | Control 3 (right, bottom) |
|---|---|---|---|---|---|
| 0 | Photo | Floyd-Steinberg + raster | preset Photograph | Contrast: Soft 0 / **Normal 10** / Strong 30 | Lines (`raster_spacing`): Wide 4 / **Normal 3** / Fine 2 |
| 1 | Pattern | Bayer + raster | new: matrix 4×4, spacing 3, contrast 10 | Pattern (`bayer_size`): Coarse 2×2 / **Medium 4×4** / Fine 8×8 | Contrast: Soft 0 / **Normal 10** / Strong 30 |
| 2 | Halftone | Halftone + connected | preset Halftone Portrait | Dots (`halftone_spacing`): Large 8 / **Medium 5** / Small 3 | Dot size: Small 70 / **Normal 100** / Large 130 % |
| 3 | One line | Stippling + connected | new: density 40, tonal | Points (`stipple_density`): Few 20 / **Normal 40** / Many 70 % | Spread: **Tonal** / Even |
| 4 | Crosshatch | Grayscale + crosshatch | preset Portrait | Layers: Two 2 / **Three 3** / Four 4 | Lines (`hatch_spacing`): Wide 6 / **Normal 4** / Close 3 |
| 5 | Line art | Contour + outline | preset Line Art | Edges (`edge_threshold`): Few 40 / **Normal 28** / Many 16 | Smooth (`edge_blur`): Off 0 / **Normal 1** / Strong 3 |
| 6 | Sketch | Contour + sketch | preset Landscape | Strokes: One 1 / **Two 2** / Three 3 | Shading: None 0 / **Light 30** / Dark 60 % |
| 7 | Outline + shading | Grayscale + outline + shading | preset Crosshatched Sketch | Outline (`outline_density`): Few 50 / **Normal 70** / Many 90 % | Shading: Light 30 / **Normal 50** / Dark 70 % |

The bold value is the start, equal to the preset's value; this is tested.

Since REQ-CHAT-20261205-017 only Lines (the default), Pattern and Crosshatch
are offered (SOT-UI-012). Since REQ-CHAT-20261205-003 Pattern and Crosshatch
each set two more values, measured on simulated drawings
(`docs/audits/look-settings-evaluation.md`): Pattern has `bayer_spread` 70 and
`raster_amplitude` 100; Crosshatch has `hatch_angle` 0 and `hatch_tone` 60 on
top of the Portrait preset. The controls and their starts are as above.

**Applying a look** (`applyLook`) works from the look's base values:
* it keeps the picture's crop, rotation, scale, brightness and invert;
* it sets each control's chosen value;
* it names the settings after the look.

Contrast, gamma and threshold come from the look, because three presets
define contrast and one defines gamma as part of their character.

**Prompt values vs the source.** All values in the prompt are valid
parameter values and are used as given. The prompt's "Crosshatch: Layers 2 /
3 / 4" is labelled Two / Three / Four.

**Validation on the engine.** `sketch-o-tron-sim looks` was run on the four
samples at the device limits: 188 cases, no errors. Each look was also
measured on the board (section 10). The sheets are in
`docs/ux/looks/`, rebuilt with `make_sheets.py`.

* The eight looks are clearly different drawings (`looks-start.png`).
* Photo and Pattern are both raster looks and are the most alike: 7–13 % of
  pixels differ. Pattern's Coarse matrix differs most.
* Cases that barely change the drawing:
  * **One line, Points Many** equals Normal on all four samples in the tool,
    whose fixed embedded work budget caps stippling at about 800 points. On
    the board, where the budget follows the free heap, it differs: Few 595,
    Normal 1,129, Many 1,248 movements at 160 px (Sphere).
  * **Outline + shading, Outline Few/Many** makes no difference on Mountains,
    and Many none on Sketch-O-Tron. The effect depends on the picture's edge
    strengths.
  * Line art "Edges Few" on Sketch-O-Tron (0.4 %), "Smooth Off" on Mountains
    (same move count, 3 % pixels), and Pattern "Fine" on Mountains (0.95 %)
    change little.

## 6. Screens

The strip is 28 px: "1 Picture · 2 Style · 3 Draw". The current stage is
amber and underlined, done stages show ✓, future stages are muted. A Wi-Fi
mark shows while the access point is on. The gear's touch area is
(268, 0, 48 × 46). Coordinates are screen pixels (x, y, w × h).

### 6.1 Picture

| Element | Area | Action |
|---|---|---|
| ◀ / ▶ | (4, 50, 60 × 116) / (256, 50, 60 × 116) | previous / next picture, wrapping |
| Picture | (68, 32, 184 × 134), amber frame and ✓ when it is the selected one | next picture (never selects) |
| Name, "2 / 4" | y 168–186 | — |
| From phone | (4, 190, 154 × 46), only with Wi-Fi hardware | upload screen |
| Next: Style | (162, 190, 154 × 48) primary | `selectArtwork`, Style |

* The image is the stored 160 px picture, read a row at a time into the
  Style screen's 168 x 120 preview buffer (`Library::loadImageInto`;
  fitted, never enlarged, on the frame's grey) and shown at 105 %: the
  Picture, Style and Draw screens share that one 20 KB block, which stays
  where it is between them, across rebuilds and during conversions,
  instead of a 25 KB block of the picture's own that was read again on
  every rebuild and landed in the middle of the block a conversion needs
  (the board's heap map, tmp/memtest/apmap-3d4bf56.log). A picture is
  read only while the heap is quiet: not while a conversion runs or the
  Wi-Fi is on, nor in the 2 s after either (`kPictureSettleMs`); the memory
  card rests right after the read (`Library::loadImageInto`) instead of
  holding its buffers (about 20 KB) for its idle seconds. While the Wi-Fi
  is on the buffer is given up; it is made again on the first tick after
  the Wi-Fi goes off (`kioskPictureBuffer`), before the card's buffers or a
  conversion can take its place, and the picture is read into it later.
  Until the picture can be read its 64 x 48 thumbnail stands in (made from
  the buffer when it is given up, or the store's cached one), and nothing is
  read from the store (REQ-CHAT-20261205-017).
* Empty library: "No pictures yet" and how to add one. "From phone" then
  sits at the primary place.

### 6.2 From phone

1. On entry, `setNetworkEnabled(true)`. The screen shows two steps with
   the values from `networkStatus()`: "1 Join the Wi-Fi" with the network
   name, "2 Open in the browser" with `http://<address>`. Both stay shown
   whatever the code is, so a phone can always be joined and the page
   opened by hand. At the right of the box there is one QR code at a time
   (REQ-CHAT-20261206-005, the owner's "join code, then address"):
   * while the access point reports no station (`NetworkLinkStatus::clients`
     is 0): the code that joins the phone to the access point, the text
     `WIFI:T:nopass;S:<name>;;` from `wifiJoinText()` (the name as the
     access point reports it; `\ ; , : "` each preceded by a backslash;
     `nopass` and no password field, the access point being open). Step 1
     is the bright one, step 2 dimmed, and the line under the steps says
     "Scan the code to join.";
   * while it reports at least one: the code of exactly the address text
     shown (REQ-CHAT-20261205-004). Step 1 reads "Phone joined" with a
     check mark, step 2 is the bright one, and the line says "Now scan to
     open the page.";
   * when the last station has left: the join code again. A phone that
     leaves without saying so is dropped by the radio after its inactivity
     time (300 s in ESP-IDF), and the join code comes back then.

   `Ui::tick()` compares the count with the state the screen was built for
   every 200 ms and builds the screen again on a change, never under a
   finger or a dialog: the previous code is deleted with the screen before
   the next one is made, so there is never a second one.

   The code is LVGL's qrcode widget sized to the smallest version that
   holds its text, black on a white square, 3 px a module inside a quiet
   zone of 4 modules where that fits the 120 px beside the steps:

   | Text | Version | Modules | Quiet zone | Square |
   |---|---|---|---|---|
   | up to 26 characters: every address | 2 (25 modules) | 3 px | 4 | 99 px |
   | up to 42: the join text of the default name, of a name of 9 to 24 characters | 3 (29) | 3 px | 4 | 111 px |
   | up to 62: a name of up to 44 characters, its backslashes counted | 4 (33) | 3 px | 3 | 117 px |
   | up to 82, the longest join text | 5 (37) | 2 px | 4 | 90 px |

   The steps and the line under them (three lines of 12 px text, for a
   reason) take the column left of the code; a name or an address that does
   not fit that column at 16 px is shown at 14 px (the simulator's address
   with its port, beside the join code). The code's pixels are one bit each
   in LVGL's pool (965 bytes for version 3, 758 for version 2) and go with
   the screen; no buffer is kept on the heap.
2. A new `lastImport()` event:
   * success: "Picture received", its thumbnail and name;
   * failure: "That picture could not be used: <reason>. Try another
     picture."

   Uploads refused by the HTTP layer before the application (too large) are
   reported to the phone's browser only.
3. Cancel (4, 190, 154 × 46) switches Wi-Fi off, then returns to Picture.
4. Continue (162, 190, 154 × 48) is disabled until a picture arrived. It
   switches Wi-Fi off and confirms `networkStatus().active` is false. If
   Wi-Fi is still on, it stays and says so. Then it selects the picture and
   goes to Style.
5. Leaving the screen any other way (for example the gear) switches Wi-Fi
   off (`Ui::build()`).

### 6.3 Style

| Element | Area | Action |
|---|---|---|
| Preview | (4, 32, 192 × 137): the 168 × 120 path preview scaled 114 % | next look |
| Look name band | inside the preview, bottom 24 px | — |
| Look dots / progress | y 175 (8 dots, or a bar while preparing) | — |
| Look control 1 / 2 | (200, 50, 116 × 46) / (200, 100, 116 × 46) | next value |
| Note | (200, 150, 116 × 36) | — |
| Back | (4, 190, 66 × 46) | cancel any preparation, Picture |
| Detail | (74, 190, 84 × 46) | next value |
| Next: Draw | (162, 190, 154 × 48) primary, disabled while preparing or without a path | Draw |

What a tap does:
1. The kiosk records the new choice and shows its name and the progress bar
   at once.
2. If a preview is being prepared, it calls `cancelProcessing()`.
3. Once processing has stopped, `applyLook` → `setWorkingSettings` →
   `startProcessing(true)`. Unchanged settings start nothing.
4. The previous preview stays until the new path is ready. An older result
   never replaces a newer choice: it is shown only when no choice is
   pending.
5. Errors show in the note.

Settings made in full mode with another algorithm/style show as "Your own
settings" and are not changed until the user taps.

The note says when there is less detail:
* "Wi-Fi is on, so there is less detail.";
* "Less detail: memory is low.", when the application converted at a
  reduced size.

### 6.4 Draw

| Element | Area | Content |
|---|---|---|
| Preview | (4, 32, 192 × 137), drawing area outlined | the planned path |
| Fit | y 172 | "✓ Fits the drawing area" / "⚠ Too big for the drawing area" (`checkDrawingFits`) / "No motors are connected" / "Preparing the drawing..." |
| 1 Start point | (200, 50, 116 × 46) | "Set it" → Start point screen; "Return" → `goToOrigin` (draws a line); "Set ✓" → set again; "Moving..." |
| 2 Erase screen | (200, 100, 116 × 46) | "After 1" (not a target) until the start point is right, then "Not yet" / "Done ✓" |
| Info | (200, 150, 116 × 36) | the next step in words; the blocker's reason; "Takes about N min" when reliable; else "Ready to draw." |
| Style | (4, 190, 154 × 46) | back |
| Start drawing | (162, 190, 154 × 48) primary | `saveJob(Kiosk)` then `startDrawing` |

* Start is enabled only when there is no preparation, the erase answer is
  given and `startBlocker(true)` is ok.
* "Reliable time" means simulated motors or a calibrated machine.
  Uncalibrated real motors show no time.

### 6.5 Start point

* ▲ (66, 32), ◀ (4, 82), ■ (66, 82), ▶ (130, 82), ▼ (66, 132), each
  60 × 46 (◀ and ▶ 58 wide).
* Tap: one validated 10-unit `jog` at 60 %. Hold: another jog each time the
  previous one has finished (`LV_EVENT_LONG_PRESSED_REPEAT`). ■ stops.
* Instruction text and the toy's screen with the start point at its top-left
  corner (Y grows downwards).
* Cancel (4, 190, 154 × 46) and "Start here ✓" (162, 190, 154 × 48),
  which calls `setOrigin`.
* Entering the screen withdraws the erase answer.
* Without motors, jog refuses and the reason is shown (the instruction text
  turns into it).

### 6.6 Drawing and the end

* Running: the planned path, the percentage, "about N min left" (when
  reliable), the state, the bar, "Keep the toy still.", Pause/Resume and
  Stop. Stop asks "The drawing ends here and cannot be continued."
* End states:

  | State | Message | Buttons |
  |---|---|---|
  | Finished | "Shake to erase before the next one." | New picture, Draw again |
  | Stopped | "It was stopped and cannot be continued." | New picture, Draw again |
  | Interrupted (after a restart) | "The power went off. Drawings never continue by themselves." | New picture, Draw again |
  | Fault | "The machine needs help: hold the gear for full mode." | New picture |

* Draw again = `loadJob` (the same job, prepared again) → Draw, where the
  start point and erase steps apply again.
* New picture = `clearJob` → Picture.

## 7. Notices

The kiosk never shows the toast over the strip or buttons:
* errors from its own actions, and warnings from the application, become
  the current screen's problem text;
* informational notices ("Job saved") are not shown.

Full mode keeps its toasts.

## 8. Job retention (SOT-UI-016)

* `JobSave::Kiosk` saves are added to `/cfg/managed_jobs`, a sealed list of
  job ids beside the history. The job files are unchanged.
* The list is rebuilt from existing jobs at start-up: stale ids are dropped.
  A damaged list is reported and treated as empty, so nothing becomes
  removable.
* **Removable**: listed, not being drawn, and its picture is not a
  favourite. Everything else is **protected**: full-mode, browser and
  imported jobs, and favourite pictures' jobs.
* On a kiosk save:
  1. The job is written and validated as before.
  2. If that fails for storage or list space, the picture's previous
     removable job, then the oldest removable jobs (creation time, then id),
     are removed one at a time and the save is retried. If none is left:
     "Storage is full and only protected drawings are left. Delete some in
     full mode."
  3. When stored, the picture's previous removable job is removed (replaced).
  4. Then removable jobs beyond `kKioskJobCap` = 24 are removed, oldest
     first.
* A save that fails (for example a write interrupted by a power cut) leaves
  the previous job and the list unchanged.
* Full-mode and browser saves (`JobSave::Normal`) remove nothing.

## 9. Full mode (preserved)

* All 14 screens, 7 algorithms, 6 styles, 43 parameters, 9 presets, user
  profiles, framing, path options, jogging, settings, calibration,
  diagnostics, jobs, the browser and the API are unchanged.
* Changes:
  * a "Simple mode" button in Main's header; the header's status block is
    100 px wide instead of 104;
  * a "Start in simple mode" row at the end of Settings, System;
  * the confirmation dialog is full width with 154 × 46/48 buttons. Its
    buttons stay where the existing tests press them.
* Not changed (separate follow-up): the audit's other full-mode defects.
  These are notices over the header, truncated labels, coarse −/+ steps,
  Threshold shown where it has no effect, the silent detail cap, and
  misleading After previews.

## 10. Resources

| Measure | Value | How |
|---|---|---|
| Firmware image | 1,921,520 bytes (was 1,885,216 at the parent commit: +36,304) | `pio run`, `build/pio/cyd/firmware.bin`, both commits built 2026-11-28 |
| Application partition left | 175,632 bytes of 2,097,152 | from the above |
| Static RAM | 79,924 bytes (24.4 %) | `pio run` summary |
| LVGL pool peak, simulator (64-bit host) | full-mode screens 37,920 B; simple-mode session 37,280 B | `sketch-o-tron-sim screenshots` |
| Preview memory | the existing 168 × 120 L8 buffer (20 KB), scaled on screen; since REQ-CHAT-20261205-017 it also holds the Picture screen's picture (one block for Picture, Style and Draw) | design |
| Device LVGL pool | peak 13,884 of 26.6 KB | `firmware/kiosk_check.py` (`lvmem`) on the owner's board |
| Device preview time per look | 0.9–2.7 s at 160 px, 0.7–1.4 s at 112 px (tap to new preview) | `firmware/kiosk_check.py`; table in `docs/PERFORMANCE.md` |
| Device free heap | 127 KB after start (card mounted, Wi-Fi off); lowest 8.6–11.8 KB inside conversions (the pipeline's own figure, as in full mode) | `heap` |
| Device stability | fixed build: 2 full runs and 2 shorter ones, over 90 previews, 4 drawings, round trips: no restart | `firmware/kiosk_check.py` (crash and restart lines) |

## 11. Verification

| Requirement | Implementation | Verified by |
|---|---|---|
| SOT-UI-010 | `ui_kiosk.cpp`, `ui.cpp` (`begin`, `build`, `tick`), `settings.*` | `sim_kiosk_starts_at_power_on_and_full_mode_is_optional`, `sim_kiosk_workflow_by_touch_only`, `config_simple_mode_flag_defaults_on_round_trips_and_old_files_load` |
| SOT-UI-011 | `buildKioskPicture`, `buildKioskPhone`, `qrCode`, `wifiJoinText`, `Ui::tick` (the station count), `kioskLeavePhone`, `Application::lastImport` | `sim_kiosk_workflow_by_touch_only`, `sim_kiosk_phone_upload_selects_the_picture_and_turns_wifi_off` (real HTTP upload, failed upload, Continue, Cancel, leaving by the gear), `sim_kiosk_phone_shows_a_qr_code_of_the_address` (with a phone joined: the code on the screen's pixels against the address's encoding, a reason beside it, gone with the screen), `sim_kiosk_phone_shows_the_join_code_until_a_phone_has_joined` (the join code's pixels against its text's encoding, the address code when a phone joins, the join code again when it leaves, nothing built again under a finger, the pool's use the same after six rounds, the reason beside the larger code, no code once a picture is received, a 32-character name and the longest text), `config_wifi_join_text_names_the_open_access_point` (the text, its escapes, read back for every printable character) |
| SOT-UI-012 | `looks.*`, `buildKioskStyle`, `kioskSetLook`, `kioskApplyPending` | `looks_*` (5), `sim_kiosk_tapping_the_picture_cycles_the_looks` (all looks, every control, rapid taps in the background, the preview equals the planned path) |
| SOT-UI-013 | `buildKioskDraw`, `buildKioskStart`, `buildKioskDrawing`, `startBlocker(true)` | `sim_kiosk_workflow_by_touch_only` (start point, jog tap/hold, erase withdrawn, pause/resume, confirmed stop, draw again, return to start, finished, new picture), `sim_kiosk_travel_limits_and_an_interrupted_drawing`, `app_kiosk_start_blocker_accepts_the_unsaved_path_and_nothing_else` |
| SOT-UI-014 | layout constants in `ui_kiosk.cpp`; `confirm()` | `sim_kiosk_touch_targets_are_large_and_do_not_overlap` (every screen and state, both dialogs, the empty library; text overflow), `sim_kiosk_geometry_check_finds_small_targets` (the check can fail) |
| SOT-UI-015 | `kioskStrip` (gear), Main's button, System row | `sim_kiosk_unlock_and_lock`, `sim_kiosk_starts_at_power_on_and_full_mode_is_optional` |
| SOT-UI-016 | `Application::saveJob`, `jobRemovableByKiosk`, `Library::*ManagedJob` | `app_kiosk_save_replaces_the_pictures_previous_job_and_protects_others`, `app_kiosk_save_makes_room_from_the_oldest_kiosk_jobs_only`, `app_kiosk_jobs_are_capped_and_a_failed_save_keeps_the_previous_job`, `storage_managed_job_list_persists_and_never_names_a_missing_job` |

**Demonstration.** `sketch-o-tron-sim screenshots` drives three sessions by
touch only and saves real 320 × 240 output in `docs/images/kiosk/`:
* a complete session: Picture → Style (all eight looks) → Draw → start
  point → erase → Start → Drawing → Paused → Finished → New picture;
* an upload: From phone → received → Continue → Style;
* the unlock into full mode.

## 12. Known limitations and follow-ups

* **Verified on the owner's board** (`docs/PERFORMANCE.md`, "The simple
  mode on the device"):
  * startup into the simple mode;
  * every screen reached by console taps and the gear by a console hold;
  * all looks and controls, with preview times;
  * a full drawing with the board's simulated motors;
  * the access point switching on and off;
  * LVGL pool and heap;
  * no restart over repeated use.

  The device check found a stack overflow that the simulator could not
  show; it was fixed and checked again on the board.
* **Not verified on the board:**
  * presses by a finger: the console injects touches at exact
    coordinates;
  * an upload from a phone, which needs a phone on its access point (the
    simulator test uploads over real HTTP);
  * real motors, which exist only in simulation until
    REQ-AUTO-20261128-001. The start point, the drawing and the time
    estimate are verified with simulated motors.
* **Detail after Wi-Fi.** With a memory card mounted, the board's free heap
  stays under the low-memory threshold once the access point has been on,
  so conversions run at 112 px until a restart and Detail has no effect.
  Style says so. Raising the threshold is a device-measurement decision for
  a separate request (`ResourceLimits`).
* **Look values** that change little on some pictures are listed in
  section 5.
* **Full-mode polish** (section 9) is a separate request.

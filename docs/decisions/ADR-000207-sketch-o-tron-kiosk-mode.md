# ADR-000207: Sketch-O-Tron simple (kiosk) mode: a second presentation over the one Application, looks as core data, a startup flag, and protected retention of kiosk jobs

**Status:** ACCEPTED
**Date:** 2026-11-28
**Type:** architecture (user interface, storage policy)
**Requirements:** `docs/requirements/sketch_o_tron.md` SOT-UI-010..016 (new), SOT-UI-001, SOT-UI-008 (amended)
**Request:** REQ-CHAT-20261128-004 (owner's prompt: `docs/KIOSK_IMPLEMENTATION_PROMPT.md`; audit REQ-CHAT-20261128-003, `docs/ux/KIOSK_UX_AUDIT.md`)
**Specification:** `docs/ux/KIOSK_UX_AUDIT_SPEC.md`

## Context

The touchscreen offered everything the machine can do on 14 screens, with
technical terms and small targets. The owner asked for an appliance:
* Picture → Style → Draw by default, from power-on;
* the full interface kept intact behind a 2-second hold on a gear icon;
* no PIN, no need for Wi-Fi;
* jobs managed automatically, so that the 64-job limit never stops a
  drawing, while jobs made in full mode are never removed.

## Decision

1. **A second presentation, not a second application.**
   * Six new screens (`Screen::KioskPicture`, `KioskPhone`, `KioskStyle`,
     `KioskDraw`, `KioskStart`, `KioskDrawing`) are built by
     `ui/cyd/ui_kiosk.cpp` inside the existing `Ui` class.
   * Every action is an existing `Application` operation. The kiosk adds no
     workspace, job model, pipeline or readiness logic. It keeps only
     presentation state: which picture is shown, a look chosen while a
     preview is still being prepared, and the user's "erased" answer, which
     any stylus movement withdraws.
   * The 14 full-mode screens are unchanged. Main gains a "Simple mode"
     button, Settings, System gains a "Start in simple mode" row, and the
     shared confirmation dialog gets 46/48 px buttons.
2. **Looks are data in the core (`core/image/looks.{h,cpp}`).**
   * There are eight looks in the owner's order. Each is an existing
     algorithm/style pair (the eight pairs are distinct) with preset values.
   * Every look has a universal Detail control (levels 3/4/5: the device
     converts at most 160 px wide, level 5) and one or two controls of its
     own, each setting one existing parameter to fixed values.
   * `applyLook()` keeps the picture's crop, rotation, scale, brightness and
     invert. Contrast and gamma belong to a look's preset.
   * `findLook()` derives the current look and choices from the workspace
     settings, so there is no copy of them.
   * No conversion code is added and no algorithm changes.
3. **`SystemSettings.kiosk`** (default on) chooses the screen at power-on
   after the first-run wizard. The settings reader keeps defaults for
   missing keys, so files of older firmware load unchanged: no version bump
   (SOT-CFG-001). Opening full mode by the gear does not change it.
4. **Kiosk jobs are marked, not reformatted.**
   * The ids of jobs saved by the simple mode are kept in `/cfg/managed_jobs`
     (sealed, beside the history). The job file format is unchanged.
   * A missing or damaged list means that no job is managed, so nothing
     becomes removable.
   * `Application::saveJob(name, id, JobSave::Kiosk)` applies the retention
     rule:
     * the picture's previous kiosk job is replaced once the new one is
       stored;
     * at most `kKioskJobCap` (24) kiosk jobs are kept;
     * when storage or the job list is full, the oldest removable kiosk jobs
       make room, ordered by creation time then id.
   * **Protected** jobs are never removed: every job not in the list (full
     mode, browser, imported) and every job of a favourite picture. When
     only protected jobs are left, the save fails with "Storage is full and
     only protected drawings are left".
   * `JobSave::Normal` (full mode, browser) behaves as before.
5. **Readiness stays in one place.**
   * `Application::startBlocker(allowUnsavedPath)` lets the simple mode
     check a generated but unsaved path, with its own size. Every other
     check is the same.
   * Start then saves the job and calls `startDrawing()`, which runs
     `makeReady()` and `startBlocker()` as before.
6. **Upload is the existing browser upload.**
   * "From phone" switches the access point on and shows the network and
     address the device reports.
   * It reports the received picture from `Application::lastImport()` (seq,
     ok, artwork id or reason). It waits for Continue, then switches Wi-Fi
     off, confirms that it is off, and selects the picture.
   * Leaving the screen in any way switches Wi-Fi off.
   * The API and the browser protocol are unchanged.

## Alternatives rejected

* **A separate kiosk application or workspace.** It would duplicate state
  and invite drift; the owner forbade it.
* **Marking kiosk jobs in the job file** (a header field). That is a job
  format change (SOT-JOB-001) for a storage policy; the side list is enough.
* **Marking by the job's settings name.** That is fragile, and reading it
  needs the job file.
* **Retention tied to the kiosk setting.** It would change how full mode and
  the browser save jobs. Retention applies only to saves made by the simple
  mode.
* **A PIN.** The owner declined it; the hold plus confirmation prevents
  accidental entry.
* **Caching the previews of all looks.** About 20 KB each, too much for the
  device's heap (28.5 KB lowest with Wi-Fi on during a conversion). A tap
  regenerates the path instead; the previous preview stays until the new
  one is ready.
* **Showing the conversion "After" image as the preview.** For the
  grayscale-based looks it shows the photo, not the lines. The preview is
  always the planned path.

## Consequences

* The device starts in the simple mode after this update (stored settings
  have no `kiosk` key, so the default applies). An operator can turn it off
  in Settings, System.
* The full interface's tests run with `SimOptions::fullMode`. The simple
  mode has its own tests (`sim_kiosk_*`, `looks_*`, `app_kiosk_*`,
  `config_simple_mode_*`, `storage_managed_*`).
* The firmware grows by about 36 KB (1,885,216 → 1,921,520 bytes; 175 KB of
  the 2 MB application partition remain).
* Measured on the owner's board (`docs/PERFORMANCE.md`): previews take
  0.9–2.7 s at 160 px; the LVGL pool peaks at 13.9 KB; there was no restart
  over repeated use. "One line: Points Many" differs from Normal there
  (1,248 vs 1,129 movements).
* Static tables are built one entry at a time. Building them as
  initializer lists on first use, deep inside a screen, overflowed the
  device's loop task. This was found on the device.

# Sketch-O-Tron V1 — Requirements

**Request:** REQ-CHAT-20261123-001  **Source specification:** `docs/SOFTWARE_SPEC.md` (the user's V1 specification, kept verbatim)
**Architecture:** `docs/ARCHITECTURE.md`  **Decision:** ADR-000204

This file is the normative owner of the Sketch-O-Tron product requirements.
Each requirement names the specification section it comes from ("Spec") and
the automated tests or recorded checks that verify it. Test names refer to
cases in `tests/unit`, `tests/integration`, `tests/simulator`,
`tests/image_regression` and `tests/web`; "device" means the recorded run on
the real ESP32-2432S028R in `docs/PERFORMANCE.md`.

## Product

| ID | Requirement | Spec | Verified by |
|---|---|---|---|
| SOT-PROD-001 | Every function works without Wi-Fi, phone, computer or internet; the touchscreen is the primary interface. | 2.1, 26 | `app_standalone_workflow_end_to_end`, `sim_standalone_workflow_by_touch_only`, `sim_touchscreen_shows_main_screen_without_wifi` |
| SOT-PROD-002 | Wi-Fi is an optional, independently switchable open access point; with it off every standalone function keeps working. | 2.2, 15.2 | `app_network_is_optional_and_independent_of_drawing`, `api_works_identically_with_the_network_disabled`, `net_server_serves_api_and_refuses_when_wifi_is_off` |
| SOT-PROD-003 | The software assumes no motor, driver, power or mechanical hardware and the firmware assigns no motor GPIO. The selected motor electronics and their wiring, including the GPIO plan, are documented in `hardware/electrical/` (`sketch_o_tron_electrical.md`, ADR-000206, REQ-CHAT-20261128-002); the firmware drives those pins only once a motor-driver request implements and verifies them (SOT-ELEC-007). | 2.3, 5, 27 | `app_machine_without_motors_never_pretends_to_move`, `motion_null_driver_reports_no_hardware`, device |
| SOT-PROD-004 | An interrupted drawing is never resumed: after a restart the job is marked interrupted, the position is invalid, stored work is kept and a new origin is required. | 2.4, 13.1 | `app_interrupted_drawing_is_never_resumed_after_restart`, `sim_restart_keeps_data_and_invalidates_position`, device |

## Architecture and hardware abstraction

| ID | Requirement | Spec | Verified by |
|---|---|---|---|
| SOT-ARCH-001 | Image processing, drawing, planning, jobs, position and motion live in a portable core used unchanged by firmware, simulator and tests. | 4, 21 | desktop build + `pio run` (both link `core/`), `tool_pipeline_and_batch_conversion` |
| SOT-ARCH-002 | The core contains no ESP32, Arduino or LVGL dependency. | 4, 20 | invariant `core-portable` (`devsys.json`) |
| SOT-HAL-001 | Display, touch, stepper, power, storage, sensor, system, network and task interfaces are explicit; missing hardware is reported as unavailable, never simulated silently. The firmware recognizes the supported board variants (resistive XPT2046 / capacitive GT911, with their different backlight pins) at start-up and reports which one it runs on. | 5, 18 | `app_machine_without_motors_never_pretends_to_move`, `api_device_and_status_documents` |
| SOT-HAL-002 | Step generation happens only in the motion engine's own execution context, never in UI, HTTP, WebSocket or image code. | 5, 11 | invariant `ui-no-step-generation`, `motion_*` |

## User interface

| ID | Requirement | Spec | Verified by |
|---|---|---|---|
| SOT-UI-001 | Main screen: branding, Wi-Fi/machine/position status, current artwork with thumbnail, job status, storage; five primary actions; Start Drawing only when a validated job, a valid position and a fault-free machine exist. | 6.1 | `sim_every_screen_renders`, `sim_standalone_workflow_by_touch_only`, `app_no_drawing_with_invalid_position_or_unvalidated_job` |
| SOT-UI-002 | Artwork browser with thumbnails, filters (all, recent, favorites, drawn) and select, preview, edit, rename, duplicate, delete (confirmed), details. | 6.2, 6.3 | `sim_every_screen_renders`, `storage_filters_duplicate_and_drawn_tracking`, `api_artwork_management` |
| SOT-UI-003 | Conversion workstation with adjustments and before/after and real-path previews on the touchscreen and, with advanced controls, in the browser. | 6.4, 7.3 | `sim_every_screen_renders`, `tests/web/e2e.mjs` |
| SOT-UI-004 | Drawing preparation shows the connected path, size, movements, time, style, speed profile and travel-limit validation; a job exceeding the limits cannot be prepared. | 6.5 | `app_job_larger_than_travel_limits_is_refused`, `sim_standalone_workflow_by_touch_only` |
| SOT-UI-005 | Manual control: four directions, three increments, speed, logical and physical coordinates, origin status, limits, set/clear origin. | 6.6 | `sim_standalone_workflow_by_touch_only`, `app_jog_respects_travel_limits_once_an_origin_exists` |
| SOT-UI-006 | Drawing screen with progress, times, speed, coordinates, pause/resume and a confirmed stop. | 6.7 | `sim_standalone_workflow_by_touch_only` |
| SOT-UI-007 | Settings by category (machine, motion, drawing, display, network, storage, power, system); unavailable or uncalibrated items are labelled, never shown as working; factory reset needs confirmation. A resistive touch panel can be calibrated from Settings, Display (four targets); the new calibration is stored only after it has been confirmed by a press made with it, otherwise the previous one returns. | 6.8 | `sim_every_screen_renders`, `sim_touch_calibration_is_tried_out_before_it_is_stored`, `touchcal_*`, `app_factory_reset_clears_user_data`, `api_settings_are_validated_and_protected` |
| SOT-UI-008 | First-run setup wizard with eight steps that completes without Wi-Fi. | 6.9 | `sim_first_run_shows_the_setup_wizard_and_finishes_without_wifi` |
| SOT-UI-009 | The same touchscreen interface code runs on the device and in the simulator. | 12, 21 | `ui/cyd` is built by both CMake and PlatformIO |

## Image processing and drawing

| ID | Requirement | Spec | Verified by |
|---|---|---|---|
| SOT-IMG-001 | PNG, JPEG and BMP import with validation; malformed, unsupported and oversized files are rejected with a clear message. | 7, 14.1 | `image_decodes_png_jpeg_and_bmp`, `image_rejects_malformed_unsupported_and_oversized_files`, `api_upload_validation` |
| SOT-IMG-002 | Grayscale conversion, brightness, contrast, gamma, threshold, invert, crop, scale, rotation and detail level. | 6.4, 7 | `image_grayscale_conversion_uses_luma_and_white_background`, `image_brightness_contrast_gamma_invert`, `image_framing_crop_rotate_scale_detail` |
| SOT-IMG-003 | Independent algorithm modules: threshold, Floyd-Steinberg, ordered/Bayer, halftone, stippling, contour (edge) detection. | 7.1 A-E | `image_floyd_steinberg_preserves_average_tone`, `image_bayer_dithering_matrix_sizes`, `image_halftone_dot_size_follows_darkness`, `image_stippling_is_reproducible_and_respects_spacing`, `image_contour_tracing_finds_the_disc_edge` |
| SOT-IMG-004 | Identical image and settings always give identical results. | 7, 23 | `image_conversion_is_reproducible_for_every_algorithm`, `regression_identical_settings_give_identical_results` |
| SOT-IMG-005 | Nine built-in presets that cannot be overwritten; user profiles can be saved. | 7.2 | `image_profiles_builtin_presets_are_valid_and_compatible`, `config_user_profiles_never_overwrite_builtin_presets` |
| SOT-DRAW-001 | Drawing styles are separate from conversion and combinable only where compatible: raster/serpentine, connected path, outline, crosshatch, sketch, outline plus shading. | 4.1 E, 7.1 F-J | `drawing_every_builtin_profile_produces_one_connected_path`, `drawing_style_algorithm_compatibility_is_enforced` |
| SOT-DRAW-002 | The stylus cannot lift: a drawing is one continuous path from the origin, and every preview and statistic includes the joining lines. | 8, 7.3 | `drawing_render_path_draws_connecting_lines`, `drawing_movement_ordering_minimizes_travel`, `sim_virtual_surface_shows_connecting_lines_and_can_be_erased` |
| SOT-DRAW-003 | Path optimization: collinear merging, redundant-point removal, simplification within the quality tolerance, stroke ordering, quantization, boundary validation; three quality profiles. | 8.2, 8.3 | `drawing_segment_merging_keeps_the_drawn_line`, `drawing_simplification_respects_tolerance`, `drawing_coordinate_quantization_and_boundary_check` |
| SOT-DRAW-004 | Movement count and drawing time are estimated and shown before drawing. | 6.5, 8.3 | `drawing_movement_estimation_scales_with_length_and_speed`, device (218 s measured against 217 s estimated) |

## Jobs, position and motion

| ID | Requirement | Spec | Verified by |
|---|---|---|---|
| SOT-JOB-001 | Versioned, hardware-independent, checksummed job format that carries everything needed to redraw. | 9 | `job_creation_and_serialization_roundtrip`, `job_storage_is_compact`, `job_version_compatibility_unknown_version_is_unsupported` |
| SOT-JOB-002 | Every job is validated before execution; invalid coordinates, out-of-bounds moves, invalid sequences, unsupported versions and corrupt data are rejected. | 9 | `job_validation_rejects_corrupted_data`, `job_validation_rejects_invalid_coordinates_and_sequences`, `job_validation_checks_travel_limits_of_the_machine` |
| SOT-JOB-003 | Formal job state machine with the eleven states; invalid transitions are refused. | 13 | `job_state_machine_valid_transitions`, `job_state_machine_refuses_invalid_transitions` |
| SOT-POS-001 | Physical step counters, logical coordinates, origin and validity are separate; setting an origin never changes the counters. | 10 | `position_origin_change_never_resets_physical_counters`, `position_physical_counters_follow_steps` |
| SOT-POS-002 | Software travel limits are enforced on every movement; an uncertain position is invalidated. | 10.2 | `position_travel_limits_are_enforced`, `motion_no_movement_outside_travel_limits`, `app_emergency_position_loss_stops_the_drawing` |
| SOT-MOT-001 | Deterministic queued motion engine with coordinated X/Y moves, speed, acceleration, deceleration, pause, resume, stop and progress; simulated backend. | 11 | `motion_coordinated_diagonal_reaches_target_exactly`, `motion_timing_is_deterministic_and_respects_speed_and_acceleration`, `motion_pause_holds_position_and_resume_finishes`, `motion_stop_prevents_further_motion` |
| SOT-MOT-002 | No motion before initialization, with an invalid position (except an explicit unreferenced jog), in a fault state or outside the limits; outputs are disabled at start-up. | 19, 22 | `motion_no_movement_before_initialization`, `motion_initialization_leaves_outputs_disabled`, `motion_no_job_motion_with_invalid_position`, `motion_driver_fault_stops_everything_until_cleared` |

## Simulator

| ID | Requirement | Spec | Verified by |
|---|---|---|---|
| SOT-SIM-001 | Permanent desktop simulator running the same core, UI and API, with a virtual Etch A Sketch drawn from the executed steps, simulation speed, pause, step, erase, origin and limit display, position, history and a command inspection view. | 12 | `sim_virtual_surface_shows_connecting_lines_and_can_be_erased`, `sim_every_screen_renders`, `app_drawn_path_matches_the_job_path` |

## Storage and configuration

| ID | Requirement | Spec | Verified by |
|---|---|---|---|
| SOT-STO-001 | Storage is behind an interface; artwork, previews, jobs, profiles, settings and history are stored; usage and counts are reported. Settings, profiles and the scratch files of a conversion are on the internal store in every case. When a memory card is found at start-up, artwork, jobs and history are kept on the card instead, and on the internal store otherwise; the card gives its memory back while a conversion runs; nothing is moved or deleted between the two, the interfaces report which store is in use, and a card that disappears while running makes operations fail with a message, never a crash (REQ-CHAT-20261125-003). | 14 | `app_with_a_card_artwork_and_jobs_go_to_the_card_settings_and_scratch_stay_internal`, `app_without_a_card_everything_is_on_the_internal_store_and_a_card_seen_later_starts_separately`, `app_card_removed_while_running_fails_cleanly_and_keeps_running`, `app_full_card_reports_storage_full`, `storage_unavailable_store_fails_every_operation_cleanly`, `storage_last_thumbnail_is_served_without_asking_the_store`, `sim_memory_card_option_puts_artwork_and_jobs_on_the_card`, device (32 GB SDHC card), `storage_save_load_delete_artwork`, `storage_library_persists_across_restart`, `storage_posix_filesystem_roundtrip_and_path_safety`, device (LittleFS) |
| SOT-STO-002 | Writes are atomic; interrupted writes, corruption and exhaustion are detected and reported without losing committed work. | 14 | `storage_atomic_write_survives_an_interrupted_write`, `storage_sealed_files_detect_corruption_and_truncation`, `storage_recovers_from_incomplete_writes_at_startup`, `storage_skips_and_reports_corrupted_files`, `storage_exhaustion_is_reported_and_leaves_nothing_behind` |
| SOT-STO-003 | Resource limits (upload size, image dimensions, working size) are enforced with clear messages; allocation failure never resets the device. The length of a drawing path is not limited by a point count held in memory: the planned path is written to scratch storage as it is generated, is read back as a stream for the preview, the job and the browser, and is bounded by free storage, which is reported as the reason when it runs out; scratch files are removed at start-up and when the conversion is replaced (REQ-CHAT-20261124-007). A conversion does not fail for lack of memory at any combination of settings the interfaces offer: strokes are kept in scratch storage and ordered in batches, a connected path is ordered in bands, and working structures are sized from the memory that is free; a reduction that memory forces (working width, number of stipple points) is reported, never silent (REQ-CHAT-20261124-009). | 14.1 | `app_embedded_limits_reject_oversized_work_with_clear_messages`, `app_device_path_is_bounded_by_storage_not_by_a_point_count`, `app_path_too_long_for_free_storage_is_refused_with_the_reason`, `app_scratch_path_of_an_interrupted_session_is_removed_at_startup`, `pathstore_long_path_spills_to_storage_and_reads_back`, `pathstore_reports_storage_running_out_instead_of_a_point_limit`, `drawing_streamed_planning_equals_planning_in_memory`, `drawing_planning_stops_cleanly_when_the_sink_is_full`, `regression_embedded_limits_never_exceed_the_device_budget`, `memory_every_style_at_its_densest_converts_within_the_device_heap`, `memory_stroke_store_*`, `memory_stored_strokes_are_ordered_like_in_memory_and_in_batches`, `memory_connected_path_in_bands_visits_every_mark_once`, `memory_long_outlines_are_split_and_lose_nothing`, `memory_stippling_is_the_same_with_the_compact_grid_and_reports_a_reduction`, `memory_scratch_storage_of_the_densest_conversions_fits_the_internal_flash`, `app_dense_styles_convert_with_little_memory_and_leave_no_scratch_files`, device (23,639 movements with Wi-Fi off, 11,619 with Wi-Fi on; dense sweep of every algorithm and style in both Wi-Fi states) |
| SOT-CFG-001 | Versioned, validated, persistent settings in separate sections; a corrupt file falls back to safe defaults, is kept and is reported; invalid machine settings never authorize movement. | 16 | `config_persists_and_survives_restart`, `config_invalid_values_are_rejected_not_applied`, `config_corrupt_file_falls_back_to_defaults_and_reports`, `config_factory_reset_restores_defaults` |

## Network and browser interface

| ID | Requirement | Spec | Verified by |
|---|---|---|---|
| SOT-NET-001 | Documented local HTTP API plus WebSocket status covering device, status, artwork, conversion, previews, jobs, execution, manual control, position, settings and diagnostics, with validated input and clear error codes. | 15.1 | `api_*`, `docs/API.md` |
| SOT-NET-002 | The device owns execution: a drawing continues when the browser or Wi-Fi goes away, and a reconnecting browser gets the current status. | 15.2 | `api_browser_workflow_then_device_draws_alone`, `net_websocket_status_disconnect_and_reconnect_while_drawing`, `tests/web/e2e.mjs` |
| SOT-NET-003 | Only one controller may issue motion commands at a time; the touchscreen can always take control; stop is always accepted. | 15.2 | `app_control_authority_one_controller_at_a_time`, `api_motion_requires_a_control_session`, `net_conflicting_browser_commands_over_http` |
| SOT-NET-004 | Browser interface: dashboard, artwork, converter with real path preview, drawing, manual, settings, diagnostics. | 15 | `tests/web/e2e.mjs` |
| SOT-SEC-001 | Uploads, paths and requests are validated; path traversal is impossible; no arbitrary file access or command execution; destructive actions need confirmation; the open network is documented as not secure. | 19, 15.2 | `api_path_traversal_is_impossible`, `api_rejects_malformed_requests`, `net_static_files_cannot_escape_the_web_root`, `net_upload_over_http_and_oversized_body_is_refused_early` |

## Diagnostics, power, performance

| ID | Requirement | Spec | Verified by |
|---|---|---|---|
| SOT-DIAG-001 | Structured in-memory log (no flash wear) and a diagnostics view on the touchscreen and through the API. | 17 | `logger_ring_keeps_newest_and_counts_errors`, `api_diagnostics_are_retrievable` |
| SOT-PWR-001 | Power interface without assumed hardware; no fabricated readings; no sleep during a drawing; the display dims independently of motion. | 18 | `api_device_and_status_documents`, `sim_display_dims_after_timeout_while_drawing_continues` |
| SOT-PERF-001 | Performance is measured, not assumed, on the desktop and on the real device. | 24 | `docs/PERFORMANCE.md` |
| SOT-TEST-001 | Automated image, drawing, position, job, storage, network and safety tests, and an image regression suite with stored references. | 22, 23 | all suites; `tests/image_regression/reference.tsv` |

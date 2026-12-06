# WORK-000116: QR code of the browser address on the simple mode's phone upload screen

**Test-Run:** 20261206T121808-1689575
**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-12-05-on-the-send-picture-page-i-wan-req-chat-20261205-004.md
**Requirements:** SOT-UI-011
**Evidence:** VER-000122
**Test-Suites:** sot_simulator

## Scope

QR code of the browser address on the simple mode's phone upload screen
(Simple mode, From phone): the owner's "I want the browser address to
additionally be a QR code on screen next to the address". The code holds
exactly the text shown (`http://` + the address the network link reports).
A second, Wi-Fi-join code (`WIFI:S:...;T:nopass;;`) was not added: it is
offered to the owner separately.

## Implementation

- `ui/cyd/lv_conf.h`: `LV_USE_QRCODE 1` and `LV_USE_CANVAS 1` (its base),
  for the firmware and the simulator alike. `LV_BIN_DECODER_RAM_LOAD` stays
  0, so the widget's indexed (1-bit) image is converted to ARGB8888 one line
  at a time while drawn (300 bytes), never whole (22 KB, more than LVGL's
  28 KB pool can spare).
- `ui/cyd/ui_kiosk.cpp`: `qrCode()` makes LVGL's qrcode widget sized to the
  smallest version that holds the text (version 2, 25 modules, for any
  IPv4 address with or without a port), 3 px a module, black on a white
  square with a quiet zone of 4 modules (99 x 99 px; 2 modules, else no
  code, if it did not fit). `buildKioskPhone()` builds the address string
  once and passes the same string to the label and to the code; the steps
  and the status take the column left of the code (status: three lines for
  a reason a picture could not be used). The code's buffer (758 bytes, 1 bit
  a pixel) is in LVGL's static pool and is deleted with the screen; nothing
  is allocated on the heap and nothing is kept after the screen.

## Tests

- `sim_kiosk_phone_shows_a_qr_code_of_the_address` (sot_simulator): the
  label shows exactly `http://` + the reported address; one qrcode widget,
  its buffer 1 bit a pixel (I1), 75 px, 758 bytes; the screen's pixels
  (screenshot read back) equal the address's own encoding module by module,
  every module 3 x 3 px black, a white quiet zone of 4 modules; the screen's
  geometry checks with the code and with a reason (a failed import) beside
  it; no code before the screen and none after Cancel. A mutation (encoding
  the address plus "/") fails it (1,782 wrong pixels).
- Existing: `sim_kiosk_touch_targets_are_large_and_do_not_overlap` (the
  phone screen's geometry), `sim_kiosk_phone_upload_selects_the_picture_and_turns_wifi_off`.
- Independent decode (evidence): OpenCV 4.13 `QRCodeDetector` on the
  simulator screenshot reads exactly the address shown
  (`http://127.0.0.1:<port>`), and on a render of the same screen over the
  test fixture's network link reads `http://192.168.4.1`.
- Firmware: `pio run -e cyd-i2c100` (private build dir) SUCCESS; on de928db
  with and without the change: flash +7,268 bytes, static RAM unchanged.

## Regression impact and documentation

- Affects only the phone screen's waiting state (and the LVGL config: two
  more widgets compiled, nothing else enabled). The "Picture received" state
  is unchanged. LVGL pool on the screen: about 1.5 KB more on the 64-bit
  simulator while the code is shown; for a moment while it is made, the
  widget's default 140 px buffer (2,528 bytes). The board's `lvmem` on the
  screen is still to be taken by the owner.
- Documentation: SOT-UI-011 (`docs/requirements/sketch_o_tron.md`),
  `docs/ux/KIOSK_UX_AUDIT_SPEC.md` 6.2 and its traceability row,
  `docs/KIOSK.md`, the user manual (`docs/manual/index.html`), the
  screenshots `docs/images/kiosk/kiosk-6-phone-waiting.png` and
  `docs/manual/img/kiosk-6-phone-waiting.png`, `docs/PERFORMANCE.md`
  (memory and flash of the code).

## Traceability

REQ-CHAT-20261205-004 -> SOT-UI-011 -> WORK-000116 -> VER-000122

## Transitions

- 2026-12-06T17:05:23.122900+00:00 created in active by agent-dev-20261206115850-f5746e
- 2026-12-06T17:20:47.930194+00:00 active -> completed by agent-dev-20261206115850-f5746e

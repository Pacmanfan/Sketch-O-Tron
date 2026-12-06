# WORK-000122: Wi-Fi join code, then the address code, on the simple mode's phone upload screen

**Test-Run:** 20261206T173914-2782021
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-06-owner-2026-12-06-answering-the-req-chat-20261206-005.md
**Requirements:** SOT-UI-011
**Evidence:** VER-000129
**Test-Suites:** sot_simulator, sot_unit

## Scope

The owner's choice "Join code, then address" for the simple mode's From
phone screen (follow-up of REQ-CHAT-20261205-004, WORK-000116): one QR code
at a time. Until a phone has joined the device's access point, the code
that joins it; while a phone is joined, the code of the browser address as
before; the join code again when the phone has left. The device and the
simulator alike (the same `ui/cyd/`). Not in scope: the access point itself
(still open, name from the settings), the upload API, the browser pages,
the full mode's screens.

What was found first:

- The access point is open (`WIFI_AUTH_OPEN` in `WifiApLink::start`,
  `INetworkLink::start` is "open access point", the API reports
  `secured: false`, SOT-SEC-001) and there is no password setting. Its name
  is the setting `network.ssid` (1..32 printable ASCII characters, default
  "Sketch-O-Tron"), passed to the link and reported back by it.
- "A phone has joined" was already there: `NetworkLinkStatus::clients` of
  `core/hal/hal.h`, on the board the radio's station list
  (`esp_wifi_ap_get_sta_list`), in the simulator the browsers holding the
  status socket. Nothing was added to the hardware layer; the field is now
  documented.

## Implementation

- `core/configuration/settings.{h,cpp}`: `wifiJoinText(ssid)` beside
  `isValidSsid`: `WIFI:T:nopass;S:<name>;;`, the name's `\ ; , : "` each
  preceded by a backslash; no password field (open network). For the
  default name: `WIFI:T:nopass;S:Sketch-O-Tron;;` (31 characters); 82 at
  most.
- `ui/cyd/ui_kiosk.cpp`: `buildKioskPhone()` shows the join code while the
  access point reports no station and the address code while it reports
  one (`kioskPhoneJoined_`, set from the status the screen is built from);
  both texts come from the values the screen shows (the name the link
  reports, the address string of the label). The step the code belongs to
  is bright, the other dimmed; a joined phone reads "Phone joined"; the
  line under the steps says "Scan the code to join." or "Now scan to open
  the page.". `qrCode()` keeps 3 px modules and a quiet zone of 4 modules
  where the code fits the 120 px beside the steps (version 2: 99 px,
  version 3: 111 px), narrows the quiet zone to 3 modules for version 4
  (117 px) and uses 2 px modules for version 5 (90 px), so every valid
  name has a code. `valueFont()`: a name or address that does not fit the
  narrower column at 16 px is shown at 14 px (the simulator's address with
  its port).
- `ui/cyd/ui.cpp`, `ui/cyd/ui.h`: `tick()` compares the station count with
  the state the screen was built for every 200 ms and builds the screen
  again on a change, not under a finger or a dialog and not once a picture
  is received. The screen is deleted before it is built, so the previous
  code's buffer is freed before the next one is made: one widget, one
  buffer, in LVGL's pool. No system-heap buffer was added.
- `core/hal/hal.h`: the meaning of `clients` written down (comment only).
- `simulator/src/tools.cpp`: the screenshot session takes
  `kiosk-6-phone-waiting` (the join code) and, with a browser holding the
  simulator's status socket over a real loopback connection,
  `kiosk-6-phone-joined` (the address code).

Choices, and why:

- Join text `WIFI:T:nopass;S:Sketch-O-Tron;;`: the common "WIFI:" form
  phone cameras read; `P:` is left out, as that form allows for an open
  network (3 characters fewer).
- QR version 3 (29 modules) for the default name: 31 characters do not fit
  version 2 (26 at the widget's error correction level M). Module size
  kept at 3 px, the size of the address code, with the full quiet zone of
  4 modules: 111 px, which fits the 120 px beside the steps. 2 px modules
  are used only for the longest texts (63 to 82 characters: a 32-character
  name with at least 13 characters that need a backslash).
- The screen is built again on a change, as every screen of this interface
  is, instead of the widget being updated in place: the two codes differ
  in size (75 and 87 px buffers), so an update in place would allocate the
  new buffer beside the old one for a moment, and the steps beside the
  code change with it.
- When the phone leaves, the join code comes back at once if the phone
  says so (it leaves the network, its Wi-Fi is switched off); a phone that
  goes out of range silently is dropped by the radio after its inactivity
  time (ESP-IDF default 300 s, not changed here).

## Tests

- `sim_kiosk_phone_shows_the_join_code_until_a_phone_has_joined`
  (sot_simulator, new): the join code on the screen's pixels against its
  text's own encoding (version 3, 3 px, quiet zone 4; buffer 965 bytes),
  the name and address shown once each; a phone joins (a real WebSocket to
  the simulator's server): the address code (version 2), "Phone joined";
  the phone leaves while a finger is on the screen: nothing is built again
  until the release, then the join code; six more rounds: one code each
  time and LVGL's pool use identical in each state (27,176 bytes with the
  join code, 26,976 with the address code, 64-bit host); a failed import
  beside the larger code; no code once a picture is received; a
  32-character name (version 4, 3 px, quiet zone 3, 1,295 bytes) and the
  longest text (82 characters, version 5, 2 px, 748 bytes).
- `config_wifi_join_text_names_the_open_access_point` (sot_unit, new): the
  text for the default name, the escapes, nothing else escaped, the
  longest text, and every printable character read back.
- `sim_kiosk_phone_shows_a_qr_code_of_the_address` (updated): a phone joins
  first; then as before, plus a check that another text fails the pixel
  comparison.
- Mutations, each failing the tests it should: the screen not following
  the station count; built again under a finger; the join code always
  shown; `;` not escaped.
- Independent decode (evidence): OpenCV `QRCodeDetector` on the simulator's
  screenshots reads `WIFI:T:nopass;S:Sketch-O-Tron;;` and the address shown
  (`http://127.0.0.1:<port>`); on renders of the same screen over the test
  fixture's network link (the board's values) it reads the same join text
  and `http://192.168.4.1`. Both detectors of OpenCV (`QRCodeDetector`,
  `QRCodeDetectorAruco`) still read these after a camera-like degradation
  (x4, perspective, blur, noise); the 2 px code of the longest name is
  read by only one of them at x1 and under the stronger blur. This is not
  a phone's camera on the display.
- Gate tier: t2 run 20261206T173914-2782021 PASS (11 jobs).
- Firmware: `pio run -e cyd-i2c100` (private build directory) SUCCESS; on
  d2f4aed with and without the change: flash +848 bytes, static RAM
  unchanged.

## Regression impact and documentation

- Affects the phone screen's waiting state only: its first code is now the
  join code, its step texts changed ("1 Join the Wi-Fi", the line under
  the steps), and it is built again when a phone joins or leaves. The
  "Picture received" state, the upload and the Wi-Fi switching are
  unchanged. In the simulator the join code is shown until a browser has
  the page open.
- Not verified here (the board is in use by the owner's test): the
  board's `lvmem` and `heap` with each code shown, and a phone's camera
  reading the codes from the real screen and joining. The reason text of a
  failed upload has a narrower column beside the larger code and is cut
  one word earlier.
- Documentation: SOT-UI-011 (`docs/requirements/sketch_o_tron.md`),
  `docs/ux/KIOSK_UX_AUDIT_SPEC.md` 6.2 and its traceability row,
  `docs/KIOSK.md`, the user manual (`docs/manual/index.html`, the picture
  list of `docs/manual/build_manual.py`), the screenshots
  `kiosk-6-phone-waiting.png` and `kiosk-6-phone-joined.png` in
  `docs/images/kiosk/` and `docs/manual/img/`, `docs/PERFORMANCE.md`,
  `docs/HARDWARE_ABSTRACTION.md` (the network link's station count),
  `docs/GALLERY.md` (the phone row's pictures), `docs/KNOWN_LIMITATIONS.md`
  (what is not verified on the board; the join code returning late when a
  phone leaves silently).

## Traceability

REQ-CHAT-20261206-005 -> SOT-UI-011 -> WORK-000122 -> VER-000129

## Transitions

- 2026-12-06T22:19:27.746861+00:00 created in active by agent-dev-20261206171205-5b1086
- 2026-12-06T22:44:20.478053+00:00 active -> completed by agent-dev-20261206171205-5b1086

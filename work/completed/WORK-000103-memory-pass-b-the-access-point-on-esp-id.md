# WORK-000103: Memory pass B: the access point on ESP-IDF directly with a lean configuration and a full stop, API requests on the loop task, async_tcp stack 8 KB

**Test-Run:** 20261205T222046-2395073
**Status:** completed
**Type:** FEATURE
**Request:** requests/processing/2026-12-05-master-development-prompt-sket-req-chat-20261205-018.md
**Requirements:** SOT-STO-003, SOT-NET-001, SOT-DIAG-001
**Evidence:** VER-000105

## Scope

The coordinator's board baseline at `d9e9888`: with the access point on, the
8-bit heap at idle is 8,500 B (79,644 with Wi-Fi off). Every API call,
including `PUT /settings {"network":{"ap_enabled":false}}`, then answered 507,
so the access point could not be switched off. About 36 KB stayed lost after
an access-point cycle. The owner's flow (phone upload over the access point,
then Lines on the device) cannot work. This batch makes the access point
small while it is on, makes switching it off give everything back, and gives
a way to switch it off when the browser cannot be served.

## Implementation

- **The access point on ESP-IDF directly** (`firmware/src/esp_platform.*`,
  `WifiApLink`). Arduino's `WiFi.softAP` is replaced by `esp_netif`,
  `esp_event` and `esp_wifi` calls. The radio is set up for one phone:
  - static receive buffers 4 → 3;
  - dynamic receive and send buffers at most 10 each (Arduino: 32 each);
  - no AMPDU in either direction (no reorder buffers);
  - management short buffers 32 → 10;
  - nothing kept in NVS;
  - at most 2 stations (4 before).

  Arduino's network event task (`arduino_events`, 4 KB stack) is never
  created. The interface is made as `esp_netif_create_default_wifi_ap()`
  makes it (192.168.4.1/24, DHCP server), but every failure is an error
  instead of an abort. `stop()` stops and de-initializes the radio,
  destroys the interface and deletes the default event loop if `start()`
  made it. `wifi heap:` lines are printed before and after on and off. Only
  lwIP's task stays after the first start; ESP-IDF has no way to end it.
- **Browser requests on the main loop** (`firmware/src/web_server.*`,
  `firmware/src/main.cpp`). The web server's task (async_tcp) hands each API
  and manual request to the loop (`webServerService()`, called with the
  application lock held) and waits on a semaphore; then it sends the
  answer. It used to wait for the application lock and run the request
  itself, so the concurrency is unchanged. The socket greeting is no longer
  written on async_tcp: a connecting socket gets the status with the next
  push (≤ 250 ms).
- **async_tcp stack 16 KB → 8 KB** (`platformio.ini`). The task stays once
  created, and now only moves bytes. The board showed 564 B used.
- **The web server's task is made before the radio's buffers.** `main.cpp`
  sets `WifiApLink::setBeforeRadio(webServerSetActive(true))`. The task's
  stack therefore does not sit between the radio's memory and the rest of
  the free heap, and the radio's memory comes back in one piece.
- **Console `wifi on` / `wifi off`.** It goes through
  `Application::setNetworkEnabled`, the same path as the touchscreen and
  `PUT /settings`, with an out-of-memory guard.
- Arduino's Wi-Fi/network layer is no longer linked: firmware.bin
  2,143,520 → 2,098,752 B, static RAM 81,980 → 81,644 B.
- Asked of REQ-CHAT-20261205-017 (it holds `core/application/app.cpp`):
  `updateSettings` should stop the access point before it writes the
  settings file when it is switched off.
- Documentation:
  - SOT-PROD-002 and SOT-STO-003 (`docs/requirements/sketch_o_tron.md`);
  - `docs/API.md`: 2 stations, the console command, the greeting within
    250 ms;
  - audit §16.6 (B1–B9, with proposals that need board figures) and §16.7
    (board steps 5–9).

## Tests

- The firmware build (`sot_firmware/build`, `pio run -e cyd-i2c100`). This
  code exists only on the device. The host tests cover the API it calls,
  which is unchanged.
- t2 for the request (run linked below).
- On the board, by the coordinator: audit §16.7, steps 5–9. These are not
  run here: the board is the main session's.

## Regression impact and documentation

- Behaviour seen by a browser is unchanged except for the greeting, which
  can come up to 250 ms later, and the second station limit.
- Throughput of the access point is lower (no aggregation, fewer buffers).
  Uploads are at most 64 KB and the page is a few hundred KB, so seconds at
  worst. The board run measures it.
- A request now runs on the loop task's stack (16 KB; the board showed
  10,884 B never used before requests ran there). The decode of an uploaded
  PNG (stb_image's inflate, about 7 KB of stack) is the deepest path.
  `tasks` after an upload shows the margin (step 7).

## Traceability

REQ-CHAT-20261205-018 -> SOT-STO-003, SOT-NET-001, SOT-DIAG-001 (and SOT-PROD-002, amended) -> WORK-000103 -> VER-000105 -> docs/audits/memory-pipeline-audit.md §16

## Transitions

- 2026-12-06T03:08:02.916142+00:00 created in active by agent-dev-20261205143528-44238c
- 2026-12-06T03:23:12.002075+00:00 active -> completed by agent-dev-20261205143528-44238c: Access point on ESP-IDF with a lean config and full stop, requests on the loop, async_tcp 8 KB; VER-000105, run 20261205T222046-2395073 PASS, gate PASS; board steps in audit 16.7

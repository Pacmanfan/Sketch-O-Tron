# Sketch-O-Tron local browser API (v1)

Reference for the HTTP/WebSocket API served by the device firmware and by the desktop simulator.
It describes what `core/network/api.cpp` does. Both transports hand complete requests to the same
router, so the routes, bodies and status codes below are identical on both.

## 1. Overview

| Item | Value |
|---|---|
| Base path | `/api/v1` |
| Operations | HTTP `GET`, `POST`, `PUT`, `PATCH`, `DELETE` |
| Live status | WebSocket `/ws` (server pushes the status document as text frames) |
| Fallback | Poll `GET /api/v1/status` (the bundled UI polls every 1.5 s when the socket is down) |
| Device | Open Wi-Fi access point, default SSID `Sketch-O-Tron`, `http://192.168.4.1` (port 80) |
| Simulator | `http://127.0.0.1:<port>` (loopback only, default port 8080, `--port N`) |
| User manual | `GET /manual/...` (outside the API): the files of `docs/manual` when that folder has been copied as `manual` to the root of the content storage (the memory card, else the internal store; the simulator: `--card DIR`, else the data folder). Only `GET`; `/manual` redirects to `/manual/`, a folder serves its `index.html`; names of `[A-Za-z0-9._-]`, at most three folders deep, no name starting with a dot; HTML, CSS, JS, SVG, PNG, JPEG, GIF, WebP, MP4, WebM, JSON and text only. Anything else, or a missing file, is `404` (plain text; for the index an HTML page saying how to copy the manual). `GET /api/v1/device` reports `manual: true` when `manual/index.html` is there |

The access point is off by default (`network.ap_enabled` is `false`) and is switched on from the
touchscreen or with `PUT /settings` (on the device also with `wifi on` / `wifi off` on the serial
console). The device accepts at most 2 Wi-Fi stations (a phone and one more): its radio is set up
for one phone, and switching the access point off gives its memory back. The simulator
accepts connections only while its simulated access point is enabled, and at most 12 at a time.

Content types:

- JSON responses are `application/json`. Errors are always JSON (section 4).
- Request bodies are JSON objects, except `POST /artworks` (the raw image file) and
  `POST /jobs/import` (the raw job file). An empty body is treated as `{}`.
- The router does not inspect the request `Content-Type`. On the device, however, the HTTP library
  consumes bodies sent as `application/x-www-form-urlencoded` or `multipart/...` itself; such a
  request is answered `415 unsupported` ("Send the body as application/json or
  application/octet-stream, not as a form"). Always send an explicit type such as
  `application/json` or `application/octet-stream` (curl `-d`/`--data-binary` default to the form
  type). The simulator accepts any type.
- Image previews (`/artworks/{id}/image`, `/thumb`, `/workspace/preview/before|after`) are
  `image/bmp`: uncompressed, palettized gray, rows bottom-up. The bit depth varies: an image that
  contains only pure black and white pixels is sent as 1 bit per pixel (2-entry palette) on every
  platform; any other image is 8 bits per pixel (256 gray levels) on the desktop simulator and
  4 bits per pixel (16 gray levels) on the device and on a simulator started with
  `--embedded-limits`. Read the depth from the BMP header.
- `/artworks/{id}/image` is read to fit the memory that is free on the device
  (REQ-CHAT-20261206-014, ADR-000229): the picture and its encoding share the
  largest free block less 1 KB, and not more than the free heap less 8 KB (16 KB
  while the Wi-Fi is on). The stored picture is sent when that holds it, else
  the same picture with fewer pixels in the same shape (use the BMP's own width
  and height, never the artwork's). With room for less than 48 x 48 the answer
  is `507`, its message ending with what the person at the page can do ("Try
  again in a moment. If it stays, switch the device off and on."). The
  simulator and the tools, which report no heap figures, always send the stored
  picture. A client should send its requests one after another, pictures
  and everything else alike: the device answers one at a time, and every
  answer is held in its memory until it is sent. The device's own page does
  (it opened with eight requests at once before, and the board answered the
  job list with `507`; REQ-CHAT-20261206-014): what the person asked for
  first, its own lists next, the thumbnails last (they are read from the
  memory card, whose buffers are then held for seconds). A `507` to a `GET`
  means "not at this moment": the page waits 0.8 s, then 1.6 s, and asks
  again before it shows the message; a command is never sent twice. The
  device can also run out of memory after it has begun to answer: the head,
  with a success status and the body's length, goes out with the first piece
  of the body, and when the buffer for a later piece cannot be had the web
  server closes the connection; when not even the first piece has one, the
  connection is closed with nothing sent. A client must take a body that
  ends before its announced length, or that is not JSON where JSON is
  promised, as a failed answer, not as an empty one. The device's page asks
  a `GET` again then as after a `507`, and shows a sentence about the
  device if that fails too (REQ-AUTO-20261208-001). While
  the workspace is `processing` the page loads nothing for itself, lists
  included (on the board the artwork list was refused then, and what a
  list takes before it is refused is taken from the picture being
  prepared): only what the person asks for and `GET /status` are sent, and
  the rest goes with the status that ends the processing. A client should
  do the same.
- Paths (`path.bin`) are `application/octet-stream`: one record per point, 4 bytes each,
  `x` then `y` as little-endian signed 16-bit integers in drawing units. The first point is `0,0`.
  `movements = points - 1`. A path and an exported job file (`/jobs/{id}/file`) are sent from storage as
  they are read, with a `Content-Length`; they are never assembled in memory on the device. If the
  workspace path is replaced by a new conversion while it is being downloaded, the rest of that
  download is zero bytes; fetch it again.
- Every API response carries `Cache-Control: no-store` and `X-Content-Type-Options: nosniff`.
- The simulator closes the connection after each response, requires `Content-Length` for a body,
  rejects headers over 8192 bytes with `431`, and drops idle HTTP connections after 15 s.

WebSocket `/ws`: on connect the server sends the current status document (section 6) at once (the
device with its next check, within 250 ms), then again whenever it changes, checked at most every 250 ms (device) or 200 ms (simulator). The device
keeps at most two sockets (the oldest beyond that are closed) and sends a new status only to a
client that has sent everything queued before; one that has fallen behind gets the latest status
when it catches up, so a client that stops reading never makes statuses pile up in memory. Commands
are not accepted over the socket; client text frames are ignored. The pushed document has no
`control.yours` field (that field exists only in `GET /status`).

Timestamps (`created`, `when`, `last_drawn`) are Unix seconds. Coordinates and lengths are drawing
units of the active machine profile.

## 2. Security model

The access point is open: no password, no encryption, no authentication. Anyone within radio range
can join it and use every endpoint in this document, including deleting artwork, changing settings,
restarting and factory-resetting the device (after taking control, which anyone can do). Traffic is plain HTTP and can be observed and modified
by others in range. The status document reports this as `network.secured: false`.

What the software does:

- Validates every request: methods, JSON types, value ranges, names, identifiers.
- Restricts path segments to `[A-Za-z0-9_-]` (1..48 characters), optionally with one inner dot
  (`path.bin`). Paths longer than 160 characters are refused. Identifiers are generated by the
  device; names are sanitized (control characters and slashes removed, 40 bytes maximum).
- Limits body sizes (section 7) and refuses larger bodies with `413`.
- Requires a control session (section 3) for motion commands, restart and factory reset, so only
  one controller moves the machine at a time. A control session is a coordination mechanism, not authentication: any client
  can pick a session id and any client can take control with `force`.
- Additionally requires a confirmation word in the body for restart and factory reset.
- Always accepts `POST /job/stop`, from anyone, with or without a session.
- Never lets the browser address a file path or a motor directly; all motion goes through the
  validated job and position checks on the device.

## 3. Control sessions

A browser identifies itself with the request header `X-SOT-Session: <id>`. The id is chosen by the
client: 1..48 characters of `[A-Za-z0-9_-]`. A missing or malformed header means "no session". Session ids live in their own namespace; the id `touch` is an ordinary browser session
and cannot impersonate the touchscreen.

| Method | Path | Body | Success | Errors |
|---|---|---|---|---|
| POST | `/control/acquire` | `{"force": bool}` optional, default `false` | `200 {"ok":true}` | `400` no valid session header or bad JSON; `409 busy` another controller is in control |
| POST | `/control/release` | none | `200 {"ok":true}` (also when the session was not the owner) | `400` no valid session header |

Other methods on `/control/...` return `404`.

Rules implemented by the application:

- There is at most one owner. Acquire succeeds when there is no owner, when the caller already is
  the owner, or when the owner has been idle for more than 15 s. The idle timer restarts on every
  acquire and on every accepted control-requiring request from the owner. Reading status does not
  restart it.
- Otherwise a second browser gets `409 busy` ("Another controller (a browser session | the
  touchscreen) is in control").
- `{"force": true}` takes control unconditionally, from another browser and from the touchscreen.
- Ownership does not expire on its own; the owner keeps it until someone else acquires or it
  releases.
- The touchscreen always wins: any motion command issued on the touchscreen takes control
  immediately, and the browser's next control-requiring request returns `403`.
- `status.control.owner` is `"none"`, `"touch"` or `"browser"`. `GET /status` adds
  `control.yours` (`true` when the request's session is the owner).

Endpoints that require the caller to own control (otherwise `403 forbidden`):
`POST /job/start`, `POST /job/pause`, `POST /job/resume`, `POST /manual/jog`,
`POST /manual/origin`, `DELETE /manual/origin`, `POST /manual/goto-origin`,
`POST /system/restart`, `POST /system/factory-reset`.

Everything else needs no session, including `POST /job/stop`, `POST /job/ready`,
`POST /job/clear`, job load/delete/import, artwork changes, `PUT /settings` and the other
`/system/...` calls.

## 4. Errors

Every error response is JSON:

```json
{"error": {"code": "not_found", "message": "No such artwork"}}
```

`message` is human-readable English and may change; branch on `code` and the HTTP status.

| `code` | HTTP | Meaning |
|---|---|---|
| `invalid_argument` | 400 | Malformed request, wrong type, value out of its allowed range, bad name or path |
| `corrupt` | 400 | Uploaded or stored data is damaged (image, job file, metadata) |
| `forbidden` | 403 | Caller does not own control; or attempt to overwrite/delete a built-in profile |
| `not_found` | 404 | Unknown route or resource |
| `invalid_argument` | 405 | Method not allowed for the resource (message "Method not allowed for this resource") |
| `invalid_state` | 409 | Operation not allowed in the current state |
| `busy` | 409 | Processing or motion in progress, or another controller is active |
| `cancelled` | 409 | Processing was cancelled (appears in `workspace.error`) |
| `too_large` | 413 | Body or image exceeds a limit |
| `unsupported` | 415 | Unknown image format, unsupported job/settings version, no motor hardware, no Wi-Fi, form-encoded body (device) |
| `out_of_range` | 422 | A movement or drawing would leave the travel limits |
| `storage_full` | 507 | No space, or a list is full |
| `out_of_memory` | 507 | Not enough memory to serve or receive the request |
| `io_error` | 500 | Storage read/write failure |

Request-level checks, in this order: path outside `/api/v1` -> `404`; method not one of the five ->
`405`; body over the limit for the route -> `413`; path over 160 characters -> `400`; invalid path
segment -> `400` ("Invalid path"); more than 5 segments or none -> `404`. A non-empty body that is
not a JSON object of at most 16384 bytes -> `400`.

Wrong-method behaviour is not uniform. `405` is returned for `/device`, `/status`, `/artworks`,
`/artworks/{id}`, `/workspace`, `GET /workspace/{anything}`, `/jobs`, `/jobs/import`, `/jobs/pattern`, `/jobs/{id}`,
`/job`, `/settings`, `/profiles`, `/diagnostics`, `/history`. All other route/method mismatches
return `404`. For `/artworks/{id}/...` and `/jobs/{id}/...` the id is looked up first, so an
unknown id returns `404` whatever the method.

The simulator transport itself may answer with plain text: `400` (malformed request line, URL
encoding or `Content-Length`), `431`, and `404`/`405` for non-API paths.

## 5. Endpoint reference

Paths are relative to `/api/v1`. "ws doc" means the workspace document (5.4), "job doc" the current
job document (5.6), "position doc" the position document (5.7).

### 5.1 Device information

`GET /device` -> `200`

| Field | Type | Notes |
|---|---|---|
| `name` | string | `"Sketch-O-Tron"` |
| `version` | string | Firmware version |
| `api` | string | `"v1"` |
| `hardware` | string | Hardware profile, e.g. `"Desktop simulator"` |
| `limits` | object | `max_upload_bytes`, `max_source_dim`, `max_source_pixels`, `max_working_width`, `max_normalized_dim`, `max_path_points`, `max_mark_points`, `max_job_bytes`, `max_artworks`, `max_jobs` (section 7) |
| `formats` | array | `["png","jpeg","bmp"]` |
| `manual` | bool | The user manual is on the content storage and served at `/manual/` (section 1) |

### 5.2 System status

`GET /status` -> `200` status document (section 6) plus `control.yours`.

### 5.3 Artwork

Artwork object:

| Field | Type | Notes |
|---|---|---|
| `id` | string | Generated, e.g. `art-0001` |
| `name` | string | 1..40 bytes |
| `created` | int | Unix seconds |
| `favorite` | bool | |
| `has_original`, `original_format` | bool, string | `"png"`, `"jpeg"`, `"bmp"`, `"svg"` or `""` when the original file was not kept |
| `vector` | bool | The artwork is an SVG line drawing: its original is the SVG (always kept), the algorithm `vector` draws its lines, and its stored image is those lines one pixel wide |
| `width`, `height` | int | Size of the stored (normalized grayscale) image |
| `processed` | bool | Conversion settings were saved with it |
| `algorithm`, `style` | string | Keys of the saved settings |
| `profile` | string | Name of the saved settings |
| `job_id` | string | Associated saved job or `""` |
| `drawn_count`, `last_drawn` | int | Completed drawings and time of the last one |

| Method | Path | Request | Success | Errors |
|---|---|---|---|---|
| GET | `/artworks` | Query `filter` = `all` (default), `recent` (newest 8), `favorites`, `drawn` | `200 {"artworks":[...]}`, newest first | `400` unknown filter |
| POST | `/artworks` | Body: the PNG, JPEG, BMP or SVG file (an SVG is recognised by its content). Every upload is saved with the Lines look as its conversion (`processed` true): an SVG with the `vector` algorithm, any other picture with `line_drawing` (ADR-000215). Query `name` (default `Upload`; sanitized) | `201` artwork object | `400 invalid_argument` empty body; `400 corrupt` damaged file or malformed SVG; `400 invalid_argument` an SVG without lines to draw or without a size (`viewBox`, or `width` and `height`); `413` file or pixel dimensions over the limits (the file limit, `max_upload_bytes`, applies to an SVG too: 64 KB on the device); `415` unknown format; `507` library full (64), storage full or out of memory (on the device a picture whose decode would not fit in the heap now is refused before decoding; the message gives what it needs and what is free) |
| GET | `/artworks/{id}` | | `200` artwork object plus `settings` (conversion settings object, 5.4) | `404` |
| PATCH | `/artworks/{id}` | `{"name": string, "favorite": bool}`, both optional | `200` artwork object | `400` wrong type or invalid name (nothing is changed); `404` |
| DELETE | `/artworks/{id}` | | `200 {"ok":true}`; saved jobs are kept | `404`; `409 busy` the artwork is being processed |
| GET | `/artworks/{id}/image` | | `200 image/bmp` the stored image; with fewer pixels, in the same shape, when the device's free memory does not hold the picture and its encoding together (see below) | `404`; `400 corrupt`; `507` with what to do |
| GET | `/artworks/{id}/thumb` | | `200 image/bmp`, 64x48 | as above |
| GET | `/artworks/{id}/original` | | `200` the uploaded file, streamed: `image/png`, `image/jpeg` or `image/bmp`; an SVG as `application/octet-stream`, so a browser never runs script it may carry from the device's address | `404` unknown id or original not kept |
| POST | `/artworks/{id}/duplicate` | `{"name": string}` optional (default `"<name> copy"`) | `201` artwork object of the copy (same saved settings; no original, except an SVG artwork's copy, which has its own copy of the SVG) | `400` invalid name; `404`; `507` |

Names: 1..40 bytes, no control characters, `/` or `\`, no leading or trailing space. `PATCH`
validates both fields before changing anything. The original file is stored only when enough free
space remains.

### 5.4 Conversion

Conversion settings object: `name` (string), `builtin` (bool) and one integer per parameter key
from the schema. Every parameter is an integer; booleans are accepted as 0/1 on input.

`GET /conversion/params` -> `200`

| Field | Content |
|---|---|
| `params` | Array of `{key, label, min, max, default, group, unit, choices?}` in table order |
| `algorithms` | Array of `{key, label}`; the array index is the value of the `algorithm` parameter |
| `styles` | Array of `{key, label}`; the array index is the value of the `style` parameter |
| `compatible` | Object: algorithm key -> array of style keys that can draw it |

`choices` (enumerations only) lists labels; the value of choice `i` is `min + i`. `group` says where
a parameter applies: `core`, `adjust`, `frame`, `plan` (always), or `alg:<keys>` / `style:<keys>`
clauses separated by `;` (applies when the current algorithm or style is listed). `unit` is a
display hint: `""`, `%`, `px`, `deg`, `x0.01`, `x0.1`, `x0.1px`.

| Key | Min | Max | Default | Group |
|---|---|---|---|---|
| `algorithm` | 0 | 8 | 1 | core |
| `style` | 0 | 5 | 0 | core |
| `connect` (0 shortest, 1 artistic) | 0 | 1 | 0 | plan |
| `quality` (0 maximum, 1 balanced, 2 fastest) | 0 | 2 | 1 | plan |
| `brightness`, `contrast` | -100 | 100 | 0 | adjust |
| `gamma` (x0.01) | 20 | 500 | 100 | adjust |
| `threshold` | 0 | 255 | 128 | adjust |
| `invert` | 0 | 1 | 0 | adjust |
| `crop_x`, `crop_y` (%) | 0 | 90 | 0 | frame |
| `crop_w`, `crop_h` (%) | 10 | 100 | 100 | frame |
| `rotation` (quarter turns) | 0 | 3 | 0 | frame |
| `scale` (%) | 25 | 200 | 100 | frame |
| `detail` | 1 | 10 | 5 | frame |
| `dither_strength` (%) | 0 | 100 | 100 | alg:floyd |
| `bayer_size` (2x2, 4x4, 8x8) | 0 | 2 | 1 | alg:bayer |
| `bayer_spread` (%) | 10 | 100 | 100 | alg:bayer |
| `halftone_spacing` (px) | 3 | 24 | 6 | alg:halftone |
| `halftone_dot` (%) | 20 | 150 | 100 | alg:halftone |
| `halftone_pattern` (square, diagonal, lines) | 0 | 2 | 1 | alg:halftone |
| `stipple_density` (%) | 1 | 100 | 40 | alg:stipple |
| `stipple_spacing` (px) | 1 | 12 | 2 | alg:stipple |
| `stipple_distribution` (tonal, even) | 0 | 1 | 0 | alg:stipple |
| `seed` | 1 | 9999 | 1 | alg:stipple;style:sketch,connected |
| `edge_threshold` | 5 | 250 | 24 | alg:contour;style:sketch,outline_shade |
| `edge_blur` | 0 | 4 | 1 | alg:contour;style:sketch,outline_shade |
| `contour_simplify` (x0.1px) | 0 | 50 | 8 | style:outline,sketch,outline_shade |
| `contour_min_length` (px) | 2 | 60 | 6 | style:outline,sketch,outline_shade |
| `raster_direction` (horizontal, vertical) | 0 | 1 | 0 | style:raster |
| `raster_spacing` (px) | 1 | 12 | 3 | style:raster |
| `raster_amplitude` (%) | 10 | 100 | 80 | style:raster |
| `hatch_layers` | 1 | 4 | 2 | style:crosshatch,outline_shade |
| `hatch_angle` (deg) | 0 | 179 | 45 | style:crosshatch,outline_shade |
| `hatch_spacing` (px) | 2 | 24 | 5 | style:crosshatch,outline_shade |
| `hatch_adaptive` | 0 | 1 | 1 | style:crosshatch,outline_shade |
| `hatch_tone` (%) | 10 | 90 | 50 | style:crosshatch,outline_shade |
| `sketch_passes` | 1 | 4 | 2 | style:sketch |
| `sketch_irregularity` (%) | 0 | 100 | 40 | style:sketch |
| `outline_density`, `shading_density` (%) | 0 | 100 | 70, 40 | style:outline_shade,sketch |
| `simplify` (x0.1) | 0 | 50 | 5 | plan |

`outline_density` = 0 disables outlines in both styles that use it (`sketch`, `outline_shade`).

Algorithms (value, key) and the styles that can draw them:

| Value | Algorithm key | Compatible style keys |
|---|---|---|
| 0 | `threshold` | `raster`, `connected`, `outline` |
| 1 | `floyd` | `raster`, `connected` |
| 2 | `bayer` | `raster`, `connected` |
| 3 | `halftone` | `raster`, `connected` |
| 4 | `stipple` | `connected` |
| 5 | `contour` | `outline`, `sketch`, `outline_shade` |
| 6 | `grayscale` | `raster`, `crosshatch`, `sketch`, `outline_shade` |
| 7 | `vector` | `outline` (the SVG's own lines; only for an artwork with `vector` true, otherwise processing fails with `400 invalid_argument`) |
| 8 | `line_drawing` | `outline` (the line drawing made on the device from the picture, ADR-000215: centre lines and hatched tones from the framed picture at 160 px, routed into one line; any artwork) |

`vector` uses only the `plan` parameters. `line_drawing` uses the `frame` parameters except `detail`, the
`adjust` parameters except `threshold`, and the `plan` parameters (`simplify` is kept the same in drawing units
at every tier); its resolution follows the device's free memory, not `detail` (`note`, below). The `group`
field of the schema does not express these two exceptions; the browser and the touchscreen apply them
(`paramApplies` in `core/image/settings.cpp`).

Style values: 0 `raster`, 1 `connected`, 2 `outline`, 3 `crosshatch`, 4 `sketch`,
5 `outline_shade`. An incompatible pair is rejected with `400`.

Profiles:

| Method | Path | Request | Success | Errors |
|---|---|---|---|---|
| GET | `/profiles` | | `200 {"profiles":[...]}`: the 10 built-ins (`builtin: true`), then user profiles | |
| POST | `/profiles` | Conversion settings object. Missing parameters take the table defaults (not the workspace values); missing `name` becomes `Custom`; unknown keys and `builtin` are ignored | `201` stored settings object. An existing user profile of the same name is replaced | `400` invalid name, type, range or incompatible pair; `403` name of a built-in; `507` 24 user profiles already stored |

Built-in profile names: `Lines` (the line drawing, `line_drawing` / `outline`; the default conversion profile
since settings version 2), `Photograph`, `Portrait`, `Landscape`, `High Contrast`, `Fine Detail`,
`Line Art`, `Logo`, `Halftone Portrait`, `Crosshatched Sketch`. User profiles are deleted with
`POST /system/delete-profile` (5.11).

Workspace: the single conversion being worked on, shared by the touchscreen and all browsers.

`GET /workspace` -> `200` ws doc:

| Field | Type | Notes |
|---|---|---|
| `artwork_id` | string | `""` when nothing is selected |
| `settings` | object | Working conversion settings |
| `has_conversion`, `has_path` | bool | Previews / path available. A path can be there without the previews: after a conversion of a picture's own SVG lines on a device whose memory had no room for the picture behind the lines (`note` says "Memory is low: the picture behind the lines is not shown."), and when the previews had to be given up for memory |
| `revision` | int | Increases whenever the previews change |
| `saved_job_id` | string | Set once the current path is stored as a job |
| `note` | string | Always present. Human-readable text when the device reduced the last conversion on its own, else `""` (see below) |
| `processing`, `percent` | bool, int | Background processing state |
| `error` | object | `{code, message}` of the last processing run of this workspace; present only when it failed or was cancelled. It goes with the workspace: selecting another artwork, deleting the selected one or loading a job clears it (before REQ-CHAT-20261206-014 it stayed until the next run and was shown for an artwork that had not been tried) |
| `image_width`, `image_height`, `convert_ms` | int, int, number | Only when `has_conversion` |
| `path` | object | Only when `has_path`: `width`, `height` (drawing area), `points`, `movements`, `length`, `connector_length`, `direction_changes`, `strokes`, `estimated_seconds`, `path_ms` |

| Method | Path | Request | Success | Errors |
|---|---|---|---|---|
| POST | `/workspace/select` | `{"artwork_id": string}` | `200` ws doc. Selecting another artwork resets the workspace and loads that artwork's saved settings, or the default profile | `400` missing or malformed id; `404`; `409 busy` |
| PUT | `/workspace/settings` | Any subset of the settings object; merged over the current working settings. A non-empty body without `name` sets `name` to `Custom` | `200` ws doc. A change discards the conversion, the path and `saved_job_id` | `400` type, range, name or incompatible pair; `409 busy` |
| POST | `/workspace/profile` | `{"name": string}` | `200` ws doc with the profile applied | `400`; `404` no such profile; `409 busy` |
| POST | `/workspace/convert` | `{"path": bool}` optional, default `false`. `true` also generates the drawing path, statistics and time estimate | `202` ws doc | `400` `path` not a bool; `409 invalid_state` no artwork selected, drawing in progress, fault, invalid machine settings; `409 busy` already processing; `404`/`400 corrupt`/`507` stored image unusable; `507` the conversion's task cannot be started for want of memory ("Not enough memory to start preparing the picture." and what to do; until REQ-CHAT-20261206-014 this was `409 busy`) |
| POST | `/workspace/cancel` | none | `200` ws doc (always; cancellation is asynchronous) | |
| POST | `/workspace/save` | none | `200` ws doc; stores the working settings with the artwork | `409 invalid_state` no artwork selected; `404`; `400` |
| GET | `/workspace/preview/before` | | `200 image/bmp` framed and adjusted image (on the device read back from the internal store, where a conversion leaves its images, ADR-000218) | `404` no conversion; `409 busy` while processing |
| GET | `/workspace/preview/after` | | `200 image/bmp` converted image | as above |
| GET | `/workspace/preview/path.bin` | | `200` binary path (section 1) | `404` no path; `409 busy` |

Conversion runs in the background on the device: `202` is returned with `processing: true`; watch
`status.workspace.processing` / `percent`, then read `GET /workspace`. A failure is reported in
`error` (and as a status notice), not as an HTTP error. A conversion that ends for want of memory
has `error.code` `out_of_memory`; where the device knows what the person can do, the message ends
with it: "Not enough memory to load the image. Try again in a moment. If it stays, switch the
device off and on." when the picture has no room, and for a picture's own SVG lines, which have
no detail to lower, "Not enough memory to plan this drawing. The Wi-Fi takes part of it: prepare
the picture at the device with the Wi-Fi off, or switch the device off and on." (without the
Wi-Fi: "... Switch the device off and on, then try again."), whether an allocation was refused or
the lines could not be joined in the memory left (ADR-000229). When the platform runs processing inline
(simulator without background processing, tests) the `202` response already contains the result. Starting a conversion discards the previous previews
and clears the current job; with `path: true` a successful run leaves the job state `prepared`,
with `path: false` it leaves it `empty`.

`note` is cleared when a conversion starts and set in three cases. (1) Low memory: on builds with a
low-memory threshold (the device: 112640 bytes of free heap, in practice whenever the Wi-Fi access
point is running) the run is limited to a 128 px wide working image and 5000 path points, and the
note reads like "Memory is low while Wi-Fi is on: converted at reduced size (128 px wide, at most
5000 movements)." (2) Otherwise, when the `detail` level asks for a working image wider than
`max_working_width` (width = 40 + 24 x detail), the note says the detail level was limited to that
width. (3) The line drawing (`line_drawing`) chooses its tier, 1 (finest) to 5, from the work
memory free when it starts; (1) and (2) do not apply to it. Below tier 1 the note says so, for
example "Less detail: the free memory (24 KB) allowed line drawing tier 3 of 5 (0.75 px per unit)."
When not even tier 5 fits, the conversion fails with `out_of_memory`. The wording may change; treat
it as display text.

### 5.5 Jobs

Job summary object: `id`, `name`, `artwork_id`, `created`, `width`, `height`, `point_count`,
`movements`, `path_length`, `estimated_seconds`, `algorithm`, `style` (keys), `bytes` (file size).

| Method | Path | Request | Success | Errors |
|---|---|---|---|---|
| GET | `/jobs` | | `200 {"jobs":[...]}` | |
| POST | `/jobs` | `{"name": string}` optional (default: artwork name) | `201` job summary. Saves the workspace path, validated against the machine, and stores the settings with the artwork. If the path is already saved, the existing job is returned (still `201`, `name` ignored) | `400` invalid name; `409 invalid_state` no path or invalid machine settings; `409 busy`; `422` exceeds travel limits; `413` over `max_job_bytes`; `507` 64 jobs or storage full |
| GET | `/jobs/{id}` | | `200` job header (below) plus `bytes` | `404`; `400 corrupt`; `415` |
| GET | `/jobs/{id}/path.bin` | | `200` binary path | `404`; `400 corrupt`; `415`; `422` |
| GET | `/jobs/{id}/file` | | `200 application/octet-stream`, the job file (starts with `SOTJ`) | `404` |
| POST | `/jobs/import` | Body: a job file as exported by `/file` | `201` job summary. A stored job with the same id is replaced. The imported job is not linked to a local artwork (`job_id` of artworks is set only for jobs saved on the device) | `400 corrupt` (not a `SOTJ` file: "Not a Sketch-O-Tron job file"; checksum mismatch; malformed or trailing path data); `409 invalid_state` a drawing is in progress; `413`; `415` unknown format version or coordinate system; `422` a point outside the job's drawing area; `507` |
| POST | `/jobs/pattern` | `{"pattern": "aspect"\|"repeat"\|"speed"}` plus optional `step` (aspect: ratio step between circles, 0.005..0.2, default 0.05), `rounds` (repeat: 1..10, default 3), `slot` and `slots` (speed: the shape, 0..slots-1, of a row of 1..8, default 0 of 5), `size` (circle diameter, star radius or square side in units; default from the area) | `201` job summary. Machine tests (SOT-MOT-009, `core/drawing/test_patterns.h`): stores the pattern for the current drawing area within the travel limits, laid out inside the machine's `margin` (its corner mark at the margin's inner corner, reached by one diagonal from the origin and left the same way), as the job `test-aspect`, `test-repeat` or `test-speed-<slot+1>`, replacing an earlier one; it starts and ends at the origin with the same corner mark and draws at the Fastest quality, so the default speed is its cruise speed. Load and start it like any job. No control needed | `400` unknown pattern, wrong type, option out of range; `409 invalid_state` drawing in progress or invalid machine settings; `409 busy` processing; `422` drawing area too small for the pattern; `507` |
| POST | `/jobs/{id}/validate` | none | `200 {"valid": bool}` plus `code` and `message` when invalid. Checks checksum, every point and the current machine's travel limits | `404` |
| POST | `/jobs/{id}/load` | none | `200` job doc; the job becomes the current job (state `prepared`) | `404`; `409 busy` processing; `409 invalid_state` drawing in progress; `400 corrupt`; `415`; `422` |
| DELETE | `/jobs/{id}` | | `200 {"ok":true}` | `404`; `409 invalid_state` the job is being drawn |

`import` is a reserved word in the id position. Job header fields: `format_version` (1), `id`,
`name`, `created`, `artwork_id`, `algorithm`, `style`, `settings` (conversion settings object,
`builtin` always `false`), `width`, `height`, `coordinates`, `point_count`, `movements`,
`path_length`, `direction_changes`, `estimated_seconds`, `validated`.

### 5.6 Job execution

`GET /job` -> `200` job doc:

| Field | Type | Notes |
|---|---|---|
| `state` | string | `empty`, `importing`, `processing`, `prepared`, `ready`, `running`, `paused`, `completed`, `stopped`, `fault`, `interrupted` |
| `id`, `name`, `artwork_id` | string | `""` when no job is loaded |
| `width`, `height`, `movements`, `estimated_seconds`, `algorithm`, `style`, `quality` | | Only when `id` is not empty |
| `progress` | object | `percent`, `done`, `total` (movements), `elapsed_seconds`, `remaining_seconds`, `speed` (units/s) |
| `can_start` | bool | All start conditions hold now |
| `blocker` | string | Reason when `can_start` is false, else `""` |

Start conditions (`can_start`, `/job/ready`, `/job/start`): no fault; state `prepared` or `ready`;
the job is stored; machine settings valid; motor hardware configured; motion initialized; position
valid (origin set); machine idle; stylus at the origin (within 0.75 units); drawing within the
travel limits. `start` also re-validates every movement against the machine, including the safe
zone of its `margin` (`422`, "Job movement i enters the safe zone at the edges").

All operations are `POST /job/{op}`, ignore the body and return `200` job doc on success.

| Op | Control | Behaviour | Errors |
|---|---|---|---|
| `ready` | no | Saves an unsaved prepared path as a job if needed, checks the start conditions, moves to `ready`. The device drops back to `prepared` when a condition stops holding | `409 invalid_state`/`busy`; `415` no motor hardware; `422` |
| `start` | yes | Performs `ready`, re-validates the whole job file, starts drawing (`running`) | `403`; as `ready`; `404` job file missing; `400 corrupt` |
| `pause` | yes | `paused`; no-op when already paused | `403`; `409` not running |
| `resume` | yes | `running` | `403`; `409` not paused or position no longer valid |
| `stop` | no | Always `200`. Stops a drawing (`stopped`, not resumable) or any manual movement, a shape included (its `result` becomes `stopped`; it is never continued); no-op otherwise | |
| `clear` | no | Unloads the current job (`empty`) | `409` drawing in progress or processing |

A drawing continues when the browser disconnects or the access point is switched off. After
`completed`, `stopped`, `interrupted` or `fault` the job must be loaded or prepared again.

### 5.7 Manual control and position

`GET /position` -> `200` position doc:

| Field | Type | Notes |
|---|---|---|
| `valid` | bool | A drawing origin is set and trusted |
| `origin_set` | bool | |
| `reason` | string | Why the position is invalid; `""` when valid |
| `source` | string | Where the origin comes from: `"set"` (set by hand, here), `"restored"` (restored at start-up from the position saved at the last clean stop, SOT-POS-003; until the origin is set again), `"none"` (no origin) |
| `physical` | object | `{x, y}` motor step counters (since start-up; never rewritten) |
| `logical` | object or null | `{x, y}` in drawing units; `null` when `valid` is false |
| `at_origin` | bool | |
| `travel` | object | `min_x`, `max_x`, `min_y`, `max_y` (drawing units) |

All calls below require control and return `200` position doc.

| Method | Path | Body | Errors |
|---|---|---|---|
| POST | `/manual/jog` | `{"dx": number, "dy": number, "speed": int}`. `dx`, `dy` in drawing units, each within +-2000, not both 0. `speed` optional, percent of maximum speed, 5..100, default 50 | `400` types, distance or speed; `403`; `409 invalid_state` drawing in progress, fault, motion not initialized; `409 busy` still moving; `415` no motor hardware; `422` target outside the travel limits |
| POST | `/manual/origin` | none | `403`; `409`; `415`. Sets the current position as the drawing origin |
| DELETE | `/manual/origin` | none | `403`; `409` drawing in progress. Clears the origin; the position becomes invalid |
| POST | `/manual/goto-origin` | none | `403`; `409 invalid_state` no origin, `409 busy`; `415`. Home: a plain move to the origin, also a restored one; it never continues a job. Nothing is queued when the stylus is already there |

The response is sent when the move is queued, not when it finishes; follow `status.motion.state`.
Without an origin a jog is not checked against the travel limits (this is how the start position
is reached). The position is saved on the internal store after a clean stop and restored at the
next start when that is safe (SOT-POS-003, ADR-000217; `docs/ARCHITECTURE.md`, state and safety
model): after a restart `source` is then `"restored"` and Home is enough to be ready to draw. The body is parsed and `dx`/`dy`/`speed` types are checked before the control check,
so a malformed jog returns `400` even without control. Use `POST /job/stop` to stop a jog.

#### Shapes around the stylus

A circle, square, triangle, star or heart drawn centred on the stylus (SOT-UI-005, ADR-000223).
The stylus cannot lift, so the path does three things:

1. It goes straight from the centre to the outline's nearest point. This
   is the radius line, the only line over blank paper.
2. It goes once around the closed outline.
3. It comes back over the radius line to the centre, where the stylus ends.

A shape is one continuous movement at the drawing speed of `drawing.quality`. No job or history
is written, and the loaded job is not changed.

`GET /manual/shape` -> `200` shape doc (no control needed):

| Field | Type | Notes |
|---|---|---|
| `active` | bool | A shape is being drawn now |
| `result` | string | `""` (none since start-up), `drawing`, `completed`, `stopped` (Stop, a released arrow, a motion stop or a lost position), `fault` |
| `shape` | string or null | `circle`, `square`, `triangle`, `star`, `heart`; `null` when `result` is `""` (the fields up to `estimated_seconds` are then absent) |
| `size_mm`, `size_units` | number | The shape's width, in millimetres and drawing units (`size_mm / mm_per_unit`) |
| `movements`, `done`, `percent` | int | Movements of the path (the outline's chords, plus the radius line out and back), finished ones, percent |
| `radius_line_units` | number | The radius line's length: the blank paper crossed, out and back over the same line. Per unit of size: circle and square 0.5, triangle 0.289, star 0.201, heart 0.236 |
| `length_units`, `estimated_seconds` | number | The whole path (the outline plus twice the radius line) and its estimated time |
| `mm_per_unit` | number | `machine.mm_per_unit` |
| `largest_mm` | object or null | For each shape name, the largest whole size in millimetres that fits around the stylus now (0: none); `null` without a valid position |

`POST /manual/shape` requires control. The body is `{"shape": string, "size_mm": number}`:
`shape` is one of the names above, and `size_mm` is the width in millimetres, 1..1000. It
returns `200` with the shape doc once the movement is queued; follow `active` and `percent`.
Every point of the path, the radius line included, must lie inside the safe zone of the
machine's `margin` and the travel limits. Otherwise the shape is refused before any step. It is
never clipped.

Errors:

* `400` — `shape` unknown or missing, `size_mm` missing, not a number or out of range.
* `403` — no control.
* `409 invalid_state` — the position is not valid (no origin), a drawing is active, or there is a fault.
* `409 busy` — the machine is moving or another shape is being drawn.
* `415` — no motor hardware.
* `422 out_of_range` — the shape does not fit here. The message names the largest size that
  fits around this point ("A 60 mm circle does not fit here: the largest that fits around this
  point is 40 mm …"), or says that no shape of that kind fits.

While a shape is being drawn the following are refused:

* jogs and Home (`409`);
* setting or clearing the origin (`409`);
* changes to `machine` or `motion` settings (`409`);
* `/job/ready` and `/job/start` (`409`).

`POST /job/stop` ends the shape for good. The saved position is marked as moving while it draws,
so a power cut leaves the position invalid.

### 5.8 Settings

`GET /settings` -> `200` settings object plus `machine_profiles` (array of `{name, driver}`).

`PUT /settings` -> `200` settings object (without `machine_profiles`). Partial update: only the
keys present inside the sections present are changed; unknown keys are ignored; if any value is
invalid nothing changes.

| Section | Key | Type | Valid values |
|---|---|---|---|
| (top) | `version` | int | 1 or 2 if sent (`415` otherwise); the device writes 2. Version 2 (ADR-000215): conversion settings may name `line_drawing`, and the default of `drawing.profile` is `Lines`. A stored version 1 file whose `drawing.profile` is version 1's default, `Photograph`, loads with `Lines`; any other profile is kept |
| `system` | `first_run_done` | bool | |
| | `kiosk` | bool | `true` (default): the touchscreen starts in the simple mode; `false`: in full mode. A stored file without the key loads with `true` |
| `machine` | `name` | string | Valid name (1..40 bytes) |
| | `driver` | string | `none`, `simulated` or `mcp23017` (V3: A4988 drivers through the MCP23017; motion is unavailable on a platform without it) |
| | `draw_width`, `draw_height` | int | 50..20000 |
| | `margin` | int | Drawing units kept clear at each edge of the drawing area: a safe zone the stylus does not enter while drawing, so it does not scrape the screen's edges. A converted picture and the machine tests are laid out inside it, and a job that enters it is refused when it is saved or started (`docs/DRAWING_JOB_FORMAT.md`, rule 14); only the path's first movement (from the origin, the area's top-left corner) and a last return to the origin cross it. 0..(min(`draw_width`, `draw_height`) - 50) / 2; default 0, and a stored file without the key loads with 0. Jobs keep declaring the whole drawing area. On the touchscreen: Settings, Machine, *Edge safe zone* (4 units per press) |
| | `travel_min_x`, `travel_min_y` | int | -20000..0 |
| | `travel_max_x`, `travel_max_y` | int | Greater than the minimum, up to 20000 |
| | `invert_x`, `invert_y` | bool | |
| | `steps_per_unit_x`, `steps_per_unit_y` | number | 0.05..1000 |
| | `swap_xy` | bool | `true`: motor X drives the drawing's Y axis and motor Y its X axis (how the machine is assembled). `invert_*` and `steps_per_unit_*` stay per drawing axis. Default `false`; a stored file without the key loads with `false`. Not shown on the touchscreen |
| | `calibrated` | bool | |
| | `mm_per_unit` | number | Millimetres per drawing unit, 0.01..10, default 0.25 (an estimate until measured). Converts sizes given in millimetres (shapes, section 5.7) into drawing units. It is not part of the coordinate frame: changing it never invalidates the position. A stored file without the key loads with 0.25. To calibrate, draw a 40 mm circle, measure its width, and multiply the value by the width over 40. On the touchscreen: Settings, Machine, *Millimetres per unit* (0.005 per press) |
| `motion` | `max_speed` | number | 5..2000 units/s |
| | `default_speed` | number | 5..`max_speed` |
| | `acceleration`, `deceleration` | number | 10..20000 units/s2 |
| | `smoothing` | int | 0..100 |
| | `hold_motors_when_idle` | bool | |
| `drawing` | `profile` | string | Valid name (existence is not checked). Default `Lines` |
| | `quality` | int | 0..2 |
| `display` | `brightness` | int | 5..100 |
| | `timeout_seconds` | int | 0 (never) or 15..3600 |
| | `theme` | int | 0 |
| | `touch_calibrated` | bool | `false`: the board's built-in touch calibration is used |
| | `touch_x_min`, `touch_x_max`, `touch_y_min`, `touch_y_max` | int | Raw controller values at the screen edges; with `touch_calibrated`, each range must span at least 500 |
| | `touch_swap_xy`, `touch_invert_x`, `touch_invert_y` | bool | Written by the calibration on the touchscreen (Settings, Display) |
| `network` | `ap_enabled` | bool | |
| | `ssid` | string | 1..32 printable ASCII characters |

Errors: `400` wrong type, section not an object, or value out of range; `415` unsupported
`version`, or `ap_enabled: true` on a platform without Wi-Fi; `409 invalid_state` a `machine` or
`motion` value changes while a drawing is active or the machine is moving; `500` storage failure.
Changing `network` restarts or stops the access point, which disconnects the caller. A machine
change returns a `ready` job to `prepared`.

### 5.9 Diagnostics

`GET /diagnostics` -> `200` diagnostics document (section 6). It is made to fit the device's largest free block (`log_left_out`), so that it is
answered when memory is short; `507` only when not even the document without its log has room.

### 5.10 History

`GET /history` -> `200 {"history":[...]}`, newest first, at most 30 entries:
`job_id`, `job_name`, `result` (`completed`, `stopped`, `fault`, `interrupted`), `when`,
`seconds` (drawing time), `percent`.

### 5.11 System

All are `POST /system/{op}`; other methods return `404`. The body, when present, must be a JSON
object (`400` otherwise). `restart` and `factory-reset` require the control session (section 3);
the control check comes before the confirmation check.

| Op | Body | Success | Errors |
|---|---|---|---|
| `clear-fault` | none | `200 {"ok":true}` | `409 invalid_state` drawing in progress, no fault to clear ("There is no fault to clear"), or the fault cannot be cleared |
| `clear-temp` | none | `200 {"removed": int}` scratch files removed | |
| `delete-profile` | `{"name": string}` | `200 {"ok":true}` | `400` missing name; `403` built-in profile; `404` no such profile |
| `restart` | `{"confirm": "RESTART"}` | `200 {"ok":true}`; the device then restarts | `403` caller does not own control; `400` confirmation missing or wrong; `409 invalid_state` drawing in progress |
| `factory-reset` | `{"confirm": "RESET"}` | `200 {"ok":true}`; erases all artwork, jobs, history, user profiles and settings, and stops the access point | `403` caller does not own control; `400`; `409 invalid_state` drawing or movement in progress; `409 busy` processing |

### 5.12 Examples

The device address is used; for the simulator replace it with `http://127.0.0.1:8080`.

```sh
# Upload an image (explicit content type, see section 1)
curl -X POST -H "Content-Type: image/png" --data-binary @photo.png \
  "http://192.168.4.1/api/v1/artworks?name=Holiday"
# -> 201 {"id":"art-0004","name":"Holiday","original_format":"png",...}

# Select it and convert with path generation
curl -X POST -H "Content-Type: application/json" -d '{"artwork_id":"art-0004"}' \
  http://192.168.4.1/api/v1/workspace/select
curl -X POST -H "Content-Type: application/json" -d '{"path":true}' \
  http://192.168.4.1/api/v1/workspace/convert
# -> 202; poll GET /status until workspace.processing is false, then:
curl -o path.bin http://192.168.4.1/api/v1/workspace/preview/path.bin

# Save the prepared path as a job
curl -X POST -H "Content-Type: application/json" -d '{"name":"Web job"}' \
  http://192.168.4.1/api/v1/jobs
# -> 201 {"id":"job-0001","name":"Web job","movements":...}

# Acquire control, set the origin at the current stylus position, start
S="X-SOT-Session: s4k2j9x1ab"
curl -X POST -H "$S" http://192.168.4.1/api/v1/control/acquire
curl -X POST -H "$S" http://192.168.4.1/api/v1/manual/origin
curl -X POST -H "$S" http://192.168.4.1/api/v1/job/start
# -> 200 {"state":"running",...}; 403 without control; 409 when a start condition fails

# Stop (no session needed)
curl -X POST http://192.168.4.1/api/v1/job/stop
```

## 6. Status and diagnostics documents

### 6.1 Status document

Returned by `GET /status` and pushed over `/ws`.

| Key | Fields |
|---|---|
| `revision` | int; increases whenever something observable changed |
| `device` | `name`, `version`, `hardware` |
| `job` | The job doc (5.6) |
| `position` | The position doc (5.7). `logical` is `null` when the position is invalid |
| `motion` | `state` (`uninitialized`, `idle`, `running`, `pausing`, `paused`, `stopping`, `fault`), `driver` (driver name or `none`), `simulated` (bool), `available` (bool: not uninitialized and not in fault), `fault` (message or `""`), `calibrated` (bool) |
| `machine` | `name`, `draw_width`, `draw_height` |
| `workspace` | `artwork_id`, `has_conversion`, `has_path`, `revision`, `processing`, `percent` |
| `network` | `supported`, `active`, `ssid`, `address`, `clients`, `secured` (always `false`), `page` (bool: the access point is on **and** the web server is listening, so the browser page answers at `address`; `false` while the access point is off or the server's start is still being tried again, SOT-NET-006. A client that reads this over HTTP or the WebSocket sees `true`; the touchscreen and the serial console read the same field) |
| `storage` | `total`, `used`, `free` (bytes), `artworks`, `jobs` (counts), `medium`: `"card"` when artwork and jobs are on a memory card found at start-up, else `"internal"`. The sizes are those of that store |
| `control` | `owner` (`none`, `touch`, `browser`); `yours` (bool) in `GET /status` only |
| `power` | `available` (bool). Only when `available` is true: `battery_present`, `charging`, `external_power`, `low_battery`, and `battery_percent` when it is known. Without power-monitoring hardware the object is just `{"available": false}` |
| `notice` | `seq` (changes with every new notice), `level` (`debug`, `info`, `warn`, `error`), `text` |

### 6.2 Diagnostics document

| Key | Fields |
|---|---|
| `firmware_version`, `hardware_profile` | strings |
| `uptime_ms` | int |
| `memory` | `available` (bool); only when true: `free_heap`, `min_free_heap`, `largest_block` (bytes; what `malloc` can use, `min_free_heap` the lowest reading since start: the device reads the heap period by period (`runtime.conversion_stages`, and the time between two conversions), and a period's reading adds up every heap region's own lowest point in it, so it is never above, and can be below, the least that was free at one moment) |
| `storage` | `total`, `used`, `free`, `artworks`, `jobs`, `medium` (`card` / `internal`), `kind` of the store in use (e.g. `LittleFS`, `microSD (FAT)`), `internal_kind` (the internal store, which always holds the settings) |
| `wifi` | `supported`, `active`, `ssid`, `address`, `clients`, `page` (as `network.page` of the status document) |
| `active_job`, `job_state` | Current job id (`""` if none) and state |
| `position_valid`, `position_reason` | bool, string |
| `position_source` | `"set"`, `"restored"` or `"none"` (as `source` in the position doc) |
| `position_saved` | What the internal store holds (`/cfg/position`, SOT-POS-003): `"idle"` (a rest record, restored at the next start), `"moving"` (a movement started after it; never restored) or `"none"` |
| `position_writes` | int: writes (and removals) of the saved position since start-up; only on movement starts and stops, never per step |
| `motion` | `state`, `driver`, `driver_state` (`not_present`, `uninitialized`, `disabled`, `enabled`, `fault`), `steps_executed`, `queue_depth`, `queue_capacity` (32), `queue_low_water` (the fewest moves queued behind a starting one during the current or last run, Idle to Idle, counting only starts after which more moves still arrived, so the final drain does not count; `null` before any run), `queue_runs` (runs since start), `queue_near_underruns` (starts with nothing queued behind them that more moves then followed: the motion was already planned to slow down), `fault` |
| `runtime` | The platform's run-time figures (REQ-CHAT-20261205-018 step 2.1). `available` (bool; `false` in the simulator, which measures none of them); only when true: `internal` (`free_heap`, `min_free_heap`, `largest_block` of internal RAM), `failed_allocations` and `last_failed_size` (bytes) since start, `failed_allocations_by_size` (the same count by request size: `under_256`, `under_1k`, `under_4k`, `under_16k`, `16k_and_more`), `failed_allocation_log` (the last twelve, oldest first: `seq` its number since start, `time_ms` since start, `size`, `free_heap` at that moment, `largest_block` or `null` where it was not read for that one, `task`, `callers`: up to five return addresses above the allocator as `"0x..."`, to decode with the toolchain's `addr2line` against the same build's `firmware.elf`), `tasks` (every task: `name`, `priority`, `core` or `null` when not pinned, `stack_free_min`: bytes of its stack never used), `process_task` (the conversion task, which ends with each conversion: `runs`, `stack_free_min` lowest over the runs or `null` before the first), `conversion_stages` (the last conversion's periods in order, at most 16: `stage` is `before` (the time since the conversion before it ended, or since start-up), then the task's own `start`/`arena`/`read`, the pipeline's `frame`/`convert`/`strokes`/`plan`/`estimate`/`done`, and `store`; a conversion made once more is listed alone, as `before`/`again`/...; `min_free_heap` the period's reading as under `memory`, `largest_block_at_end`) |
| `error_count`, `warning_count` | ints |
| `settings_problem` | string; `""` when the stored settings loaded cleanly |
| `storage_problems` | array of strings (damaged entries found at start-up) |
| `log_left_out` | int: how many of the 40 most recent log entries are missing from `log`, the oldest first. `0` unless the device's largest free block could not hold the whole document; then the document is made to fit it by leaving log entries out, and everything else is complete (REQ-CHAT-20261206-014). Always `0` in the simulator |
| `log` | Up to 40 most recent entries, oldest first: `seq`, `time_ms`, `level`, `tag`, `message` |

## 7. Resource limits

`GET /device` reports the limits of the running build. The simulator uses the desktop values unless
started with `--embedded-limits`.

| Limit | `/device` field | Desktop | Embedded (ESP32) |
|---|---|---|---|
| Image upload body | `max_upload_bytes` | 16 MiB (16777216) | 64 KiB (65536) |
| Source image side | `max_source_dim` | 8192 px | 160 px (the stored size: a larger source only costs memory) |
| Source image pixels | `max_source_pixels` | 40000000 | 25600 (160x160) |
| Stored image long side | `max_normalized_dim` | 320 px | 160 px |
| Working image width | `max_working_width` | 280 px | 160 px |
| Path points | `max_path_points` | 400000 | 4000000 (the job format's bound; in practice free storage, see below) |
| Upper bound of stipple points (on the device the free memory is reached first; a reduction is reported in the workspace `note`) | `max_mark_points` | 400000 | 20000 |
| Job import body | `max_job_bytes` | 2 MiB (2097152) | 48 KiB (49152) |
| Artworks | `max_artworks` | 64 | 64 |
| Jobs | `max_jobs` | 64 | 64 |
| Preview BMP depth (non black/white images) | (not reported) | 8 bit | 4 bit |
| Low-memory threshold (free heap) | (not reported) | none | 110 KiB (112640) |
| Low-memory working width / mark points | (not reported) | n/a | 112 px / 4000 |
| Path bytes kept in memory before the scratch file is used | (not reported) | 64 MiB (never on storage) | 8192 |
| User conversion profiles | (not reported) | 24 | 24 |
| History entries | (not reported) | 30 | 30 |
| JSON request body | (not reported) | 16384 bytes | 16384 bytes |

Body limits per route: `POST /artworks` -> `max_upload_bytes`; `POST /jobs/import` ->
`max_job_bytes`; every other request -> 16384 bytes. Larger bodies get `413` before they are read.
A body is received into one buffer of its announced length, and the API reads it there
(`ApiRequest::setBodyView`): an uploaded picture is in memory once while it is decoded and stored,
and the buffer is released when the request has been handled, before the response is sent. A job
import is copied once more for the job store.

On the device a planned path longer than 8192 encoded bytes (about 3,500 movements) continues in a scratch file on the
internal flash. That file may take half of the free storage (the other half is left for saving the
path as a job); a conversion whose path does not fit ends with the code `storage_full` in the
workspace `error`, with a message that names the storage available. `max_job_bytes` limits imports only: a
job saved on the device (`POST /jobs`) may be larger, and `GET /jobs/{id}/file` exports it whole.

An image within the byte limit is still refused with `413` when either side exceeds
`max_source_dim` or its pixel count exceeds `max_source_pixels`. The bundled browser UI therefore
reads `limits` from `GET /device` and downsizes images client-side before uploading: as PNG for a
device with an upload limit of 1 MiB or more (the simulator), and to any device with a smaller limit
it always sends a JPEG it makes itself (quality 0.9; a canvas JPEG is baseline 4:2:0), also when the
picture would fit as it is. The device decodes a baseline JPEG in little more than the picture's own
memory (about 31 KB for 160 x 160); with the pictures on the memory card it writes it to the internal
store a band of 8 or 16 rows at a time instead, so the upload needs about 8 KB beside its body
(7.7 KB for 160 x 120 on the host) and the picture is never in memory whole. A PNG or a progressive
JPEG takes stb_image's 70 to 210 KB and may be refused with `507` while the access point is on
(`docs/IMAGE_PROCESSING.md` section 3). The device validates whatever it receives regardless;
other clients must do their own downsizing or expect `413`.

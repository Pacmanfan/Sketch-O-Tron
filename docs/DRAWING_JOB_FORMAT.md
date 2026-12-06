# Drawing job format ("SOTJ")

A drawing job is the stored form of one finished drawing: metadata plus a single continuous path. This document
describes format version 2 as implemented in `core/jobs/job.cpp` (which also reads version 1, section 10), how jobs
are stored and validated, and how a job moves through its life cycle.

## 1. Purpose and design goals

- **Self-contained.** A job carries its path, its drawing size, the complete conversion settings that produced it and
  its statistics. It does not need the source artwork to be drawn.
- **Hardware-independent.** Coordinates are integer drawing units, not motor steps. Steps per unit, axis inversion, axis swap and
  travel limits belong to the machine profile and are applied when the job runs.
- **Streamable in constant memory.** Validation, preview rendering and execution read the path through a 256-byte
  buffer (`JobPathReader`); a device never holds a whole path in memory.
- **Versioned.** A version byte and a header field identify the format.
- **Exportable.** The file is the exchange format: export returns the stored bytes unchanged, import validates them
  and stores them.

## 2. File layout

All integers are little-endian.

| Offset | Size | Field | Content |
|---|---|---|---|
| 0 | 4 | magic | ASCII `SOTJ` |
| 4 | 1 | version | format version: written as 2; 1 and 2 are read |
| 5 | 1 | flags | written as 0; not examined by the reader |
| 6 | 2 | reserved | written as 0; not examined by the reader |
| 8 | 4 | headerLength | `H`, bytes of header JSON (2..16384) |
| 12 | H | header | UTF-8 JSON object, section 3 |
| 12+H | 4 | pointCount | number of path points `N` |
| 16+H | 4 | pathLength | `P`, bytes of path data |
| 20+H | P | path | encoded points, section 5 |
| 20+H+P | 4 | crc32 | CRC-32 of all preceding bytes, section 6 |

The total size is exactly `H + P + 24` bytes.

## 3. Header

The header is one JSON object. Fields written by `JobHeader::toJson`, and how `JobHeader::fromJson` treats them:

| Field | Type | Meaning | Validation on read |
|---|---|---|---|
| `format_version` | integer | format version (written as 2) | must be 1 or 2, else `Unsupported`; a missing field reads as 0 and is also `Unsupported` |
| `id` | string | job identifier, also the file name | 1..48 characters from `A-Z a-z 0-9 _ -`, else `Corrupt` |
| `name` | string | display name | 1..40 bytes, no control characters, no `/` or `\`, no leading or trailing space, else `Corrupt` |
| `created` | integer | Unix seconds, 0 when the clock was unknown | none |
| `artwork_id` | string | source artwork, may be empty | empty or a valid identifier, else `Corrupt` |
| `algorithm` | string | algorithm key (`threshold`, `floyd`, `bayer`, `halftone`, `stipple`, `contour`, `grayscale`, `vector`, and since version 2 `line_drawing`), for readers that only want a summary | written only; not read |
| `style` | string | style key | written only; not read |
| `settings` | object | every conversion parameter by key (see IMAGE_PROCESSING.md), plus `name` and `builtin` (always false in a job) | must be an object; known keys must be numbers within range; algorithm and style must be compatible; unknown keys are ignored, missing keys take defaults; any failure is `Corrupt` |
| `width`, `height` | integer | drawing size in drawing units | each 1..32000, else `Corrupt` |
| `coordinates` | string | coordinate system identifier | must equal `drawing-units;x-right;y-down;origin-at-start`, else `Unsupported` |
| `point_count` | integer | number of path points | 2..4,000,000, else `Corrupt`; must equal the binary `pointCount` |
| `movements` | integer | line segments, `point_count - 1` | none |
| `path_length` | number | total stylus travel, drawing units | must not be negative, else `Corrupt` |
| `direction_changes` | integer | vertices that are not a straight continuation | none |
| `estimated_seconds` | number | drawing time at the motion settings in effect when created | must not be negative, else `Corrupt` |
| `validated` | boolean | set by the application after the job passed validation against the machine at save time | none; no reader relies on it |

Checks run in the table's order and the first failure is reported. Unknown header fields are ignored. The statistics
fields are descriptive: a reader does not recompute them from the path, and `movements` is not compared with
`point_count`. `serializeJob` always sets `point_count` and `movements` from the actual path.

## 4. Coordinate system

- Units are **drawing units**, integers. The size of a unit on the screen is defined by the machine profile (steps per
  unit), not by the job.
- X grows to the right, Y grows downward.
- The origin `(0,0)` is the stylus position at which the user set the logical origin; it is the top-left corner of the
  drawing. The path always starts there.
- Every point lies in `[0, width] x [0, height]`, both bounds inclusive.
- Points are 16-bit signed in memory (`IPt`); `width` and `height` are limited to 32000.

## 5. Path encoding

The path is a sequence of `N` points. Each point is stored as two signed integers `(dx, dy)`: the difference to the
previous point. The predecessor of the first point is `(0,0)`, so the first point is stored as a difference too (and,
since a valid path starts at the origin, as `00 00`).

Each integer is zig-zag encoded and written as an unsigned LEB128 varint:

```
z = (v << 1) ^ (v >> 31)        0 -> 0, -1 -> 1, 1 -> 2, -2 -> 3, ...
while z >= 0x80: emit (z & 0x7F) | 0x80; z >>= 7
emit z
```

| Value range | Bytes |
|---|---|
| -64 .. 63 | 1 |
| -8192 .. 8191 | 2 |
| -1,048,576 .. 1,048,575 | 3 |

The reader accepts at most 5 bytes per varint and fails if a running coordinate leaves the 16-bit range.

### Worked example

Path `(0,0) -> (100,0) -> (97,50)`:

| Point | dx | dy | zig-zag | Bytes |
|---|---|---|---|---|
| (0,0) | 0 | 0 | 0, 0 | `00 00` |
| (100,0) | +100 | 0 | 200, 0 | `C8 01 00` |
| (97,50) | -3 | +50 | 5, 100 | `05 64` |

200 is `0b1_1001000`: the low seven bits `1001000` with the continuation bit give `C8`, the remaining `1` gives `01`.
The path section is therefore

```
pointCount = 03 00 00 00
pathLength = 07 00 00 00
path       = 00 00 C8 01 00 05 64
```

## 6. Checksum

CRC-32 as used by zlib, PNG and Ethernet: reflected polynomial `0xEDB88320`, initial value `0xFFFFFFFF`, final XOR
`0xFFFFFFFF` (check value `0xCBF43926` for the ASCII string `123456789`). It covers every byte from the magic to the
end of the path and is stored in the last four bytes, little-endian.

## 7. Validation

`validateJobStream()` validates a stored job in constant memory. Steps, in order:

| # | Rule | Error |
|---|---|---|
| 1 | File is at least 28 bytes | `Corrupt` "The job file is truncated" |
| 2 | The first four bytes are `SOTJ` | `Corrupt` "Not a Sketch-O-Tron job file" |
| 3 | CRC-32 is computed over the file (verdict in step 6); then the header is read: | read failure: `Corrupt` / `IoError` |
| 3b | Version byte is 1 or 2 | `Unsupported` "Unsupported job format version N" |
| 3c | `headerLength` is 2..16384 and fits the file | `Corrupt` "The job header length is invalid" |
| 3d | Header parses as JSON | `Corrupt` "The job header is not valid JSON" |
| 3e | Header fields (section 3) | `Corrupt`, or `Unsupported` for `format_version` and `coordinates` |
| 3f | Binary `pointCount` equals `point_count` | `Corrupt` |
| 3g | File size is exactly `20 + H + P + 4` | `Corrupt` "The job file has a wrong size" |
| 4 | Header-read failures of kind `Unsupported` (3b, 3e) are returned at once | `Unsupported` |
| 5 | Stored CRC equals the computed CRC | `Corrupt` "The job file is damaged (checksum mismatch)" |
| 6 | Any other failure of step 3 is the result | as above |
| 7 | Each of the `N` points decodes | `Corrupt` "The job path data is malformed" |
| 8 | Each point lies in `[0, width] x [0, height]` | `OutOfRange` "Job movement i leaves the drawing area" |
| 9 | The first point is `(0,0)` | `Corrupt` "The job path does not start at the origin" |
| 10 | No point equals its predecessor | `Corrupt` "The job contains a zero-length movement" |
| 11 | No path bytes remain after the last point | `Corrupt` "The job has data after its last movement" |
| 12 | With a machine profile: the profile itself is valid | `InvalidState` |
| 13 | With a machine profile: `width <= travelMaxX`, `height <= travelMaxY`, travel minimums not above 0 | `OutOfRange` "The job (W x H units) exceeds the travel limits" |
| 14 | With a valid machine profile whose `margin` m is above 0 (checked with each point, after 8–10): every point except the first and a last point at `(0,0)` lies in `[m, min(drawWidth, travelMaxX) - m] x [m, min(drawHeight, travelMaxY) - m]`, the machine's area less its safe zone | `OutOfRange` "Job movement i enters the safe zone at the edges (m units, Settings > Machine)" |

Consequences of this order:

- A file that is not a job at all is named as such (step 2) before its checksum is looked at.
- An unknown version is reported as **unsupported, not corrupt**, even though its checksum is never judged (step 4
  precedes step 5).
- The same precedence means a damaged job whose damage happens to hit the version byte, the `format_version` field or
  the `coordinates` field is reported as `Unsupported`.
- For each point the bounds check (8) precedes the origin check (9).
- The path section must be consumed exactly: too few bytes fail step 7, surplus bytes fail step 11, even when the
  length field and the checksum are consistent.

Not checked: the flags and reserved bytes; the statistics fields against the path; the `validated` field. The varint
reader also accepts non-minimal encodings of a value.

`deserializeJob()` (in-memory variant) runs the full validation without a machine and then reads the points.

### When a job is validated

| Moment | What runs |
|---|---|
| Save (`Application::saveJob`) | full validation including the machine profile; then `validated` is set and the library validates the content again before writing |
| Import (`Library::importJob`) | size limit, then full validation without a machine |
| Start-up indexing | header only (magic, version, header fields, sizes); the header `id` must match the file name. Damaged jobs are skipped and reported. The checksum is not verified here. |
| Load (`Application::loadJob`) | full validation without a machine |
| Start (`Application::startDrawing`) | full validation including checksum, every point, the machine's travel limits and its safe zone, immediately before the first movement |

## 8. Storage, import and export

- Jobs are stored as `/jobs/<id>.sotj`. New identifiers are `job-0001`, `job-0002`, ...
- A job saved from a conversion is written piece by piece from the stored path (`Library::saveJobFromPath`): prefix,
  path bytes in 2 KiB pieces, checksum, into `<id>.sotj.tmp`; that file is validated in full and only then renamed.
  Its size is bounded by free storage and by the format (at most 4,000,000 points), not by `maxJobBytes`.
- An imported job arrives in memory and may not exceed `maxJobBytes`: 2 MiB on desktop, 48 KiB on the ESP32
  (`TooLarge`). A job larger than that, made on a device, can be exported but not imported into a device.
- At most 64 jobs are kept, and a new job needs its size plus 4096 bytes of free storage (`StorageFull`).
- Files are written atomically; incomplete files left by an interrupted write are removed at start-up.
- **Export** returns the file bytes unchanged.
- **Import** stores the bytes unchanged under the `id` in the header. An existing job with the same `id` is replaced.
  An imported job is not linked to an artwork of the receiving library, because artwork identifiers are per-device
  counters; its `artwork_id` stays in the header as information. Only a job saved on the device itself
  (`Library::saveJob`) is linked to its artwork.

## 9. Typical sizes

- Fixed framing: 24 bytes.
- Header: about 1.1 KB (the settings object lists all 43 parameters).
- Path: two varints per point. In a drawing of at most 8191 units per side every coordinate difference fits 2 bytes,
  so a point takes 2 to 4 bytes. An outline drawing measured 219 bytes for 102 points (2.1 bytes per point, 1336 bytes
  in total); the unit test for compactness requires a 5001-point job to stay under 3 bytes per point plus 2500 bytes.
- The ESP32 limits (8000 points, 48 KiB) are consistent for such drawings: 8000 points need at most 32 KB of path.

## 10. Versioning

| Version | Since | Change |
|---|---|---|
| 1 | V1 | the format as described here |
| 2 | REQ-CHAT-20261205-017 (ADR-000215) | the conversion settings may name the algorithm `line_drawing` (`algorithm` value 8, the on-device line drawing), which a version 1 reader does not know. Layout, path encoding, checksum and every other field are version 1's |

Every job is written as version 2 (`kJobFormatVersion`), also one first read as version 1 and written again. A
version 1 file is read as before: its settings never name `line_drawing`.

What the reader does:

- A version byte other than 1 or 2, or a header `format_version` other than 1 or 2: `Unsupported`, with the version
  number in the message. A version 1 reader (older firmware) refuses every version 2 job this way, so a job made with
  the line drawing is reported as unsupported there, not as damaged.
- An unknown `coordinates` value: `Unsupported`.
- Unknown header fields and unknown settings keys: ignored. Missing settings keys: defaults.
- Flags and reserved bytes: ignored.

What follows for future changes (a consequence of the reader above, not existing code):

- Additive header fields and new conversion parameters with defaults need no version change; older readers ignore
  them.
- Any change to the binary layout, the path encoding, the checksum or the meaning of an existing field needs a new
  version byte **and** `format_version`, so that older readers refuse the file as unsupported.
- The flags and reserved bytes cannot signal an incompatible change, because version 1 readers do not look at them.
- A reader for a new version should keep accepting the earlier versions (version 2 reads version 1).

## 11. Job state machine

States (`core/jobs/job_state.h`): `empty`, `importing`, `processing`, `prepared` (a job exists and its content is
valid), `ready` (validated against the machine, origin set: may start), `running`, `paused`, `completed`, `stopped`,
`fault`, `interrupted`.

Allowed transitions (`canTransition`); everything else, including a transition to the same state, is refused with
`InvalidState` and leaves the state unchanged:

| From | To |
|---|---|
| empty | importing, processing, prepared |
| importing | empty, processing, fault |
| processing | prepared, empty, fault |
| prepared | ready, processing, empty, importing |
| ready | running, prepared, processing, empty, importing |
| running | paused, completed, stopped, fault, interrupted |
| paused | running, stopped, fault, interrupted |
| completed | prepared, processing, empty, importing |
| stopped | prepared, processing, empty, importing |
| interrupted | prepared, processing, empty, importing |
| fault | prepared, empty |

Notable refusals:

- `prepared -> running`: a job cannot start before it is `ready`.
- `stopped`, `interrupted`, `completed` or `fault` `-> running`, `paused` or `ready`: no continuation. After any
  ending the job must become `prepared` again and pass the start checks again; it then starts from its first point.
- `paused -> completed`, `ready -> paused`.

A job becomes `ready` only when `Application::startBlocker()` finds nothing in the way. Its checks, in order: no fault
(job or motion); state is `prepared` or `ready`; the job is saved in the library; machine settings are valid; motor
hardware is configured; motion is initialized; the position is valid (an origin has been set); the machine is idle;
the stylus is at the origin (within 0.75 units on each axis); the drawing size passes the position tracker's fit check
(`checkDrawingFits`). A `ready` job falls back to `prepared` as soon as any of these stops holding. Starting an
unsaved prepared path saves it first.

In the current application code the `importing` state is never entered, and `interrupted` is entered only by the
start-up restore described below.

## 12. Running, restart and interruption

- **Start.** After the full validation the application writes a run marker (`/cfg/running`, containing the job id and
  name) and only then enters `running`. If the marker cannot be written the run does not start.
- **Execution.** Points are streamed from the file into the motion queue as space becomes available. The speed limit
  is the configured default speed times the speed factor of the job's stored quality setting. A read error during the
  run stops the motion and ends in `fault`. A motion fault ends in `fault`. A position that becomes invalid ends in
  `stopped`.
- **Pause and resume** keep the file position; resume is refused when the position is no longer valid.
- **End.** On completion, stop or fault the marker is removed and a history entry (`completed`, `stopped` or `fault`,
  elapsed time, percent) is written.
- **Restart.** The stylus position is invalid after a start-up unless it is restored from the position saved at the
  last clean stop (SOT-POS-003); it is never restored after an interrupted run. If a run marker is found, the previous run was cut
  short. The marker is removed, a history entry `interrupted` is written, the user is told that the drawing will not
  resume, and, if the job file is still readable, the job is shown in state `interrupted`.
- **Never resumed.** There is no record of how far the drawing got and no transition from `interrupted` to `running`.
  The user erases the screen, repositions, sets a new origin and prepares the job again; it is then drawn from the
  beginning.

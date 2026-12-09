# Image processing

This document describes how Sketch-O-Tron turns an image file into the single continuous line an Etch A Sketch can
draw. It describes what the code in `core/image`, `core/drawing`, `core/motion/profile.*` and
`core/application/pipeline.*` does today, including the places where the behaviour is rough.

## 1. The central constraint

An Etch A Sketch stylus cannot lift. Every movement draws.

- The result of the pipeline is always **one polyline**. There is no "travel move".
- The lines that join separate strokes are real, visible lines. They are part of the path, they are drawn in every
  path preview (`renderPath`), and they are included in every statistic (length, movements, estimated time). The share
  of the length spent on joins is reported separately as the "connector length".
- The path always starts at the logical origin `(0,0)`, the top-left corner of the drawing area. It enters the
  picture's area at its corner (with a margin, a short diagonal across the margin), walks along the area's border (the
  margin's line, never the screen's edge) to the border point nearest the first stroke, and only then goes in, so no
  line crosses the picture on the way to its start (REQ-CHAT-20261205-009).
- Inside the drawing no join draws a new line over blank paper where ink connects its ends: the path goes back over
  lines drawn before (or strokes still to come) to a common point, and crosses blank paper only between parts no ink
  connects, by the shortest bridges it finds, each counted (`PathStats::blankLength`; SOT-DRAW-002,
  REQ-CHAT-20261206-001; planning steps 2 and 5).

## 2. Pipeline

One function, `runConversionPipeline()` (`core/application/pipeline.cpp`), is used by the device, the simulator, the
command-line tool and the regression suite.

```
 image file (PNG / JPEG / BMP)
      |  import: probe, decode, alpha over white, EXIF orientation
      v
 GrayImage (upright, 8-bit, 0 = black, 255 = white)
      |  library: reduce to maxNormalizedDim, store as "SOTG"
      v
 stored artwork  ------------------------------- pipeline starts here
      |  frame:   crop, rotate, scale, detail -> white working canvas
      |  adjust:  brightness, contrast, gamma, invert
      v
 working image ("tone")
      |  convert: one algorithm
      v
 Converted { tone, mask (optional), dots (optional) }
      |  strokes: one drawing style -> stroke sets (working pixels, float)
      v
 vector<StrokeSet>
      |  plan:    order, simplify, join, scale, quantize, merge
      v
 path: vector<IPt> (integer drawing units) + PathStats
      |  estimate: windowed speed planning
      v
 estimated seconds
```

Stage names reported through the optional trace callback are `frame`, `convert`, `strokes`, `plan`, `estimate`,
`done` (with a path sink the estimate is part of `plan` and `estimate` is not reported). The line drawing
(`line_drawing`, section 6) reports `frame`, `lines` (stages A-C), `route`, `plan`, `done` instead: it has no
`convert` stage and makes its strokes in `lines` and `route`. A picture's own SVG lines (`vector`, section 6) with
the view made last report `strokes`, `plan`, `estimate`, `view`, `done`. With `withPath = false` the
pipeline stops after `convert`. The working image is moved into the result as
`tone` (no copy), and an optional `releaseSource` image is freed as soon as framing has run. Progress is reported as a
percentage and a cancel flag; a cancelled stage returns `Cancelled`.

The working canvas has the proportions of the drawing area (`drawWidth / drawHeight`, default 560 x 400 drawing
units); proportions outside 0.2 .. 5.0 are refused with `InvalidArgument`.

## 3. Import and validation

Import (`core/image/decode.cpp`) accepts PNG, JPEG and BMP. A baseline JPEG is decoded with TJpgDec
(`third_party/tjpgd`, ChaN's R0.03 as LVGL ships it, configured for grey output), everything else with stb_image built
for these three formats only (REQ-CHAT-20261205-017).

Checks, in this order (`probeImage`), all before any pixel is decoded:

| Check | Error |
|---|---|
| No data | `InvalidArgument` "The image file is empty" |
| File larger than `maxUploadBytes` | `TooLarge` |
| Signature is not PNG (8-byte signature), JPEG (`FF D8 FF`) or BMP (`BM`, at least 26 bytes) | `Unsupported` |
| Header unreadable or width/height <= 0 | `Corrupt` |
| Width or height above `maxSourceDim`, or width x height above `maxSourcePixels` | `TooLarge` (message names the size and the limits) |

The format is taken from the file signature only, never from a file name.

**SVG line drawings** (REQ-CHAT-20261205-016, ADR-000213). A file whose first 1 KB is an SVG document
(`looksLikeSvg`: after an optional BOM, whitespace, an XML declaration, comments and a DOCTYPE, the root element is
`<svg>`) is not decoded as an image. It is read once by `core/drawing/svg.cpp` to check it and to draw its stored
picture: its lines one pixel wide, black on white, at most `maxNormalizedDim` on the long side with the SVG's
proportions (`renderSvg`). The SVG itself is kept as the artwork's original (`original_format` `"svg"`), and here the
original is required: without room for it the import fails. A document that is not SVG or is malformed is `Corrupt`; one
without a frame (no `viewBox`, `width` or `height`) or without lines to draw is `InvalidArgument`. The conversion of
such an artwork with the algorithm `vector` is described in section 6.

Decoding:

- **Baseline JPEG** (frame SOF0 or SOF1, 8-bit, grey or Y/Cb/Cr with the luma sampled 1x1, 2x1 or 2x2 and the chroma
  1x1, that is 4:4:4, 4:2:2 or 4:2:0, restart markers allowed): TJpgDec decodes it one MCU at a time in a 5 KB work area
  and writes the luma (Y) straight into the grey picture, so the decode needs the picture and 5 KB (30,736 bytes at
  160 x 160 on the host, where stb_image needed 83 KB for a 4:2:0 file and 121 KB for a 4:4:4 one: it holds every
  component whole and an 18 KB state). Its picture is stb_image's luma within rounding (mean difference 0.5 levels, at
  most 1 in the tests). A progressive, 12-bit, CMYK or otherwise sampled JPEG, or one TJpgDec refuses as unsupported,
  goes to stb_image. Browsers' canvases write baseline 4:2:0 JPEGs, and the browser interface always sends a small
  device such a JPEG (`ui/web/app.js`, `fitForDevice`).
- Otherwise the image is decoded to 8-bit gray, one byte per pixel, or to gray plus alpha (two bytes per pixel) when the file has
  an alpha channel. The gray value is the one stb_image computes:
  `(77 R + 150 G + 29 B) >> 8`, an integer form of the Rec. 601 weights. `lumaOf()` in `decode.h`
  (`(299 R + 587 G + 114 B + 500) / 1000`) is the reference formula; the decoder does not call it, and the two differ
  by at most one level.
- Alpha is composited over white: `out = (g * a + 255 * (255 - a) + 127) / 255`.
- For JPEG the EXIF orientation tag (0x0112, values 1..8) is read from the APP1 segment and applied (mirror and/or
  quarter turns), so the result is upright. A missing or invalid tag counts as 1. PNG and BMP are never rotated.
- A decoder failure is `Corrupt`; a failed allocation is `OutOfMemory`.
- The header is read with the reader of the format the signature names (`stbi__png_info`, `stbi__bmp_info`; for a
  JPEG the frame header is found by walking the markers, `jpegFrame`, with stb_image's checks: SOF0..2, 8-bit, 1, 3 or
  4 components, sampling 1..4, the exact segment length). `stbi_info_from_memory` would try JPEG first and allocate the
  JPEG decoder's state (about 18 KB) for every file, and `stbi__jpeg_info` allocates it for a JPEG.
- **Decode budget** (REQ-CHAT-20261205-018 step 2.3). `estimateDecodeMemory()` replays from the header alone what
  stb_image 2.30 allocates and frees, in order, for this file: for a PNG the IDAT buffer (grown by doubling from the
  first chunk or 4 KB), the zlib output (a first guess, doubled while an interlaced file needs more; a reallocation
  counts old and new), the picture, the interlace passes, two lines of filter workspace, the palette expansion and the
  conversion to the channels asked for (and from 16 to 8 bits); for a JPEG the decoder's state, every component's
  samples padded to whole MCUs (plus 2 bytes per sample of coefficients when progressive), the line buffers and the
  output; for a BMP the picture at 3 or 4 channels and its reduction. Then the grey picture beside stb's result and
  an EXIF quarter turn; for a baseline JPEG TJpgDec's work area, the picture and the turn. Each block is charged 16
  bytes of heap bookkeeping. The result is the peak held at once and
  the largest single block. On the host it is at most 0.7 % above the counted peak of a real decode for 22 kinds of
  file (`image_decode_memory_estimate_covers_what_the_decode_takes`).
- When the limits can tell the heap (`ResourceLimits::heapNow`; the firmware reads `MALLOC_CAP_8BIT`), `decodeImage`
  refuses the file before stb_image allocates anything if the peak plus `decodeReserveBytes` (8 KB on the device,
  left to the network and the display) is more than the free heap, or the largest block is larger than the largest
  free block: `OutOfMemory` "Not enough memory to decode this picture now: it needs about N KB, F KB are free
  (largest block L KB)". On a desktop `heapNow` is not set and nothing is checked.
- The containers of the C++ standard library report an exhausted heap by throwing `std::bad_alloc`. The points where
  work is started (image import, background processing, API requests, touchscreen events) catch it (`core/common/guard.h`) and return
  `OutOfMemory`, so an oversized request does not reset the device.

Storing (`Library::storeImage`): the image is reduced by area averaging so that its long side does not exceed
`maxNormalizedDim` (never enlarged) and is written in the stored format (below). On the device, with the pictures on
the memory card (`Library::setStaging`), an import writes the picture and its thumbnail to the internal store first
(`/tmp/import.gray`, `/tmp/import.thumb`), releases them, and only then has the card mounted and copies them to it in
1 KB pieces (`Library::storeStaged`): the card's mount takes a 22.8 KB block, and with the access point on the
picture, the upload and the card's buffers do not fit in the heap together. The card rests (`relax`) while the
picture is decoded. The staged files are removed whether the import succeeds or not. A baseline JPEG that needs no
reduction and no turn (orientation 1, at most `maxNormalizedDim` on its long side; what the browser sends) is not
decoded into memory at all there (`Library::storeStagedRows`, REQ-CHAT-20261205-017): TJpgDec hands its rows over a
band of 8 or 16 at a time (`decodeImageRows`, `GrayRowSink`), each band is appended to `/tmp/import.gray` and fed to
the thumbnail's `RowResizer` (the same pixels as `resizeImage`), so the import needs the upload, TJpgDec's 5 KB and
one band (7,696 bytes for a 160 x 120 4:2:0 JPEG on the host, where the whole decode needs 24,336). The stored
picture, thumbnail and original are byte for byte those of a direct import
(`storage_a_staged_import_stores_what_a_direct_one_does`). On the board the failed allocation was the thumbnail's
intermediate copy (2,944 bytes) beside the upload and the decoded picture; `makeThumbnail` now writes into the
thumbnail directly.

The touchscreen's Picture screen reads the stored picture the same way into the Style screen's 168 x 120 preview
buffer (`Library::loadImageInto`: fitted, never enlarged, a row at a time; 112 bytes held beside the buffer for a
160 x 107 picture, 6,008 for a 160 x 160 one reduced, on the host), so a picture shown does not take a block of its
own (`docs/ux/KIOSK_UX_AUDIT_SPEC.md` section 6.1). The memory card rests right after that read.

```
"SOTG" | u16 width | u16 height | width*height gray bytes | u32 CRC-32
```

All integers are little-endian; the CRC covers every preceding byte. Reading verifies magic, exact file size and
checksum (`Corrupt` otherwise). The file is written piecewise (header, pixels, trailer) and read by stream straight
into the pixel buffer, so no second copy of the image exists.

Previews sent to the browser are BMP files (`encodePreviewBmp`): 1 bit per pixel when the image is purely black and
white, 4 bits (16 gray levels) for other images when the platform sets `compactPreviews`, otherwise 8 bits.

## 4. Framing

`frameImage()` maps the stored artwork into the working canvas. No tone is changed here.

1. **Canvas size.** `W = min(40 + 24 * detail, maxWorkingWidth)`, `H = max(8, round(W / aspect))`, filled with white.
   Detail 1..10 gives 64..280 pixels.
2. **Crop** in percent of the source, in source orientation: `cx = srcW * crop_x / 100` (clamped to `0 .. srcW-1`),
   `cw = srcW * crop_w / 100` (clamped to `1 .. srcW-cx`); same for y. Integer division; a crop that runs past the
   edge is shortened, not refused.
3. **Rotation** by `rotation` quarter turns clockwise, applied to the cropped rectangle.
4. **Scale.** `f = min(W / rw, H / rh) * scale / 100` output pixels per source pixel, where `rw x rh` is the rotated
   crop. At 100 % the crop fits inside the canvas and is centred; white margins remain where the proportions differ.
   Below 100 % the image is smaller and centred. Above 100 % only the centre of the crop that still fits the canvas is
   used (zoom in).
5. **Resampling** is area averaging straight from the stored artwork into the target rectangle; no intermediate image
   is created.

## 5. Adjustments

`applyAdjustments()` builds one 256-entry lookup table and applies it in place. For an input level `i`:

```
b  = brightness * 1.275                      (-100..100 -> -127.5..127.5)
c  = contrast * 2.55
cf = 259 * (c + 255) / (255 * (259 - c))
v  = i + b
v  = cf * (v - 128) + 128
v  = clamp(v, 0, 255)
v  = 255 * (v / 255) ^ (1 / (gamma / 100))
v  = 255 - v            if invert is on
out = clamp(round(v), 0, 255)
```

The order is fixed: brightness, contrast, gamma, invert. Gamma above 100 lightens midtones. The white margins added by
framing pass through the same table, so `invert` turns them black.

## 6. Conversion algorithms

Every algorithm receives the adjusted working image and returns a `Converted` value. The tone image is **always
kept**. A mask uses 0 for a mark and 255 for empty. The "converted image" shown to the user is the mask when there is
one, otherwise the tone.

| Algorithm (key) | Produces | Parameters used |
|---|---|---|
| Threshold (`threshold`) | mask | `threshold` |
| Floyd-Steinberg (`floyd`) | mask | `threshold`, `dither_strength` |
| Bayer dither (`bayer`) | mask | `threshold`, `bayer_size`, `bayer_spread` |
| Halftone (`halftone`) | mask + dots (grid patterns), mask only (lines) | `halftone_spacing`, `halftone_dot`, `halftone_pattern` |
| Stippling (`stipple`) | mask + dots | `stipple_density`, `stipple_spacing`, `stipple_distribution`, `seed`, `threshold` (even mode only) |
| Contour (`contour`) | mask of thin edges | `edge_threshold`, `edge_blur` |
| Grayscale (`grayscale`) | nothing extra (tone only) | none |
| SVG lines (`vector`) | nothing: the strokes come from the artwork's SVG (below) | none (the planning parameters apply) |
| Line drawing (`line_drawing`) | nothing (tone only): the strokes are made from the framed picture (below) | none (framing except `detail`, adjustments except `threshold`, planning) |

All algorithms are deterministic: the same working image and settings give the same bytes. Only stippling uses random
numbers; it draws them from a xorshift generator seeded with `seed`.

**SVG lines** (`vector`, drawn by the Outline style; the simple mode's **Lines** look). Only an artwork whose original
is an SVG can use it; for any other, processing fails with `InvalidArgument` ("This picture has no lines of its own
(SVG): choose another look"), and `convertImage` refuses it in the same way. No image is converted. The pipeline streams the
SVG once (`readSvg`), building no document tree and holding one shape's points at a time, at most `maxSvgShapePoints` (1024 on
the device; a longer shape is `TooLarge`):

* drawn: `<path>` (every command, absolute and relative; curves and arcs flattened to a quarter of a drawing unit),
  `<line>`, `<polyline>`, `<polygon>`, `<rect>` (with rounded corners), `<circle>`, `<ellipse>`, with `transform` on
  any element (matrix, translate, scale, rotate, skewX, skewY), nesting at most 32 deep;
* not drawn: fills, stroke widths and colours, text, images, `<use>`, `<defs>`, `<clipPath>`, `<mask>`, `<symbol>`,
  `<pattern>`, `<marker>`, `<style>`, `<script>`, metadata, and anything with `display:none` or `visibility:hidden`.

The SVG's frame (its `viewBox`, else `0 0 width height`) is fitted whole and centred into the area inside the margin,
proportions kept, at one working pixel per drawing unit; parts outside the frame are cut off (Liang–Barsky per segment).
Every shape becomes one or more strokes in the stroke store (spilled to scratch storage like any conversion's, section 8),
and planning, the margin, joins, the path and the job are those of every other conversion. When the root carries
`data-sot-order="as-written"` (the drawings made by `tools/vectorize/vectorize.py` and the gallery's own line art, `examples/gallery/make_line_art.py`), the strokes are drawn in document
order and direction, joined end to start, so the route planned on the PC is kept; otherwise the planner orders them. An SVG
with no line inside its frame is `InvalidArgument` ("The SVG has no lines to draw"). The "before" preview is the stored
picture framed whole. Every other algorithm converts an SVG artwork's stored picture like any picture, so a look that
fills dark areas may find nothing to draw in its one-pixel lines.

The reader holds the points of one shape at a time in one buffer, kept from shape to shape (the largest so far), so a
block for them is asked of the heap once and not for every shape. Each stroke is moved into the drawing's frame in that buffer and stored from there
(`SvgReadOptions::onStroke` may change the stroke it is given); only a stroke that leaves the frame is cut into a second
buffer. The store writes a stroke's record as it is made, in pieces, so its write buffer keeps its size whatever the
stroke's length. The lines do not depend on the picture: the pipeline takes the view either first, from a picture
given to it (the simulator and the tools), or last, from a picture it asks for once the route is planned
(`PipelineInput::viewSource`; the device, REQ-CHAT-20261206-014, ADR-000229). On the device the SVG is closed as soon as
it has been read (`PipelineInput::vectorRead`) and the memory card's buffers are given back before the route is planned;
the picture behind the lines is then read from the internal store to fit what is free, and when it has no room the
conversion ends with its path and without the previews (`PipelineOutput::viewMissing`; the workspace's note says
"Memory is low: the picture behind the lines is not shown."). The path is the same in either order, point for point.
With `withPath = false` only the view is made and the SVG is not opened.

**Threshold.** A pixel is a mark when `tone < threshold`.

**Floyd-Steinberg.** Error diffusion with weights 7/16, 3/16, 5/16, 1/16 in integer arithmetic (values scaled by 16),
scanned serpentine (even rows left to right, odd rows right to left). A pixel is a mark when
`tone + error < threshold`. The diffused error is multiplied by `dither_strength / 100`; at 0 the result equals a
plain threshold. Memory is two rows of error.

**Bayer.** Ordered dither with a 2x2, 4x4 or 8x8 matrix (`bayer_size` 0, 1, 2). With matrix value `m` and
`cells = n * n`: `offset = ((2m + 1) * 255 / (2 * cells) - 127) * bayer_spread / 100`; a pixel is a mark when
`tone < threshold + offset`.

**Halftone.** Cell darkness is the mean of `1 - tone/255` over a `spacing x spacing` window around the cell centre
(pixels outside the image count as white).
- Square grid (0) and diagonal grid (1): centres every `spacing` pixels; in the diagonal grid odd rows are shifted by
  half a cell. Radius `r = halftone_dot/100 * spacing/2 * sqrt(darkness) * 1.1` working pixels; dots with `r < 0.4`
  are omitted. Each dot is stored (centre, radius) and filled as a disc in the mask.
- Lines (2): horizontal lines every `spacing` pixels whose half-thickness at each column is
  `darkness * spacing/2 * halftone_dot/100` (omitted below 0.3). This pattern produces a mask but no dots.

**Stippling.** Random candidate positions are accepted or rejected:
- Tonal (0): target count `density/100 * pixels * meanDarkness * 0.5`. A candidate is accepted with probability equal
  to its darkness and must keep a distance of `spacing * (0.6 + 1.8 * (1 - darkness))` from existing points, so dark
  areas are denser.
- Even (1): target count `pixels / spacing^2`. Candidates are accepted only where `tone < threshold`, with a fixed
  distance of `spacing`.
- At most one point per `spacing`-sized grid cell; at most `40 * target` attempts. Each point is a dot of radius 0.5
  and one mask pixel.
- Stipple points stay in memory, because a new point is tested against its neighbours. The target count is capped
  at `maxMarkPoints` and, on a platform with a working-memory limit, at what that memory holds: about 20 bytes a
  point (the point plus a hash table keyed by grid cell that replaces the dense occupancy grid there; both give the
  same points). When the cap takes effect the workspace note says "Stippling was limited to N of M points by the
  free memory".

**Contour (edge detection).** `edge_blur` passes of a 3x3 box blur, a Sobel gradient
(`magnitude = sqrt(gx^2 + gy^2) / 4`, clamped to 255), a threshold (`magnitude >= edge_threshold`) and non-maximum
suppression along the gradient direction quantized to four directions. There is no hysteresis and no gap closing.
Images smaller than 3x3 are refused (`InvalidArgument`).

**Grayscale.** No processing; the styles that need tone read it directly.

**Centre lines of a one-bit image** (`core/drawing/centerline.h`, `core/image/bitset.h`; the building block of the
line drawing, ADR-000215 stage B). A mask is held as a `BitImage`, one bit per pixel. `thinZhangSuen` thins it in place
to a one-pixel, 8-connected skeleton (Zhang-Suen; each sub-iteration decides from the image as it was before it,
using two rows of removal flags, so the result equals the parallel algorithm's; pixels outside count as clear).
`traceCenterlines` follows the skeleton without writing to it. A neighbour on a diagonal counts only where neither
pixel beside it is set; pixels with other than two neighbours are nodes, recognised from the skeleton itself (no list
is kept). Every chain is walked from each node
(nodes in raster order, neighbours in the order NW, N, NE, W, E, SW, S, SE) and kept once: a chain between two nodes
from the node first in raster order, a loop through one node in the direction whose first step comes first; then the
closed loops without a node, from their first pixel in raster order. A chain with a free end and a junction that is
shorter than `spur` pixels is dropped. A kept chain is smoothed (two passes of `(p[i-1] + 2 p[i] + p[i+1]) / 4`, ends
kept, chains of fewer than 4 points unchanged; exact, in sixteenths of a pixel), simplified with OpenCV's
`approxPolyDP` (ported: Ramer-Douglas-Peucker with its segment distance and its final clean-up of nearly straight
points; a chain whose ends coincide is treated as closed, as OpenCV does) to `eps`, and dropped when shorter than
`minLen`. Skeleton and strokes equal those of `tools/vectorize/vectorize.py` and the design prototype for the same
mask (test `centerline_trace_gives_the_prototypes_strokes_in_its_order`). A chain is walked once to decide whether it
is kept and again into a buffer sized to it (4 bytes a pixel; the smoothing works in place in it).

**Line drawing, stages A and C and the ink map** (`core/drawing/line_drawing.h`; ADR-000215). The input is the
picture's part of the framed canvas (`srcW` x `srcH` bytes, at most 160 wide) and a working size `w` x `h`: the
picture fitted into the area inside the margin at `K` pixels per drawing unit (`lineWorkingSize`). Every blur is the
prototype's integer Gaussian: kernel to `ceil(3 sigma)` (at least 1), weights `round(g * 4096)` with the remainder on
the centre, a pass across and a pass down, each `(sum + 2048) >> 12` to a byte, borders replicated, none under
sigma 0.15. The blurs run on the canvas in bands (a ring of `2R + 1` rows blurred across, two output rows kept), and a
working row is upsampled from two blurred rows with OpenCV's `INTER_LINEAR` coefficients and order of operations
(byte / 255 as float); no grey image at the working size exists. With `sc = w / srcW`:

* **A, lines.** `g1` = blur `1.2 K / sc`, `g2` = blur `1.92 K / sc`; a pixel is line where
  `21 g1 - 20 g2 < 0.75 + atanh(-0.5) / 8` (float). Specks under `(1.0 K)^2` pixels are removed (none for K <= 1).
  Then stage B (centre lines above) with `spur 6 K`, `eps 0.3 K`, `minLen 0.8 K`.
* **C, tone.** For the levels 0.35 and 0.6: blur `1.5 K / sc`, upsampled, below the level, then islands under
  `(2 * 3.4 K)^2` pixels removed (`removeSpecks`: a fill bounded to that many pixels starts only at a pixel with no set
  W, NW, N or NE neighbour, and a fill that stays under the bound is cleared; exact, memory the fill's own list). The
  mask is hatched (`hatchMask`) at 45 and 105 degrees, spacing `3.4 K`: lines at `spacing / 2 + k spacing` along the
  normal, sampled every half pixel (rounded to the nearest pixel, half to even); a run inside the mask of at least
  `1.0 K` is a stroke; then for each pair of neighbouring lines the end of each run of line k (forward on even k,
  backward on odd k), in row order, is joined to the nearest free start on line k + 1 within 2.5 spacings whose
  segment stays inside the mask. Strokes come out as the prototype's: every run line by line, then every join.
* **Ink map** (for the route, made last): the picture upsampled to the working size and rounded to bytes, blurred
  there with `0.5 K` (a ring of rows at the working width), dark below 0.6, widened by OpenCV's ellipse of radius
  `round(0.8 K)` (none under half a pixel), marked on cells of `round(c K)` pixels (`c` = 2, 2, 4, 4, 8 units for tiers
  1-5): one bit a cell. `paper(a, b)` is the share of 24 samples of the segment on unmarked cells times its length.

The edge, tone and ink masks equal the prototype's bit for bit and the strokes point for point (within the stroke
IR's 1/8 pixel) on a piece of a gallery picture at K = 1 and 0.5 (`line_drawing_masks_match_the_prototype`,
`line_drawing_strokes_match_the_prototype`). Strokes shorter than 0.001 pixel or of one point are not stored (the
route could not draw them). Each stage frees its memory before the next; the peaks of stages A-C on the nine regression
pictures, with a 2 KB stroke buffer spilling to a file, are 28.3, 28.3, 17.7, 10.6 and 7.0 KB at tiers 1-5
(`line_drawing_memory_stays_within_the_tier_and_never_holds_a_grey_image`, `SOT_MEMLAB=1`). Cancel is checked every
8 rows (A, C, ink), every 32 rows per thinning pass, every 16 rows of nodes and every 8 hatch lines, and each check
lets the device's other tasks run.

**Line drawing, stage D: the route** (`core/drawing/line_route.h`; ADR-000215). The strokes of stages A-C come out
unordered; the route orders them into one line (an Etch A Sketch cannot lift the stylus) that goes back over its own
strokes wherever they connect and crosses blank paper only between parts no stroke connects (SOT-DRAW-002,
REQ-CHAT-20261206-001, ADR-000220), and writes it as an ordered stroke IR (records of at most 64 points, each starting
where the one before ended, every point kept in the working frame). It grew from the prototype's `route_tiled` /
`route_postman`; the planner routes every other unordered set with it too (section 8):

* **Tiles.** The strokes are split by their midpoints (the mean of the two ends, in 1/16 pixel) into tiles of at most
  `tileCap` ends (1024, 384, 384, 256, 64 at tiers 1-5): a region is counted on a grid of up to 1024 cells by one read of
  the IR's record heads (up to 16 regions per read), split at the median cell of its longer side, recursively, and a
  single cell holding too many is counted again on a finer grid. The prototype splits at the exact median of the
  midpoints; the grid needs no list of midpoints. When the tiles' list would not fit an eighth of the memory, the
  regions are found first (the same way) and each region's tiles when the line reaches it. Tiles are visited nearest
  first (their centre from the grid) from where the line stands, starting at the top-left corner; a tile's strokes are
  gathered by another read of the heads (with those of the nearest tiles that fit an eighth of the memory).
* **Graph.** In a tile, ends within 1 pixel are one node (numbered by its smallest end; the position, the mean of its
  ends, kept in single precision). Strokes are cut where they touch another within 1 pixel (`contact`): the contact
  is a node of both (one per run of touching segments; every contact that joins two parts, at most a quarter of the
  strokes' count more). Parts that nearly touch are then joined across the gap at their closest points, in passes of
  growing reach (`gap` 3 pixels, then 1.5 times more up to `gapReach`, 12 drawing units in the pipeline): the line
  jumps the gap there, counted as blank paper. The parts still apart are joined by the cheapest bridges, a bridge
  costing the blank paper it crosses on the ink map plus 0.05 x its length: the minimum spanning tree over each node's
  12 nearest nodes in other parts (Borůvka); parts still apart are joined smallest first to their cheapest of 32, 128,
  ... nearest nodes. A bridge whose straight line crosses blank paper follows the ink map's inked cells when they
  connect its ends (section 8: every segment of the way on inked cells), else it is drawn straight and counted.
* **Pairs.** Nodes of odd degree are paired only by retracing: each with its `candidates` (4, then 2) nearest by way
  along the lines and bridges (Dijkstra up to `reach`, 500 units, cost 0.05 x the way), in the order (cost, node,
  node); a node's candidates are made again when it needs its next one, in up to six rounds, then without the reach
  limit until every node is paired (the graph is connected). The most expensive pair is left open as the line's ends;
  in a later tile the one of the 64 most expensive whose end is cheapest to reach from where the line stands. A pair
  adds the edges of its way again: no straight line ever pairs two ends.
* **Line.** An Euler walk (Hierholzer, edges in their order) from the open end nearer the frame's border (first tile)
  or nearer where the line stands; the way in from where the line stands goes over the ink map's inked cells, or is a
  counted bridge; each stroke's points are read back from the IR in the walk's direction; consecutive points closer
  than 1e-4 pixel are one.
* **Ink map.** The route's own: one bit a cell for every stroke of the IR and every bridge drawn; in the pipeline on
  cells of about 2 drawing units (`round(2 K)` pixels, at least 1), taken from the tier's memory after the stages'
  map of the picture is given back.

Every order is fixed: nearest nodes by (squared distance, index), Dijkstra settles by (distance, index) and keeps the
first shortest predecessor, union-find roots are the smallest member, so a second run writes the same line. On tiles of
654, 200 and 354 strokes of a gallery picture (`tests/unit/line_route/fixtures.txt`) every stroke segment is in the
line and the blank paper the line crosses, measured against the strokes, is within the route's counted bridges
(`line_route_tile_goes_back_over_ink_and_crosses_blank_paper_only_on_its_bridges`). Memory: the
nodes, edges and search arrays of a tile are counted against the route's memory (the tier's need less the ink map,
`lineRouteMemory`); a tile that does not fit is routed in two halves, each entered from where the line stands, and so
on: its strokes ordered along the longer side of the box of their ends' midpoints (noted when the tile's strokes are
gathered; an in-place heap sort, nothing read and nothing held), the first half first. The parts still to route are a
list, not recursion, so the stack a conversion uses does not depend on how often a part is halved (the device's
conversion task has 12,288 bytes; REQ-CRASH-20261206-001, ADR-000221). A part one and a half times as large as one that
did not fit is halved without being tried. Each tile keeps the strokes it reads in a cache in the scratch arena's far
end (at most a quarter of the route's free memory and 8 KB; never the heap; given back first when memory is short), so
each stroke is read from the store about once: on the device the store is a scratch file on the memory card, each read a
seek (`line_route_reads_each_stroke_about_once_with_an_arena`: Portrait at Tier 2, 13,856 reads without the cache and
1,142 with it; the line is the same). On the nine regression pictures the route's peak with the ink map is 44.6, 31.3, 19.1, 13.0 and 6.7 KB at
tiers 1-5 (within 44, 31, 19, 13 and 7 KB; 2026-12-06, with the strict joins), the IR read 1-19 times at tiers 1-2 and up to 211 times at Tier 5 for
the densest texture (`line_route_memory_stays_within_the_tier`, `SOT_MEMLAB=1`). Every segment of every stroke is in
the line, the records continue one another, all points lie in the frame and a second run writes the same line
(`line_route_draws_every_stroke_once_in_one_line_in_the_frame`). Cancel is checked every 64 nodes, candidates and
walk steps and every 1024 heads read.

**Line drawing in the pipeline** (`line_drawing`, drawn by the Outline style; the **Lines** look and built-in profile,
ADR-000215). Every picture can use it; it is the default look of every new picture (section 10). The stages:

1. `frame`: the picture is framed and adjusted as for any algorithm (crop, rotation, scale, brightness, contrast,
   gamma, invert), always at detail 5 (`kLineDrawingDetail`, 160 px wide on the device and on the desktop alike);
   `detail` and `threshold` are not used. This canvas is the converted image ("tone"); nothing is converted.
2. The tier: `chooseLineTier` takes the finest of the five tiers (table) whose need fits the work memory free now
   (`ResourceLimits::workBudget()`: on the device the free heap less 20 KiB, section 11; on the
   desktop unlimited). If not even Tier 5 fits, the conversion fails with `OutOfMemory` ("Not enough free memory for
   a line drawing: it needs 7 KB, N KB is free"). A tier below 1 is reported in the conversion's note ("Less detail:
   the free memory (N KB) allowed line drawing tier T of 5 (K px per unit).").

   | Tier | K (px per unit) | Tile cap | Candidates | Stages' ink cell (units) | Need |
   |---|---:|---:|---:|---:|---:|
   | 1 | 1 | 1024 | 4 | 2 | 44 KB |
   | 2 | 1 | 384 | 2 | 2 | 31 KB |
   | 3 | 0.75 | 384 | 2 | 4 | 19 KB |
   | 4 | 0.5 | 256 | 2 | 4 | 13 KB |
   | 5 | 160/519 | 64 | 2 | 8 | 7 KB |

3. `lines`: stages A-C (above) read only the picture's pixels of the canvas (`framePlacement`, `core/image/convert.h`:
   the rectangle `frameImage` fills; the rest of the canvas is white margin of the frame) and make the strokes at
   the picture's size in the working frame: the working frame is the area inside the margin at K pixels per drawing
   unit (at most 2000 pixels a side), and the picture's size in it is `fitFrame` of the same crop, rotation and scale
   in that area, unrounded until it is a whole number of working pixels. The strokes go into an unordered stroke IR
   (scratch file `lines.scratch` with the stroke buffer of `strokeMemoryBytes`), with the ink map.
4. `route`: stage D into an ordered stroke set (scratch file `0.scratch`), with the tier's tile cap and candidates,
   `reach` 500 K pixels, `gapReach` 12 K pixels and the tier's route memory; the stages' ink map is freed before it
(the route makes its own of the strokes) and the unordered IR after it. The route
   works in the picture's frame and writes its line at the picture's offset in the working frame: centred as
   framing centres it, exactly (the canvas holds it only to a whole canvas pixel, about 3 drawing units, which put
   a picture up to 1.6 units to one side), plus half a pixel, because the stages give a pixel's centre as its index
   while the frame, like every other style, has pixel i over [i, i + 1). A picture with no lines at all fails with
   `InvalidArgument` ("The picture has no lines to draw").
5. `plan`: the planner draws the ordered set as written (no reordering, no joins and no join routing: the route's
   line is already one), mapping the working frame into the area inside the margin, so the border walk of the way
   in runs along the margin. `simplify` is in tenths of a working pixel, and a working pixel is 1/K drawing units,
   so it is scaled by K (at least 1 when not 0) to keep the same tolerance in drawing units at every tier.

Progress is 0-50 % during `lines` and 50-90 % during the route; the planning then reports its own. Cancel is honoured
at every check of stages A-D (above) and of the planner. The route uses the tier's memory on every platform, so the
desktop and the device draw the same line from the same tier; only the tier can differ, with the free memory.

An SVG artwork shown with the Lines look is drawn as its own lines (`vector`, above); the Lines look sets `vector` for
an artwork with an SVG and `line_drawing` for any other (`applyLook`, `core/image/looks.cpp`).

The device runs the PC's line algorithm (`tools/vectorize/vectorize.py`, SOT-GAL-007) with fixed defaults on the
stored 160 px picture, while the PC searched the settings for each picture on the full photo: 92.4 against 94.6
accuracy on the gallery's 24 pictures. The device does no such search: each candidate would have to be drawn and
scored (REQ-CHAT-20261205-017).

**Looks.** The simple mode offers three looks (`looks()`, `core/image/looks.cpp`): Lines (above), Pattern (Bayer,
Raster: `bayer_size` 1, `bayer_spread` 70, `raster_spacing` 3, `raster_amplitude` 100, `contrast` 10) and Crosshatch
(the Portrait preset, Grayscale and Crosshatch, with `hatch_angle` 0 and `hatch_tone` 60). Pattern's mark height and
spread and Crosshatch's angle and tonal balance were measured over rounds of simulated drawings against 50 pictures
(REQ-CHAT-20261205-003, `docs/audits/look-settings-evaluation.md`): against the values before (`bayer_spread` 100,
`raster_amplitude` 80; `hatch_angle` 45, `hatch_tone` 50) the balanced measure rose from 69.2 to 74.7 and from 64.2 to
70.0, in every class of picture, for 13 % and 14 % more drawing time. The first hatch layer is level with the knobs:
such a line is drawn by one knob, without a diagonal's stair steps. The full mode's Portrait preset is unchanged, every
look keeps Shortest joins (the only ones routed back over ink) and the default `simplify`, and Lines keeps the line
drawing's values (a search found +1.4 accuracy with more blank paper and worse tone on photographs: not taken). Photo, Halftone, One line, Line art, Sketch and
Outline + shading were retired (REQ-CHAT-20261205-017, ADR-000218); `retiredLook()` still recognises their
algorithm and style pairs, so that a picture saved with one opens on Lines (artwork metadata format 2,
`kArtworkMetaVersion`, `core/storage/library.h`). Their algorithms and the full mode's profiles are unchanged.

## 7. Drawing styles

A style turns marks into strokes: polylines in working-pixel coordinates. A style knows nothing about motors or units.
Which style can draw which algorithm's output is fixed by `isCompatible()`:

| Style \ Algorithm | Threshold | Floyd-Steinberg | Bayer | Halftone | Stippling | Contour | Grayscale |
|---|---|---|---|---|---|---|---|
| Raster (`raster`) | yes | yes | yes | yes | - | - | yes |
| Connected path (`connected`) | yes | yes | yes | yes | yes | - | - |
| Outline (`outline`) | yes | - | - | - | - | yes | - |
| Crosshatch (`crosshatch`) | - | - | - | - | - | - | yes |
| Sketch (`sketch`) | - | - | - | - | - | yes | yes |
| Outline + shading (`outline_shade`) | - | - | - | - | - | yes | yes |

SVG lines (`vector`) is drawn by Outline only: its strokes go straight to planning.

An incompatible pair is rejected when settings are loaded (`InvalidArgument`) and again by `generateStrokes()`
(`Unsupported`).

A style returns one or more stroke sets. A set is either *ordered* (drawn as given), *unordered* (the planner may
reorder and reverse its strokes), or *generated* (strokes are produced one at a time while the planner consumes them,
so the whole drawing never exists in floating point).

**Raster.** A generated serpentine. Scan lines sit every `raster_spacing` pixels (horizontal or vertical,
`raster_direction`); even lines run forward, odd lines backward. Every scan line is drawn over its full length whether
or not it carries marks. At each pixel position the darkness of the band of `spacing` rows the line stands for is
averaged (mask: share of marked pixels; tone: `1 - tone/255`). Where it is at least 0.08 the line makes a triangular
tooth one pixel wide and `spacing * raster_amplitude/100 * 0.9 * darkness` high, on the side of the next scan line.
Adjoining teeth share a point. Each scan line is one stroke; the join to the next line is a short line at the canvas
edge. The exact upper bound of the point count is known before any stroke is generated and is given to the planner.

**Connected path.** One tour through all marks. The points are the dots when the algorithm produced dots, otherwise
the centres of all mask pixels; every mark is visited, none is dropped. The tour is a greedy
nearest-neighbour tour that starts from the point nearest to `(0,0)`, improved by 2-opt restricted to a sliding
window: window 80 and up to 4 passes at Maximum quality, window 40 and up to 2 passes at Balanced, none at Fastest.
The tour is a list of mark numbers (the index of a dot, or a pixel number), not a copy of the points. With a
working-memory limit it is built in bands: consecutive rows holding at most `workBudget / 16` marks (at least 256)
are ordered at a time, each band starting where the previous one ended, so the tour needs about 6 bytes per mark of
one band however many marks the image has. Without a limit there is one band, the plain tour. A
dot with a radius of at least 1 pixel (halftone) is drawn as a small diamond with half-diagonal `0.8 * r` around its
centre. The tour is handed to the planner in pieces of 48 points; there are no separate joins, the tour itself is the
line.

**Outline.** For a Contour mask the edge pixels are traced directly. For a Threshold mask the boundary pixels are
traced: marks with at least one empty 4-neighbour (outside the image counts as empty). Tracing follows 8-connected
pixels (4-neighbours preferred) in both directions from a seed; a branch starts a new chain. Chains shorter than
`contour_min_length` pixels are dropped, the rest are simplified with a tolerance of `contour_simplify / 10` pixels.
The set is unordered: the planner chooses order and direction and joins the chains (section 8: with Shortest joins one
route over the set's own lines).

The minimum length and the simplification are the chain's, whatever the working memory (REQ-CHAT-20261206-018). A
chain of at most as many points as one stroke may hold (`workBudget / 96`, 64..4096; without a limit every chain) is
held as a stroke, filtered and simplified. A longer one is never held as points: every traced pixel of the mask's
working copy keeps the step to the next pixel of its chain, so the chain is gone over there, from its first pixel:
its length is summed for the minimum length, and the simplification marks the points it keeps in the same copy,
comparing the same distances in the same order as for a chain held in memory. The line is then stored in strokes of
at most that many points, each beginning on the point the one before ended on. Put end to end, those strokes are
point for point the stroke stored without a limit: no piece is dropped, no point moved, none added. What depends on
the working memory is only the number of strokes a line comes in, and through it the planner's part (section 8),
which takes the strokes as they come: the end of a piece is the end of a stroke (a node of the route), what the
planner draws is simplified record by record (stroke by stroke without a route), and the pieces may be drawn in
another order and direction. The path of an outline drawing is therefore not promised to be the same at every
working memory; the lines it follows are. Going over a long chain costs time instead of memory: on the
host about twice the tracing of the same chain held in memory (0.8 ms against 0.4 ms for one chain of 4,600 pixels,
where simplifying it piece by piece took 0.1 ms; on the nine regression pictures 0.6 to 1.9 times the time before,
3.2 times in one case; not measured on the board); `generateStrokes()` passes its `Progress`, which is asked every
4,096 steps, so the platform's other tasks run meanwhile and the conversion can be cancelled.

**Crosshatch.** Up to four layers of parallel lines at `hatch_angle` plus 0, 90, 45 and 135 degrees. With
`balance = 2 * (1 - hatch_tone/100)`, layer `k` (1-based) of `L` draws where darkness exceeds
`clamp(k / (L + 1) * balance, 0.05, 0.95)`, so darker areas receive more layers. With adaptive hatching the line step
is halved and every second line only draws where darkness exceeds `limit + 0.5 * (1 - limit)`. Lines are sampled every
pixel with bilinear interpolation; each dark run becomes a two-point segment, runs shorter than 2 pixels are dropped.
Lines alternate direction (serpentine). The set is unordered: with Shortest joins the planner draws it as one route
over its own segments (section 8), so the order and direction the segments are drawn in and the joins between them are
the route's, and follow the working memory (section 11). The segments themselves do not: `crosshatch()` takes no
limit, and the set handed to the planner is the same at every working memory, segment for segment (test
`memory_crosshatch_hands_the_planner_the_same_strokes_at_every_working_memory`).

**Sketch.** When `outline_density > 0`, outlines are traced as in Outline and each line is repeated `sketch_passes`
times with random displacement of up to `sketch_irregularity/100 * 1.6` pixels per coordinate (segments longer than 6
pixels get intermediate points; every second pass runs backward). The outlines form an unordered set. When
`shading_density > 0` a second set follows, unordered too (the planner routes it over its own ink, section 8): one
hatch layer at a fixed 50 degrees, spacing `clamp(14 - shading_density / 10, 3, 14)`, tone balance 35 %, roughened
once. The random displacement is seeded from `seed`, the number of the line and the pass. A line is a stroke together
with the strokes that continue it, each beginning on the point the one before ended on (the pieces of a long outline;
no two chains share a point, and no two hatch lines): every pass goes on in its random sequence where the piece
before left it, from the displaced point it had reached. An outline in pieces is so displaced exactly as it would be
whole, and the lines after it keep their displacements (REQ-CHAT-20261206-018; before, the stroke index seeded it,
so one outline more in pieces changed every stroke after it). A roughened line of more points than one stroke may
hold (`workBudget / 96`, 64..4096) is stored in pieces that share their end points. The line segments Sketch draws
are therefore the same, coordinate for coordinate, at every working memory; the strokes they are divided into are
not (a piece of pass 2 is stored after the same piece of pass 1, not after the whole of pass 1). With both densities
at 0 there is nothing to draw and planning fails.

**Outline + shading.** When `outline_density > 0`, traced outlines (unordered set), then, when `shading_density > 0`,
a crosshatch with the hatch parameters and a spacing of `clamp(hatch_spacing * (150 - shading_density) / 100, 2, 24)`.
With both at 0 there is nothing to draw and planning fails.

Edges for Sketch and Outline + shading: the edge threshold is scaled to `(160 - outline_density)` percent of
`edge_threshold` (clamped to 5..250). The Contour mask from the conversion is reused only when the algorithm is
Contour **and** `outline_density` is exactly 60; in every other case edges are detected again from the tone image with
the scaled threshold. The drawn outlines can therefore differ from the Contour mask shown as the converted image. In
both styles `outline_density = 0` draws no outlines.

## 8. Planning and optimization

`planPath()` builds the final path and quantizes it while building, so only the stroke currently being joined is held
in floating point.

1. The path starts with `(0,0)` and, with a margin `m`, the area's corner `(m,m)`.
2. With Shortest joins (and `PlanOptions::routeJoins`, default on) an unordered set is drawn as one **route** over
   its own strokes (below): the stylus cannot lift, so the route goes back over drawn lines instead of drawing new ones
   over blank paper (SOT-DRAW-002, REQ-CHAT-20261206-001). Otherwise (Artistic joins, or routing off) an unordered set
   is ordered greedily: the next stroke is the one whose nearer end is closest to the current position; it is reversed
   when its far end is the nearer one; while nothing has been drawn yet, the first stroke is instead the one with the
   best **way in**: the end with the lowest `distance to the nearest border point + walk along the border / 10` (a
   pixel of line going in weighs as much as ten along the edge). Ordered and generated sets are taken as they come.
   Sets are never mixed.
3. Each stroke is simplified with Ramer-Douglas-Peucker. The tolerance in working pixels is
   `simplify / 10 * quality tolerance factor`.
4. Points are clamped to the working canvas. The first stroke of the drawing, when it is closed (an outline: first
   and last point within 0.5 pixel) and not part of a route (a route chooses its own start, below), is turned to start
   at its point with the best way in. The path then walks along the canvas border from the corner to the border point
   nearest the stroke's start (clockwise: top, right, bottom, left; or anticlockwise when that is shorter; of equally
   near border points the one the shorter walk reaches) and joins the stroke from there.
5. The stroke is joined to the current position. *Shortest*: a route's strokes continue one another (its joins are
   its own); any other join (between sets, or inside an ordered set whose strokes do not continue one another) goes
   back over ink when ink connects its ends (below, **joins over ink**), else it is a straight bridge, counted.
   *Artistic*: joins of at least 6 pixels become a quadratic curve bulging 10..22 % of their length to a random side
   (seeded from `seed`), in `clamp(length / 4, 2, 24)` segments, clamped to the canvas. Shorter joins stay straight.
   Artistic joins are never routed (a setting of the full interface).

   **Routes (REQ-CHAT-20261206-001, ADR-000220).** `routeLineDrawing()` (`core/drawing/line_route.h`), the router
   of the Lines look, turns the set into one line in its working frame:

   * The strokes are split in space into tiles of at most `tileCap` stroke ends (1,024 for the planner's sets).
   * In a tile, stroke ends within 1 pixel are one node, and strokes are cut where they touch another (within
     `contact`, 1 pixel): the contact is a node of both.
   * Parts that nearly touch are joined across the gap at their closest points: within `gap` (3 pixels), then in
     passes of 1.5 times the reach up to `gapReach` (12 drawing units). The line jumps the gap there; the gap is
     counted as blank paper.
   * The remaining parts are joined by a minimum spanning tree over the nodes (Boruvka), a bridge costing the blank
     paper it crosses on the ink map plus 0.05 x its length: the fewest and shortest bridges. A bridge whose straight
     line crosses blank paper goes over the ink map's inked cells when they connect its ends (a breadth-first search,
     4 neighbours, in a window around the ends, then their distance, then the whole map; a window too large for the
     memory is searched on coarser cells first and each step is then found on the map's own cells; the way is pulled
     straight wherever the straight line stays on inked cells, and no segment of it leaves them); else it is drawn
     straight and counted.
   * Odd nodes are paired only by going back over the drawn lines (Dijkstra over the pieces and bridges, nearest pairs
     first within `reach`, 500 drawing units, then however far: the graph is connected); a straight line never pairs
     two ends. The dearest pair is left open; its node with the best way in starts the line (the tile the line starts
     with also has its point with the best way in as a node, so an outline starts there).
   * The line is the Euler walk of the result (Hierholzer). The way in from the tile before goes over ink, or is a
     counted bridge.
   * The ink map has one bit per cell for every stroke of the set and every bridge drawn; for the planner's sets on
     cells that keep it within `min(8 KB, memory / 4)`, for the Lines look on cells of about 2 drawing units.
   * Memory: the planner gives the route the work memory free (`PlanOptions::routeMemoryBytes`); a way's search takes
     3 bytes a cell while it is open (`memory / 24` cells, within 256 .. 4,096). A tile holds at most `memory / 64`
     ends (384 in 24 KB, 96 in 6 KB); one that does not fit is routed in halves, as the line drawing's (section 6). At
     the least work memory a conversion is given (6 KB) the gallery's pictures convert in every look
     (`join_rule_gallery_pictures_convert_in_every_look_in_little_memory_on_a_bounded_stack`); a 160-pixel picture's
     ink map is then in 2-pixel cells. When the memory cannot be had at all, the conversion is refused with "The drawing's lines cannot be
     joined without crossing blank paper in the memory free now; lower the detail or try again with fewer apps
     running": the joins are never made straight for want of memory.

   **Joins over ink.** When the drawing has an ordered set whose strokes do not continue one another, or two or more
   sets that are not generated, the planner keeps one ink map of every stroke of the stored and in-memory sets (ink
   still to come; generated raster sets are not known in advance) and of everything drawn, joins included. Such a join
   goes over the inked cells (`inkWay()`, the same search) when they connect its ends, else it is a straight bridge,
   counted. The first join (the way in) walks the border (step 4). Generated sets (Pattern's scan lines, the connected
   path) are joined by their own scan-line steps along the edge and the tour's own edges.

6. Points are scaled to drawing units (`m + x * (drawWidth - 2m) / W`, `m + y * (drawHeight - 2m) / H`), rounded,
   clamped to `[m, drawWidth - m] x [m, drawHeight - m]`; a point equal to its predecessor is dropped. The canvas
   border is therefore the margin's line.
7. Adjacent collinear segments that continue in the same direction are merged. A reversal along the same line is kept.
   This never changes the drawn line.

Quality profiles:

| Quality | Simplification tolerance factor | Speed factor | Connected-path 2-opt |
|---|---|---|---|
| Maximum quality | 0.5 | 0.6 | window 80, 4 passes |
| Balanced | 1.0 | 0.8 | window 40, 2 passes |
| Fastest drawing | 2.0 | 1.0 | none |

The speed factor multiplies the configured default drawing speed (`MotionSettings::kinematics`), for the estimate and
for the actual run.

**Statistics** (`PathStats`): points, movements (points - 1), total length in drawing units, connector length,
blank paper crossed and bridges, direction changes (every vertex that is not a straight continuation), stroke count
and bounding box. The connector length is the sum of the straight distances between the end of one stroke and the
start of the next (including the walk along the border and the line in to the first stroke; not the diagonal across
the margin; a join over ink by its own length; for a route, what it goes back over and its bridges), measured in
working pixels and multiplied by the mean of the two scale factors. `blankLength` is the blank paper crossed inside
the drawing by bridges between parts no ink connects (gaps, bridges, straight joins, the line drawing's route
included), in drawing units, and `bridges` their number (REQ-CHAT-20261206-001). For
Artistic joins it is the chord, not the curve, so it understates slightly. For the Connected path it only counts the
tour edges between the 48-point pieces and is not meaningful.

**Time estimate.** `estimateDrawingTime()` plans vertex speeds in a sliding window of 96 vertices, committing 64 at a
time, so memory is constant. Corner speed follows a junction-deviation model (`v = sqrt(accel * jd * s / (1 - s))`,
`s = sqrt((1 + cos) / 2)`; straight on gives the maximum speed, a reversal the minimum speed), limited by a backward
(braking) and a forward (acceleration) pass. Each segment is timed as a trapezoid. Each window assumes it must be able
to stop at its end, which makes the estimate slightly conservative. With default motion settings the maximum speed is
90 units/s times the speed factor, acceleration and deceleration 400 units/s^2, junction deviation
`0.05 + smoothing/100 * 1.5` = 0.65.

**Path preview.** `renderPath()` draws the path, joins included, as one-pixel lines into an existing image, scaled by
`(imageWidth - 1) / drawWidth`. It can render only the first N segments.

## 9. Parameters

All parameters are integers defined in one table (`core/image/settings.cpp`). Setting a value through the API clamps
it to the range; loading settings from JSON rejects out-of-range values, ignores unknown keys and keeps defaults for
missing keys. "Applies to" is what the table declares (it drives which controls the user interfaces show).

| Key | Label | Range | Default | Unit | Applies to |
|---|---|---|---|---|---|
| `algorithm` | Algorithm | 0..8 | 1 (Floyd-Steinberg) | choice (7 SVG lines, 8 Line drawing) | all |
| `style` | Drawing style | 0..5 | 0 (Raster) | choice | all |
| `connect` | Connections | 0..1 | 0 (Shortest) | choice: Shortest, Artistic | planning |
| `quality` | Quality | 0..2 | 1 (Balanced) | choice | planning |
| `brightness` | Brightness | -100..100 | 0 | - | all |
| `contrast` | Contrast | -100..100 | 0 | - | all |
| `gamma` | Gamma | 20..500 | 100 | x0.01 | all |
| `threshold` | Threshold | 0..255 | 128 | gray level | declared for all but line_drawing; used by threshold, floyd, bayer, stipple (even) |
| `invert` | Invert | 0..1 | 0 | Off, On | all |
| `crop_x` | Crop left | 0..90 | 0 | % | framing |
| `crop_y` | Crop top | 0..90 | 0 | % | framing |
| `crop_w` | Crop width | 10..100 | 100 | % | framing |
| `crop_h` | Crop height | 10..100 | 100 | % | framing |
| `rotation` | Rotation | 0..3 | 0 | quarter turns (0, 90, 180, 270 deg) | framing |
| `scale` | Scale | 25..200 | 100 | % | framing |
| `detail` | Detail level | 1..10 | 5 | - | framing (not line_drawing: its resolution follows the free memory) |
| `dither_strength` | Diffusion | 0..100 | 100 | % | floyd |
| `bayer_size` | Matrix size | 0..2 | 1 (4x4) | 2x2, 4x4, 8x8 | bayer |
| `bayer_spread` | Pattern strength | 10..100 | 100 | % | bayer |
| `halftone_spacing` | Dot spacing | 3..24 | 6 | px | halftone |
| `halftone_dot` | Dot size | 20..150 | 100 | % | halftone |
| `halftone_pattern` | Pattern | 0..2 | 1 (Diagonal grid) | Square grid, Diagonal grid, Lines | halftone |
| `stipple_density` | Point density | 1..100 | 40 | % | stipple |
| `stipple_spacing` | Min spacing | 1..12 | 2 | px | stipple |
| `stipple_distribution` | Distribution | 0..1 | 0 (Tonal) | Tonal, Even | stipple |
| `seed` | Random seed | 1..9999 | 1 | - | stipple; styles sketch, connected (also seeds Artistic joins in every style) |
| `edge_threshold` | Edge threshold | 5..250 | 24 | - | contour; styles sketch, outline_shade |
| `edge_blur` | Noise reduction | 0..4 | 1 | passes | contour; styles sketch, outline_shade |
| `contour_simplify` | Contour simplify | 0..50 | 8 | x0.1 px | styles outline, sketch, outline_shade |
| `contour_min_length` | Min contour length | 2..60 | 6 | px | styles outline, sketch, outline_shade |
| `raster_direction` | Raster direction | 0..1 | 0 (Horizontal) | Horizontal, Vertical | raster |
| `raster_spacing` | Line spacing | 1..12 | 3 | px | raster |
| `raster_amplitude` | Mark height | 10..100 | 80 | % | raster |
| `hatch_layers` | Hatch layers | 1..4 | 2 | - | crosshatch, outline_shade |
| `hatch_angle` | Hatch angle | 0..179 | 45 | deg | crosshatch, outline_shade |
| `hatch_spacing` | Hatch spacing | 2..24 | 5 | px | crosshatch, outline_shade |
| `hatch_adaptive` | Adaptive hatching | 0..1 | 1 (On) | Off, On | crosshatch, outline_shade |
| `hatch_tone` | Tonal balance | 10..90 | 50 | % | crosshatch, outline_shade |
| `sketch_passes` | Stroke passes | 1..4 | 2 | - | sketch |
| `sketch_irregularity` | Irregularity | 0..100 | 40 | % | sketch |
| `outline_density` | Outline density | 0..100 | 70 | % | outline_shade, sketch |
| `shading_density` | Shading density | 0..100 | 40 | % | outline_shade, sketch |
| `simplify` | Path simplification | 0..50 | 5 | x0.1 px | planning |

Pixel units are working pixels, so their size on the screen depends on the detail level.

## 10. Built-in profiles

Ten presets, never modified at run time. Values not listed are the defaults above. Lines is the default profile
(`drawing.profile`) since settings version 2 and the conversion of every new picture (ADR-000215).

| Profile | Algorithm | Style | Other settings |
|---|---|---|---|
| Lines | Line drawing (SVG lines for an artwork with an SVG) | Outline | detail 5 (not used) |
| Photograph | Floyd-Steinberg | Raster | contrast 10, detail 5, raster_spacing 3 |
| Portrait | Grayscale | Crosshatch | contrast 15, gamma 110, hatch_layers 3, hatch_spacing 4, detail 6 |
| Landscape | Contour | Sketch | connect Artistic, edge_threshold 20, sketch_passes 2, shading_density 30, detail 6 |
| High Contrast | Threshold | Raster | contrast 40, raster_spacing 2, detail 5 |
| Fine Detail | Floyd-Steinberg | Raster | quality Maximum, detail 9, raster_spacing 2, simplify 2 |
| Line Art | Contour | Outline | edge_threshold 28, edge_blur 1, detail 7 |
| Logo | Threshold | Outline | contrast 30, contour_simplify 5, detail 7 |
| Halftone Portrait | Halftone | Connected path | halftone_spacing 5, halftone_pattern Diagonal grid, contrast 15, detail 6 |
| Crosshatched Sketch | Grayscale | Outline + shading | connect Artistic, hatch_layers 2, outline_density 70, shading_density 50, detail 6 |

## 11. Resource limits

`ResourceLimits` (`core/image/image.cpp`). The embedded values are marked provisional in the code for the
ESP32-2432S028 (no PSRAM); `docs/PERFORMANCE.md` has the measurements behind them.

| Limit | Desktop | Embedded (ESP32) |
|---|---|---|
| `maxUploadBytes` (image file) | 16 MiB | 192 KiB |
| `maxSourceDim` (width or height) | 8192 px | 640 px |
| `maxSourcePixels` (width x height) | 40,000,000 | 76,800 (320 x 240) |
| `maxNormalizedDim` (stored long side) | 320 px | 160 px |
| `maxWorkingWidth` | 280 px | 160 px |
| `maxPathPoints` | 400,000 | 4,000,000 (the bound of the job format; free storage is reached first) |
| `maxMarkPoints` (upper bound of stipple points) | 400,000 | 20,000 (the working memory is reached first) |
| `workMemoryBytes` (memory a stage may use for its working structures) | unlimited | free heap minus 20 KiB, asked each time it is needed, at least 6 KiB (24 KiB where the platform reports no figure) |
| `strokeMemoryBytes` (stroke data kept in memory before it continues in a scratch file) | unlimited | 2,048 |
| `pathMemoryBytes` (encoded path kept in memory before it continues in a scratch file) | 64 MiB | 0 (the scratch file from the first point, through a 2 KB write buffer; with 8,192 the buffer doubled to 15,360 bytes and the board's SVG conversion failed) |
| `scratchArenaBytes` (the most a conversion's scratch arena takes) | 0 (none) | 64 KiB |
| `maxJobBytes` (imported job files) | 2 MiB | 48 KiB |
| `compactPreviews` (reduced bit depth for previews) | off | on |
| `lowMemoryThreshold` (free heap below which a conversion is reduced) | never | 110 KiB |
| `lowMemoryWorkingWidth` | - | 112 px |

On the ESP32 the stored artwork is never larger than the widest working image.

**The scratch arena** (ADR-000218, `core/common/arena.*`). On the device the processing task takes an arena when it
starts and gives it back when the conversion ends. Its size is what the conversion needs, at most `scratchArenaBytes`:
for Lines the picture with the canvas, the canvas with stages A-C at Tier 1 (31 KB) and the route at Tier 1 (44 KB),
the heap keeping 14 KB beside it; for Pattern and Crosshatch the picture with the canvas and then the canvas with the
mask, at 160 px when the heap keeps 28 KB beside it, else at 112 px (noted; keeping 28 KB, or 24 KB rather than not
converting). With the Wi-Fi on the conversion leaves the network 8 KB more (`kWifiHeapKeep`): the arena is that much
smaller, though not below 20 KB, and the stages' work memory keeps 28 KB of heap instead of 20 KB; should the
conversion run out of memory so, it is made again without the network's share before the arena is given up. A line
arena then keeps 2 KB more beside it for the radio's frames (`kRadioHeapKeep`), and an arena large enough for Tier 1
6 KB more again (`kWideHeapKeep`), else it stays below Tier 1's least and the line drawing takes Tier 3: with only the
share kept the board went down to 3,208 bytes free during Lines with the access point on. It is made of up to four heap blocks,
the largest first, when no single block is large enough (after the access point has been on); each allocation is
placed within one. A block is placed at the top of its free block when 8 KB of heap stay free meanwhile, so that what
the other tasks allocate during the conversion lands below it. `GrayImage`, `BitImage` and the line stages' arrays are
allocated in it through a scope (`ScratchScope`: the picture from its top, what is kept from its bottom); whatever
does not fit comes from the heap. The picture is read from a working copy on the internal store
(`/tmp/work-source.gray`, made once per picture); when no free block holds it whole it is read smaller to fit the
largest (`readGrayFileWithin`: the mean of the stored pixels each covers), with a note. At the end the canvas and mask
are written to `/tmp/work-tone.gray` and `/tmp/work-mask.gray` and read back for a preview
(`Application::convertedImage`); nothing large stays on the heap between conversions. When the attempt with the arena
runs out of memory the conversion runs once more without it at the reduced width; a line drawing keeps its working
width in that attempt (its tier follows the memory) and, should it run out again, is made at the reduced width (noted
"Memory is low: converted at reduced size"), so that a heap split into small blocks (after the access point was on)
lowers the line drawing instead of failing it.

Nothing the conversion allocates may outlive it inside the arena's block: a small block left there splits it, and
the next conversion finds a smaller largest block (on the board 57,332 bytes fell to 38,900 after the first
conversion, firmware ecdab20). The log keeps its entries in a text ring allocated once (`core/diagnostics/logger.*`:
80 bytes of text per entry, an entry allocates nothing), the line tiers' table is made at start-up, a style's dots
are given back once the path is planned, and the note handed to the workspace is copied out of the block. The host
model counts what the conversion's task leaves (none, in every model test); the console's `heapmap` shows what
splits the block on the board.

**Where the path goes.** The planner does not build the path in memory. It hands each point, once it is final, to a
sink (`IPathSink`, `planPathTo`): repeated points are dropped and collinear segments merged on the way (only the newest
point is held back, because the next one may extend it), and the statistics, the bounds check and the drawing-time
estimate are computed in the same pass. In the application the sink is a `PathStore` (`core/jobs/path_store.h`), which
keeps the path in the job file's path encoding: in memory up to `pathMemoryBytes`, beyond that in the scratch file
`/tmp/path.scratch` with a 2 KiB write buffer. The scratch file may take half of the free storage minus 32 KiB (the
other half is for saving the path as a job). Preview, job saving and the browser download read the path back as a
stream. The in-memory variant `planPath` (tools, tests) uses the same code with a vector as the sink, and the results
are identical point for point.

**Where the strokes go.** A style does not build `std::vector`s of strokes either. Every stroke set of a conversion
is a `StrokeStore` (`core/drawing/stroke_store.h`), held in one buffer up to `strokeMemoryBytes` and beyond that in a
scratch file `/tmp/strokes-<n>.scratch` (removed when the set has been planned, when the conversion is replaced, and
at start-up; a buffer that may spill is reserved once at `strokeMemoryBytes` + 256 bytes, so it never doubles). The bytes are the stroke IR v1 (ADR-000216), the same in memory and on storage, so a result does not
depend on whether the store spilled:

| Part | Content |
|---|---|
| header (16 bytes) | `SOTS`, version 1, flags (bit 0: the strokes are in drawing order), scale shift 3, 0, frame width and height in working pixels (u16 each, 0 when not given), 4 zero bytes |
| record | varint point count (at least 1), varint payload bytes, first point and last point as zig-zag varints, then the points between them as zig-zag varint deltas from the point before |
| end | varint 0, then the CRC-32 (little-endian) of every byte before it |

Coordinates are integers in 1/8 working pixel: a point is rounded to the nearest eighth when it is added (at most
1/16 pixel away; `strokeIrRound`). A traced or hatched line, whose points are a pixel or two apart, takes about two
bytes a point instead of eight. A record head (count, first, last) is read without its points, so the planner can
index a set it reorders and fetch one stroke at a time. A store that is damaged or cut short is reported as
unreadable (`IoError`), and `verify()` checks the structure and the checksum. Outline chains are filtered, simplified and stored one at a time; a
line of more than `workBudget / 96` points (64..4096) is stored in pieces that share their end points, so no single
stroke outgrows the working memory. The pieces put end to end are, point for point, the stroke stored without a
limit: the minimum length and the simplification are decided for the whole chain, which, when it is too long to
hold, is gone over in the mask's working copy instead of being copied (section 7, Outline; tracing one chain of 4,608
pixels in strokes of 64 points takes 1.3 KB beside that copy on the host, where tracing it without a limit takes
108 KB; test `memory_an_outline_of_any_length_is_simplified_whole_without_being_held_in_memory`). Sketch's roughened lines are
stored in pieces the same way, and are the same line segments whatever pieces they come in. The planner reads an ordered set in sequence. An unordered set (outlines,
the roughened lines of a sketch, hatching, the shapes of an SVG) is, with Shortest joins, drawn as one route (section
8): the route reads the store itself, tile by tile, in the work memory free then (`PlanOptions::routeMemoryBytes`, the
`workBudget`). Only where a set is ordered greedily (Artistic joins; routing off, which tests and comparisons use) does
the planner read the record heads into an index and apply the greedy nearest-end order to at most `workBudget / 48`
strokes at a time (`PlanOptions::orderBatch`, at least 32), batch after batch in the order the style produced them;
the points of one stroke are fetched when it is drawn. Without a working-memory limit there is then one batch, the
plain greedy order, and the path is identical point for point to planning from vectors (test
`memory_stored_strokes_are_ordered_like_in_memory_and_in_batches`). The densest conversion of the built-in artwork needs 65 KB of scratch storage for strokes and path
together (Rings, grayscale raster; test `memory_scratch_storage_of_the_densest_conversions_fits_the_internal_flash`
with `SOT_MEMLAB=1`, measured with the stroke IR v1).

A result that would exceed a limit is refused with an explanatory message. A path is never cut short to make it fit:

- Image file or dimensions too large: `TooLarge` at import, before decoding.
- A generated stroke set (raster, connected path) announces its point count. If the announced total exceeds
  `1.25 * maxPathPoints`, planning refuses with `TooLarge` before spending memory. The announced count is an upper
  bound before simplification, so a drawing can be refused here although the simplified path might have fitted.
- While joining, planning stops with `TooLarge` as soon as the path exceeds `maxPathPoints + 2`; the final path is
  checked against `maxPathPoints`.
- A path that does not fit in the storage available to the scratch file: `StorageFull`, with the available size in
  the message; the scratch file is removed.
- Strokes that do not fit in the free storage: `StorageFull` ("Storage is full: this drawing needs more working
  space than is free").
- Any failed allocation: `OutOfMemory`. With the working structures sized from the free memory this is the last
  resort, not an expected outcome: every algorithm and style at its densest settings converts on the device with the
  access point running (`docs/PERFORMANCE.md`, test
  `memory_every_style_at_its_densest_converts_within_the_device_heap`).
- A conversion with fewer than two path points: `InvalidArgument` ("The conversion produced nothing to draw").

Reductions that are applied and reported. `Application::startProcessing` sets a note on the workspace
(`Workspace.note`), which the API returns as `note` with the workspace state:

- **Low memory.** When the platform reports free heap below `lowMemoryThreshold`, the conversion runs with
  `maxWorkingWidth` lowered to `lowMemoryWorkingWidth`, instead of failing. The note names the width used and says
  when Wi-Fi is on. The length of the path is not reduced.
- **Stipple points.** When the working memory holds fewer stipple points than the density asks for, the note says
  how many of how many were placed.
- **The line drawing's tier.** Below Tier 1 the note says which tier the free memory allowed (section 6); another
  tier is another drawing.
- **A picture read smaller.** When no free block holds the stored picture whole it is read smaller, and the note
  gives the size (the scratch arena, above). The picture behind a picture's own SVG lines is only a view: it may be
  made at the reduced width (logged) or left out (noted); the lines do not depend on it.
- **Detail cap.** When the detail level asks for a wider working image than `maxWorkingWidth` (on the ESP32, detail
  levels 6..10 all give 160 pixels), the note says the detail level was limited.

The note exists only in the application. Code that calls `runConversionPipeline()` directly (command-line tool,
regression suite) gets the capped width without a message.

**What follows the working memory (SOT-IMG-004, REQ-CHAT-20261206-015).** The same picture, settings, limits and
working memory give the same result: the converted image, the strokes, the path point for point, its statistics and
the estimate (tests `regression_identical_settings_give_identical_results` without a limit,
`memory_the_same_working_memory_gives_the_same_result_twice_on_the_device_limits` for the three looks and the ten
built-in profiles at 24,576, 12,000 and 6,144 bytes). On the device the working memory is the free heap of the moment
(the table above), so it is not the same at every start, and the same picture and settings can give another result
from one conversion to the next. Not every part of a result follows it:

| Part of the result | Follows the working memory? |
|---|---|
| The converted image | No, for every algorithm but stippling (`memory_the_converted_image_is_the_same_at_every_working_memory_except_for_stippling`). Stipple points: their number, with a note. |
| Raster (Pattern, Photograph, High Contrast, Fine Detail) | No: the image, the path and the statistics are the same (`memory_pattern_and_the_raster_profiles_are_the_same_drawing_at_every_working_memory`). The set is generated and drawn as it comes; nothing of it is routed. |
| Crosshatch | The strokes no (`memory_crosshatch_hands_the_planner_the_same_strokes_at_every_working_memory`); their route yes (below). |
| Outline, Sketch, Outline + shading | The lines no (section 7; `memory_outlines_are_the_same_lines_at_every_working_memory_in_more_or_fewer_strokes`, `memory_sketch_draws_the_same_segments_whether_or_not_an_outline_came_in_pieces`); the number of strokes a long line comes in (`workBudget / 96` points a stroke, 64..4096) and the route yes. |
| Connected path | The marks no: every one is visited once (`memory_connected_path_in_bands_visits_every_mark_once`). The tour yes, when the marks do not fit one band (`workBudget / 16`, at least 256): other lines between the same marks. |
| Lines (the line drawing) | The tier yes, with a note; inside a tier nothing: the route has the tier's memory, not the moment's (`memory_a_line_drawing_is_the_same_at_any_working_memory_inside_its_tier`). |
| SVG lines | The strokes no (by the code: reading an SVG takes no working memory figure; not measured at several memories); the route of shapes the planner orders yes, and the joins of shapes drawn as written where they do not continue one another. |

**The route follows the working memory, without a note.** For an unordered set with Shortest joins (section 8) the
planner sizes the route's working structures from the work memory free when the plan stage starts: among them the
tiles (`memory / 64` stroke ends, within 32..1,024), the parts a tile that does not fit is routed in, the ink map's
cell (the map within `min(8 KB, memory / 4)`) and the window in which a way over ink is searched (`memory / 24` cells,
within 256..4,096). Joins outside a route (between two sets, as in Sketch and Outline + shading, and inside an ordered
set whose strokes do not continue one another) go over an ink map and a search sized the same way. With them the
order and direction the strokes are drawn in, the joins between them, the blank paper the joins cross, the number of
movements, the path's length and the estimated time change. No bound is given for any of these. The count of blank
paper (`PathStats::blankLength`, `bridges`) is taken on the ink map, so one and the same path is counted differently
on other cells (Line Art on one picture: the same path counted as 430 units on 1-pixel cells and 422 on the 2-pixel
cells of 6,144 bytes).

Measured on the host under the device's limits, the working memory fixed (the Crosshatch look on six pictures of 160
pixels, the owner's machine of 559 x 388 units with a margin of 20; WORK-000134, `evidence/VER-000142/`, taken again
with the same figures on the code of REQ-CHAT-20261206-018). The strokes are the same in every row of a picture:

| Picture (strokes) | Blank paper crossed, drawing units, at unlimited / 96,000 / 48,000 / 32,000 / 24,576 / 20,000 / 12,000 / 6,144 bytes | Bridges | Different paths of 8 | Movements | Length | Estimated time |
|---|---|---|---:|---|---|---|
| photo (275) | 133 / 133 / 144 / 220 / 220 / 240 / 401 / 434 | 14 to 34 | 7 | 0.0 % to +11.0 % | -0.7 % to +3.8 % | 0.0 % to +4.4 % |
| Sphere (125) | 20 / 20 / 20 / 20 / 20 / 20 / 29 / 43 | 2 to 7 | 5 | -0.4 % to +15.4 % | -3.0 % to 0.0 % | -1.8 % to +1.7 % |
| Mountains (188) | 92 / 92 / 92 / 107 / 107 / 195 / 391 / 228 | 6 to 22 | 6 | 0.0 % to +20.6 % | -1.8 % to +2.2 % | -0.4 % to +3.2 % |
| portrait (184) | 180 / 180 / 180 / 275 / 366 / 523 / 307 / 359 | 20 to 30 | 6 | 0.0 % to +5.9 % | -0.9 % to +1.3 % | -0.3 % to +1.7 % |
| line_drawing (7) | 455 / 455 / 455 / 455 / 455 / 455 / 455 / 441 | 6 | 2 | 0.0 % | 0.0 % to +2.1 % | 0.0 % to +3.1 % |
| photo_detail (543) | 120 / 120 / 241 / 239 / 343 / 467 / 809 / 491 | 15 to 50 | 7 | -1.1 % to +1.5 % | -1.2 % to +1.7 % | -0.7 % to +1.5 % |

Movements, length and time are against unlimited memory. The blank paper crossed is 2.2 to 6.7 times as much at the
most as at the least on five of the six pictures; more memory is not always less of it. The cause, seen with the same
strokes given to the route alone (the first picture): one tile makes 14 crossings (143 units); tiles of 96 stroke
ends make 21 (244 units) and tiles of 32 make 25 (361 units); one tile routed in the 22 parts that 12,000 bytes give
makes 29 (470 units). A crossing beyond what joining the strokes needs lies between pieces that the rest of the
drawing connects, through strokes of another tile or part. The join rule itself (SOT-DRAW-002: one route over the set's own strokes; a refusal
for want of memory, never a straight join) is applied in the same way at every working memory; it is applied tile by
tile and part by part, so the blank paper crossed is the least the route finds in each, not the least for the drawing.

**With Artistic joins** (the full interface) an unordered set is not routed but ordered greedily, in batches of
`workBudget / 48` strokes (above): the order then follows the working memory through the batch.

No reduction of the picture is applied without a report: the working width, a picture read smaller, the stipple
points and the line drawing's tier are in the note. For an outline the lines are exact (REQ-CHAT-20261206-018): the
strokes of Outline, Sketch and Outline + shading at any working memory are the lines of unlimited memory, point for
point for the outlines and segment for segment for Sketch's roughened lines; only the number of strokes a line comes
in differs (tests `memory_long_outlines_are_split_and_lose_nothing`,
`memory_outlines_are_the_same_lines_at_every_working_memory_in_more_or_fewer_strokes`,
`memory_sketch_draws_the_same_segments_whether_or_not_an_outline_came_in_pieces`).

Measurements of this build on one ESP32-2432S028R board (full tables in `docs/PERFORMANCE.md`):

- Free heap at start: about 157 KB with Wi-Fi off, about 87 KB with the access point running. The second figure is
  below `lowMemoryThreshold`, so conversions started while the access point is up run at the reduced size.
- Conversion of a 160-pixel-wide working image: about 0.4..0.6 s for framing and conversion, 0.02..2 s for path
  generation.
- A drawing with simulated motors took 218 s against an estimate of 217 s.

## 12. Regression suite

`tests/image_regression/` runs every built-in profile on nine synthetic images (81 combinations) through the shared
pipeline.

- **Images** (`images/*.png`, 400 x 286, generated by `make_images.py` with Pillow and fixed seeds; the PNGs are
  committed): `portrait`, `landscape`, `photo_detail`, `logo`, `line_drawing`, `geometric`, `high_contrast`,
  `low_contrast`, `fine_texture`. Each is decoded and reduced to a 320-pixel long side, as the library would store it.
- **References** are one line per combination in `reference.tsv`: CRC-32 of the converted image (mask, else tone),
  CRC-32 of the path points (x then y of each point as 16-bit little-endian, so the value does not depend on the
  host), number of movements, path length, join length, estimated seconds. A refused combination
  is recorded as `refused:<error code>`. The lines are compared as text, so any change in any of these values fails
  the test.
- **Reference pictures** (`reference/<image>__<profile>.png`, 280 x 200, path drawn on gray) are written only when
  references are updated. They are for human review; the test does not compare them.
- **Update** after an intended change: `SOT_UPDATE_REFERENCES=1 ./sot_image_regression`. Only the exact value `1`
  triggers the update. It rewrites `reference.tsv` and the pictures; review the differences before committing.
- Every run also writes a comparison table to `tmp/image-regression-table.md`.

Tests in the suite: all images load; each combination run twice gives identical results; results match the references
and each successful result forms a valid job within the default machine; fewer than a quarter of the combinations are
refused; with the embedded limits every successful result gives a job that fits the device's storage twice over, every
refusal is `TooLarge` or `InvalidArgument`, and at least 60 combinations succeed. The embedded test reduces each image
to the embedded `maxNormalizedDim` first.

Currently two combinations are refused on desktop: Line Art on `low_contrast` and on `fine_texture` (no edges above
the threshold, nothing to draw).

## 13. Limitations

- **Joins take a large share of the path.** Joins are now mostly lines gone back over rather than new lines on
  paper. In the references (2026-12-06, REQ-CHAT-20261206-001) the joins, retraces included, are 42..84 % of the path
  length for Portrait, 12..66 % for Landscape, 8..31 % for Crosshatched Sketch, 24..48 % for Line Art and 12..49 % for
  Logo. Raster and connected path profiles stay at 0..2 %. The Lines look's retraces are inside its route's line. Going
  back costs drawing time: Lines +42 % path at Tier 1, Crosshatch +3 % on the nine regression pictures.
- **Bridges between far parts start at stroke ends.** Parts up to 12 drawing units apart are joined at their closest
  points; farther parts are bridged between stroke ends and the places where strokes touch, so a bridge can be
  longer than the gap (an outline far from everything is reached at its starting point).
- **Ways over ink follow cells.** A way over ink keeps to the ink map's inked cells (about 2 drawing units in Lines;
  within 8 KB for the planner's sets, so coarser on a large frame) and can run up to a cell beside the line it goes
  back over. Ink of generated raster sets is not known in advance.
- **Sets are not mixed.** Hatch layers and outlines of different sets are never interleaved; each unordered set is
  one route.
- **Raster shows every scan line.** Each scan line is drawn across the whole canvas, including white areas and the
  framing margins; tone is carried only by the teeth. The length is therefore nearly independent of image content.
- **Outlines are open chains.** A closed contour is not closed again, and every branch point splits the contour into
  separate strokes with joins.
- **Edge detection is basic.** A single threshold without hysteresis or gap closing; low-contrast images can yield
  nothing at all.
- **The connected path is heuristic.** Greedy tour plus windowed 2-opt; long jumps remain. Path simplification applies
  to the tour as well, so a dot lying within the tolerance of a straight run is passed but not kept as a vertex.
- **Halftone dots are symbols.** In the connected path a dot is a diamond outline, not a filled disc; dots below 1
  pixel radius are plain vertices.
- **Sketch and Outline + shading re-detect edges** unless `outline_density` is 60, so the converted-image preview is
  not always what is drawn.
- **Pixel-based parameters depend on detail.** Spacings and tolerances are in working pixels, and the horizontal and
  vertical scale to drawing units can differ slightly because the canvas height is rounded.
- **The line drawing needs memory and time.** Its detail follows the free memory (Tier 1 needs 44 KB of work
  memory, Tier 5 7 KB); on the device with the access point on it is drawn at a lower tier than on the desktop,
  and with less than 7 KB free it fails. Its route crosses bare paper where the picture's parts are apart; the
  amount is measured per picture by `sot-art-lab` (`docs/KNOWN_LIMITATIONS.md`). Profile pictures, a full moon and
  a ringed planet were judged better in tone than in lines in the design study (ADR-000215); the gallery recommends
  Pattern or Crosshatch for them where those score better.
- **Statistics are approximate where noted** (connector length, section 8), and the time estimate assumes the motion
  settings in effect at conversion.

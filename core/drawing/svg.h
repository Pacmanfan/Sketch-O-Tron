// Sketch-O-Tron — reading line drawings from SVG files (REQ-CHAT-20261205-016).
//
// An SVG picture is drawn as its lines: every shape's outline (or a line's
// centre line) becomes a stroke, and the planner joins the strokes into the
// one continuous path the stylus needs, like the strokes of a conversion.
// Nothing is rendered or filled: fills, stroke widths, colours, text, images,
// gradients and <use> are ignored.
//
// The reader streams the document once, in document order, and builds no
// tree: it holds the open elements' transforms (nesting at most 32 deep),
// short attribute values (at most 1 KB) and the points of one shape at a time
// (at most SvgReadOptions::maxShapePoints). Path data is read as it arrives,
// so a long `d` attribute costs only its points.
//
// Read: <path d> (all commands, absolute and relative, curves and arcs
// flattened to a tolerance), <line>, <polyline>, <polygon>, <rect> (with
// rounded corners), <circle>, <ellipse>; `transform` on any element (matrix,
// translate, scale, rotate, skewX, skewY); the root's viewBox, else its width
// and height (units ignored: only proportions matter). Skipped: <defs>,
// <clipPath>, <mask>, <symbol>, <pattern>, <marker>, <text>, <style>,
// <script>, <metadata> and similar, and anything with display:none or
// visibility:hidden. Comments, CDATA, processing instructions and the
// DOCTYPE are skipped.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

#include "common/status.h"
#include "drawing/geometry.h"
#include "image/image.h"

namespace sot {

class IReadStream;

// The picture's area in the SVG's user units: its viewBox, else 0 0 width height.
struct SvgFrame {
    double x = 0, y = 0, w = 0, h = 0;
    // The root carries data-sot-order="as-written": the shapes are one route,
    // to be drawn in document order and direction (tools/vectorize writes
    // them so); otherwise the planner chooses the order.
    bool asWritten = false;
};

struct SvgReadOptions {
    // Called once, when the root element has been read; returns the
    // flattening tolerance in user units (how far the line segments that
    // replace a curve may stray from it). Without it: 1/1000 of the frame's
    // larger side.
    std::function<double(const SvgFrame&)> onFrame;
    // Called for every stroke, in user units, transforms applied; false stops
    // the reading (readSvg then returns `stopped`, or Cancelled).
    // The stroke is the reader's own buffer and is dropped after the call:
    // the receiver may change it in place (the pipeline moves it into the
    // drawing's frame there instead of into a copy).
    std::function<bool(Stroke&)> onStroke;
    size_t maxShapePoints = 20000;   // points of one shape held at a time
};

struct SvgReadStats {
    size_t shapes = 0, strokes = 0, points = 0;
    size_t skipped = 0;   // elements not drawn (text, images, <use>, hidden)
};

// Reads the strokes of an SVG document. Fails with Corrupt for a document
// that is not SVG or is malformed, InvalidArgument without a frame (no
// viewBox, width or height), TooLarge for a shape with more points than
// maxShapePoints, Cancelled when onStroke stops it.
Status readSvg(IReadStream& in, const SvgReadOptions& opt, SvgFrame* frame = nullptr, SvgReadStats* stats = nullptr);
Status readSvgText(const std::string& text, const SvgReadOptions& opt, SvgFrame* frame = nullptr, SvgReadStats* stats = nullptr);

// Draws the SVG's lines, one pixel wide, black on white, into a picture of
// the SVG's proportions that fits within maxDim x maxDim: the stored picture
// and the thumbnail of an SVG artwork. Fails like readSvg, and with
// InvalidArgument when the SVG has no lines.
Status renderSvg(IReadStream& in, int maxDim, size_t maxShapePoints, GrayImage& out, SvgReadStats* stats = nullptr);

// True when the data starts like an SVG document (after an optional BOM,
// whitespace, an XML declaration, comments and a DOCTYPE, the root element
// is <svg>). Looks at the first 1 KB only.
bool looksLikeSvg(const uint8_t* data, size_t len);

}  // namespace sot

// Sketch-O-Tron — the route of the on-device line drawing (ADR-000215
// stage D; docs/IMAGE_PROCESSING.md section 6).
//
// The strokes of a line drawing (drawing/line_drawing.h) come out unordered
// in the stroke IR. An Etch A Sketch draws one continuous line, so they are
// ordered here into one line that crosses as little bare paper as it can:
// the port of the design prototype's tiled postman route
// (evidence/VER-000090/proto.py route_tiled and route_postman, without the
// cuts):
//
//   tiles   the strokes are split by their midpoints into tiles of at most
//           `tileCap` stroke ends (recursive splits of the longer side at
//           the median, found on a grid of counts made by reading the IR;
//           with many strokes into regions first, and each region into its
//           tiles when the line gets there); the tiles are routed one after
//           the other, each from where the one before ended, nearest first;
//   graph   in a tile the stroke ends within 1 pixel are one node; the
//           parts are joined by the cheapest straight joins (a minimum
//           spanning tree over each node's 12 nearest nodes; a join costs
//           the bare paper it crosses plus 0.05 x its length);
//   pairs   the nodes of odd degree are paired, each pair by the cheaper of
//           drawing over drawn lines again (a retrace, 0.05 x its length)
//           or a straight join: per odd node its `candidates` nearest by
//           way along the lines and as many nearest straight ones, taken in
//           cost order (the candidates of a node are made again when it
//           needs its next one, so no list of all candidates is kept);
//           the most expensive pair (for a later tile: the one that makes
//           the way in cheapest) is left open as the line's ends;
//   line    an Euler walk over the strokes, joins and retraces.
//
// Memory: the route keeps per tile the nodes, edges and the work arrays of
// the searches, all taken from `memoryBytes`; a tile that does not fit is
// routed in parts. The strokes' points stay in the IR: they are read for a
// tile's lengths and again when the line is written.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>

#include "common/status.h"
#include "drawing/geometry.h"
#include "drawing/line_drawing.h"
#include "image/image.h"

namespace sot {

class StrokeStore;

struct LineRouteOptions {
    int tileCap = 1024;                              // most stroke ends a tile holds
    int candidates = 4;                              // retrace candidates per odd node (straight ones: min(8, this))
    double reach = 500;                              // longest retrace, working pixels (500 units x K)
    size_t memoryBytes = static_cast<size_t>(-1);    // the route's own work memory
    // Added to every point written: the picture's place in a larger frame
    // (the area inside the margin at K, the pipeline's). The route itself
    // works in the strokes' frame.
    float offsetX = 0, offsetY = 0;
};

struct LineTileStats {
    size_t nodes = 0, edgesDrawn = 0, edgesTotal = 0, components = 0, odd = 0, retraced = 0;
    double paper = 0;   // bare paper the joins cross, working pixels
};

struct LineRouteStats {
    size_t strokes = 0;      // routed (strokes shorter than 0.001 pixel are not)
    size_t tiles = 0;        // tiles of the split
    size_t parts = 0;        // tiles routed in more than one part for memory
    size_t passes = 0;       // reads of the stroke IR's heads (counting and gathering)
    size_t nodesMax = 0, oddMax = 0, edgesMax = 0, componentsMax = 0;
    size_t joins = 0;        // straight joins (between parts and of odd pairs)
    size_t retraced = 0;     // edges drawn a second time
    size_t points = 0;       // of the line
    double length = 0;       // of the line, working pixels
    double paper = 0;        // of the joins and the ways between tiles over bare paper, working pixels
    size_t peakBytes = 0;    // highest work memory taken (the route's own count)
};

// The route's own memory at a tier: the tier's need less the ink map and
// the little the route holds outside its count.
size_t lineRouteMemory(const LineTier& tier, const InkMap& ink);

// Orders the finished, unordered set `in` (frame from its header) into one
// line, appended to `out` as records of at most 64 points, each starting
// where the one before ended (the caller has begun `out`, described it as
// ordered, and finishes it). The ink map is the one of the same picture.
// Cancel and progress (the share of the strokes routed) through `progress`.
Status routeLineDrawing(const StrokeStore& in, const InkMap& ink, const LineRouteOptions& opt, StrokeStore& out,
                        LineRouteStats* stats = nullptr, Progress* progress = nullptr);

// One tile, for the tests and the tools: the strokes of `in` at `offsets`
// (ascending; strokes shorter than 0.001 pixel are left out) routed as one
// line, entered from `entry` (nullptr: the first tile, whose line starts at
// the open end nearer the frame's border). The points go to `emit`.
Status routeLineTile(const StrokeStore& in, uint32_t* offsets, size_t count, const InkMap& ink, const LineRouteOptions& opt,
                     const Pt* entry, const std::function<bool(const Pt&)>& emit, LineTileStats* stats = nullptr,
                     Progress* progress = nullptr);

}  // namespace sot

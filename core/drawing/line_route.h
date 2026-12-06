// Sketch-O-Tron — the route of the on-device line drawing (ADR-000215
// stage D; docs/IMAGE_PROCESSING.md section 6).
//
// The strokes of a line drawing (drawing/line_drawing.h), or of any style or
// SVG (the planner routes every set it does not draw as written here), come
// out unordered in the stroke IR. An Etch A Sketch draws one continuous line
// and cannot lift its stylus, so they are ordered here into one line that
// goes back over ink instead of drawing a new line over blank paper
// (SOT-DRAW-002, REQ-CHAT-20261206-001; it began as the port of the design
// prototype's tiled postman route, evidence/VER-000090/proto.py):
//
//   tiles   the strokes are split by their midpoints into tiles of at most
//           `tileCap` stroke ends (recursive splits of the longer side at
//           the median, found on a grid of counts made by reading the IR;
//           with many strokes into regions first, and each region into its
//           tiles when the line gets there); the tiles are routed one after
//           the other, each from where the one before ended, nearest first;
//   graph   in a tile the stroke ends within 1 pixel are one node, and where
//           two strokes touch away from their ends (they cross, or one ends
//           on the other, within `contact` pixels) both are cut and the cut
//           is a node: the graph is connected wherever the ink is;
//   bridges the parts that no ink connects are joined by the bridges that
//           cross the least blank paper (a minimum spanning tree over each
//           node's 12 nearest nodes; a bridge costs the blank paper it
//           crosses plus 0.05 x its length); a bridge whose ends ink outside
//           the tile connects goes over that ink (an ink path, below);
//   pairs   the nodes of odd degree are paired, each pair by drawing back
//           over lines already drawn (a retrace), never by a new straight
//           line: per odd node its `candidates` nearest by way along the
//           lines, taken in cost order (first within `reach`, then however
//           far: the graph is connected); the most expensive pair (for a
//           later tile: the one that makes the way in cheapest) is left open
//           as the line's ends;
//   line    an Euler walk over the pieces, bridges and retraces; the way in
//           from the tile before goes over ink where ink connects it.
//
// Ink: the route keeps an ink map (one bit per cell) of every stroke, drawn
// or still to come, and of every bridge drawn. An ink path between two
// points is a search over the inked cells of a window around them (at most
// `pathCells` cells, coarser cells for a larger window), pulled straight where
// the straight line stays on ink. Blank paper is crossed only by a bridge
// between parts that no ink connects; it is counted (LineRouteStats::paper).
//
// Memory: the route keeps per tile the nodes, pieces, edges and the work
// arrays of the searches, all taken from `memoryBytes`; a tile that does not
// fit is routed in parts (each entered over ink like a tile). The strokes'
// points stay in the IR: they are read for a tile's lengths and contacts and
// again when the line is written. The ink paths' window is taken once.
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
    int candidates = 4;                              // retrace candidates per odd node
    double reach = 500;                              // retraces looked for first within this, working pixels (500 units x K)
    double contact = 1.0;                            // strokes this near touch, working pixels
    double gap = 3.0;                                // parts this near are joined across the gap at their closest points, working pixels
    double gapReach = 3.0;                           // then, in passes of 1.5 times the reach, parts up to this far, working pixels
    int inkCell = 2;                                 // ink map cell, working pixels, when the caller has made none
    int pathCells = 4096;                            // most cells of an ink path's window
    size_t memoryBytes = static_cast<size_t>(-1);    // the route's own work memory
    int frameWidth = 0, frameHeight = 0;             // the strokes' frame; 0: the one in the store's header
    // Where the line stands before the route (its frame): the first tile is
    // entered from there over ink. nullptr: the line starts at the open end
    // nearest the frame's border.
    const Pt* entry = nullptr;
    // Without an entry: what starting at a point costs (the planner's way in
    // along the border); empty: its distance to the frame's border.
    std::function<double(const Pt&)> entryCost;
    // The ink map passed in already holds the ink (the caller's map of every
    // stroke of the drawing and of what is drawn): used as it is.
    bool inkGiven = false;
    // Added to every point written: the picture's place in a larger frame
    // (the area inside the margin at K, the pipeline's). The route itself
    // works in the strokes' frame.
    float offsetX = 0, offsetY = 0;
};

struct LineTileStats {
    size_t nodes = 0, edgesDrawn = 0, edgesTotal = 0, components = 0, odd = 0, retraced = 0;
    double paper = 0;           // blank paper the bridges and the way in cross, working pixels
    size_t bridges = 0;         // bridges over blank paper (parts no ink connects; the way in)
    double bridgeLength = 0;    // their length, working pixels
    double retracedLength = 0;  // drawn a second time, working pixels
    size_t contacts = 0;        // places where strokes touch, made nodes
    size_t joins = 0;           // bridges between parts (over ink or blank paper)
    size_t gaps = 0;            // parts joined across a gap narrower than `gap` (in paper and bridges)
};

struct LineRouteStats {
    size_t strokes = 0;      // routed (strokes shorter than 0.001 pixel are not)
    size_t tiles = 0;        // tiles of the split
    size_t parts = 0;        // tiles routed in more than one part for memory
    size_t passes = 0;       // reads of the stroke IR's heads (counting and gathering)
    size_t nodesMax = 0, oddMax = 0, edgesMax = 0, componentsMax = 0;
    size_t joins = 0;        // bridges between parts (over ink or blank paper)
    size_t retraced = 0;     // edges drawn a second time
    size_t points = 0;       // of the line
    double length = 0;       // of the line, working pixels
    double paper = 0;        // blank paper crossed: bridges and ways between tiles where no ink connects, working pixels
    size_t bridges = 0;      // bridges and ways over blank paper
    double bridgeLength = 0; // their length, working pixels
    double retracedLength = 0;   // drawn a second time, working pixels
    size_t contacts = 0;     // places where strokes touch, made nodes
    size_t gaps = 0;         // parts joined across a narrow gap at their closest points (counted in paper and bridges)
    size_t peakBytes = 0;    // highest work memory taken (the route's own count)
    size_t reads = 0;        // strokes read from the store at random (on the device a scratch file:
                             // a seek and a read each); the tiles' cache keeps it near one a stroke
};

// The route's own memory at a tier: the tier's need less the ink map and
// the little the route holds outside its count.
size_t lineRouteMemory(const LineTier& tier, const InkMap& ink);

// Orders the finished, unordered set `in` (frame from its header) into one
// line, appended to `out` as records of at most 64 points, each starting
// where the one before ended (the caller has begun `out`, described it as
// ordered, and finishes it). `ink` becomes the route's ink map: made again
// from the strokes at its own cell size (o.inkCell for an empty map, whose
// memory then comes from opt.memoryBytes). Cancel and progress (the share
// of the strokes routed) through `progress`.
Status routeLineDrawing(const StrokeStore& in, InkMap& ink, const LineRouteOptions& opt, StrokeStore& out,
                        LineRouteStats* stats = nullptr, Progress* progress = nullptr);
// The same, each record handed to `out` as it is made (the planner draws
// them at once: nothing of the line is kept). A false from `out` stops the
// route with an IoError.
Status routeLineDrawing(const StrokeStore& in, InkMap& ink, const LineRouteOptions& opt, const std::function<bool(const Stroke&)>& out,
                        LineRouteStats* stats = nullptr, Progress* progress = nullptr);

// ---- ink, for the planner's joins outside a route -------------------------
// Marks the segment a-b (working pixels) in `ink`.
void markInkLine(InkMap& ink, const Pt& a, const Pt& b);
// The part of the straight line a-b over blank paper, working pixels.
double blankPaper(const InkMap& ink, const Pt& a, const Pt& b);
// The way from a to b over ink: its inner points in `out` (a and b not
// included) and `overInk` true when ink connects them within the search's
// window, else `out` empty and `overInk` false (the caller bridges them
// straight and counts it). The window's memory (`cells` cells, two bytes
// each) is taken for the call; TooLarge when it cannot be had.
Status inkWay(const InkMap& ink, const Pt& a, const Pt& b, size_t cells, std::vector<Pt>& out, bool& overInk);

// One tile, for the tests and the tools: the strokes of `in` at `offsets`
// (ascending; strokes shorter than 0.001 pixel are left out) routed as one
// line, entered from `entry` (nullptr: the first tile, whose line starts at
// the open end nearer the frame's border). The points go to `emit`; `ink`
// is made again from all of `in`'s strokes, as routeLineDrawing makes it.
Status routeLineTile(const StrokeStore& in, uint32_t* offsets, size_t count, InkMap& ink, const LineRouteOptions& opt,
                     const Pt* entry, const std::function<bool(const Pt&)>& emit, LineTileStats* stats = nullptr,
                     Progress* progress = nullptr);

}  // namespace sot

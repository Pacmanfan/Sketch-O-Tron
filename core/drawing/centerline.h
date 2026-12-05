// Sketch-O-Tron — centre lines of a one-bit image (the on-device line
// drawing, ADR-000215 stage B).
//
// thinZhangSuen() thins the mask in place to a one-pixel, 8-connected
// skeleton; traceCenterlines() then follows the skeleton without writing to
// it and hands out each chain smoothed and simplified. They port
// tools/vectorize/vectorize.py's thin(), smooth() and simplify() (OpenCV's
// approxPolyDP) and the read-only tracer of the design prototype
// (evidence/VER-000090/proto.py trace_bitset), and give the same chains in
// the same order (tests/unit/test_centerline.cpp checks against the
// prototype's output).
//
// Memory: thinning needs two rows of flags; the tracer a sorted list of the
// skeleton's nodes (4 bytes each), the chain being followed (4 bytes a
// pixel, coordinates kept in sixteenths of a pixel so that the smoothing is
// exact in place) and the simplification's keep bits and stack.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>

#include "common/status.h"
#include "drawing/geometry.h"
#include "image/bitset.h"
#include "image/image.h"

namespace sot {

// Zhang-Suen thinning in place (both sub-iterations of a pass decide from
// the image as it was before the sub-iteration, as the parallel algorithm
// does). False when cancelled through `progress`.
bool thinZhangSuen(BitImage& mask, Progress* progress = nullptr);

struct CenterlineOptions {
    double spur = 6;       // a chain with a free end and a junction shorter than this (pixels) is dropped
    double eps = 0.3;      // simplification tolerance, pixels
    double minLen = 0.8;   // shorter simplified chains are dropped, pixels
};

struct CenterlineStats {
    size_t skeletonPixels = 0;
    size_t nodes = 0;          // ends and junctions
    size_t chains = 0;         // chains kept after the spur filter
    size_t longestChain = 0;   // pixels
    size_t strokes = 0;        // handed out
};

// Calls emit(stroke) for every chain of the skeleton, in the prototype's
// order: the chains walked from each node (nodes in raster order, neighbours
// in the order NW, N, NE, W, E, SW, S, SE; a chain between two nodes is
// kept from the node first in raster order), then the closed loops without
// a node. Coordinates are pixel centres. emit returning false stops the
// trace with Status Cancelled. `memoryBytes` bounds the node list.
Status traceCenterlines(const BitImage& skeleton, const CenterlineOptions& opt, size_t memoryBytes,
                        const std::function<bool(const Stroke&)>& emit, CenterlineStats* stats = nullptr,
                        Progress* progress = nullptr);

// The pieces, exposed for the tests and the tools.
// Two passes of (p[i-1] + 2 p[i] + p[i+1]) / 4 with the ends kept; fewer
// than 4 points are left as they are.
void smoothChain(Stroke& pts, int passes = 2);
// OpenCV's approxPolyDP (Ramer-Douglas-Peucker with its segment distance
// and its final clean-up of nearly straight points), for float points.
void approxPolyDP(const Stroke& in, double eps, bool closed, Stroke& out);

}  // namespace sot

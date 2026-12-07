// Sketch-O-Tron — path planner and optimizer (sections 4.1 F and 8).
//
// An Etch A Sketch stylus cannot lift: every movement draws. The planner
// therefore turns strokes into ONE continuous polyline that starts at the
// logical origin (0,0), and the lines that join strokes are part of the
// result — previews and statistics always show them. The way to the first
// stroke runs along the border of the picture's area (the margin's line) to
// the border point nearest it, so no line crosses the picture before it starts.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "common/status.h"
#include "drawing/geometry.h"
#include "image/image.h"
#include "image/settings.h"
#include "motion/profile.h"

namespace sot {

struct PlanOptions {
    int drawWidth = 560;          // drawing size in drawing units
    int drawHeight = 400;
    int margin = 0;               // drawing units kept clear at each edge: the picture fills the area inside it
    Connect connect = Connect::Shortest;
    // With Shortest: an unordered set becomes one line that goes back over
    // its own ink to reach the next stroke and crosses blank paper only
    // between parts no ink connects (SOT-DRAW-002, REQ-CHAT-20261206-001;
    // drawing/line_route.h). Off: the greedy order with straight joins
    // (tests and comparisons only).
    bool routeJoins = true;
    // The work memory of that route (its tiles are split into parts to fit;
    // a drawing that does not fit even so is refused, never joined straight).
    size_t routeMemoryBytes = static_cast<size_t>(-1);
    Quality quality = Quality::Balanced;
    int simplifyTenths = 5;       // tolerance in 0.1 working pixels (before the quality factor)
    size_t maxPoints = 400000;
    // Strokes of an unordered set ordered at one time. A larger set is
    // ordered batch after batch (in the order the style produced it, which
    // keeps a batch local), so the index of stroke ends held in memory is
    // bounded. Unlimited by default: one batch, the plain greedy order.
    size_t orderBatch = static_cast<size_t>(-1);
    uint32_t seed = 1;
};

struct PathStats {
    uint32_t points = 0;
    uint32_t movements = 0;           // line segments = points - 1
    double length = 0;                // total stylus travel, drawing units
    double connectorLength = 0;       // part of length spent joining strokes
    double blankLength = 0;           // blank paper crossed by bridges between parts no ink connects, drawing units (SOT-DRAW-002)
    uint32_t bridges = 0;             // those bridges
    uint32_t directionChanges = 0;
    uint32_t strokes = 0;
    int minX = 0, minY = 0, maxX = 0, maxY = 0;
};

// Simplification tolerance factor and speed factor of a quality profile.
double qualityToleranceFactor(Quality q);   // Maximum 0.5, Balanced 1, Fastest 2
double qualitySpeedFactor(Quality q);       // Maximum 0.6, Balanced 0.8, Fastest 1

// Orders (unordered sets only), simplifies and joins the strokes, scales
// working pixels to drawing units, quantizes, and merges collinear segments.
// The points go to `sink` as they become final, so the path is never held
// in memory here; statistics, the bounds check and (with `kinematics`) the
// drawing-time estimate are computed in the same pass.
// Fails with TooLarge when the result exceeds maxPoints, with the sink's own
// failure when it cannot take a point (storage full), and with OutOfRange
// if a point would leave the drawing area (it cannot: points are clamped;
// the check guards the invariant).
Status planPathTo(std::vector<StrokeSet>& sets, int workWidth, int workHeight, const PlanOptions& opt,
                  IPathSink& sink, PathStats& stats, const Kinematics* kinematics = nullptr,
                  double* estimatedSeconds = nullptr, Progress* progress = nullptr);

// Whether `st` is the planner's refusal to join the lines in the memory free
// now (the lines are never joined across blank paper instead, SOT-DRAW-002).
// Its text proposes a lower detail; a caller whose drawing has none (a
// picture's own SVG lines) says something else (ADR-000229).
bool isNoRoomToJoin(const Status& st);

// The same into a vector (desktop tools and tests).
Status planPath(std::vector<StrokeSet>& sets, int workWidth, int workHeight, const PlanOptions& opt,
                std::vector<IPt>& path, PathStats& stats, Progress* progress = nullptr);

// Removes repeated points and merges adjacent collinear segments that
// continue in the same direction. Never changes the drawn line.
void mergeCollinear(std::vector<IPt>& path);

PathStats measurePath(const std::vector<IPt>& path);

// Path statistics, one point at a time (constant memory).
class PathMeasure {
public:
    void add(const IPt& p);
    const PathStats& stats() const { return st_; }

private:
    PathStats st_;
    IPt prev_, prev2_;
};

// Drawing time of a path, one point at a time (constant memory). Speeds are
// planned in a sliding window, like the motion engine's bounded look-ahead.
class DrawingTimeEstimator {
public:
    explicit DrawingTimeEstimator(const Kinematics& k) : k_(k), vStart_(k.minSpeed) {}
    void add(const IPt& p);
    double finish();   // total seconds; call once, after the last point

private:
    enum { kWindow = 96, kCommit = 64 };
    void window(bool last);
    Kinematics k_;
    IPt pts_[kWindow + 1];
    size_t n_ = 0;
    double total_ = 0, vStart_;
};

// Every point inside [0,width] x [0,height]?
Status validatePathBounds(const std::vector<IPt>& path, int width, int height);

// Drawing time for a path at the given kinematics (in drawing units).
double estimateDrawingTime(const std::vector<IPt>& path, const Kinematics& k);

// Draws one path segment into an existing image (black line).
void renderSegment(const IPt& a, const IPt& b, int drawWidth, int drawHeight, GrayImage& out);

// Renders the first `count` segments of the path (all by default) into an
// existing image: black line on the image's current content.
void renderPath(const std::vector<IPt>& path, int drawWidth, int drawHeight, GrayImage& out, size_t count = static_cast<size_t>(-1));

}  // namespace sot

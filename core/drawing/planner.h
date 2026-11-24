// Sketch-O-Tron — path planner and optimizer (sections 4.1 F and 8).
//
// An Etch A Sketch stylus cannot lift: every movement draws. The planner
// therefore turns strokes into ONE continuous polyline that starts at the
// logical origin (0,0), and the lines that join strokes are part of the
// result — previews and statistics always show them.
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
    Connect connect = Connect::Shortest;
    Quality quality = Quality::Balanced;
    int simplifyTenths = 5;       // tolerance in 0.1 working pixels (before the quality factor)
    size_t maxPoints = 400000;
    uint32_t seed = 1;
};

struct PathStats {
    uint32_t points = 0;
    uint32_t movements = 0;           // line segments = points - 1
    double length = 0;                // total stylus travel, drawing units
    double connectorLength = 0;       // part of length spent joining strokes
    uint32_t directionChanges = 0;
    uint32_t strokes = 0;
    int minX = 0, minY = 0, maxX = 0, maxY = 0;
};

// Simplification tolerance factor and speed factor of a quality profile.
double qualityToleranceFactor(Quality q);   // Maximum 0.5, Balanced 1, Fastest 2
double qualitySpeedFactor(Quality q);       // Maximum 0.6, Balanced 0.8, Fastest 1

// Orders (unordered sets only), simplifies and joins the strokes, scales
// working pixels to drawing units, quantizes, and merges collinear segments.
// Fails with TooLarge when the result exceeds maxPoints and with OutOfRange
// if a point would leave the drawing area (it cannot: points are clamped;
// the check guards the invariant).
Status planPath(std::vector<StrokeSet>& sets, int workWidth, int workHeight, const PlanOptions& opt,
                std::vector<IPt>& path, PathStats& stats, Progress* progress = nullptr);

// Removes repeated points and merges adjacent collinear segments that
// continue in the same direction. Never changes the drawn line.
void mergeCollinear(std::vector<IPt>& path);

PathStats measurePath(const std::vector<IPt>& path);

// Every point inside [0,width] x [0,height]?
Status validatePathBounds(const std::vector<IPt>& path, int width, int height);

// Drawing time for a path at the given kinematics (in drawing units).
double estimateDrawingTime(const std::vector<IPt>& path, const Kinematics& k);

// Renders the first `count` segments of the path (all by default) into an
// existing image: black line on the image's current content.
void renderPath(const std::vector<IPt>& path, int drawWidth, int drawHeight, GrayImage& out, size_t count = static_cast<size_t>(-1));

}  // namespace sot

// Sketch-O-Tron — shapes drawn around the stylus (SOT-UI-005, ADR-000223).
//
// A shape is three numbers — its kind, its size and a chord tolerance — and
// its path is computed point by point from them, so a shape of any size takes
// the same few bytes: nothing holds its points.
//
// The stylus cannot lift. The path starts at the centre (where the stylus
// is), goes straight out to the outline's point nearest the centre (the only
// line over blank paper: the "radius line"), goes once around the closed
// outline back to that point, and returns along the same line to the centre.
// The stylus ends exactly where it started, ready for another shape around
// the same centre; the way back draws no new line.
//
// Coordinates are drawing units relative to the centre, X right, Y down. The
// size is the shape's width (also its largest dimension):
//
//   circle    diameter; starts at the top. Radius line: size / 2.
//   square    side; starts at the middle of the top side. Radius line: size / 2.
//   triangle  equilateral, side = size, point up, centred on its centre (the
//             centroid); starts at the middle of the bottom side. Radius line:
//             size / (2 sqrt 3) = 0.289 size.
//   star      five points, one up, from point to point (the widest) = size,
//             centred on its centre; inner radius 0.382 of the outer (a
//             regular pentagram's outline); starts at the inner corner
//             straight below the centre. Radius line: 0.201 size.
//   heart     the classic curve x = 16 sin^3 t, y = 13 cos t - 5 cos 2t -
//             2 cos 3t - cos 4t, width = size, centred in its height; starts at
//             the dip between the lobes, straight above the centre. Radius
//             line: 0.236 size.
//
// Curves are cut into chords no farther than the tolerance from the curve
// (the application uses one motor step): a 40 mm circle has 40 chords at
// 4 steps per unit, a 100 mm one 64; the heart twice the circle's.
#pragma once
#include <cstdint>
#include <string>

#include "common/status.h"

namespace sot {

enum class ShapeKind : uint8_t { Circle = 0, Square, Triangle, Star, Heart, Count };

constexpr int kShapeKinds = static_cast<int>(ShapeKind::Count);
// The smallest and largest shape sizes, drawing units.
constexpr double kMinShapeUnits = 4;
constexpr double kMaxShapeUnits = 20000;

bool shapeFromName(const std::string& name, ShapeKind& out);
const char* shapeName(ShapeKind k);    // "circle", "square", "triangle", "star", "heart"
const char* shapeTitle(ShapeKind k);   // "Circle", ...

struct ShapePoint {
    double x = 0;
    double y = 0;
};

// How far a shape of size 1 reaches from its centre in each direction (all
// >= 0; the radius line lies inside). The outline of a shape of size s never
// reaches farther than s times these.
struct ShapeExtent {
    double left = 0, right = 0, up = 0, down = 0;
};
ShapeExtent shapeExtent(ShapeKind k);
// The radius line of a shape of size 1: its length (the blank paper crossed).
double shapeRadiusLine(ShapeKind k);

// Chords of a circle of `radius` (drawing units) no farther than `tolerance`
// from it: a multiple of 4 (so the chords meet the top, right, bottom and
// left), at least 24, at most 720.
uint32_t circleSegments(double radius, double tolerance);

// The largest size of the shape whose outline stays inside the box
// [x0, x1] x [y0, y1] around the centre (cx, cy), less `guard` on every side
// (the rounding of a point to motor steps); 0 when the centre is not inside.
double largestShapeSize(ShapeKind k, double cx, double cy, double x0, double y0, double x1, double y1, double guard = 0);

class ShapePath {
public:
    // InvalidArgument for an unknown kind, a size outside
    // kMinShapeUnits..kMaxShapeUnits or a tolerance outside 0.01..10 units.
    Status init(ShapeKind kind, double size, double tolerance);
    bool valid() const { return n_ > 0; }
    ShapeKind kind() const { return kind_; }
    double size() const { return size_; }
    // The points: 0 the centre, 1..n+1 the outline from the radius line's
    // end around to it again, n+2 the centre. count() = n + 3.
    uint32_t count() const { return n_ ? n_ + 3 : 0; }
    uint32_t movements() const { return n_ ? n_ + 2 : 0; }
    uint32_t outlineSegments() const { return n_; }
    ShapePoint at(uint32_t i) const;
    // Length of the radius line, drawing units: crossed over blank paper once
    // on the way out, drawn over again on the way back.
    double radiusLine() const { return radius_; }
    // The outline's length and the whole path's (the radius line twice).
    double outlineLength() const { return outline_; }
    double length() const { return outline_ + 2 * radius_; }

private:
    ShapePoint outline(uint32_t j) const;   // j = 0..n_, outline(0) == outline(n_)
    ShapeKind kind_ = ShapeKind::Circle;
    double size_ = 0;
    uint32_t n_ = 0;
    double radius_ = 0;
    double outline_ = 0;
};

}  // namespace sot

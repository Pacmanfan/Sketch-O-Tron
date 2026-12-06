#include "drawing/shapes.h"

#include <algorithm>
#include <cmath>

namespace sot {

namespace {
const double kPi = 3.14159265358979323846;
const double kSqrt3 = 1.7320508075688772;

// Star: outer radius per unit of width (the points at -18 and -162 degrees
// are the widest), inner radius per outer (a regular pentagram's outline).
const double kStarOuter = 0.5257311121191336;           // 1 / (2 sin 72)
const double kStarInner = 0.3819660112501051;           // cos 72 / cos 36
// Heart: the curve's highest point (y = 13 cos t - 5 cos 2t - 2 cos 3t -
// cos 4t at t = 0.90806) and lowest (-17 at t = pi); 32 wide. Drawn with Y
// down and centred in its height.
const double kHeartTop = 11.923252415335435;
const double kHeartCentre = (17.0 - kHeartTop) / 2;    // screen Y of the middle, curve units

struct Names {
    const char* name;
    const char* title;
};
const Names kNames[kShapeKinds] = {
    {"circle", "Circle"}, {"square", "Square"}, {"triangle", "Triangle"}, {"star", "Star"}, {"heart", "Heart"},
};

Status bad(const char* what) { return makeError(ErrorCode::InvalidArgument, what); }

ShapePoint polar(double radius, double degrees) {
    const double a = degrees * kPi / 180.0;
    ShapePoint p;
    p.x = radius * std::cos(a);
    p.y = radius * std::sin(a);
    return p;
}
}  // namespace

bool shapeFromName(const std::string& name, ShapeKind& out) {
    for (int i = 0; i < kShapeKinds; i++)
        if (name == kNames[i].name) {
            out = static_cast<ShapeKind>(i);
            return true;
        }
    return false;
}

const char* shapeName(ShapeKind k) { return static_cast<int>(k) < kShapeKinds ? kNames[static_cast<int>(k)].name : ""; }
const char* shapeTitle(ShapeKind k) { return static_cast<int>(k) < kShapeKinds ? kNames[static_cast<int>(k)].title : ""; }

ShapeExtent shapeExtent(ShapeKind k) {
    ShapeExtent e;
    e.left = e.right = 0.5;   // the size is the width, centred
    switch (k) {
        case ShapeKind::Circle:
        case ShapeKind::Square: e.up = e.down = 0.5; break;
        case ShapeKind::Triangle:
            e.up = 1 / kSqrt3;          // the top corner: the circumradius
            e.down = 0.5 / kSqrt3;      // the bottom side: the inradius
            break;
        case ShapeKind::Star:
            e.up = kStarOuter;                                  // the top point
            e.down = kStarOuter * std::cos(36 * kPi / 180);     // the two lower points
            break;
        case ShapeKind::Heart: e.up = e.down = (17.0 - kHeartCentre) / 32; break;
        default: e.up = e.down = 0.5; break;
    }
    return e;
}

double shapeRadiusLine(ShapeKind k) {
    switch (k) {
        case ShapeKind::Circle:
        case ShapeKind::Square: return 0.5;
        case ShapeKind::Triangle: return 0.5 / kSqrt3;
        case ShapeKind::Star: return kStarOuter * kStarInner;
        case ShapeKind::Heart: return (5.0 + kHeartCentre) / 32;   // the dip at curve Y 5, screen Y -5
        default: return 0.5;
    }
}

uint32_t circleSegments(double radius, double tolerance) {
    double n = 24;
    if (radius > tolerance && tolerance > 0) {
        // A chord of angle 2a lies at most r (1 - cos a) from its arc.
        const double a = std::acos(1 - tolerance / radius);
        if (a > 0) n = std::ceil(kPi / a);
    }
    n = std::max(24.0, std::min(720.0, n));
    return static_cast<uint32_t>(std::ceil(n / 4) * 4);
}

double largestShapeSize(ShapeKind k, double cx, double cy, double x0, double y0, double x1, double y1, double guard) {
    const double left = cx - (x0 + guard), right = (x1 - guard) - cx, up = cy - (y0 + guard), down = (y1 - guard) - cy;
    if (!(left >= 0 && right >= 0 && up >= 0 && down >= 0)) return 0;
    const ShapeExtent e = shapeExtent(k);
    return std::min(std::min(left / e.left, right / e.right), std::min(up / e.up, down / e.down));
}

Status ShapePath::init(ShapeKind kind, double size, double tolerance) {
    n_ = 0;
    if (static_cast<int>(kind) >= kShapeKinds) return bad("Unknown shape");
    if (!(size >= kMinShapeUnits)) return bad("The shape is too small to draw");
    if (!(size <= kMaxShapeUnits)) return bad("The shape is too large");
    if (!(tolerance >= 0.01 && tolerance <= 10)) return bad("Invalid shape tolerance");
    kind_ = kind;
    size_ = size;
    switch (kind) {
        case ShapeKind::Circle: n_ = circleSegments(size / 2, tolerance); break;
        case ShapeKind::Square: n_ = 5; break;      // half the top side, three sides, the other half
        case ShapeKind::Triangle: n_ = 4; break;    // half the bottom side, two sides, the other half
        case ShapeKind::Star: n_ = 10; break;
        // Equal steps of t bunch the points at the dip and the tip, where the
        // curve turns sharpest; twice the circle's chords keep every chord
        // within the tolerance (tests/unit/test_shapes.cpp measures it).
        case ShapeKind::Heart: n_ = 2 * circleSegments(size / 2, tolerance); break;
        default: break;
    }
    radius_ = shapeRadiusLine(kind) * size;
    outline_ = 0;
    ShapePoint prev = outline(0);
    for (uint32_t j = 1; j <= n_; j++) {
        const ShapePoint p = outline(j);
        outline_ += std::hypot(p.x - prev.x, p.y - prev.y);
        prev = p;
    }
    return Status::Ok();
}

ShapePoint ShapePath::at(uint32_t i) const {
    if (i == 0 || i >= n_ + 2) return ShapePoint();   // the centre, first and last
    return outline(i - 1);
}

ShapePoint ShapePath::outline(uint32_t j) const {
    if (j >= n_) j = 0;   // closed: the outline ends exactly where it began
    const double s = size_;
    switch (kind_) {
        case ShapeKind::Circle: return polar(s / 2, -90.0 + 360.0 * j / n_);   // from the top, clockwise on the paper
        case ShapeKind::Square: {
            static const double kSquare[5][2] = {{0, -0.5}, {0.5, -0.5}, {0.5, 0.5}, {-0.5, 0.5}, {-0.5, -0.5}};
            ShapePoint p;
            p.x = kSquare[j][0] * s;
            p.y = kSquare[j][1] * s;
            return p;
        }
        case ShapeKind::Triangle: {
            const double low = 0.5 / kSqrt3 * s, top = -1 / kSqrt3 * s;
            const double xs[4] = {0, -s / 2, 0, s / 2}, ys[4] = {low, low, top, low};
            ShapePoint p;
            p.x = xs[j];
            p.y = ys[j];
            return p;
        }
        case ShapeKind::Star: {
            // From the inner corner straight below the centre, clockwise:
            // inner and outer corners alternate every 36 degrees.
            const double outer = kStarOuter * s;
            return polar(j % 2 == 0 ? outer * kStarInner : outer, 90.0 + 36.0 * j);
        }
        case ShapeKind::Heart: {
            const double t = 2 * kPi * j / n_, k = s / 32, st = std::sin(t);
            const double y = 13 * std::cos(t) - 5 * std::cos(2 * t) - 2 * std::cos(3 * t) - std::cos(4 * t);
            ShapePoint p;
            p.x = k * 16 * st * st * st;
            p.y = k * (-y - kHeartCentre);
            return p;
        }
        default: return ShapePoint();
    }
}

}  // namespace sot

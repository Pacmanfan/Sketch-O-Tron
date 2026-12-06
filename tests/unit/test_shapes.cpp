// Shapes drawn around the stylus (SOT-UI-005, ADR-000223): core/drawing/shapes.*
#include <algorithm>
#include <cmath>
#include <vector>

#include "drawing/shapes.h"
#include "test.h"

using namespace sot;

namespace {
const ShapeKind kAll[] = {ShapeKind::Circle, ShapeKind::Square, ShapeKind::Triangle, ShapeKind::Star, ShapeKind::Heart};
const double kPi = 3.14159265358979323846;

double len(const ShapePoint& a, const ShapePoint& b) { return std::hypot(a.x - b.x, a.y - b.y); }

// Distance from p to the segment a-b.
double toSegment(const ShapePoint& p, const ShapePoint& a, const ShapePoint& b) {
    const double dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy;
    double t = l2 > 0 ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / l2 : 0;
    t = std::max(0.0, std::min(1.0, t));
    return std::hypot(p.x - (a.x + t * dx), p.y - (a.y + t * dy));
}

struct Box {
    double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
};
Box outlineBox(const ShapePath& p) {
    Box b;
    for (uint32_t i = 1; i + 1 < p.count(); i++) {
        const ShapePoint q = p.at(i);
        b.x0 = std::min(b.x0, q.x);
        b.y0 = std::min(b.y0, q.y);
        b.x1 = std::max(b.x1, q.x);
        b.y1 = std::max(b.y1, q.y);
    }
    return b;
}

// The heart as the header defines it, independently: Y down, centred in its height, `size` wide.
ShapePoint heartAt(double t, double size) {
    const double k = size / 32, s = std::sin(t);
    const double y = 13 * std::cos(t) - 5 * std::cos(2 * t) - 2 * std::cos(3 * t) - std::cos(4 * t);
    ShapePoint p;
    p.x = k * 16 * s * s * s;
    p.y = k * (-y - (17.0 - 11.923252415335435) / 2);
    return p;
}
}  // namespace

TEST(shape_names_round_trip) {
    for (ShapeKind k : kAll) {
        ShapeKind back = ShapeKind::Count;
        REQUIRE(shapeFromName(shapeName(k), back));
        CHECK(back == k);
        CHECK(shapeTitle(k)[0] >= 'A' && shapeTitle(k)[0] <= 'Z');
    }
    ShapeKind out;
    CHECK(!shapeFromName("hexagon", out));
    CHECK(!shapeFromName("", out));
}

TEST(shape_path_goes_out_around_and_back_to_the_centre) {
    for (ShapeKind k : kAll) {
        for (double size : {4.0, 40.0, 160.0, 400.0}) {
            ShapePath p;
            REQUIRE_OK(p.init(k, size, 0.25));
            const uint32_t n = p.outlineSegments();
            REQUIRE(n >= 4);
            CHECK_EQ(p.count(), n + 3);
            CHECK_EQ(p.movements(), n + 2);
            // Starts and ends exactly at the centre: the stylus is back where it began.
            CHECK(p.at(0).x == 0 && p.at(0).y == 0);
            CHECK(p.at(p.count() - 1).x == 0 && p.at(p.count() - 1).y == 0);
            // The outline is closed exactly: it ends on the point where the radius line met it.
            const ShapePoint in = p.at(1), out = p.at(n + 1);
            CHECK(in.x == out.x && in.y == out.y);
            // The way back is the way in, reversed: the radius line is drawn twice, the second time over its own ink.
            CHECK_NEAR(len(p.at(0), p.at(1)), p.radiusLine(), 1e-9);
            CHECK_NEAR(len(p.at(n + 1), p.at(n + 2)), p.radiusLine(), 1e-9);
            CHECK_NEAR(p.radiusLine(), shapeRadiusLine(k) * size, 1e-9);
            // The whole path: the outline plus the radius line twice.
            double total = 0;
            for (uint32_t i = 1; i < p.count(); i++) total += len(p.at(i - 1), p.at(i));
            CHECK_NEAR(total, p.length(), 1e-6);
            CHECK_NEAR(p.length(), p.outlineLength() + 2 * p.radiusLine(), 1e-9);
            // No zero-length movement and no repeated point on the outline.
            for (uint32_t i = 1; i < p.count(); i++) CHECK(len(p.at(i - 1), p.at(i)) > 1e-9);
        }
    }
}

TEST(shape_radius_line_is_the_shortest_way_to_the_outline) {
    // The only blank paper the shape crosses is the radius line: one line from
    // the centre to the outline's nearest point, so it is as short as it can be.
    for (ShapeKind k : kAll) {
        ShapePath p;
        REQUIRE_OK(p.init(k, 200, 0.25));
        double nearest = 1e9;
        const ShapePoint c;
        for (uint32_t i = 2; i <= p.outlineSegments() + 1; i++) nearest = std::min(nearest, toSegment(c, p.at(i - 1), p.at(i)));
        CHECK(nearest > 0);                                    // the outline does not pass through the centre
        // The start is the nearest point: exactly for the corners and sides,
        // within the chords' tolerance for the curves (a chord's middle lies
        // a little inside the curve).
        CHECK(p.radiusLine() >= nearest - 1e-9);
        CHECK(p.radiusLine() <= nearest + 0.25 + 1e-9);
    }
    // The figures the documents give, per unit of size.
    CHECK_NEAR(shapeRadiusLine(ShapeKind::Circle), 0.5, 1e-12);
    CHECK_NEAR(shapeRadiusLine(ShapeKind::Square), 0.5, 1e-12);
    CHECK_NEAR(shapeRadiusLine(ShapeKind::Triangle), 0.2887, 1e-4);
    CHECK_NEAR(shapeRadiusLine(ShapeKind::Star), 0.2008, 1e-4);
    CHECK_NEAR(shapeRadiusLine(ShapeKind::Heart), 0.2356, 1e-4);
}

TEST(shape_is_as_wide_as_its_size_and_centred_on_the_stylus) {
    for (ShapeKind k : kAll) {
        for (double size : {20.0, 160.0, 500.0}) {
            ShapePath p;
            REQUIRE_OK(p.init(k, size, 0.25));
            const Box b = outlineBox(p);
            const ShapeExtent e = shapeExtent(k);
            // As wide as the size, centred left to right.
            CHECK_NEAR(b.x1 - b.x0, size, 0.005 * size);
            CHECK_NEAR(b.x0 + b.x1, 0, 0.005 * size);
            // Never beyond the extents (what the fit check relies on), and reaching them.
            CHECK(b.x0 >= -e.left * size - 1e-9 && b.x1 <= e.right * size + 1e-9);
            CHECK(b.y0 >= -e.up * size - 1e-9 && b.y1 <= e.down * size + 1e-9);
            CHECK_NEAR(b.y0, -e.up * size, 0.005 * size);
            CHECK_NEAR(b.y1, e.down * size, 0.005 * size);
        }
    }
    // Circle, square and heart are centred in their height; the triangle and
    // the star on their own centre: every corner of the triangle and every
    // point of the star the same distance from it.
    ShapePath tri, star;
    REQUIRE_OK(tri.init(ShapeKind::Triangle, 100, 0.25));
    REQUIRE_OK(star.init(ShapeKind::Star, 100, 0.25));
    const ShapePoint c;
    CHECK_NEAR(len(c, tri.at(2)), len(c, tri.at(3)), 1e-9);
    CHECK_NEAR(len(c, tri.at(3)), len(c, tri.at(4)), 1e-9);
    CHECK_NEAR(len(tri.at(2), tri.at(3)), 100, 1e-9);       // the side is the size
    for (uint32_t j = 2; j <= 10; j += 2) CHECK_NEAR(len(c, star.at(j)), len(c, star.at(2)), 1e-9);   // the five points
    for (uint32_t j = 1; j <= 11; j += 2) CHECK_NEAR(len(c, star.at(j)), len(c, star.at(1)), 1e-9);   // the five inner corners
    CHECK(star.at(6).y < 0 && std::fabs(star.at(6).x) < 1e-9);   // one point straight up
    CHECK(heartAt(0, 100).y < 0);                                 // the heart's dip is above its centre
}

TEST(shape_curves_are_round_at_the_machine_resolution) {
    // Every chord within the tolerance (one motor step) of the true curve.
    const double tol = 0.25;
    for (double size : {16.0, 40.0, 160.0, 400.0, 560.0}) {
        ShapePath circle, heart;
        REQUIRE_OK(circle.init(ShapeKind::Circle, size, tol));
        REQUIRE_OK(heart.init(ShapeKind::Heart, size, tol));
        const uint32_t n = circle.outlineSegments();
        CHECK(n % 4 == 0);
        // Circle: the chord's distance from its arc, r (1 - cos(pi / n)).
        CHECK(size / 2 * (1 - std::cos(kPi / n)) <= tol + 1e-9);
        for (uint32_t i = 1; i <= n + 1; i++) CHECK_NEAR(len(ShapePoint(), circle.at(i)), size / 2, 1e-9);
        // Heart: the true curve between two neighbouring points, sampled finely.
        const uint32_t h = heart.outlineSegments();
        CHECK_EQ(h, 2 * n);
        double worst = 0;
        for (uint32_t j = 0; j < h; j++) {
            const ShapePoint a = heart.at(j + 1), b = heart.at(j + 2);
            CHECK_NEAR(a.x, heartAt(2 * kPi * j / h, size).x, 1e-9);
            CHECK_NEAR(a.y, heartAt(2 * kPi * j / h, size).y, 1e-9);
            for (int s = 1; s < 16; s++) worst = std::max(worst, toSegment(heartAt(2 * kPi * (j + s / 16.0) / h, size), a, b));
        }
        CHECK(worst <= tol);
    }
    // Not wasted: a 40 mm circle at 4 units per mm and a one-step tolerance has
    // 40 chords, a 100 mm one 64; never fewer than 24 or more than 720.
    CHECK_EQ(circleSegments(80, 0.25), 40u);
    CHECK_EQ(circleSegments(200, 0.25), 64u);
    CHECK_EQ(circleSegments(2, 0.25), 24u);
    CHECK_EQ(circleSegments(20000, 0.01), 720u);
}

TEST(shape_largest_size_fills_the_room_around_the_centre) {
    // A box like the owner's area inside its 20-unit safe zone.
    const double x0 = 20, y0 = 20, x1 = 539, y1 = 368;
    const double centres[4][2] = {{280, 194}, {60, 60}, {500, 340}, {100, 300}};
    for (ShapeKind k : kAll) {
        for (const auto& c : centres) {
            const double s = largestShapeSize(k, c[0], c[1], x0, y0, x1, y1);
            REQUIRE(s > kMinShapeUnits);
            for (double size : {s, s * 1.02}) {
                ShapePath p;
                REQUIRE_OK(p.init(k, size, 0.25));
                bool inside = true;
                for (uint32_t i = 0; i < p.count(); i++) {
                    const double x = c[0] + p.at(i).x, y = c[1] + p.at(i).y;
                    inside = inside && x >= x0 - 1e-6 && x <= x1 + 1e-6 && y >= y0 - 1e-6 && y <= y1 + 1e-6;
                }
                CHECK(inside == (size == s));   // the largest fits; 2 % more leaves the box
            }
        }
        // The guard keeps that much more room on every side.
        CHECK(largestShapeSize(k, 280, 194, x0, y0, x1, y1, 1) < largestShapeSize(k, 280, 194, x0, y0, x1, y1));
        // A centre on or outside the box's edge leaves no room.
        CHECK_EQ(largestShapeSize(k, 10, 194, x0, y0, x1, y1), 0.0);
        CHECK_EQ(largestShapeSize(k, 20, 194, x0, y0, x1, y1), 0.0);
    }
}

TEST(shape_refuses_sizes_it_cannot_draw) {
    ShapePath p;
    CHECK_CODE(p.init(ShapeKind::Circle, 3.9, 0.25), ErrorCode::InvalidArgument);
    CHECK(!p.valid());
    CHECK_EQ(p.count(), 0u);
    CHECK_CODE(p.init(ShapeKind::Circle, 20001, 0.25), ErrorCode::InvalidArgument);
    CHECK_CODE(p.init(ShapeKind::Circle, std::nan(""), 0.25), ErrorCode::InvalidArgument);
    CHECK_CODE(p.init(ShapeKind::Circle, 40, 0), ErrorCode::InvalidArgument);
    CHECK_CODE(p.init(ShapeKind::Circle, 40, 11), ErrorCode::InvalidArgument);
    CHECK_CODE(p.init(ShapeKind::Count, 40, 0.25), ErrorCode::InvalidArgument);
    CHECK_OK(p.init(ShapeKind::Star, kMinShapeUnits, 0.25));
    CHECK(p.valid());
    // The description is all it keeps: a shape of any size is the same few bytes.
    CHECK(sizeof(ShapePath) <= 48);
}

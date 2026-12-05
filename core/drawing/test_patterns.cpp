#include "drawing/test_patterns.h"

#include <algorithm>
#include <cmath>

namespace sot {

namespace {
const double kPi = 3.14159265358979323846;
const int kCircleSegments = 72;

class Builder {
public:
    explicit Builder(std::vector<IPt>& out) : out_(out) { out_.clear(); }
    void to(double x, double y) {
        IPt p(static_cast<int>(std::lround(x)), static_cast<int>(std::lround(y)));
        if (out_.empty() || out_.back() != p) out_.push_back(p);
    }
    // An ellipse around (cx, cy) from angle a0 (radians, Y down: pi/2 is the bottom) once around.
    void ellipse(double cx, double cy, double rx, double ry, double a0) {
        for (int i = 0; i <= kCircleSegments; i++) {
            const double a = a0 + 2 * kPi * i / kCircleSegments;
            to(cx + rx * std::cos(a), cy + ry * std::sin(a));
        }
    }
    // The corner mark at the origin: along the top edge and back, down the left edge and back.
    void cornerMark(int m) {
        to(0, 0);
        to(m, 0);
        to(0, 0);
        to(0, m);
        to(0, 0);
    }

private:
    std::vector<IPt>& out_;
};

Status bad(const char* what) { return makeError(ErrorCode::InvalidArgument, what); }
Status tooSmall(const char* what) { return makeError(ErrorCode::OutOfRange, what); }
}  // namespace

bool testPatternFromName(const std::string& name, TestPattern& out) {
    if (name == "aspect") out = TestPattern::Aspect;
    else if (name == "repeat") out = TestPattern::Repeat;
    else if (name == "speed") out = TestPattern::Speed;
    else return false;
    return true;
}

const char* testPatternName(TestPattern p) {
    switch (p) {
        case TestPattern::Aspect: return "aspect";
        case TestPattern::Repeat: return "repeat";
        case TestPattern::Speed: return "speed";
    }
    return "";
}

const char* testPatternTitle(TestPattern p) {
    switch (p) {
        case TestPattern::Aspect: return "Test aspect ratio";
        case TestPattern::Repeat: return "Test repeatability";
        case TestPattern::Speed: return "Test speed";
    }
    return "";
}

double aspectRatioOf(int i, double step) { return 1.0 + (i - kAspectCircles / 2) * step; }

Status makeTestPattern(TestPattern p, const TestPatternOptions& o, int width, int height, std::vector<IPt>& out, int margin) {
    out.clear();
    if (width < 50 || height < 50 || width > 20000 || height > 20000) return bad("The drawing area must be 50..20000 units");
    if (margin < 0 || width - 2 * margin < 50 || height - 2 * margin < 50) return bad("The margin leaves less than 50 x 50 units");
    if (margin > 0) {
        // The pattern for the area inside the margin, moved there; the origin
        // stays at the area's corner, so the path enters and leaves the inner
        // corner by one diagonal each.
        Status st = makeTestPattern(p, o, width - 2 * margin, height - 2 * margin, out, 0);
        if (!st.ok()) return st;
        for (IPt& q : out) q = IPt(q.x + margin, q.y + margin);
        out.insert(out.begin(), IPt(0, 0));
        out.push_back(IPt(0, 0));
        return Status::Ok();
    }
    if (o.size < 0 || o.size > 20000) return bad("Invalid pattern size");
    const int mark = std::max(6, std::min(15, std::min(width, height) / 40));
    Builder b(out);
    b.cornerMark(mark);
    switch (p) {
        case TestPattern::Aspect: {
            if (!(o.step >= 0.005 && o.step <= 0.2)) return bad("The aspect step must be 0.005..0.2");
            const double d = o.size > 0 ? o.size : std::min(width / 7, height / 3);
            const double gap = d / 3, row = kAspectCircles * d + (kAspectCircles - 1) * gap;
            const double rMax = aspectRatioOf(kAspectCircles - 1, o.step);
            const double base = height / 2.0 + d / 2;                     // the circles stand on this line
            const double x0 = (width - row) / 2;
            if (d < 20 || x0 < mark + 2 || base - d * rMax < mark + 2 || base + d / 4 > height)
                return tooSmall("The drawing area is too small for the aspect test");
            b.to(x0, base);
            for (int i = 0; i < kAspectCircles; i++) {
                const double cx = x0 + d / 2 + i * (d + gap), rx = d / 2, ry = rx * aspectRatioOf(i, o.step);
                b.to(cx, base);
                b.ellipse(cx, base - ry, rx, ry, kPi / 2);               // from the bottom, once around
                if (i == kAspectCircles / 2) {                            // the tick under the current calibration
                    b.to(cx, base + d / 4);
                    b.to(cx, base);
                }
            }
            b.to(x0 + row, base);
            b.to(x0, base);                                               // back along the same line
            break;
        }
        case TestPattern::Repeat: {
            if (o.rounds < 1 || o.rounds > 10) return bad("The repeat rounds must be 1..10");
            const double cx = width / 2.0, cy = height / 2.0;
            const double r = o.size > 0 ? o.size : 0.35 * std::min(width, height);
            if (r < 10 || r > std::min(cx, cy) - 1) return tooSmall("The drawing area is too small for the repeat test");
            b.to(cx, cy);
            for (int round = 0; round < o.rounds; round++) {
                for (int k = 0; k < 8; k++) {
                    const double a = k * kPi / 4;
                    b.to(cx + r * std::cos(a), cy + r * std::sin(a));
                    b.to(cx, cy);
                }
            }
            break;
        }
        case TestPattern::Speed: {
            if (o.slots < 1 || o.slots > 8) return bad("The speed slots must be 1..8");
            if (o.slot < 0 || o.slot >= o.slots) return bad("The speed slot must be 0..slots-1");
            const double cell = static_cast<double>(width) / o.slots;
            const double s = o.size > 0 ? o.size : 0.6 * std::min(cell, height / 2.0);
            const double x = cell * o.slot + (cell - s) / 2, y = (height - s) / 2;
            if (s < 20 || s > cell - 2 || x < (o.slot == 0 ? mark + 2 : 0) || y < mark + 2)
                return tooSmall("The drawing area is too small for the speed test");
            b.to(x, y);
            b.to(x + s, y);
            b.to(x + s, y + s);
            b.to(x, y + s);
            b.to(x, y);
            b.to(x + s / 2, y);                                           // along the top edge to the circle's top
            b.ellipse(x + s / 2, y + s / 2, s / 2, s / 2, -kPi / 2);
            b.to(x, y);
            break;
        }
    }
    b.to(0, 0);
    b.cornerMark(mark);
    for (const IPt& q : out)
        if (q.x < 0 || q.y < 0 || q.x > width || q.y > height) return makeError(ErrorCode::OutOfRange, "A test pattern point is outside the drawing area");
    return Status::Ok();
}

}  // namespace sot

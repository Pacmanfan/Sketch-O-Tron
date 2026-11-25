// Sketch-O-Tron — touch calibration arithmetic.
#include "configuration/touch_calibration.h"

#include <cstdlib>

namespace sot {

namespace {
constexpr int kMinTravel = 800;      // raw counts between opposite targets
constexpr int kMaxSkew = 500;        // disagreement of two readings of the same side

Status failed(const char* why) { return makeError(ErrorCode::InvalidArgument, std::string("Calibration failed: ") + why); }

// Range of one raw channel from its mean reading at the low and high targets.
void axisRange(double low, double high, int screenSize, int& rawMin, int& rawMax, bool& invert) {
    const double perPixel = (high - low) / (screenSize - 1 - 2 * kTouchCalInset);
    const double at0 = low - kTouchCalInset * perPixel;
    const double atEnd = high + kTouchCalInset * perPixel;
    invert = at0 > atEnd;
    rawMin = static_cast<int>(invert ? atEnd : at0);
    rawMax = static_cast<int>(invert ? at0 : atEnd);
}
}  // namespace

Status TouchCalibration::validate() const {
    if (!valid) return Status::Ok();
    auto bad = [](int lo, int hi) { return lo < -4096 || hi > 8192 || hi - lo < 500; };
    if (bad(xMin, xMax) || bad(yMin, yMax)) return makeError(ErrorCode::InvalidArgument, "Touch calibration range is not plausible");
    return Status::Ok();
}

void touchCalTarget(int index, int screenW, int screenH, int& x, int& y) {
    x = (index == 1 || index == 2) ? screenW - 1 - kTouchCalInset : kTouchCalInset;
    y = (index == 2 || index == 3) ? screenH - 1 - kTouchCalInset : kTouchCalInset;
}

Status computeTouchCalibration(const RawTouch c[4], int screenW, int screenH, TouchCalibration& out) {
    // Mean of each channel on the four sides (0 TL, 1 TR, 2 BR, 3 BL).
    const double uLeft = (c[0].u + c[3].u) / 2.0, uRight = (c[1].u + c[2].u) / 2.0;
    const double uTop = (c[0].u + c[1].u) / 2.0, uBottom = (c[2].u + c[3].u) / 2.0;
    const double vLeft = (c[0].v + c[3].v) / 2.0, vRight = (c[1].v + c[2].v) / 2.0;
    const double vTop = (c[0].v + c[1].v) / 2.0, vBottom = (c[2].v + c[3].v) / 2.0;
    TouchCalibration cal;
    cal.valid = true;
    // The channel that changes most from left to right is the X channel.
    cal.swapXY = std::abs(uRight - uLeft) < std::abs(vRight - vLeft);
    const double xLow = cal.swapXY ? vLeft : uLeft, xHigh = cal.swapXY ? vRight : uRight;
    const double yLow = cal.swapXY ? uTop : vTop, yHigh = cal.swapXY ? uBottom : vBottom;
    if (std::abs(xHigh - xLow) < kMinTravel || std::abs(yHigh - yLow) < kMinTravel) return failed("the presses were too close together");
    // The two readings of one side must agree, otherwise a target was missed.
    auto xOf = [&](int i) { return cal.swapXY ? c[i].v : c[i].u; };
    auto yOf = [&](int i) { return cal.swapXY ? c[i].u : c[i].v; };
    if (std::abs(xOf(0) - xOf(3)) > kMaxSkew || std::abs(xOf(1) - xOf(2)) > kMaxSkew || std::abs(yOf(0) - yOf(1)) > kMaxSkew ||
        std::abs(yOf(3) - yOf(2)) > kMaxSkew)
        return failed("a target was missed");
    axisRange(xLow, xHigh, screenW, cal.xMin, cal.xMax, cal.invertX);
    axisRange(yLow, yHigh, screenH, cal.yMin, cal.yMax, cal.invertY);
    Status st = cal.validate();
    if (!st.ok()) return st;
    out = cal;
    return Status::Ok();
}

void mapTouch(const TouchCalibration& cal, int u, int v, int screenW, int screenH, int& x, int& y) {
    const int a = cal.swapXY ? v : u, b = cal.swapXY ? u : v;
    auto scale = [](int raw, int lo, int hi, int size, bool invert) {
        long p = hi > lo ? static_cast<long>(raw - lo) * (size - 1) / (hi - lo) : 0;
        if (invert) p = size - 1 - p;
        return static_cast<int>(p < 0 ? 0 : p > size - 1 ? size - 1 : p);
    };
    x = scale(a, cal.xMin, cal.xMax, screenW, cal.invertX);
    y = scale(b, cal.yMin, cal.yMax, screenH, cal.invertY);
}

}  // namespace sot

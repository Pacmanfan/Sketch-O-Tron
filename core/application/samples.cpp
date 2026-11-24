// Sketch-O-Tron — bundled sample artwork, generated procedurally so the
// firmware carries no image files. Every renderer is deterministic.
#include <cmath>

#include "application/app.h"
#include "common/util.h"

namespace sot {

namespace {
inline uint8_t toGray(double v) { return static_cast<uint8_t>(clampT(static_cast<int>(v * 255.0 + 0.5), 0, 255)); }

// A lit sphere on a soft ground shadow: smooth tone for dithering and hatching.
void renderSphere(GrayImage& img) {
    const double cx = img.width() * 0.5, cy = img.height() * 0.46, r = img.height() * 0.36;
    for (int y = 0; y < img.height(); y++)
        for (int x = 0; x < img.width(); x++) {
            double dx = (x - cx) / r, dy = (y - cy) / r, d2 = dx * dx + dy * dy;
            double v = 0.93 - 0.10 * y / img.height();                       // backdrop
            double sx = (x - cx - r * 0.25) / (r * 1.25), sy = (y - cy - r * 1.02) / (r * 0.22);
            double shadow = sx * sx + sy * sy;
            if (shadow < 1) v *= 0.45 + 0.55 * shadow;                       // ground shadow
            if (d2 < 1) {
                double nz = std::sqrt(1 - d2);
                double light = clampT(-0.5 * dx - 0.55 * dy + 0.67 * nz, 0.0, 1.0);
                v = 0.08 + 0.9 * light * light;
            }
            img.at(x, y) = toGray(v);
        }
}

// Layered ridges under a sun: strong outlines, flat tones.
void renderMountains(GrayImage& img) {
    const int w = img.width(), h = img.height();
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            double v = 0.97 - 0.12 * (1.0 - static_cast<double>(y) / h);    // sky
            double sx = x - w * 0.74, sy = y - h * 0.24;
            if (sx * sx + sy * sy < (h * 0.11) * (h * 0.11)) v = 0.55;       // sun disc
            for (int layer = 0; layer < 4; layer++) {
                double base = h * (0.42 + 0.14 * layer);
                double ridge = base - h * (0.20 - 0.035 * layer) *
                                          (0.55 * std::sin(x * (0.021 + 0.011 * layer) + layer * 1.9) +
                                           0.30 * std::sin(x * (0.057 + 0.017 * layer) + layer * 0.7) + 0.5);
                if (y > ridge) v = 0.70 - 0.19 * layer;
            }
            img.at(x, y) = toGray(v);
        }
}

// Interfering rings: a geometric pattern with fine detail.
void renderRings(GrayImage& img) {
    const double cx = img.width() * 0.5, cy = img.height() * 0.5;
    for (int y = 0; y < img.height(); y++)
        for (int x = 0; x < img.width(); x++) {
            double d1 = std::hypot(x - cx, y - cy), d2 = std::hypot(x - cx * 0.45, y - cy * 1.2);
            double v = 0.5 + 0.25 * std::cos(d1 * 0.32) + 0.25 * std::cos(d2 * 0.21);
            img.at(x, y) = toGray(v);
        }
}

// The machine itself: a framed screen with two knobs. High-contrast logo-like art.
void renderEmblem(GrayImage& img) {
    const int w = img.width(), h = img.height();
    auto inRound = [](double x, double y, double x0, double y0, double x1, double y1, double rad) {
        double qx = std::max(std::max(x0 + rad - x, x - (x1 - rad)), 0.0), qy = std::max(std::max(y0 + rad - y, y - (y1 - rad)), 0.0);
        return x >= x0 && x <= x1 && y >= y0 && y <= y1 && qx * qx + qy * qy <= rad * rad;
    };
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            double v = 1.0;
            if (inRound(x, y, w * 0.06, h * 0.06, w * 0.94, h * 0.94, h * 0.12)) v = 0.12;          // body
            if (inRound(x, y, w * 0.14, h * 0.14, w * 0.86, h * 0.70, h * 0.04)) v = 0.82;          // screen
            // a staircase line on the screen
            double sx = (x - w * 0.20) / (w * 0.60), sy = (h * 0.64 - y) / (h * 0.44);
            if (sx >= 0 && sx <= 1 && sy >= 0 && sy <= 1) {
                double stair = std::floor(sx * 6) / 6.0;
                if (std::fabs(sy - stair) < 0.03 || (std::fabs(sx * 6 - std::floor(sx * 6 + 0.5)) < 0.06 && sy > stair - 1.0 / 6 && sy < stair + 0.03)) v = 0.2;
            }
            for (double kx : {w * 0.20, w * 0.80}) {                                                  // knobs
                double d = std::hypot(x - kx, y - h * 0.82);
                if (d < h * 0.085) v = 0.95;
                if (d < h * 0.085 && d > h * 0.065) v = 0.6;
            }
            img.at(x, y) = toGray(v);
        }
}
}  // namespace

const std::vector<SampleArtwork>& sampleArtworks() {
    static const std::vector<SampleArtwork> samples = {
        {"Sphere", renderSphere},
        {"Mountains", renderMountains},
        {"Rings", renderRings},
        {"Sketch-O-Tron", renderEmblem},
    };
    return samples;
}

}  // namespace sot

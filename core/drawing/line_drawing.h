// Sketch-O-Tron — the on-device line drawing (the Lines look of a picture
// without an SVG; ADR-000215, docs/IMAGE_PROCESSING.md section 6).
//
// The tone method of tools/vectorize/vectorize.py with fixed defaults, made
// from the framed picture at canvas size (the 160 px working canvas) at the
// working resolution free memory allows (a tier):
//
//   A  XDoG lines: two Gaussian blurs of the canvas (integer Q12 kernels,
//      8-bit, replicated borders) computed in bands, upsampled bilinearly
//      to the working size row by row and thresholded into a one-bit image;
//   B  centre lines of that image (drawing/centerline.h);
//   C  for each tone level, the blurred tone upsampled and thresholded into
//      a one-bit image, islands removed by a bounded fill, then hatched
//      (runs along parallel lines, the end of each run joined to the
//      nearest free start on the next line);
//   ink  the map of where a join may run unseen (the picture's dark parts,
//      widened by half a stylus line) on a coarse grid, for the route.
//
// Nothing holds a grey image at working size: the blurs keep a ring of
// rows at canvas width. The strokes go into a StrokeStore (the stroke IR).
// The route that orders them into one line is drawing/line_route.h.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "common/status.h"
#include "drawing/geometry.h"
#include "image/bitset.h"
#include "image/image.h"

namespace sot {

class StrokeStore;

// The fixed defaults (ADR-000215: the median of the PC search), in drawing
// units where a length is meant; multiplied by the tier's K.
struct LineDrawingParams {
    double sigma = 1.2;            // XDoG: inner blur
    double kRatio = 1.6;           // outer blur = kRatio * sigma
    double p = 20;                 // (1 + p) g1 - p g2
    double eps = 0.75;
    double phi = 8;
    double edge = 0.5;             // threshold on the XDoG response: eps + atanh(edge - 1) / phi
    double speck = 1.0;            // line specks under speck^2 pixels removed
    double spur = 6;               // centre lines: spur length
    double simplify = 0.3;         // centre lines: Douglas-Peucker tolerance
    double minLen = 0.8;           // centre lines: shortest kept
    double levels[2] = {0.35, 0.6};   // tone levels hatched (0 black .. 1 white)
    double angle = 45;             // first hatch angle, degrees; level i adds i * angleStep
    double angleStep = 60;
    double spacing = 3.4;          // hatch line spacing
    double toneBlur = 1.5;
    double island = 2.0;           // tone islands under (island * spacing)^2 removed
    double minRun = 1.0;           // shortest hatch run
    double joinReach = 2.5;        // hatch joins reach at most this many spacings
    double inkBlur = 0.5;          // ink map: blur, threshold and widening
    double inkDark = 0.6;
    double inkLine = 1.6;          // stylus line width; the map is widened by half of it
};

// A working resolution and the route's limits, chosen from the free memory.
struct LineTier {
    int number;          // 1 = full resolution
    double K;            // working pixels per drawing unit
    int tileCap;         // most stroke ends a route tile holds
    int candidates;      // retrace candidates per odd node (straight ones: min(8, this))
    double inkCell;      // ink map cell, drawing units
    size_t needs;        // work memory the tier needs, bytes (docs/audits/line-drawing-on-device.md section 7): the route's, its largest stage
    size_t strokeNeeds;  // of which stages A-C need (the edge bitset and its row buffers), measured peak + 10 %
};
const std::vector<LineTier>& lineTiers();
// The first tier whose needs fit `budget` (bytes; SIZE_MAX = unlimited), or nullptr.
const LineTier* chooseLineTier(size_t budget);
// The same with the stages' budget apart: stages A-C have `strokesBudget`,
// the route `routeBudget` (more, when the canvas waits in a file meanwhile).
const LineTier* chooseLineTier(size_t strokesBudget, size_t routeBudget);

// Where a join may run without being seen: one bit per cell of `cell`
// working pixels.
class InkMap {
public:
    bool create(int w, int h, int cell);
    void clear() { bits_.clear(); }
    int width() const { return w_; }
    int height() const { return h_; }
    int cell() const { return cell_; }
    size_t bytes() const { return bits_.bytes(); }
    void markPixel(int x, int y) {
        if (x >= 0 && y >= 0 && x < w_ && y < h_) bits_.set(x / cell_, y / cell_);
    }
    bool dark(int x, int y) const { return bits_.get(x / cell_, y / cell_); }
    // Length of the straight join a -> b that crosses bare paper (24 samples,
    // as the prototype measures it).
    double paper(const Pt& a, const Pt& b) const { return paper(a.x, a.y, b.x, b.y); }
    double paper(double ax, double ay, double bx, double by) const;

private:
    BitImage bits_;
    int w_ = 0, h_ = 0, cell_ = 1;
};

struct LineDrawingStats {
    int w = 0, h = 0;              // working size of the picture
    size_t edgePixels = 0;         // XDoG line pixels
    size_t skeletonPixels = 0, nodes = 0, longestChain = 0;
    size_t lineStrokes = 0;        // centre lines
    size_t hatchStrokes = 0;       // runs and joins
    size_t points = 0;
    double msLines = 0, msHatch = 0;   // host timing (filled by the caller's clock, optional)
};

// The working size of a picture of `srcW` x `srcH` canvas pixels at K
// pixels per drawing unit, fitted into an area of innerW x innerH units.
void lineWorkingSize(int srcW, int srcH, double K, double innerW, double innerH, int& w, int& h);

// Stages A-C and the ink map for `src` (the picture's part of the canvas,
// row stride `stride`). The strokes (working pixels of w x h) are appended
// to `out` in the prototype's order: centre lines, then per level the runs
// and the joins; then `ink` receives the map (made last, so that it is not
// held while the stages run). Cancel and progress (0..100) through
// `progress`.
Status lineDrawingStrokes(const uint8_t* src, int srcW, int srcH, int stride, int w, int h, const LineTier& tier,
                          const LineDrawingParams& prm, StrokeStore& out, InkMap& ink,
                          LineDrawingStats* stats = nullptr, Progress* progress = nullptr);

// The pieces, for the tests and the tools.
// XDoG line mask of the picture at w x h.
Status lineEdgeMask(const uint8_t* src, int srcW, int srcH, int stride, int w, int h, double K, const LineDrawingParams& prm,
                    BitImage& out, Progress* progress = nullptr);
// The tone mask below `level` at w x h, islands under `minArea` pixels removed.
Status lineToneMask(const uint8_t* src, int srcW, int srcH, int stride, int w, int h, double K, const LineDrawingParams& prm,
                    double level, BitImage& out, Progress* progress = nullptr);
// Removes 8-connected components of fewer than minArea pixels (exact;
// memory: the fill's own list, under minArea entries). False when cancelled.
bool removeSpecks(BitImage& m, double minArea, Progress* progress = nullptr);
// Hatching of `mask`: strokes in the prototype's order. False when emit
// returned false or the work was cancelled.
bool hatchMask(const BitImage& mask, double spacing, double angleDeg, double minRun, double joinReach,
               const std::function<bool(const Stroke&)>& emit, Progress* progress = nullptr);
Status lineInkMap(const uint8_t* src, int srcW, int srcH, int stride, int w, int h, double K, const LineDrawingParams& prm,
                  double cellUnits, InkMap& out, Progress* progress = nullptr);

}  // namespace sot

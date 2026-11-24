// Sketch-O-Tron — drawing-style engine (sections 4.1 E, 7.1 F-J).
//
// A style turns the marks of a converted image into strokes: polylines in
// working-pixel coordinates. Styles do not know about motors, units or the
// stylus position; the planner (planner.h) joins the strokes into the single
// continuous line an Etch A Sketch can draw.
#pragma once
#include <vector>

#include "common/status.h"
#include "drawing/geometry.h"
#include "image/convert.h"

namespace sot {

// ---- Individual styles ----------------------------------------------------------
// Serpentine raster over a mask: every scan line is drawn (the stylus cannot
// lift); marks become teeth below the line. direction 0 horizontal, 1 vertical.
Status rasterFromMask(const GrayImage& mask, int direction, int spacing, int amplitudePercent, StrokeSet& out);
// Serpentine raster over tone: tooth height follows darkness.
Status rasterFromTone(const GrayImage& tone, int direction, int spacing, int amplitudePercent, StrokeSet& out);
// One path through all marks (dots, or mask pixels when there are no dots).
Status connectedPath(const Converted& c, int quality, uint32_t seed, size_t maxPoints, StrokeSet& out, Progress* progress = nullptr);
// Polylines along thin edges (fromEdges) or along the boundary of filled areas.
Status traceOutlines(const GrayImage& mask, bool maskIsEdges, int simplifyTenths, int minLength, StrokeSet& out);
// Layers of parallel hatch lines; darker tone receives more layers.
Status crosshatch(const GrayImage& tone, int layers, int baseAngleDeg, int spacing, bool adaptive, int tonePercent, StrokeSet& out);
// Repeats strokes with deterministic wobble for a hand-drawn look.
void roughenStrokes(const StrokeSet& in, int passes, int irregularityPercent, uint32_t seed, float maxX, float maxY, StrokeSet& out);

// Runs the style selected in the settings. Returns one or more stroke sets in
// drawing order. Fails with Unsupported when the style cannot draw the
// algorithm's output (isCompatible()).
Status generateStrokes(const Converted& c, const ConversionSettings& s, const ResourceLimits& limits,
                       std::vector<StrokeSet>& out, Progress* progress = nullptr);

// Ramer-Douglas-Peucker simplification (tolerance in the stroke's units).
void simplifyStroke(const Stroke& in, float tolerance, Stroke& out);

}  // namespace sot

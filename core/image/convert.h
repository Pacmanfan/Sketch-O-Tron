// Sketch-O-Tron — image conversion: framing, tonal adjustments and the
// conversion algorithms (section 7.1 A-E). Each algorithm is an independent
// function; convertImage() dispatches on the settings.
//
// Conversion produces *marks* (a binary mask and/or a list of dots) plus the
// adjusted tone image. Turning marks into stylus movement is the job of the
// drawing-style engine (core/drawing), never of these functions.
#pragma once
#include <string>
#include <vector>

#include "common/status.h"
#include "image/image.h"
#include "image/settings.h"

namespace sot {

struct Dot {
    float x = 0;
    float y = 0;
    float r = 0;      // radius in working pixels
};

struct Converted {
    Algorithm algorithm = Algorithm::Grayscale;
    GrayImage tone;          // adjusted grayscale working image (always present)
    GrayImage mask;          // 0 = mark, 255 = empty; empty image when the algorithm has none
    std::vector<Dot> dots;   // stipple points / halftone dots
    std::string note;        // a reduction the user should know about ("" = none)
    // On the device the images leave memory when the conversion ends: they
    // are written to the internal store (Application::convertedImage() reads
    // them back for a preview) so that nothing large stays on the heap
    // between conversions (REQ-CHAT-20261205-017). Their size then.
    bool toneParked = false, maskParked = false;
    int parkedWidth = 0, parkedHeight = 0;
    bool hasMask() const { return !mask.empty(); }
    int width() const { return toneParked ? parkedWidth : tone.width(); }
    int height() const { return toneParked ? parkedHeight : tone.height(); }
    // What the user sees as "converted image": the mask, else the tone.
    const GrayImage& preview() const { return mask.empty() ? tone : mask; }
};

// Crops, rotates and scales the stored artwork into a white working canvas
// whose width follows the detail level and whose shape follows the drawing
// area (aspect = width / height). No tonal change.
Status frameImage(const GrayImage& source, const ConversionSettings& s, double aspect,
                  const ResourceLimits& limits, GrayImage& out);

// Where framing puts the picture, before any rounding: the visible
// rectangle of the (rotated) source and its size in a box of boxW x boxH,
// in which it is centred. frameImage uses it with its canvas as the box;
// the line drawing with the area inside the margin, in drawing units, so
// that it places the picture exactly where the canvas holds it to a pixel.
struct FrameFit {
    int quarterTurns = 0;
    double rx = 0, ry = 0, rw = 1, rh = 1;   // visible source rectangle, rotated view
    double w = 1, h = 1;                     // its size in the box
};
FrameFit fitFrame(int srcW, int srcH, const ConversionSettings& s, double boxW, double boxH);

// The canvas frameImage makes from a srcW x srcH artwork and the pixels of
// it that hold the picture (the rest is white).
struct FramePlacement {
    int canvasW = 0, canvasH = 0;
    int x = 0, y = 0, w = 0, h = 0;
};
FramePlacement framePlacement(int srcW, int srcH, const ConversionSettings& s, double aspect, const ResourceLimits& limits);

// Brightness, contrast, gamma and invert, in that order, in place.
void applyAdjustments(GrayImage& img, const ConversionSettings& s);

// frameImage + applyAdjustments.
Status prepareWorkingImage(const GrayImage& source, const ConversionSettings& s, double aspect,
                           const ResourceLimits& limits, GrayImage& out);

// ---- Individual algorithms ----------------------------------------------------
Status thresholdImage(const GrayImage& tone, int threshold, GrayImage& mask);
Status floydSteinberg(const GrayImage& tone, int threshold, int strengthPercent, GrayImage& mask, Progress* progress = nullptr);
// sizeIndex: 0 = 2x2, 1 = 4x4, 2 = 8x8.
Status bayerDither(const GrayImage& tone, int threshold, int sizeIndex, int spreadPercent, GrayImage& mask);
// pattern: 0 square grid, 1 diagonal grid, 2 lines.
Status halftone(const GrayImage& tone, int spacing, int dotPercent, int pattern, GrayImage& mask, std::vector<Dot>& dots);
// distribution: 0 tonal (denser and tighter in dark areas), 1 even (uniform spacing below the threshold).
Status stipple(const GrayImage& tone, int densityPercent, int minSpacing, int distribution, int threshold,
               uint32_t seed, size_t maxPoints, GrayImage& mask, std::vector<Dot>& dots, Progress* progress = nullptr,
               bool compact = false, size_t* wanted = nullptr);
// Blur (noise reduction passes), Sobel gradient, threshold, thinning.
Status detectEdges(const GrayImage& tone, int threshold, int blurPasses, GrayImage& mask, Progress* progress = nullptr);

// Runs the algorithm selected in the settings on a prepared working image.
Status convertImage(const GrayImage& working, const ConversionSettings& s, const ResourceLimits& limits,
                    Converted& out, Progress* progress = nullptr);
// The same, taking ownership of the working image (no copy is made).
Status convertImage(GrayImage&& working, const ConversionSettings& s, const ResourceLimits& limits,
                    Converted& out, Progress* progress = nullptr);

}  // namespace sot

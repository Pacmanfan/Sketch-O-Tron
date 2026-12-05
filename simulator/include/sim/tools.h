// Sketch-O-Tron simulator — command-line tools built on the same core as the
// device: batch conversion, UI screenshots and performance measurement.
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "common/status.h"
#include "drawing/planner.h"
#include "image/convert.h"

namespace sot {

struct PipelineResult {
    Converted converted;
    std::vector<IPt> path;
    PathStats stats;
    double estimatedSeconds = 0;
    double convertMs = 0, pathMs = 0;
    int drawWidth = 0, drawHeight = 0;
};

// Runs image -> conversion -> strokes -> planned path with default machine
// and motion settings (560 x 400 units).
Status runPipeline(const GrayImage& source, const ConversionSettings& settings, const ResourceLimits& limits, PipelineResult& out);

// Converts an image file and writes converted.png, path.png, job.sotj and
// stats.json into outDir. overrides are "key=value" conversion parameters.
int toolConvert(const std::string& imagePath, const std::string& profile, const std::vector<std::string>& overrides,
                const std::string& outDir, bool embeddedLimits);

// Walks every screen of the touchscreen UI headlessly and saves PNGs; with
// galleryDir (a bundle from tools/gallery/build_gallery.py) also the gallery
// screens. Returns the number of screenshots written (0 on failure).
int toolScreenshots(const std::string& outDir, const std::string& dataDir, std::vector<std::string>* names = nullptr,
                    const std::string& galleryDir = "");

// Measures conversion and path generation for every built-in profile on the
// sample artwork and writes a Markdown report.
int toolBench(const std::string& outFile, const std::string& imageDir);

// The simple mode's looks (core/image/looks.h) on the four built-in samples at
// the device's resource limits: every look at its start values and at both
// extremes of each control. Writes one path PNG per case and looks.tsv with
// movements, length, estimate and times. Returns the number of cases (0: failure).
int toolLooks(const std::string& outDir);

// V3 (ADR-000209): every look's planned path on the four samples, driven
// through the unchanged MotionEngine into the MCP23017 backend
// (core/motion/mcp_stepper.*) over the register model with MODELED bus time
// (I2cTimingModel: 400 kHz, overheadUs per transaction). Reports per case the
// steps, the duration, the mean and peak (100 ms) step-event rate, the mean
// and peak bus utilization, the worst lateness and lag, and lost steps; a case
// whose peak utilization exceeds 50 % is marked over budget. Writes
// motionbus.tsv into outDir. unitsPerSecond: drawing speed (default 120 =
// the device's maximum); maxRate: the driver's event limit. Returns the
// number of cases (0: failure).
int toolMotionBus(const std::string& outDir, double unitsPerSecond, double maxRate, int overheadUs);

// Renders a path as a PNG of the virtual screen (grey background, dark line).
bool savePathPng(const std::string& hostPath, const std::vector<IPt>& path, int drawWidth, int drawHeight, int pixelWidth = 560);

}  // namespace sot

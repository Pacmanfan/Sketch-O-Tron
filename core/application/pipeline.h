// Sketch-O-Tron — the conversion pipeline as one function:
// artwork -> framed/adjusted image -> conversion -> strokes -> planned path.
// The device, the simulator, the command-line tools and the regression
// suite all call this same function, so they cannot drift apart.
#pragma once
#include <string>
#include <vector>

#include "common/status.h"
#include "drawing/planner.h"
#include "hal/hal.h"
#include "image/convert.h"
#include "storage/filesystem.h"

namespace sot {

struct PipelineInput {
    const GrayImage* source = nullptr;      // normalized artwork
    GrayImage* releaseSource = nullptr;     // optional: the same image, freed as soon as it has been framed
    ConversionSettings settings;
    bool withPath = true;                   // false: stop after the conversion
    int drawWidth = 560;                    // drawing size, drawing units
    int drawHeight = 400;
    int margin = 0;                         // drawing units kept clear at each edge (PlanOptions::margin)
    ResourceLimits limits = ResourceLimits::desktop();
    Kinematics kinematics;                  // for the drawing-time estimate (drawing units)
    IClock* clock = nullptr;                // optional: measures the stages
    Progress* progress = nullptr;           // optional: progress and cancellation
    // Optional: where the planned path goes. With a sink the path is written
    // there point by point and PipelineOutput::path stays empty (the device);
    // without one it is returned in memory (tools, tests).
    IPathSink* pathSink = nullptr;
    // Optional: where strokes that outgrow limits.strokeMemoryBytes continue
    // (files named <scratchPrefix><n>.scratch, removed when planning is done).
    IFileSystem* scratchFs = nullptr;
    std::string scratchPrefix;
    // Optional: called at the start of each stage (memory diagnostics).
    void (*trace)(const char* stage, void* ctx) = nullptr;
    void* traceCtx = nullptr;
};

struct PipelineOutput {
    Converted converted;
    std::vector<IPt> path;
    PathStats stats;
    double estimatedSeconds = 0;
    double convertMs = 0, pathMs = 0;
};

Status runConversionPipeline(const PipelineInput& in, PipelineOutput& out);

}  // namespace sot

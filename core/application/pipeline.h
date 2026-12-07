// Sketch-O-Tron — the conversion pipeline as one function:
// artwork -> framed/adjusted image -> conversion -> strokes -> planned path.
// The device, the simulator, the command-line tools and the regression
// suite all call this same function, so they cannot drift apart.
#pragma once
#include <string>
#include <vector>

#include "common/arena.h"
#include "common/status.h"
#include "drawing/line_drawing.h"
#include "drawing/line_route.h"
#include "drawing/planner.h"
#include "hal/hal.h"
#include "image/convert.h"
#include "storage/filesystem.h"

namespace sot {

struct PipelineInput {
    const GrayImage* source = nullptr;      // normalized artwork
    // Optional: an SVG line drawing (drawing/svg.h, REQ-CHAT-20261205-016).
    // Its shapes are drawn as they are, fitted into the area inside the
    // margin (centred, proportions kept, anything outside its frame cut
    // off): no conversion; the settings' framing, adjustments and style do
    // not apply, connect, quality, simplify and seed do. `source` is still
    // needed: the stored picture of the drawing, the "before" view. The
    // application gives it for Algorithm::Vector (the "lines" look), which
    // is refused without it.
    IReadStream* vectorSource = nullptr;
    // Optional, for an SVG drawing with a path (the device, ADR-000229):
    // the picture of the "before" view is asked for last. The lines are
    // then read and planned first, with nothing of the view in memory;
    // vectorRead() is called when the SVG has been read to its end (its
    // stream may be closed: on the device that gives the memory card's
    // buffers back before the path is planned); and after the plan
    // viewSource() reads the picture, which is framed into the view.
    // `source` is not used then and may be null. viewSource() may lower
    // maxWorkingWidth (the view's width). A view that cannot be made is no
    // failure of the conversion: PipelineOutput::viewMissing says so and
    // the path stands.
    Status (*viewSource)(void* ctx, GrayImage& picture, int& maxWorkingWidth) = nullptr;
    void (*vectorRead)(void* ctx) = nullptr;
    void* viewCtx = nullptr;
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
    // Optional: the scratch arena the caller has put this thread's images in
    // (common/arena.h, ScratchScope). Its free space counts toward the line
    // drawing's work memory, beside limits.workBudget() (the heap's).
    const ScratchArena* scratch = nullptr;
    // Optional: called at the start of each stage (memory diagnostics):
    // "frame", "convert", "strokes", "plan", "estimate", "done"; the line
    // drawing has "lines" and "route" in place of "convert" and "strokes";
    // an SVG drawing whose view comes last (viewSource) has "strokes",
    // "plan", "estimate", "view", "done".
    void (*trace)(const char* stage, void* ctx) = nullptr;
    void* traceCtx = nullptr;
    // Optional, tools only (the art lab's search, REQ-CHAT-20261205-003): the
    // line drawing's values in place of LineDrawingParams(). The device and
    // the application never set it.
    const LineDrawingParams* lineParams = nullptr;
};

struct PipelineOutput {
    Converted converted;
    std::vector<IPt> path;
    PathStats stats;
    double estimatedSeconds = 0;
    double convertMs = 0, pathMs = 0;
    // With PipelineInput::viewSource: the "before" view could not be made
    // (why: viewStatus); `converted` has no picture, the path is complete.
    bool viewMissing = false;
    Status viewStatus;
    // The line drawing (Algorithm::LineDrawing, ADR-000215): the tier the
    // free memory allowed (0: not a line drawing), what its stages made and
    // how long they took (part of pathMs).
    int lineTier = 0;
    LineDrawingStats lines;
    LineRouteStats route;
    double linesMs = 0, routeMs = 0;
};

Status runConversionPipeline(const PipelineInput& in, PipelineOutput& out);

}  // namespace sot

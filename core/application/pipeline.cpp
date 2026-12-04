#include "application/pipeline.h"

#include <algorithm>

#include "drawing/stroke_store.h"
#include "drawing/styles.h"

namespace sot {

Status runConversionPipeline(const PipelineInput& in, PipelineOutput& out) {
    if (!in.source || in.source->empty()) return makeError(ErrorCode::InvalidArgument, "No image to convert");
    if (in.drawWidth <= 0 || in.drawHeight <= 0) return makeError(ErrorCode::InvalidArgument, "Invalid drawing dimensions");
    const uint64_t t0 = in.clock ? in.clock->nowMs() : 0;
    auto trace = [&](const char* stage) { if (in.trace) in.trace(stage, in.traceCtx); };
    Status st;
    trace("frame");
    {
        GrayImage working;   // released before the memory-hungry path stage
        const int m = std::max(in.margin, 0);   // the picture's shape: the area inside the margin
        st = prepareWorkingImage(*in.source, in.settings, static_cast<double>(std::max(in.drawWidth - 2 * m, 1)) / std::max(in.drawHeight - 2 * m, 1),
                                 in.limits, working);
        if (in.releaseSource) in.releaseSource->clear();
        if (!st.ok()) return st;
        trace("convert");
        st = convertImage(std::move(working), in.settings, in.limits, out.converted, in.progress);
        if (!st.ok()) return st;
    }
    const uint64_t t1 = in.clock ? in.clock->nowMs() : 0;
    out.convertMs = static_cast<double>(t1 - t0);
    if (!in.withPath) return Status::Ok();

    if (in.progress) in.progress->set(0);
    std::vector<StrokeSet> sets;
    trace("strokes");
    StrokeScratch scratch;
    scratch.fs = in.scratchFs;
    scratch.prefix = in.scratchPrefix;
    st = generateStrokes(out.converted, in.settings, in.limits, sets, in.progress, in.scratchFs ? &scratch : nullptr);
    if (!st.ok()) return st;
    PlanOptions opt;
    opt.drawWidth = in.drawWidth;
    opt.drawHeight = in.drawHeight;
    opt.margin = in.margin;
    opt.connect = in.settings.connect();
    opt.quality = in.settings.quality();
    opt.simplifyTenths = in.settings.get(Param::Simplify);
    opt.maxPoints = in.limits.maxPathPoints;
    {   // the index of an unordered set may take half the working memory
        const size_t work = in.limits.workBudget();
        if (work != static_cast<size_t>(-1)) opt.orderBatch = std::max<size_t>(work / 2 / sizeof(StrokeInfo), 32);
    }
    opt.seed = static_cast<uint32_t>(in.settings.get(Param::Seed));
    trace("plan");
    if (in.pathSink) {
        st = planPathTo(sets, out.converted.tone.width(), out.converted.tone.height(), opt, *in.pathSink, out.stats, &in.kinematics, &out.estimatedSeconds, in.progress);
        if (!st.ok()) return st;
    } else {
        st = planPath(sets, out.converted.tone.width(), out.converted.tone.height(), opt, out.path, out.stats, in.progress);
        if (!st.ok()) return st;
        trace("estimate");
        out.estimatedSeconds = estimateDrawingTime(out.path, in.kinematics);
    }
    trace("done");
    out.pathMs = in.clock ? static_cast<double>(in.clock->nowMs() - t1) : 0;
    return Status::Ok();
}

}  // namespace sot

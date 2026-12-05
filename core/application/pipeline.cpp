#include "application/pipeline.h"

#include <algorithm>

#include "drawing/stroke_store.h"
#include "drawing/styles.h"
#include "drawing/svg.h"

namespace sot {

namespace {

// Cuts a stroke to the rectangle [0,w] x [0,h]: the parts inside are kept,
// each as a stroke of its own (Liang-Barsky per segment).
template <typename Fn>
bool clipStroke(const Stroke& s, float w, float h, Stroke& piece, Fn&& emit) {
    piece.clear();
    for (size_t i = 0; i + 1 < s.size(); i++) {
        const Pt a = s[i], b = s[i + 1];
        float t0 = 0, t1 = 1;
        const float dx = b.x - a.x, dy = b.y - a.y;
        const float p[4] = {-dx, dx, -dy, dy}, q[4] = {a.x, w - a.x, a.y, h - a.y};
        bool inside = true;
        for (int k = 0; k < 4 && inside; k++) {
            if (p[k] == 0) {
                inside = q[k] >= 0;
            } else {
                const float t = q[k] / p[k];
                if (p[k] < 0) t0 = std::max(t0, t);
                else t1 = std::min(t1, t);
                inside = t0 <= t1;
            }
        }
        if (!inside) {
            if (piece.size() >= 2 && !emit(piece)) return false;
            piece.clear();
            continue;
        }
        const Pt from(a.x + t0 * dx, a.y + t0 * dy), to(a.x + t1 * dx, a.y + t1 * dy);
        if (piece.empty() || t0 > 0) {
            if (piece.size() >= 2 && !emit(piece)) return false;
            piece.clear();
            piece.push_back(from);
        }
        piece.push_back(to);
        if (t1 < 1) {
            if (piece.size() >= 2 && !emit(piece)) return false;
            piece.clear();
        }
    }
    return piece.size() < 2 || emit(piece);
}

// The strokes of an SVG drawing in a working frame of w x h pixels (one per
// drawing unit of the area inside the margin).
Status vectorStrokes(const PipelineInput& in, int w, int h, std::vector<StrokeSet>& sets, const StrokeScratch& scratch) {
    StrokeSet set;
    set.store = std::make_shared<StrokeStore>();
    set.store->begin(scratch.fs, scratch.fs ? scratch.prefix + "0.scratch" : std::string(), in.limits.strokeMemoryBytes);
    double s = 1, ox = 0, oy = 0;
    SvgReadOptions opt;
    opt.onFrame = [&](const SvgFrame& f) {
        s = std::min(w / f.w, h / f.h);
        ox = (w - f.w * s) / 2 - f.x * s;
        oy = (h - f.h * s) / 2 - f.y * s;
        set.ordered = f.asWritten;   // a route planned beforehand is drawn as written
        return 0.25 / s;             // curves within a quarter of a drawing unit
    };
    Stroke mapped, piece;
    opt.onStroke = [&](const Stroke& st) {
        mapped.clear();
        for (const Pt& p : st) mapped.emplace_back(static_cast<float>(p.x * s + ox), static_cast<float>(p.y * s + oy));
        return clipStroke(mapped, static_cast<float>(w), static_cast<float>(h), piece, [&](const Stroke& k) { return set.store->add(k); });
    };
    opt.maxShapePoints = in.limits.maxSvgShapePoints;
    Status st = readSvg(*in.vectorSource, opt);
    if (!st.ok()) return st.code == ErrorCode::Cancelled && !set.store->failure().ok() ? set.store->failure() : st;
    st = set.store->finish();
    if (!st.ok()) return st;
    if (set.store->empty()) return makeError(ErrorCode::InvalidArgument, "The SVG has no lines to draw");
    sets.push_back(std::move(set));
    return Status::Ok();
}

}  // namespace

Status runConversionPipeline(const PipelineInput& in, PipelineOutput& out) {
    if (!in.source || in.source->empty()) return makeError(ErrorCode::InvalidArgument, "No image to convert");
    if (in.drawWidth <= 0 || in.drawHeight <= 0) return makeError(ErrorCode::InvalidArgument, "Invalid drawing dimensions");
    if (in.settings.algorithm() == Algorithm::Vector && !in.vectorSource)
        return makeError(ErrorCode::InvalidArgument, "This picture has no lines of its own (SVG): choose another look");
    const uint64_t t0 = in.clock ? in.clock->nowMs() : 0;
    auto trace = [&](const char* stage) {
        if (in.limits.stageMark) in.limits.stageMark(in.limits.stageMarkCtx, stage);
        if (in.trace) in.trace(stage, in.traceCtx);
    };
    // The last stage ends with the conversion, however it ends (error,
    // preview only, std::bad_alloc): stageMark(nullptr).
    struct StageEnd {
        const ResourceLimits& limits;
        ~StageEnd() {
            if (limits.stageMark) limits.stageMark(limits.stageMarkCtx, nullptr);
        }
    } stageEnd{in.limits};
    Status st;
    trace("frame");
    {
        GrayImage working;   // released before the memory-hungry path stage
        const int m = std::max(in.margin, 0);   // the picture's shape: the area inside the margin
        const double aspect = static_cast<double>(std::max(in.drawWidth - 2 * m, 1)) / std::max(in.drawHeight - 2 * m, 1);
        if (in.vectorSource) {
            // The drawing's stored picture, framed as the drawing is (whole, centred): the "before" view.
            ConversionSettings whole = in.settings;
            for (const auto& kv : {std::make_pair(Param::CropX, 0), std::make_pair(Param::CropY, 0), std::make_pair(Param::CropW, 100),
                                   std::make_pair(Param::CropH, 100), std::make_pair(Param::Rotation, 0), std::make_pair(Param::Scale, 100)})
                whole.set(kv.first, kv.second);
            st = frameImage(*in.source, whole, aspect, in.limits, working);
            if (in.releaseSource) in.releaseSource->clear();
            if (!st.ok()) return st;
            out.converted = Converted();
            out.converted.tone = std::move(working);
        } else {
            st = prepareWorkingImage(*in.source, in.settings, aspect, in.limits, working);
            if (in.releaseSource) in.releaseSource->clear();
            if (!st.ok()) return st;
            trace("convert");
            st = convertImage(std::move(working), in.settings, in.limits, out.converted, in.progress);
            if (!st.ok()) return st;
        }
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
    // The working frame the strokes are in: the converted image's, or for an
    // SVG one pixel per drawing unit of the area inside the margin.
    int workW = out.converted.tone.width(), workH = out.converted.tone.height();
    if (in.vectorSource) {
        workW = std::max(in.drawWidth - 2 * std::max(in.margin, 0), 1);
        workH = std::max(in.drawHeight - 2 * std::max(in.margin, 0), 1);
        st = vectorStrokes(in, workW, workH, sets, scratch);
    } else {
        st = generateStrokes(out.converted, in.settings, in.limits, sets, in.progress, in.scratchFs ? &scratch : nullptr);
    }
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
        st = planPathTo(sets, workW, workH, opt, *in.pathSink, out.stats, &in.kinematics, &out.estimatedSeconds, in.progress);
        if (!st.ok()) return st;
    } else {
        st = planPath(sets, workW, workH, opt, out.path, out.stats, in.progress);
        if (!st.ok()) return st;
        trace("estimate");
        out.estimatedSeconds = estimateDrawingTime(out.path, in.kinematics);
    }
    trace("done");
    out.pathMs = in.clock ? static_cast<double>(in.clock->nowMs() - t1) : 0;
    return Status::Ok();
}

}  // namespace sot

#include "application/pipeline.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "common/util.h"
#include "drawing/line_drawing.h"
#include "drawing/line_route.h"
#include "drawing/stroke_store.h"
#include "drawing/styles.h"
#include "drawing/svg.h"
#include "storage/library.h"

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
SOT_NOINLINE Status vectorStrokes(const PipelineInput& in, int w, int h, std::vector<StrokeSet>& sets, const StrokeScratch& scratch) {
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
    // A stroke is moved into the working frame where it is, in the reader's
    // own buffer, and one that lies inside the frame (nearly all do) goes to
    // the store from there. Moved into a copy and cut into another, a shape
    // of 500 points was held four times, 4 KB each in one block, and on the
    // device with a phone's page open and the memory card mounted the heap
    // had no block left for the third (REQ-CHAT-20261206-014). Only a
    // stroke that leaves the frame is cut, into `piece`.
    Stroke piece;
    const float fw = static_cast<float>(w), fh = static_cast<float>(h);
    opt.onStroke = [&](Stroke& st) {
        bool inside = true;
        for (Pt& p : st) {
            p = Pt(static_cast<float>(p.x * s + ox), static_cast<float>(p.y * s + oy));
            inside = inside && p.x >= 0 && p.x <= fw && p.y >= 0 && p.y <= fh;
        }
        if (!inside) return clipStroke(st, fw, fh, piece, [&](const Stroke& k) { return set.store->add(k); });
        if (st.size() < 2) return true;
        // What the cut gives for a stroke inside the frame, to the bit: each
        // point after the first is its predecessor plus the step to it.
        Pt before = st[0];
        for (size_t i = 1; i < st.size(); i++) {
            const Pt at = st[i];
            st[i] = Pt(before.x + 1.0f * (at.x - before.x), before.y + 1.0f * (at.y - before.y));
            before = at;
        }
        return set.store->add(st);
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

// A part [lo, hi] of the pipeline's percent for a stage that reports 0..100;
// its checks reach the pipeline's Progress (cancel, and the platform's pause
// that lets the other tasks run and feeds the watchdog).
class SubProgress {
public:
    SubProgress(Progress* parent, int lo, int hi) : parent_(parent), lo_(lo), hi_(hi) {
        own_.pause = [](void* ctx) { static_cast<SubProgress*>(ctx)->sync(); };
        own_.pauseCtx = this;
    }
    SubProgress(const SubProgress&) = delete;
    SubProgress& operator=(const SubProgress&) = delete;
    Progress* get() { return parent_ ? &own_ : nullptr; }

private:
    void sync() {
        parent_->set(lo_ + own_.percent.load() * (hi_ - lo_) / 100);
        if (parent_->cancel.load()) own_.cancel.store(true);
    }
    Progress own_;
    Progress* parent_;
    int lo_, hi_;
};

// The line drawing's canvas is always framed at detail 5 (the device's widest working image).
ConversionSettings lineFramingOf(const ConversionSettings& s) {
    ConversionSettings f = s;
    f.set(Param::Detail, kLineDrawingDetail);
    return f;
}

std::string kib(size_t bytes) { return std::to_string((bytes + 512) / 1024) + " KB"; }

// The line drawing (ADR-000215): stages A-C make the unordered strokes and the
// ink map from the picture's pixels of the canvas, the route orders them into
// one line (an ordered set, which the planner draws as written). The tier is
// the highest whose need fits the work memory free now; one below Tier 1 is
// reported. The working frame is the area inside the margin at K pixels per
// drawing unit; the picture lies in it where framing puts it, exactly (the
// canvas holds it only to a whole canvas pixel, about 3 units).
template <typename Trace>
SOT_NOINLINE Status lineDrawingSet(const PipelineInput& in, PipelineOutput& out, const StrokeScratch& scratch, int srcW, int srcH,
                      double aspect, int& workW, int& workH, std::vector<StrokeSet>& sets, Trace&& trace) {
    const ConversionSettings framing = lineFramingOf(in.settings);   // as the canvas was framed
    const GrayImage& canvas = out.converted.tone;
    // The heap's work memory and the arena's free space: the stages' images
    // and the route's arrays are placed in the arena while it has room.
    const size_t heapBudget = in.limits.workBudget();
    const bool unlimited = heapBudget == static_cast<size_t>(-1);
    const size_t budget = unlimited || !in.scratch ? heapBudget : heapBudget + in.scratch->freeBytes();
    // The route does not read the canvas: when its memory needs the canvas's
    // room, the canvas waits in a scratch file meanwhile (REQ-CHAT-20261205-017).
    const bool canPark = !unlimited && scratch.fs != nullptr;
    const size_t routeBudget = canPark ? budget + canvas.size() : budget;
    const LineTier* tier = chooseLineTier(budget, routeBudget);
    if (!tier)
        return makeError(ErrorCode::OutOfMemory, "Not enough free memory for a line drawing: it needs " + kib(lineTiers().back().needs) + ", " +
                                                     kib(budget) + " is free");
    const int m = std::max(in.margin, 0);
    const double innerW = std::max(in.drawWidth - 2 * m, 1), innerH = std::max(in.drawHeight - 2 * m, 1);
    const FramePlacement place = framePlacement(srcW, srcH, framing, aspect, in.limits);
    if (place.canvasW != canvas.width() || place.canvasH != canvas.height())
        return makeError(ErrorCode::InvalidState, "The line drawing's canvas does not match its framing");
    const FrameFit fit = fitFrame(srcW, srcH, framing, innerW, innerH);   // the picture in drawing units, centred
    workW = std::max(1, static_cast<int>(std::lround(innerW * tier->K)));
    workH = std::max(1, static_cast<int>(std::lround(innerH * tier->K)));
    if (workW > 2000 || workH > 2000) return makeError(ErrorCode::InvalidArgument, "The drawing area is too large for a line drawing");
    const int w = clampT(static_cast<int>(std::lround(fit.w * workW / innerW)), 1, workW);
    const int h = clampT(static_cast<int>(std::lround(fit.h * workH / innerH)), 1, workH);
    out.lineTier = tier->number;
    const uint64_t t0 = in.clock ? in.clock->nowMs() : 0;
    StrokeStore raw;   // stages A-C, unordered; removed (with its scratch file) when routed
    raw.begin(scratch.fs, scratch.fs ? scratch.prefix + "lines.scratch" : std::string(), in.limits.strokeMemoryBytes);
    InkMap ink;
    Status st;
    {
        SubProgress p(in.progress, 0, 50);
        const LineDrawingParams defaults;
        st = lineDrawingStrokes(canvas.data() + static_cast<size_t>(place.y) * canvas.width() + place.x, place.w, place.h, canvas.width(), w, h,
                                *tier, in.lineParams ? *in.lineParams : defaults, raw, ink, &out.lines, p.get());
    }
    if (st.ok()) st = raw.finish();
    if (!st.ok()) return st;
    const uint64_t t1 = in.clock ? in.clock->nowMs() : 0;
    out.linesMs = static_cast<double>(t1 - t0);
    // The canvas waits in a scratch file while the route runs, when the
    // route needs its room (the tier was chosen on that condition); it comes
    // back afterwards, to the bottom of the arena the route has emptied.
    struct Parked {
        IFileSystem* fs = nullptr;
        std::string path;
        ~Parked() {
            if (fs) (void)fs->remove(path);
        }
    } parked;
    if (canPark && tier->needs > budget) {
        const std::string path = scratch.prefix + "canvas.scratch";
        if (writeGrayFile(*scratch.fs, path, out.converted.tone).ok()) {
            parked.fs = scratch.fs;
            parked.path = path;
            out.converted.tone.clear();
        }
    }
    trace("route");
    StrokeSet set;
    set.store = std::make_shared<StrokeStore>();
    set.store->begin(scratch.fs, scratch.fs ? scratch.prefix + "0.scratch" : std::string(), in.limits.strokeMemoryBytes);
    set.store->describe(workW, workH, true);
    set.ordered = true;
    LineRouteOptions opt;
    opt.tileCap = tier->tileCap;
    opt.candidates = tier->candidates;
    opt.reach = 500 * tier->K;
    opt.gapReach = std::max(opt.gap, 12.0 * tier->K);   // parts up to 12 drawing units apart joined at their closest points
    // The route's own ink map, of the strokes, on cells of about two drawing
    // units (a way over ink strays from the strokes by up to a cell): the
    // picture's map is given back first, and the route's is taken from the
    // tier's memory (SOT-DRAW-002).
    opt.inkCell = std::max(1, static_cast<int>(std::lround(2.0 * tier->K)));
    ink.clear();
    InkMap routeInk;
    opt.memoryBytes = lineRouteMemory(*tier, routeInk);   // the tier's, on every platform: the same line everywhere
    // Centred, as framing centres the picture. The stages give a pixel's
    // centre as its index; the frame (like every other style) has pixel i
    // over [i, i + 1): half a pixel more.
    opt.offsetX = static_cast<float>((workW - w) / 2.0 + 0.5);
    opt.offsetY = static_cast<float>((workH - h) / 2.0 + 0.5);
    {
        SubProgress p(in.progress, 50, 90);
        if (in.progress) in.progress->set(50);
        st = routeLineDrawing(raw, routeInk, opt, *set.store, &out.route, p.get());
    }
    raw.clear();
    routeInk.clear();
    if (parked.fs) {
        const Status back = readGrayFile(*parked.fs, parked.path, out.converted.tone);
        if (st.ok() && !back.ok()) st = back;
    }
    if (st.ok()) st = set.store->finish();
    if (!st.ok()) return st;
    out.routeMs = in.clock ? static_cast<double>(in.clock->nowMs() - t1) : 0;
    if (set.store->empty()) return makeError(ErrorCode::InvalidArgument, "The picture has no lines to draw");
    sets.push_back(std::move(set));
    if (tier->number > 1) {
        char k[16];
        snprintf(k, sizeof(k), "%.2g", tier->K);
        out.converted.note = "Less detail: the free memory (" + kib(budget) + ") allowed line drawing tier " + std::to_string(tier->number) + " of " +
                             std::to_string(lineTiers().size()) + " (" + k + " px per unit).";
    }
    return Status::Ok();
}


// The stages of runConversionPipeline() below, each a function of its own:
// what a stage needs (a copy of the settings, the plan's options, the line
// drawing's stores and maps) is on the stack only while that stage runs. As
// one function their locals were all in one frame, 1,440 bytes on the
// device, which stayed under the planner and the route for the whole plan
// stage; the conversion task's stack is 12,288 bytes (REQ-CHAT-20261206-009).

// "frame" and "convert": the picture framed and adjusted into out.converted.
// An SVG drawing's stored picture, framed as the drawing is (whole, centred): the "before" view.
SOT_NOINLINE Status frameVectorView(const GrayImage& picture, const ConversionSettings& settings, double aspect, const ResourceLimits& limits, Converted& converted) {
    ConversionSettings whole = settings;
    for (const auto& kv : {std::make_pair(Param::CropX, 0), std::make_pair(Param::CropY, 0), std::make_pair(Param::CropW, 100),
                           std::make_pair(Param::CropH, 100), std::make_pair(Param::Rotation, 0), std::make_pair(Param::Scale, 100)})
        whole.set(kv.first, kv.second);
    GrayImage working;
    const Status st = frameImage(picture, whole, aspect, limits, working);
    if (!st.ok()) return st;
    converted = Converted();
    converted.tone = std::move(working);
    return Status::Ok();
}

// The view of an SVG drawing made last (PipelineInput::viewSource): the
// picture is read now, framed and freed. Any failure leaves the view out.
SOT_NOINLINE void lateView(const PipelineInput& in, PipelineOutput& out, double aspect) {
    ResourceLimits limits = in.limits;
    GrayImage picture;
    Status st = in.viewSource(in.viewCtx, picture, limits.maxWorkingWidth);
    if (st.ok() && picture.empty()) st = makeError(ErrorCode::OutOfMemory, "Not enough memory to load the image");
    if (st.ok()) st = frameVectorView(picture, in.settings, aspect, limits, out.converted);
    if (st.ok()) return;
    out.converted = Converted();
    out.viewMissing = true;
    out.viewStatus = st;
}

template <typename Trace>
SOT_NOINLINE Status frameStage(const PipelineInput& in, PipelineOutput& out, bool lines, double aspect, Trace& trace) {
    Status st;
    GrayImage working;   // released before the memory-hungry path stage (aspect: the area inside the margin)
    if (in.vectorSource || in.settings.algorithm() == Algorithm::Vector) {
        st = frameVectorView(*in.source, in.settings, aspect, in.limits, out.converted);
        if (in.releaseSource) in.releaseSource->clear();
        if (!st.ok()) return st;
    } else if (lines) {
        // The canvas: the framed, adjusted picture, always at the device's
        // widest working size; the lines are made from it after the framing.
        st = prepareWorkingImage(*in.source, lineFramingOf(in.settings), aspect, in.limits, working);
        if (in.releaseSource) in.releaseSource->clear();
        if (!st.ok()) return st;
        out.converted = Converted();
        out.converted.algorithm = Algorithm::LineDrawing;
        out.converted.tone = std::move(working);
    } else {
        st = prepareWorkingImage(*in.source, in.settings, aspect, in.limits, working);
        if (in.releaseSource) in.releaseSource->clear();
        if (!st.ok()) return st;
        trace("convert");
        st = convertImage(std::move(working), in.settings, in.limits, out.converted, in.progress);
        if (!st.ok()) return st;
    }
    return Status::Ok();
}

// "plan" (and "estimate"): the sets joined into the path.
template <typename Trace>
SOT_NOINLINE Status planStage(const PipelineInput& in, PipelineOutput& out, std::vector<StrokeSet>& sets, int workW, int workH, Trace& trace) {
    Status st;
    PlanOptions opt;
    opt.drawWidth = in.drawWidth;
    opt.drawHeight = in.drawHeight;
    opt.margin = in.margin;
    opt.connect = in.settings.connect();
    opt.quality = in.settings.quality();
    opt.simplifyTenths = in.settings.get(Param::Simplify);
    // The line drawing's working pixels are 1/K drawing units: its tolerance
    // is kept the same in drawing units (tenths of a working pixel, rounded).
    if (out.lineTier > 0 && opt.simplifyTenths > 0)
        opt.simplifyTenths = std::max(1, static_cast<int>(std::lround(opt.simplifyTenths * lineTiers()[static_cast<size_t>(out.lineTier - 1)].K)));
    // The routed line is one: its records continue one another, so there is
    // no join to route and the router's ink grid is not needed.
    if (out.lineTier > 0) opt.routeJoins = false;
    opt.maxPoints = in.limits.maxPathPoints;
    {   // the route of an unordered set (or its index, unrouted) may take half the working memory
        const size_t work = in.limits.workBudget();
        if (work != static_cast<size_t>(-1)) {
            opt.orderBatch = std::max<size_t>(work / 2 / sizeof(StrokeInfo), 32);
            opt.routeMemoryBytes = work;
        }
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
    return Status::Ok();
}

}  // namespace

Status runConversionPipeline(const PipelineInput& in, PipelineOutput& out) {
    const bool vector = in.vectorSource != nullptr || in.settings.algorithm() == Algorithm::Vector;
    // An SVG drawing with a path whose view is made last (the device): the
    // lines are read and planned with nothing of the view in memory.
    const bool viewLast = vector && in.withPath && in.viewSource != nullptr;
    if (!viewLast && (!in.source || in.source->empty())) return makeError(ErrorCode::InvalidArgument, "No image to convert");
    if (in.drawWidth <= 0 || in.drawHeight <= 0) return makeError(ErrorCode::InvalidArgument, "Invalid drawing dimensions");
    // The view alone (no path) needs no lines: the SVG is not read for it.
    if (!in.vectorSource && in.withPath && in.settings.algorithm() == Algorithm::Vector)
        return makeError(ErrorCode::InvalidArgument, "This picture has no lines of its own (SVG): choose another look");
    const bool lines = in.settings.algorithm() == Algorithm::LineDrawing && !in.vectorSource;
    const int m0 = std::max(in.margin, 0);
    const double aspect = static_cast<double>(std::max(in.drawWidth - 2 * m0, 1)) / std::max(in.drawHeight - 2 * m0, 1);
    const int srcW = viewLast ? 0 : in.source->width(), srcH = viewLast ? 0 : in.source->height();   // before releaseSource frees it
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
    if (!viewLast) {
        trace("frame");
        st = frameStage(in, out, lines, aspect, trace);
        if (!st.ok()) return st;
    } else {
        out.converted = Converted();
    }
    const uint64_t t1 = in.clock ? in.clock->nowMs() : 0;
    out.convertMs = static_cast<double>(t1 - t0);
    if (!in.withPath) return Status::Ok();

    if (in.progress) in.progress->set(0);
    std::vector<StrokeSet> sets;
    trace(lines ? "lines" : "strokes");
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
        // The SVG has been read to its end (or given up): nothing reads it again.
        if (in.vectorRead) in.vectorRead(in.viewCtx);
    } else if (lines) {
        st = lineDrawingSet(in, out, scratch, srcW, srcH, aspect, workW, workH, sets, trace);
    } else {
        st = generateStrokes(out.converted, in.settings, in.limits, sets, in.progress, in.scratchFs ? &scratch : nullptr);
    }
    if (!st.ok()) return st;
    st = planStage(in, out, sets, workW, workH, trace);
    if (!st.ok()) return st;
    // The line drawing's route crossed its blank paper before the planner: counted with the rest (SOT-DRAW-002).
    if (out.lineTier > 0) {
        out.stats.blankLength += out.route.paper / lineTiers()[static_cast<size_t>(out.lineTier - 1)].K;
        out.stats.bridges += static_cast<uint32_t>(out.route.bridges);
    }
    out.pathMs = in.clock ? static_cast<double>(in.clock->nowMs() - t1) : 0;
    if (viewLast) {
        // The strokes and the planner's memory are back; the view takes what is left.
        sets.clear();
        trace("view");
        const uint64_t t2 = in.clock ? in.clock->nowMs() : 0;
        lateView(in, out, aspect);
        out.convertMs = in.clock ? static_cast<double>(in.clock->nowMs() - t2) : 0;
    }
    trace("done");
    return Status::Ok();
}

}  // namespace sot

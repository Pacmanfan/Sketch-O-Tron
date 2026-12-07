#include "drawing/planner.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <new>

#include "common/util.h"
#include "drawing/line_drawing.h"
#include "drawing/line_route.h"
#include "drawing/stroke_store.h"
#include "drawing/styles.h"

namespace sot {

namespace {
const Status kCancelled(ErrorCode::Cancelled, "Processing was cancelled");

// ---- the way in (REQ-CHAT-20261205-009) ----
// The drawing enters the picture's area at its corner (working pixel (0,0)),
// walks along the area's border (the edge of the margin, never the screen's
// edge) to the border point nearest the first stroke, and goes in from there,
// so the line into the picture is as short as it can be and the rest lies
// along its edge. The border is walked clockwise from the corner (top edge
// left to right, right edge down, bottom edge right to left, left edge up),
// or the other way round when that is shorter.

// Border walking is far less visible than a line across the picture: one
// pixel of line going in weighs as much as this many pixels along the edge.
const float kBorderWalkWeight = 10.0f;

// Position of border point b on the clockwise walk from the corner.
float borderPosition(const Pt& b, float w, float h) {
    if (b.y <= 0) return b.x;
    if (b.x >= w) return w + b.y;
    if (b.y >= h) return w + h + (w - b.x);
    return 2 * w + h + (h - b.y);
}

// Length of the shorter walk from the corner to border point b.
float borderWalkLength(const Pt& b, float w, float h) {
    const float t = borderPosition(b, w, h), around = 2 * (w + h);
    return std::min(t, around - t);
}

// The border point nearest p; of equally near ones, the one the shorter walk reaches.
Pt nearestBorderPoint(const Pt& p, float w, float h) {
    const Pt cand[4] = {Pt(p.x, 0), Pt(w, p.y), Pt(p.x, h), Pt(0, p.y)};
    const float d[4] = {p.y, w - p.x, h - p.y, p.x};
    int bi = 0;
    for (int i = 1; i < 4; i++)
        if (d[i] < d[bi] - 1e-3f || (d[i] <= d[bi] + 1e-3f && borderWalkLength(cand[i], w, h) < borderWalkLength(cand[bi], w, h))) bi = i;
    return cand[bi];
}

// How good p is as the drawing's first point: the line going in, plus the walk
// along the border weighted down.
float entryCost(const Pt& p, float w, float h) {
    const Pt b = nearestBorderPoint(p, w, h);
    return dist(p, b) + borderWalkLength(b, w, h) / kBorderWalkWeight;
}

// Appends the walk from the corner to border point b: the corners passed, then b.
void borderWalk(const Pt& b, float w, float h, Stroke& out) {
    const float t = borderPosition(b, w, h), around = 2 * (w + h);
    if (t <= around - t) {
        const Pt corners[3] = {Pt(w, 0), Pt(w, h), Pt(0, h)};
        const float at[3] = {w, w + h, 2 * w + h};
        for (int i = 0; i < 3; i++)
            if (t > at[i]) out.push_back(corners[i]);
    } else {
        const float u = around - t;   // walked anticlockwise: left edge down first
        const Pt corners[3] = {Pt(0, h), Pt(w, h), Pt(w, 0)};
        const float at[3] = {h, h + w, 2 * h + w};
        for (int i = 0; i < 3; i++)
            if (u > at[i]) out.push_back(corners[i]);
    }
    out.push_back(b);
}

// A closed stroke (an outline) may start anywhere on it: it is turned to start
// at its point with the best entry.
void startClosedStrokeNearBorder(Stroke& s, float w, float h) {
    if (s.size() < 4 || dist(s.front(), s.back()) > 0.5f) return;
    size_t bi = 0;
    float best = entryCost(s[0], w, h);
    for (size_t i = 1; i + 1 < s.size(); i++) {
        const float c = entryCost(s[i], w, h);
        if (c < best) { best = c; bi = i; }
    }
    if (bi == 0) return;
    Stroke turned(s.begin() + static_cast<long>(bi), s.end() - 1);
    turned.insert(turned.end(), s.begin(), s.begin() + static_cast<long>(bi) + 1);
    s.swap(turned);
}

// ---- an unordered set: one line over its own ink (SOT-DRAW-002) ----
const char* const kNoRoomToJoin = "The drawing's lines cannot be joined without crossing blank paper in the memory free now; "
                                  "lower the detail or try again with fewer apps running";

Status noRoomToJoin() { return makeError(ErrorCode::TooLarge, kNoRoomToJoin); }

// An ink map's cell (whole working pixels): the map at most 8 KB and a quarter of `memory`.
int inkCellFor(int w, int h, size_t memory) {
    const size_t most = std::min<size_t>(8192, memory / 4);
    int cell = 1;
    while (cell < 16 && BitImage::bytesFor((w + cell - 1) / cell, (h + cell - 1) / cell) > most) cell++;
    return cell;
}

// The strokes of `store` (working pixels of a w x h frame) are ordered by the
// line route into one line that goes back over ink to reach the next stroke
// and crosses blank paper only between parts that no ink connects. Each
// record of the line goes to `add` as it is made. The route's memory is
// opt.routeMemoryBytes; it splits what does not fit into parts, and when
// even that is not enough the conversion is refused (TooLarge): never
// straight joins instead.
template <typename Add>
Status routeSet(const StrokeStore& store, int w, int h, const PlanOptions& opt, size_t memory, InkMap* given, const Pt* entry, Add& add,
                LineRouteStats& rs, Progress* progress) {
    if (store.empty()) return Status::Ok();
    LineRouteOptions ro;
    ro.frameWidth = w;
    ro.frameHeight = h;
    ro.memoryBytes = memory;
    ro.inkCell = inkCellFor(w, h, memory);
    // Tiles the memory holds at once (as the line drawing's tiers: 64 ends in
    // 7 KB, 256 in 13 KB): a tile that does not fit is halved until it does,
    // and each attempt that does not fit costs time.
    if (memory != static_cast<size_t>(-1)) ro.tileCap = clampT<int>(static_cast<int>(std::min<size_t>(memory / 64, 1 << 20)), 32, ro.tileCap);
    const double perUnit = static_cast<double>(std::max(w, h)) / std::max(1, std::max(opt.drawWidth, opt.drawHeight));   // working pixels per drawing unit
    ro.reach = 500.0 * perUnit;                       // 500 drawing units
    ro.gapReach = std::max(ro.gap, 12.0 * perUnit);  // parts up to 12 drawing units apart joined at their closest points
    ro.entry = entry;
    ro.inkGiven = given != nullptr;
    const float fw = static_cast<float>(w), fh = static_cast<float>(h);
    ro.entryCost = [fw, fh](const Pt& p) { return static_cast<double>(entryCost(p, fw, fh)); };
    InkMap own;
    const std::function<bool(const Stroke&)> put = [&](const Stroke& r) {
        Stroke k(r);
        return add(k, true);
    };
    Status st = routeLineDrawing(store, given ? *given : own, ro, put, &rs, progress);
    own.clear();
    if (st.code == ErrorCode::OutOfMemory || st.code == ErrorCode::TooLarge) return noRoomToJoin();
    return st;
}

// True when a stroke of an ordered set does not start where the one before ended.
// (Its own frame, like markSets() and the per-set parts of planPathTo(): a
// store's Reader holds a 96-byte buffer, and planPathTo()'s frame lies under
// the route and the path's writes for the whole plan stage; REQ-CHAT-20261206-009.)
SOT_NOINLINE bool hasGaps(const StrokeSet& set) {
    bool any = false;
    Pt last;
    auto gap = [&](const Pt& first, const Pt& end) {
        const bool g = any && dist(last, first) > 0.5f;
        last = end;
        any = true;
        return g;
    };
    if (set.store) {
        StrokeStore::Reader r;
        if (!set.store->open(r).ok()) return false;
        StrokeInfo info;
        while (r.nextInfo(info))
            if (gap(info.first, info.last)) return true;
        return false;
    }
    for (const auto& st : set.strokes)
        if (!st.empty() && gap(st.front(), st.back())) return true;
    return false;
}

// Marks every stroke of the drawing's sets (not the generated ones) in `ink`.
SOT_NOINLINE Status markSets(const std::vector<StrokeSet>& sets, InkMap& ink) {
    Stroke raw;
    for (const auto& set : sets) {
        if (set.generator) continue;
        auto mark = [&](const Stroke& k) {
            if (k.size() == 1) markInkLine(ink, k[0], k[0]);
            for (size_t i = 1; i < k.size(); i++) markInkLine(ink, k[i - 1], k[i]);
        };
        if (set.store) {
            StrokeStore::Reader r;
            Status so = set.store->open(r);
            if (!so.ok()) return so;
            while (r.next(raw)) mark(raw);
            if (r.failed()) return makeError(ErrorCode::IoError, "The working file of the drawing could not be read");
            continue;
        }
        for (const auto& k : set.strokes) mark(k);
    }
    return Status::Ok();
}

// Joins `from` to `to`. Shortest: a straight line (nothing to add).
// Artistic: a gentle arc with a deterministic bulge, kept inside the canvas.
void addConnector(Stroke& path, const Pt& from, const Pt& to, Connect mode, Rng& rng, float maxX, float maxY) {
    float len = dist(from, to);
    if (mode != Connect::Artistic || len < 6.0f) return;
    float nx = -(to.y - from.y) / len, ny = (to.x - from.x) / len;
    float bulge = len * static_cast<float>(rng.range(0.10, 0.22)) * (rng.uniform() < 0.5 ? -1.0f : 1.0f);
    Pt ctrl((from.x + to.x) * 0.5f + nx * bulge, (from.y + to.y) * 0.5f + ny * bulge);
    int n = clampT(static_cast<int>(len / 4.0f), 2, 24);
    for (int i = 1; i < n; i++) {
        float t = static_cast<float>(i) / static_cast<float>(n), u = 1 - t;
        Pt p(u * u * from.x + 2 * u * t * ctrl.x + t * t * to.x, u * u * from.y + 2 * u * t * ctrl.y + t * t * to.y);
        p.x = clampT(p.x, 0.0f, maxX);
        p.y = clampT(p.y, 0.0f, maxY);
        path.push_back(p);
    }
}
}  // namespace

double qualityToleranceFactor(Quality q) { return q == Quality::Maximum ? 0.5 : (q == Quality::Fastest ? 2.0 : 1.0); }
double qualitySpeedFactor(Quality q) { return q == Quality::Maximum ? 0.6 : (q == Quality::Fastest ? 1.0 : 0.8); }

void mergeCollinear(std::vector<IPt>& path) {
    if (path.size() < 2) return;
    // In place: `n` is the length of the compacted prefix.
    size_t n = 0;
    for (size_t i = 0; i < path.size(); i++) {
        const IPt p = path[i];
        if (n > 0 && path[n - 1] == p) continue;   // repeated point
        while (n >= 2) {
            const IPt& a = path[n - 2];
            const IPt& b = path[n - 1];
            long abx = b.x - a.x, aby = b.y - a.y, bpx = p.x - b.x, bpy = p.y - b.y;
            // Collinear and continuing forward: b is redundant.
            if (abx * bpy - aby * bpx == 0 && abx * bpx + aby * bpy > 0) n--;
            else break;
        }
        path[n++] = p;
    }
    path.resize(n);
}

void PathMeasure::add(const IPt& p) {
    if (st_.points == 0) {
        st_.minX = st_.maxX = p.x;
        st_.minY = st_.maxY = p.y;
    } else {
        st_.length += std::hypot(static_cast<double>(p.x - prev_.x), static_cast<double>(p.y - prev_.y));
        st_.minX = std::min<int>(st_.minX, p.x);
        st_.maxX = std::max<int>(st_.maxX, p.x);
        st_.minY = std::min<int>(st_.minY, p.y);
        st_.maxY = std::max<int>(st_.maxY, p.y);
        if (st_.points >= 2) {   // the turn at prev_
            long ax = prev_.x - prev2_.x, ay = prev_.y - prev2_.y;
            long bx = p.x - prev_.x, by = p.y - prev_.y;
            if (ax * by - ay * bx != 0 || ax * bx + ay * by < 0) st_.directionChanges++;
        }
    }
    prev2_ = prev_;
    prev_ = p;
    st_.points++;
    st_.movements = st_.points - 1;
}

PathStats measurePath(const std::vector<IPt>& path) {
    PathMeasure m;
    for (const IPt& p : path) m.add(p);
    return m.stats();
}

Status validatePathBounds(const std::vector<IPt>& path, int width, int height) {
    for (size_t i = 0; i < path.size(); i++) {
        if (path[i].x < 0 || path[i].y < 0 || path[i].x > width || path[i].y > height)
            return makeError(ErrorCode::OutOfRange, "Path point " + std::to_string(i) + " (" + std::to_string(path[i].x) + "," +
                                                        std::to_string(path[i].y) + ") is outside the drawing area");
    }
    return Status::Ok();
}

namespace {
// The messages of the planner's refusals, each built in a function of its
// own: the strings they are put together from would otherwise take room in
// the frames of PathWriter::out() and planPathTo(), which lie under every
// write of the path (REQ-CHAT-20261206-009).
SOT_NOINLINE Status tooManyPointsSoFar(size_t maxPoints) {
    return makeError(ErrorCode::TooLarge, "The drawing path has more than " + std::to_string(maxPoints) +
                                              " points, the limit of this device; lower the detail or raise the simplification");
}
SOT_NOINLINE Status pointOutside(size_t index, const IPt& p) {
    return makeError(ErrorCode::OutOfRange,
                     "Path point " + std::to_string(index) + " (" + std::to_string(p.x) + "," + std::to_string(p.y) + ") is outside the drawing area");
}
SOT_NOINLINE Status tooManyPointsEstimated(size_t estimate, size_t maxPoints) {
    return makeError(ErrorCode::TooLarge, "This drawing needs about " + std::to_string(estimate) + " points, more than the limit of " +
                                              std::to_string(maxPoints) + "; lower the detail level or widen the line spacing");
}
SOT_NOINLINE Status tooManyPoints(size_t count, size_t maxPoints) {
    return makeError(ErrorCode::TooLarge, "The drawing path has " + std::to_string(count) + " points, more than the limit of " +
                                              std::to_string(maxPoints) + "; lower the detail or raise the simplification");
}

// The last stage of planning: takes quantized points, drops repeats, merges
// collinear segments that continue forward (the same rule as
// mergeCollinear), and hands each point to the sink once it is final. Only
// the newest point is held back, because the next one may extend it.
class PathWriter {
public:
    PathWriter(IPathSink& sink, const PlanOptions& opt, const Kinematics* k) : sink_(sink), opt_(opt), timed_(k != nullptr), time_(k ? *k : Kinematics()) {}
    void add(const IPt& q) {
        if (!status_.ok()) return;
        if (!hasB_) {
            b_ = q;
            hasB_ = true;
            return;
        }
        if (b_ == q) return;
        if (hasA_) {
            long abx = b_.x - a_.x, aby = b_.y - a_.y, bqx = q.x - b_.x, bqy = q.y - b_.y;
            if (abx * bqy - aby * bqx == 0 && abx * bqx + aby * bqy > 0) {   // b is redundant
                b_ = q;
                return;
            }
        }
        out(b_);
        a_ = b_;
        hasA_ = true;
        b_ = q;
    }
    void finish() {
        if (hasB_ && status_.ok()) out(b_);
        hasB_ = false;
    }
    bool ok() const { return status_.ok(); }
    const Status& status() const { return status_; }
    const PathStats& stats() const { return measure_.stats(); }
    size_t count() const { return measure_.stats().points; }
    double seconds() { return timed_ ? time_.finish() : 0; }

private:
    void out(const IPt& p) {
        if (count() >= opt_.maxPoints + 2) {   // the limit is exceeded for certain: stop before more is produced
            status_ = tooManyPointsSoFar(opt_.maxPoints);
            return;
        }
        if (p.x < 0 || p.y < 0 || p.x > opt_.drawWidth || p.y > opt_.drawHeight) {
            status_ = pointOutside(count(), p);
            return;
        }
        if (!sink_.add(p)) {
            status_ = sink_.failure();
            if (status_.ok()) status_ = makeError(ErrorCode::IoError, "The drawing path could not be stored");
            return;
        }
        measure_.add(p);
        if (timed_) time_.add(p);
    }
    IPathSink& sink_;
    const PlanOptions& opt_;
    bool timed_;
    DrawingTimeEstimator time_;
    PathMeasure measure_;
    Status status_;
    IPt a_, b_;
    bool hasA_ = false, hasB_ = false;
};
}  // namespace

Status planPath(std::vector<StrokeSet>& sets, int workWidth, int workHeight, const PlanOptions& opt,
                std::vector<IPt>& path, PathStats& stats, Progress* progress) {
    path.clear();
    VectorPathSink sink(path);
    Status st = planPathTo(sets, workWidth, workHeight, opt, sink, stats, nullptr, nullptr, progress);
    if (!st.ok()) path.clear();
    else if (path.capacity() > path.size() + path.size() / 8 + 64) path.shrink_to_fit();
    return st;
}

bool isNoRoomToJoin(const Status& st) { return st.code == ErrorCode::TooLarge && st.message == kNoRoomToJoin; }

Status planPathTo(std::vector<StrokeSet>& sets, int workWidth, int workHeight, const PlanOptions& opt,
                  IPathSink& sink, PathStats& stats, const Kinematics* kinematics, double* estimatedSeconds, Progress* progress) {
    stats = PathStats();
    if (estimatedSeconds) *estimatedSeconds = 0;
    if (workWidth <= 0 || workHeight <= 0 || opt.drawWidth <= 0 || opt.drawHeight <= 0 || opt.drawWidth > 32000 || opt.drawHeight > 32000)
        return makeError(ErrorCode::InvalidArgument, "Invalid drawing dimensions");
    const float maxX = static_cast<float>(workWidth), maxY = static_cast<float>(workHeight);
    const float tol = static_cast<float>(opt.simplifyTenths / 10.0 * qualityToleranceFactor(opt.quality));
    // The picture fills the area inside the margin; the path still starts at the
    // origin, the area's corner, and its first movement crosses the margin.
    const int m = clampT(opt.margin, 0, std::max((std::min(opt.drawWidth, opt.drawHeight) - 2) / 2, 0));
    const double sx = static_cast<double>(opt.drawWidth - 2 * m) / workWidth, sy = static_cast<double>(opt.drawHeight - 2 * m) / workHeight;
    Rng rng(opt.seed * 2654435761u + 99u);

    // The single continuous line is quantized as it is built (working pixels
    // -> integer drawing units) and written out point by point, so only the
    // strokes still to be joined are held in memory.
    PathWriter writer(sink, opt, kinematics);
    // An unordered set is made one line that goes back over its own ink
    // instead of drawing new lines over blank paper (SOT-DRAW-002,
    // REQ-CHAT-20261206-001): the strict line route of drawing/line_route.h.
    // Off (Artistic, or routeJoins false: tests and comparisons): the greedy
    // nearest-end order with straight joins.
    const bool routing = opt.connect == Connect::Shortest && opt.routeJoins;
    // Joins outside a route (between sets, and between the strokes of an
    // ordered set that do not continue one another) go over ink as well:
    // then a map of every stroke of the drawing (ink still to come) and of
    // everything drawn is kept, a quarter of the route's memory at most. The
    // routes use that map; their memory is the rest.
    InkMap shared;
    size_t routeMemory = opt.routeMemoryBytes;
    const size_t wayCells = clampT<size_t>(opt.routeMemoryBytes / 24, 256, 4096);
    if (routing) {
        size_t known = 0;
        bool gaps = false;
        for (const auto& set : sets) {
            if (set.generator) continue;
            known++;
            gaps = gaps || (set.ordered && hasGaps(set));
        }
        if (known >= 2 || gaps) {
            const int cell = inkCellFor(workWidth, workHeight, opt.routeMemoryBytes);
            if (!shared.create(workWidth, workHeight, cell)) return noRoomToJoin();
            if (routeMemory != static_cast<size_t>(-1)) routeMemory -= std::min(routeMemory, shared.bytes() + 16);
            Status ms = markSets(sets, shared);
            if (!ms.ok()) return ms;
        }
    }
    const bool overInk = shared.width() > 0;
    Pt drawnTo(0, 0);
    auto emit = [&](const Pt& p) {
        writer.add(IPt(clampT(m + static_cast<int>(std::lround(p.x * sx)), m, opt.drawWidth - m),
                       clampT(m + static_cast<int>(std::lround(p.y * sy)), m, opt.drawHeight - m)));
        if (overInk) markInkLine(shared, drawnTo, p);
        drawnTo = p;
    };
    writer.add(IPt(0, 0));         // the stylus starts at the logical origin
    if (m > 0) emit(Pt(0, 0));     // ... enters the picture's area at its corner
                                   // ... and walks along its border to the first stroke (addStroke)
    Pt cursor(0, 0);
    double connectorPx = 0;
    uint32_t strokeCount = 0;     // strokes drawn (a routed line's records each count)
    int64_t routedExtra = 0;      // strokes a routed line holds less the records it was drawn in
    double blankPx = 0;           // blank paper the routes' bridges cross, working pixels
    uint32_t bridges = 0;
    // An unordered set routed into one line (below), its statistics kept.
    auto routeStored = [&](const StrokeStore& store, auto& add) SOT_NOINLINE -> Status {
        LineRouteStats rst;
        const uint32_t before = strokeCount;
        const Pt at = cursor;
        Status rs = routeSet(store, workWidth, workHeight, opt, routeMemory, overInk ? &shared : nullptr, strokeCount > 0 ? &at : nullptr, add, rst,
                             progress);
        if (!rs.ok()) return rs;
        routedExtra += static_cast<int64_t>(store.count()) - static_cast<int64_t>(strokeCount - before);
        blankPx += rst.paper;
        bridges += static_cast<uint32_t>(rst.bridges);
        connectorPx += rst.retracedLength + rst.bridgeLength;   // what joins the strokes: drawn again, or bridged
        return Status::Ok();
    };
    size_t estimate = 0;
    for (const auto& set : sets) estimate += set.estimatedPoints;
    // A generated set knows its size in advance: refuse an oversized drawing
    // before any work is spent on it.
    if (estimate > opt.maxPoints + opt.maxPoints / 4) return tooManyPointsEstimated(estimate, opt.maxPoints);
    Stroke s, connector;
    Status joinStatus;   // a join over ink that could not have its memory
    // `routed`: a record of a routed line, which continues the one before
    // (a closed one is not turned to start elsewhere).
    auto addStroke = [&](Stroke& raw, bool routed = false) {
        if (raw.empty()) return true;
        simplifyStroke(raw, tol, s);
        Stroke().swap(raw);    // release the source stroke right away
        for (auto& p : s) {
            p.x = clampT(p.x, 0.0f, maxX);
            p.y = clampT(p.y, 0.0f, maxY);
        }
        if (strokeCount == 0) {
            // The way in: along the border to the point nearest the start, then in.
            if (!routed) startClosedStrokeNearBorder(s, maxX, maxY);
            const Pt b = nearestBorderPoint(s.front(), maxX, maxY);
            connector.clear();
            borderWalk(b, maxX, maxY, connector);
            for (const Pt& p : connector) emit(p);
            connectorPx += borderWalkLength(b, maxX, maxY);
            cursor = b;
        }
        connector.clear();
        if (strokeCount > 0 && overInk && !routed) {
            // over ink where ink connects them; else straight, counted (a route's records continue one another)
            bool found = false;
            Status ws = inkWay(shared, cursor, s.front(), wayCells, connector, found);
            if (!ws.ok()) {
                joinStatus = noRoomToJoin();
                return false;
            }
            if (!found) {
                blankPx += blankPaper(shared, cursor, s.front());
                bridges++;
            }
        } else {
            addConnector(connector, cursor, s.front(), opt.connect, rng, maxX, maxY);
        }
        {
            Pt prev = cursor;
            for (const Pt& p : connector) {
                if (opt.connect == Connect::Shortest) connectorPx += dist(prev, p);   // a route's own length
                prev = p;
            }
            connectorPx += opt.connect == Connect::Shortest ? dist(prev, s.front()) : dist(cursor, s.front());
        }
        for (const Pt& p : connector) emit(p);
        for (const Pt& p : s) emit(p);
        cursor = s.back();
        strokeCount++;
        return writer.ok();
    };
    // The ways a set is drawn, each with a frame of its own: what one needs
    // (the readers of a stored set, the batch of the greedy order, a
    // hand-made set's store) is not in this function's frame, which stays
    // under the route and under every write of the path. A failure is
    // returned; Ok means the set was drawn.
    // A stored set drawn as written.
    auto drawOrdered = [&](const StrokeStore& store) SOT_NOINLINE -> Status {
        StrokeStore::Reader reader;
        Status so = store.open(reader);
        if (!so.ok()) return so;
        Stroke raw;
        while (reader.next(raw)) {
            if (!addStroke(raw)) return joinStatus.ok() ? writer.status() : joinStatus;
            if (progress && progress->cancelled()) return kCancelled;
        }
        if (reader.failed()) return makeError(ErrorCode::IoError, "The working file of the drawing could not be read");
        return Status::Ok();
    };
    // A stored set in the greedy order (routing off): over an index of
    // stroke ends, one batch at a time; the points of a stroke are fetched
    // when it is drawn.
    auto drawGreedyStored = [&](const StrokeStore& store) SOT_NOINLINE -> Status {
        StrokeStore::Reader reader, loader;
        Status so = store.open(reader);
        if (!so.ok()) return so;
        so = store.open(loader);
        if (!so.ok()) return so;
        Stroke raw;
        const size_t batchSize = std::max<size_t>(opt.orderBatch, 16);
        std::vector<StrokeInfo> batch;
        Pt c = cursor;   // the ordering follows the strokes as stored, before simplification
        bool more = true;
        while (more) {
            batch.clear();
            StrokeInfo info;
            while (batch.size() < batchSize && (more = reader.nextInfo(info))) batch.push_back(info);
            for (size_t done = 0; done < batch.size(); done++) {
                float best = 1e30f;
                size_t bi = 0;
                bool rev = false;
                const bool entry = strokeCount == 0;   // nothing drawn yet: the best way in
                for (size_t i = 0; i < batch.size(); i++) {
                    if (batch[i].count == 0) continue;   // used
                    float d0 = entry ? entryCost(batch[i].first, maxX, maxY) : dist(c, batch[i].first);
                    if (d0 < best) { best = d0; bi = i; rev = false; }
                    float d1 = entry ? entryCost(batch[i].last, maxX, maxY) : dist(c, batch[i].last);
                    if (d1 < best) { best = d1; bi = i; rev = true; }
                }
                if (best > 1e29f) break;
                if (!loader.load(batch[bi], raw)) break;
                batch[bi].count = 0;
                if (rev) std::reverse(raw.begin(), raw.end());
                c = raw.back();
                if (!addStroke(raw)) return joinStatus.ok() ? writer.status() : joinStatus;
                if (progress && progress->cancelled()) return kCancelled;
            }
        }
        if (loader.failed() || reader.failed()) return makeError(ErrorCode::IoError, "The working file of the drawing could not be read");
        return Status::Ok();
    };
    // A hand-made unordered set: into a store of its own, routed like the others.
    auto routeHandMade = [&](StrokeSet& set) SOT_NOINLINE -> Status {
        StrokeStore tmp;
        tmp.begin(nullptr, std::string(), static_cast<size_t>(-1));
        for (const auto& raw : set.strokes)
            if (!tmp.add(raw)) return tmp.failure();
        std::vector<Stroke>().swap(set.strokes);
        Status rs = tmp.finish();
        if (rs.ok()) rs = routeStored(tmp, addStroke);
        if (!rs.ok()) return writer.ok() ? rs : writer.status();
        return Status::Ok();
    };
    // A hand-made set in the greedy order, one stroke at a time, like a stored set.
    auto drawGreedy = [&](StrokeSet& set) SOT_NOINLINE -> Status {
        Pt c = cursor;
        for (size_t done = 0; done < set.strokes.size(); done++) {
            float best = 1e30f;
            size_t bi = 0;
            bool rev = false;
            const bool entry = strokeCount == 0;
            for (size_t i = 0; i < set.strokes.size(); i++) {
                const Stroke& st = set.strokes[i];
                if (st.empty()) continue;   // used
                float d0 = entry ? entryCost(st.front(), maxX, maxY) : dist(c, st.front());
                if (d0 < best) { best = d0; bi = i; rev = false; }
                float d1 = entry ? entryCost(st.back(), maxX, maxY) : dist(c, st.back());
                if (d1 < best) { best = d1; bi = i; rev = true; }
            }
            if (best > 1e29f) break;
            Stroke raw;
            raw.swap(set.strokes[bi]);
            if (rev) std::reverse(raw.begin(), raw.end());
            c = raw.back();
            if (!addStroke(raw)) return joinStatus.ok() ? writer.status() : joinStatus;
            if (progress && progress->cancelled()) return kCancelled;
        }
        return Status::Ok();
    };
    // A generated set, a stroke at a time.
    auto drawGenerated = [&](StrokeSet& set) SOT_NOINLINE -> Status {
        Stroke raw;
        while (set.generator(raw)) {
            if (!addStroke(raw)) return joinStatus.ok() ? writer.status() : joinStatus;
            if (progress && progress->cancelled()) return kCancelled;
        }
        return Status::Ok();
    };
    for (auto& set : sets) {
        if (progress && progress->cancelled()) return kCancelled;
        Status ds;
        if (set.generator) {
            ds = drawGenerated(set);
            if (!ds.ok()) return ds;
            set.generator = nullptr;
            continue;
        }
        if (set.store) {
            // (a reader is closed, with its function, before the store and its scratch file are released)
            if (set.ordered) {
                ds = drawOrdered(*set.store);
            } else if (routing) {
                // The route reads the store itself: no reader is held open here meanwhile.
                ds = routeStored(*set.store, addStroke);
                if (!ds.ok()) ds = writer.ok() ? ds : writer.status();
            } else {
                ds = drawGreedyStored(*set.store);
            }
            if (!ds.ok()) return ds;
            set.store.reset();
            continue;
        }
        if (set.ordered) {
            for (auto& raw : set.strokes) {
                if (!addStroke(raw)) return joinStatus.ok() ? writer.status() : joinStatus;
                if (progress && progress->cancelled()) return kCancelled;
            }
        } else if (routing) {
            ds = routeHandMade(set);
            if (!ds.ok()) return ds;
        } else {
            ds = drawGreedy(set);
            if (!ds.ok()) return ds;
        }
        std::vector<Stroke>().swap(set.strokes);
    }
    writer.finish();
    if (!writer.ok()) return writer.status();
    if (writer.count() < 2) return makeError(ErrorCode::InvalidArgument, "The conversion produced nothing to draw; adjust the settings");
    if (writer.count() > opt.maxPoints) return tooManyPoints(writer.count(), opt.maxPoints);
    stats = writer.stats();
    stats.strokes = static_cast<uint32_t>(std::max<int64_t>(0, static_cast<int64_t>(strokeCount) + routedExtra));
    stats.connectorLength = connectorPx * (sx + sy) * 0.5;
    stats.blankLength = blankPx * (sx + sy) * 0.5;
    stats.bridges = bridges;
    if (estimatedSeconds) *estimatedSeconds = writer.seconds();
    if (progress) progress->set(100);
    return Status::Ok();
}

void DrawingTimeEstimator::window(bool final) {
    // Each window assumes it must be able to stop at its end, which makes
    // the result slightly conservative.
    if (n_ < 2) return;
    const size_t last = n_ - 1;   // index of the window's last vertex
    // The segments' lengths are worked out where they are needed rather than
    // kept: this runs at the deepest point of a conversion's calls, below
    // the route, and its frame is kept small (the device's conversion task
    // has 12 KB, REQ-CRASH-20261206-001). The figures are the same.
    auto len = [this](size_t i) {
        return std::hypot(static_cast<double>(pts_[i + 1].x - pts_[i].x), static_cast<double>(pts_[i + 1].y - pts_[i].y));
    };
    double v[kWindow + 1];
    v[0] = vStart_;
    v[last] = k_.minSpeed;
    for (size_t i = 1; i < last; i++) {
        v[i] = k_.minSpeed;
        const double l0 = len(i - 1), l1 = len(i);
        if (l0 <= 0 || l1 <= 0) continue;
        const IPt &a = pts_[i - 1], &b = pts_[i], &c = pts_[i + 1];
        v[i] = junctionSpeed((b.x - a.x) / l0, (b.y - a.y) / l0, (c.x - b.x) / l1, (c.y - b.y) / l1, k_);
    }
    for (size_t i = last; i-- > 1;) v[i] = std::min(v[i], std::sqrt(v[i + 1] * v[i + 1] + 2.0 * k_.decel * len(i)));
    for (size_t i = 1; i <= last; i++) v[i] = std::min(v[i], std::sqrt(v[i - 1] * v[i - 1] + 2.0 * k_.accel * len(i - 1)));
    const size_t commit = final ? last : std::min<size_t>(kCommit, last);
    for (size_t i = 0; i < commit; i++) total_ += segmentTime(len(i), v[i], v[i + 1], k_);
    vStart_ = v[commit];
    // Keep the uncommitted tail as the start of the next window.
    for (size_t i = commit; i < n_; i++) pts_[i - commit] = pts_[i];
    n_ -= commit;
}

void DrawingTimeEstimator::add(const IPt& p) {
    if (n_ == kWindow + 1) window(false);   // full, and more follows
    pts_[n_++] = p;
}

double DrawingTimeEstimator::finish() {
    window(true);
    n_ = 0;
    return total_;
}

double estimateDrawingTime(const std::vector<IPt>& path, const Kinematics& k) {
    if (path.size() < 2) return 0;
    DrawingTimeEstimator e(k);
    for (const IPt& p : path) e.add(p);
    return e.finish();
}

void renderSegment(const IPt& a, const IPt& b, int drawWidth, int drawHeight, GrayImage& out) {
    if (out.empty() || drawWidth <= 0 || drawHeight <= 0) return;
    const double sx = static_cast<double>(out.width() - 1) / drawWidth, sy = static_cast<double>(out.height() - 1) / drawHeight;
    int x0 = static_cast<int>(std::lround(a.x * sx)), y0 = static_cast<int>(std::lround(a.y * sy));
    int x1 = static_cast<int>(std::lround(b.x * sx)), y1 = static_cast<int>(std::lround(b.y * sy));
    int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0);
    int stepX = x0 < x1 ? 1 : -1, stepY = y0 < y1 ? 1 : -1, err = dx + dy;
    for (;;) {
        if (x0 >= 0 && y0 >= 0 && x0 < out.width() && y0 < out.height()) out.at(x0, y0) = 0;
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += stepX; }
        if (e2 <= dx) { err += dx; y0 += stepY; }
    }
}

void renderPath(const std::vector<IPt>& path, int drawWidth, int drawHeight, GrayImage& out, size_t count) {
    if (path.size() < 2) return;
    size_t n = std::min(count, path.size() - 1);
    for (size_t i = 0; i < n; i++) renderSegment(path[i], path[i + 1], drawWidth, drawHeight, out);
}

}  // namespace sot

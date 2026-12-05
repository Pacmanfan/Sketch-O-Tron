#include "drawing/planner.h"

#include <algorithm>
#include <cmath>

#include "common/util.h"
#include "drawing/stroke_store.h"
#include "drawing/styles.h"

namespace sot {

namespace {
const Status kCancelled(ErrorCode::Cancelled, "Processing was cancelled");

// Greedy ordering of an unordered stroke set: always continue with the
// stroke whose nearer end is closest to the current position, reversing it
// when its far end is the nearer one.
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

// Greedy order; with `entry` (nothing drawn yet) the first stroke is the one
// with the best entry from the border, the rest follow by distance.
void orderStrokes(std::vector<Stroke>& strokes, Pt& cursor, bool entry, float w, float h) {
    std::vector<Stroke> out;
    out.reserve(strokes.size());
    std::vector<char> used(strokes.size(), 0);
    for (size_t done = 0; done < strokes.size(); done++) {
        float best = 1e30f;
        size_t bi = 0;
        bool rev = false;
        const bool first = entry && done == 0;
        for (size_t i = 0; i < strokes.size(); i++) {
            if (used[i] || strokes[i].empty()) continue;
            float d0 = first ? entryCost(strokes[i].front(), w, h) : dist(cursor, strokes[i].front());
            float d1 = first ? entryCost(strokes[i].back(), w, h) : dist(cursor, strokes[i].back());
            if (d0 < best) { best = d0; bi = i; rev = false; }
            if (d1 < best) { best = d1; bi = i; rev = true; }
        }
        if (best > 1e29f) break;
        used[bi] = 1;
        if (rev) std::reverse(strokes[bi].begin(), strokes[bi].end());
        cursor = strokes[bi].back();
        out.push_back(std::move(strokes[bi]));
    }
    strokes.swap(out);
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
            status_ = makeError(ErrorCode::TooLarge, "The drawing path has more than " + std::to_string(opt_.maxPoints) +
                                                         " points, the limit of this device; lower the detail or raise the simplification");
            return;
        }
        if (p.x < 0 || p.y < 0 || p.x > opt_.drawWidth || p.y > opt_.drawHeight) {
            status_ = makeError(ErrorCode::OutOfRange, "Path point " + std::to_string(count()) + " (" + std::to_string(p.x) + "," +
                                                           std::to_string(p.y) + ") is outside the drawing area");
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
    auto emit = [&](const Pt& p) {
        writer.add(IPt(clampT(m + static_cast<int>(std::lround(p.x * sx)), m, opt.drawWidth - m),
                       clampT(m + static_cast<int>(std::lround(p.y * sy)), m, opt.drawHeight - m)));
    };
    writer.add(IPt(0, 0));         // the stylus starts at the logical origin
    if (m > 0) emit(Pt(0, 0));     // ... enters the picture's area at its corner
                                   // ... and walks along its border to the first stroke (addStroke)
    Pt cursor(0, 0);
    double connectorPx = 0;
    uint32_t strokeCount = 0;
    size_t estimate = 0;
    for (const auto& set : sets) estimate += set.estimatedPoints;
    // A generated set knows its size in advance: refuse an oversized drawing
    // before any work is spent on it.
    if (estimate > opt.maxPoints + opt.maxPoints / 4)
        return makeError(ErrorCode::TooLarge, "This drawing needs about " + std::to_string(estimate) + " points, more than the limit of " +
                                                  std::to_string(opt.maxPoints) + "; lower the detail level or widen the line spacing");
    Stroke s, connector;
    auto addStroke = [&](Stroke& raw) {
        if (raw.empty()) return true;
        simplifyStroke(raw, tol, s);
        Stroke().swap(raw);    // release the source stroke right away
        for (auto& p : s) {
            p.x = clampT(p.x, 0.0f, maxX);
            p.y = clampT(p.y, 0.0f, maxY);
        }
        if (strokeCount == 0) {
            // The way in: along the border to the point nearest the start, then in.
            startClosedStrokeNearBorder(s, maxX, maxY);
            const Pt b = nearestBorderPoint(s.front(), maxX, maxY);
            connector.clear();
            borderWalk(b, maxX, maxY, connector);
            for (const Pt& p : connector) emit(p);
            connectorPx += borderWalkLength(b, maxX, maxY);
            cursor = b;
        }
        connectorPx += dist(cursor, s.front());
        connector.clear();
        addConnector(connector, cursor, s.front(), opt.connect, rng, maxX, maxY);
        for (const Pt& p : connector) emit(p);
        for (const Pt& p : s) emit(p);
        cursor = s.back();
        strokeCount++;
        return writer.ok();
    };
    for (auto& set : sets) {
        if (progress && progress->cancelled()) return kCancelled;
        if (set.generator) {
            Stroke raw;
            while (set.generator(raw)) {
                if (!addStroke(raw)) return writer.status();
                if (progress && progress->cancelled()) return kCancelled;
            }
            set.generator = nullptr;
            continue;
        }
        if (set.store) {
          {   // the readers are closed before the store (and its scratch file) is released below
            StrokeStore::Reader reader;
            Status so = set.store->open(reader);
            if (!so.ok()) return so;
            Stroke raw;
            if (set.ordered) {
                while (reader.next(raw)) {
                    if (!addStroke(raw)) return writer.status();
                    if (progress && progress->cancelled()) return kCancelled;
                }
            } else {
                // Greedy order over an index of stroke ends, one batch at a
                // time; the points of a stroke are fetched when it is drawn.
                StrokeStore::Reader loader;
                so = set.store->open(loader);
                if (!so.ok()) return so;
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
                            float d1 = entry ? entryCost(batch[i].last, maxX, maxY) : dist(c, batch[i].last);
                            if (d0 < best) { best = d0; bi = i; rev = false; }
                            if (d1 < best) { best = d1; bi = i; rev = true; }
                        }
                        if (best > 1e29f) break;
                        if (!loader.load(batch[bi], raw)) break;
                        batch[bi].count = 0;
                        if (rev) std::reverse(raw.begin(), raw.end());
                        c = raw.back();
                        if (!addStroke(raw)) return writer.status();
                        if (progress && progress->cancelled()) return kCancelled;
                    }
                }
                if (loader.failed()) return makeError(ErrorCode::IoError, "The working file of the drawing could not be read");
            }
            if (reader.failed()) return makeError(ErrorCode::IoError, "The working file of the drawing could not be read");
          }
            set.store.reset();
            continue;
        }
        if (!set.ordered) {
            Pt c = cursor;
            orderStrokes(set.strokes, c, strokeCount == 0, maxX, maxY);
        }
        for (auto& raw : set.strokes) {
            if (!addStroke(raw)) return writer.status();
            if (progress && progress->cancelled()) return kCancelled;
        }
        std::vector<Stroke>().swap(set.strokes);
    }
    writer.finish();
    if (!writer.ok()) return writer.status();
    if (writer.count() < 2) return makeError(ErrorCode::InvalidArgument, "The conversion produced nothing to draw; adjust the settings");
    if (writer.count() > opt.maxPoints)
        return makeError(ErrorCode::TooLarge, "The drawing path has " + std::to_string(writer.count()) + " points, more than the limit of " +
                                                  std::to_string(opt.maxPoints) + "; lower the detail or raise the simplification");
    stats = writer.stats();
    stats.strokes = strokeCount;
    stats.connectorLength = connectorPx * (sx + sy) * 0.5;
    if (estimatedSeconds) *estimatedSeconds = writer.seconds();
    if (progress) progress->set(100);
    return Status::Ok();
}

void DrawingTimeEstimator::window(bool final) {
    // Each window assumes it must be able to stop at its end, which makes
    // the result slightly conservative.
    if (n_ < 2) return;
    const size_t last = n_ - 1;   // index of the window's last vertex
    double v[kWindow + 1], len[kWindow];
    for (size_t i = 0; i < last; i++)
        len[i] = std::hypot(static_cast<double>(pts_[i + 1].x - pts_[i].x), static_cast<double>(pts_[i + 1].y - pts_[i].y));
    v[0] = vStart_;
    v[last] = k_.minSpeed;
    for (size_t i = 1; i < last; i++) {
        v[i] = k_.minSpeed;
        if (len[i - 1] <= 0 || len[i] <= 0) continue;
        const IPt &a = pts_[i - 1], &b = pts_[i], &c = pts_[i + 1];
        v[i] = junctionSpeed((b.x - a.x) / len[i - 1], (b.y - a.y) / len[i - 1], (c.x - b.x) / len[i], (c.y - b.y) / len[i], k_);
    }
    for (size_t i = last; i-- > 1;) v[i] = std::min(v[i], std::sqrt(v[i + 1] * v[i + 1] + 2.0 * k_.decel * len[i]));
    for (size_t i = 1; i <= last; i++) v[i] = std::min(v[i], std::sqrt(v[i - 1] * v[i - 1] + 2.0 * k_.accel * len[i - 1]));
    const size_t commit = final ? last : std::min<size_t>(kCommit, last);
    for (size_t i = 0; i < commit; i++) total_ += segmentTime(len[i], v[i], v[i + 1], k_);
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

#include "drawing/planner.h"

#include <algorithm>
#include <cmath>

#include "common/util.h"
#include "drawing/styles.h"

namespace sot {

namespace {
const Status kCancelled(ErrorCode::Cancelled, "Processing was cancelled");

// Greedy ordering of an unordered stroke set: always continue with the
// stroke whose nearer end is closest to the current position, reversing it
// when its far end is the nearer one.
void orderStrokes(std::vector<Stroke>& strokes, Pt& cursor) {
    std::vector<Stroke> out;
    out.reserve(strokes.size());
    std::vector<char> used(strokes.size(), 0);
    for (size_t done = 0; done < strokes.size(); done++) {
        float best = 1e30f;
        size_t bi = 0;
        bool rev = false;
        for (size_t i = 0; i < strokes.size(); i++) {
            if (used[i] || strokes[i].empty()) continue;
            float d0 = dist(cursor, strokes[i].front()), d1 = dist(cursor, strokes[i].back());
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

PathStats measurePath(const std::vector<IPt>& path) {
    PathStats st;
    st.points = static_cast<uint32_t>(path.size());
    if (path.empty()) return st;
    st.movements = st.points - 1;
    st.minX = st.maxX = path[0].x;
    st.minY = st.maxY = path[0].y;
    for (size_t i = 1; i < path.size(); i++) {
        st.length += std::hypot(static_cast<double>(path[i].x - path[i - 1].x), static_cast<double>(path[i].y - path[i - 1].y));
        st.minX = std::min<int>(st.minX, path[i].x);
        st.maxX = std::max<int>(st.maxX, path[i].x);
        st.minY = std::min<int>(st.minY, path[i].y);
        st.maxY = std::max<int>(st.maxY, path[i].y);
        if (i + 1 < path.size()) {
            long ax = path[i].x - path[i - 1].x, ay = path[i].y - path[i - 1].y;
            long bx = path[i + 1].x - path[i].x, by = path[i + 1].y - path[i].y;
            if (ax * by - ay * bx != 0 || ax * bx + ay * by < 0) st.directionChanges++;
        }
    }
    return st;
}

Status validatePathBounds(const std::vector<IPt>& path, int width, int height) {
    for (size_t i = 0; i < path.size(); i++) {
        if (path[i].x < 0 || path[i].y < 0 || path[i].x > width || path[i].y > height)
            return makeError(ErrorCode::OutOfRange, "Path point " + std::to_string(i) + " (" + std::to_string(path[i].x) + "," +
                                                        std::to_string(path[i].y) + ") is outside the drawing area");
    }
    return Status::Ok();
}

Status planPath(std::vector<StrokeSet>& sets, int workWidth, int workHeight, const PlanOptions& opt,
                std::vector<IPt>& path, PathStats& stats, Progress* progress) {
    path.clear();
    stats = PathStats();
    if (workWidth <= 0 || workHeight <= 0 || opt.drawWidth <= 0 || opt.drawHeight <= 0 || opt.drawWidth > 32000 || opt.drawHeight > 32000)
        return makeError(ErrorCode::InvalidArgument, "Invalid drawing dimensions");
    const float maxX = static_cast<float>(workWidth), maxY = static_cast<float>(workHeight);
    const float tol = static_cast<float>(opt.simplifyTenths / 10.0 * qualityToleranceFactor(opt.quality));
    const double sx = static_cast<double>(opt.drawWidth) / workWidth, sy = static_cast<double>(opt.drawHeight) / workHeight;
    Rng rng(opt.seed * 2654435761u + 99u);

    // The single continuous line is quantized as it is built (working pixels
    // -> integer drawing units), so only the strokes still to be joined are
    // held in floating point.
    auto emit = [&](const Pt& p) {
        IPt q(clampT(static_cast<int>(std::lround(p.x * sx)), 0, opt.drawWidth),
              clampT(static_cast<int>(std::lround(p.y * sy)), 0, opt.drawHeight));
        if (path.size() > opt.maxPoints + 2) return;   // over the limit: reported below, never grown further
        if (path.empty() || path.back() != q) path.push_back(q);
    };
    emit(Pt(0, 0));                // the stylus starts at the logical origin
    Pt cursor(0, 0);
    double connectorPx = 0;
    uint32_t strokeCount = 0;
    size_t estimate = 0;
    for (const auto& set : sets) estimate += set.estimatedPoints;
    // A generated set knows its size in advance: refuse an oversized drawing
    // before any memory is spent on it.
    if (estimate > opt.maxPoints + opt.maxPoints / 4)
        return makeError(ErrorCode::TooLarge, "This drawing needs about " + std::to_string(estimate) + " points, more than the limit of " +
                                                  std::to_string(opt.maxPoints) + "; lower the detail level or widen the line spacing");
    if (estimate) path.reserve(std::min(estimate, opt.maxPoints) + 16);   // one allocation instead of repeated growth
    Stroke s, connector;
    Status failure;
    auto addStroke = [&](Stroke& raw) {
        if (raw.empty()) return true;
        simplifyStroke(raw, tol, s);
        Stroke().swap(raw);    // release the source stroke right away
        for (auto& p : s) {
            p.x = clampT(p.x, 0.0f, maxX);
            p.y = clampT(p.y, 0.0f, maxY);
        }
        connectorPx += dist(cursor, s.front());
        connector.clear();
        addConnector(connector, cursor, s.front(), opt.connect, rng, maxX, maxY);
        for (const Pt& p : connector) emit(p);
        for (const Pt& p : s) emit(p);
        cursor = s.back();
        strokeCount++;
        if (path.size() > opt.maxPoints + 2) {   // the limit is exceeded for certain: stop before more memory is used
            failure = makeError(ErrorCode::TooLarge, "The drawing path has more than " + std::to_string(opt.maxPoints) +
                                                         " points, the limit of this device; lower the detail or raise the simplification");
            return false;
        }
        return true;
    };
    for (auto& set : sets) {
        if (progress && progress->cancelled()) return kCancelled;
        if (set.generator) {
            Stroke raw;
            while (set.generator(raw)) {
                if (!addStroke(raw)) return failure;
                if (progress && progress->cancelled()) return kCancelled;
            }
            set.generator = nullptr;
            continue;
        }
        if (!set.ordered) {
            Pt c = cursor;
            orderStrokes(set.strokes, c);
        }
        for (auto& raw : set.strokes)
            if (!addStroke(raw)) return failure;
        std::vector<Stroke>().swap(set.strokes);
    }
    mergeCollinear(path);
    if (path.size() < 2) {
        path.clear();
        return makeError(ErrorCode::InvalidArgument, "The conversion produced nothing to draw; adjust the settings");
    }
    if (path.size() > opt.maxPoints)
        return makeError(ErrorCode::TooLarge, "The drawing path has " + std::to_string(path.size()) + " points, more than the limit of " +
                                                  std::to_string(opt.maxPoints) + "; lower the detail or raise the simplification");
    Status st = validatePathBounds(path, opt.drawWidth, opt.drawHeight);
    if (!st.ok()) return st;
    if (path.capacity() > path.size() + path.size() / 8 + 64) path.shrink_to_fit();   // return the unused reservation
    stats = measurePath(path);
    stats.strokes = strokeCount;
    stats.connectorLength = connectorPx * (sx + sy) * 0.5;
    if (progress) progress->set(100);
    return Status::Ok();
}

double estimateDrawingTime(const std::vector<IPt>& path, const Kinematics& k) {
    // Speeds are planned in a sliding window (like the motion engine's
    // bounded look-ahead), so the estimate needs constant memory however
    // long the path is. Each window assumes it must be able to stop at its
    // end, which makes the result slightly conservative.
    const size_t n = path.size();
    if (n < 2) return 0;
    const size_t kWindow = 96, kCommit = 64;
    double v[kWindow + 1], len[kWindow];
    double total = 0, vStart = k.minSpeed;
    for (size_t start = 0; start + 1 < n; start += kCommit) {
        const size_t last = std::min(n - 1, start + kWindow) - start;   // index of the window's last vertex
        for (size_t i = 0; i < last; i++)
            len[i] = std::hypot(static_cast<double>(path[start + i + 1].x - path[start + i].x), static_cast<double>(path[start + i + 1].y - path[start + i].y));
        v[0] = vStart;
        v[last] = k.minSpeed;
        for (size_t i = 1; i < last; i++) {
            v[i] = k.minSpeed;
            if (len[i - 1] <= 0 || len[i] <= 0) continue;
            const IPt &a = path[start + i - 1], &b = path[start + i], &c = path[start + i + 1];
            v[i] = junctionSpeed((b.x - a.x) / len[i - 1], (b.y - a.y) / len[i - 1], (c.x - b.x) / len[i], (c.y - b.y) / len[i], k);
        }
        for (size_t i = last; i-- > 1;) v[i] = std::min(v[i], std::sqrt(v[i + 1] * v[i + 1] + 2.0 * k.decel * len[i]));
        for (size_t i = 1; i <= last; i++) v[i] = std::min(v[i], std::sqrt(v[i - 1] * v[i - 1] + 2.0 * k.accel * len[i - 1]));
        const size_t commit = (start + kWindow >= n - 1) ? last : std::min(kCommit, last);
        for (size_t i = 0; i < commit; i++) total += segmentTime(len[i], v[i], v[i + 1], k);
        vStart = v[commit];
        if (commit == last) break;
    }
    return total;
}

void renderPath(const std::vector<IPt>& path, int drawWidth, int drawHeight, GrayImage& out, size_t count) {
    if (out.empty() || path.size() < 2 || drawWidth <= 0 || drawHeight <= 0) return;
    const double sx = static_cast<double>(out.width() - 1) / drawWidth, sy = static_cast<double>(out.height() - 1) / drawHeight;
    size_t n = std::min(count, path.size() - 1);
    for (size_t i = 0; i < n; i++) {
        int x0 = static_cast<int>(std::lround(path[i].x * sx)), y0 = static_cast<int>(std::lround(path[i].y * sy));
        int x1 = static_cast<int>(std::lround(path[i + 1].x * sx)), y1 = static_cast<int>(std::lround(path[i + 1].y * sy));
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
}

}  // namespace sot

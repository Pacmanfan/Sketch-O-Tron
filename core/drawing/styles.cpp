#include "drawing/styles.h"

#include <algorithm>
#include <cmath>
#include <memory>

#include "common/util.h"
#include "drawing/stroke_store.h"

namespace sot {

namespace {
const float kPi = 3.14159265358979f;
const Status kCancelled(ErrorCode::Cancelled, "Processing was cancelled");

// Maps raster coordinates (along, across) to image coordinates.
inline Pt orient(int direction, float along, float across) { return direction == 0 ? Pt(along, across) : Pt(across, along); }

// Serpentine raster as a generated stroke set: one scan line per call.
// `image` must outlive the planning of the set. isMask: marks are pixels of
// value 0; otherwise darkness is 1 - tone.
Status rasterGenerated(const GrayImage& image, bool isMask, int direction, int spacing, int amplitudePercent, StrokeSet& out) {
    out = StrokeSet();
    out.ordered = true;
    const GrayImage* img = &image;
    const int w = image.width(), h = image.height();
    const int len = direction == 0 ? w : h;       // along the scan
    const int span = direction == 0 ? h : w;      // across the scan
    const int s = clampT(spacing, 1, 64);
    const float amp = static_cast<float>(s) * static_cast<float>(amplitudePercent) / 100.0f * 0.9f;
    auto darkness = [img, isMask](int x, int y) { return isMask ? (img->at(x, y) == 0 ? 1.0f : 0.0f) : 1.0f - static_cast<float>(img->at(x, y)) / 255.0f; };
    // The mark of a position covers the band of image rows its scan line stands for.
    auto bandDarkness = [=](int along, int line) {
        float d = 0;
        int cnt = 0;
        for (int k = 0; k < s && line + k < span; k++, cnt++) d += direction == 0 ? darkness(along, line + k) : darkness(line + k, along);
        return cnt ? d / static_cast<float>(cnt) : 0.0f;
    };
    // Exact upper bound of the points the generator will emit: two per mark,
    // one more where a run of marks begins, two per scan line.
    size_t marks = 0, runs = 0;
    int rows = 0;
    for (int line = 0; line < span; line += s, rows++) {
        bool previous = false;
        for (int a = 0; a < len; a++) {
            const bool mark = bandDarkness(a, line) >= 0.08f;
            marks += mark;
            runs += mark && !previous;
            previous = mark;
        }
    }
    out.estimatedPoints = marks * 2 + runs + static_cast<size_t>(rows) * 2 + 2;
    int row = 0;
    out.generator = [=](Stroke& path) mutable {
        const int line = row * s;
        if (line >= span) return false;
        const bool fwd = (row & 1) == 0;
        const float base = static_cast<float>(line) + 0.5f;
        path.clear();
        path.push_back(orient(direction, fwd ? 0.0f : static_cast<float>(len), base));
        for (int i = 0; i < len; i++) {
            const int a = fwd ? i : len - 1 - i;
            const float d = bandDarkness(a, line);
            if (d < 0.08f) continue;
            const float a0 = static_cast<float>(fwd ? a : a + 1), a1 = static_cast<float>(fwd ? a + 1 : a);
            const Pt start = orient(direction, a0, base);
            if (path.back().x != start.x || path.back().y != start.y) path.push_back(start);   // adjoining teeth share a point
            path.push_back(orient(direction, (a0 + a1) * 0.5f, base + amp * d));
            path.push_back(orient(direction, a1, base));
        }
        path.push_back(orient(direction, fwd ? static_cast<float>(len) : 0.0f, base));
        row++;
        return true;
    };
    return Status::Ok();
}

// Perpendicular distance of p from segment a-b.
float segDist(const Pt& p, const Pt& a, const Pt& b) {
    float dx = b.x - a.x, dy = b.y - a.y;
    float l2 = dx * dx + dy * dy;
    if (l2 <= 1e-12f) return dist(p, a);
    float t = clampT(((p.x - a.x) * dx + (p.y - a.y) * dy) / l2, 0.0f, 1.0f);
    return std::hypot(p.x - (a.x + t * dx), p.y - (a.y + t * dy));
}

// The marks a connected path runs through, addressed by a number: the index
// of a dot, or of a mask pixel. Nothing is copied: the tour
// is a list of these numbers.
struct MarkSource {
    const Converted* c = nullptr;
    bool dots = false;
    int w = 0, h = 0;
    // A pixel's number is (y << shift) | x: taking it apart needs no division,
    // which matters in the inner loops of the tour on a small processor.
    int shift = 16;
    void setSize(int width, int height) {
        w = width;
        h = height;
        shift = width <= 256 ? 8 : 16;
    }
    uint64_t maxId() const { return dots ? c->dots.size() : (static_cast<uint64_t>(h) << shift); }
    Pt at(uint32_t id) const {
        if (dots) return Pt(c->dots[id].x, c->dots[id].y);
        return Pt(static_cast<float>(id & ((1u << shift) - 1u)) + 0.5f, static_cast<float>(id >> shift) + 0.5f);
    }
    int rowOf(uint32_t id) const { return dots ? clampT(static_cast<int>(c->dots[id].y), 0, h - 1) : static_cast<int>(id >> shift); }
    // Calls fn(id) for every mark in the rows [row0, row1), in a fixed order.
    template <typename F>
    void forEach(int row0, int row1, F fn) const {
        if (dots) {
            for (size_t i = 0; i < c->dots.size(); i++) {
                const int r = rowOf(static_cast<uint32_t>(i));
                if (r >= row0 && r < row1) fn(static_cast<uint32_t>(i));
            }
        } else {
            for (int y = row0; y < row1; y++)
                for (int x = 0; x < w; x++)
                    if (c->mask.at(x, y) == 0) fn((static_cast<uint32_t>(y) << shift) | static_cast<uint32_t>(x));
        }
    }
};

// Greedy nearest-neighbour tour over the marks of the rows [row0, row1),
// using a bucket grid, starting from `start`. The result is the list of mark
// numbers in drawing order. I is the integer type that holds a mark number:
// 16 bits where that is enough, which is what keeps a tour small on a device.
template <typename I>
void nearestNeighbourOrder(const MarkSource& src, int row0, int row1, size_t n, Pt start, std::vector<I>& order, Progress* progress) {
    order.clear();
    order.reserve(n);
    if (n < 3) {
        src.forEach(row0, row1, [&](uint32_t id) { order.push_back(static_cast<I>(id)); });
        return;
    }
    const float w = static_cast<float>(src.w), h = static_cast<float>(row1 - row0), y0 = static_cast<float>(row0);
    const float cell = std::max(2.0f, std::sqrt(w * h / static_cast<float>(n)) * 1.5f);
    const int gw = static_cast<int>(w / cell) + 1, gh = static_cast<int>(h / cell) + 1;
    auto cellOf = [&](const Pt& p, int& cx, int& cy) {
        cx = clampT(static_cast<int>(p.x / cell), 0, gw - 1);
        cy = clampT(static_cast<int>((p.y - y0) / cell), 0, gh - 1);
    };
    // The buckets as one array: the marks of cell c are items[first[c]] .. items[first[c] + len[c] - 1].
    const size_t cells = static_cast<size_t>(gw) * static_cast<size_t>(gh);
    std::vector<I> len(cells, 0), items(n);
    std::vector<uint32_t> first(cells + 1, 0);
    src.forEach(row0, row1, [&](uint32_t id) {
        int cx, cy;
        cellOf(src.at(id), cx, cy);
        first[static_cast<size_t>(cy) * static_cast<size_t>(gw) + static_cast<size_t>(cx) + 1]++;
    });
    for (size_t c = 0; c < cells; c++) first[c + 1] += first[c];
    src.forEach(row0, row1, [&](uint32_t id) {
        int cx, cy;
        cellOf(src.at(id), cx, cy);
        const size_t c = static_cast<size_t>(cy) * static_cast<size_t>(gw) + static_cast<size_t>(cx);
        items[first[c] + len[c]] = static_cast<I>(id);
        len[c]++;
    });
    Pt cur = start;
    for (size_t done = 0; done < n; done++) {
        if (progress && (done & 63) == 0) (void)progress->cancelled();   // lets the platform breathe
        int cx, cy;
        cellOf(cur, cx, cy);
        float best = 1e30f;
        size_t bestCell = 0, bestSlot = 0;
        bool found = false;
        const int maxRing = std::max(gw, gh);
        for (int ring = 0; ring <= maxRing; ring++) {
            // Once a candidate is found, one more ring guarantees the true nearest.
            if (found && static_cast<float>(ring - 1) * cell > best) break;
            for (int yy = cy - ring; yy <= cy + ring; yy++) {
                if (yy < 0 || yy >= gh) continue;
                for (int xx = cx - ring; xx <= cx + ring; xx++) {
                    if (xx < 0 || xx >= gw) continue;
                    if (std::abs(xx - cx) != ring && std::abs(yy - cy) != ring) continue;   // ring shell only
                    size_t ci = static_cast<size_t>(yy) * static_cast<size_t>(gw) + static_cast<size_t>(xx);
                    const I* bucket = items.data() + first[ci];
                    for (size_t k = 0; k < len[ci]; k++) {
                        float d = dist(cur, src.at(bucket[k]));
                        if (d < best) { best = d; bestCell = ci; bestSlot = k; found = true; }
                    }
                }
            }
        }
        if (!found) break;
        I* bucket = items.data() + first[bestCell];
        cur = src.at(bucket[bestSlot]);
        order.push_back(bucket[bestSlot]);
        bucket[bestSlot] = bucket[len[bestCell] - 1];
        len[bestCell]--;
    }
}

// 2-opt improvement restricted to a sliding window: removes crossings left
// by the greedy tour without the quadratic cost of a full pass.
template <typename I>
void twoOptWindow(const MarkSource& src, std::vector<I>& p, int window, int passes, Progress* progress) {
    const int n = static_cast<int>(p.size());
    for (int pass = 0; pass < passes; pass++) {
        bool improved = false;
        for (int i = 0; i + 2 < n; i++) {
            if (progress && (i & 255) == 0 && progress->cancelled()) return;
            int jmax = std::min(n - 2, i + window);
            const Pt a = src.at(p[i]);
            Pt b = src.at(p[i + 1]);
            for (int j = i + 2; j <= jmax; j++) {
                const Pt cj = src.at(p[j]), dj = src.at(p[j + 1]);
                float before = dist(a, b) + dist(cj, dj);
                float after = dist(a, cj) + dist(b, dj);
                if (after + 1e-4f < before) {
                    std::reverse(p.begin() + i + 1, p.begin() + j + 1);
                    b = src.at(p[i + 1]);
                    improved = true;
                }
            }
        }
        if (!improved) break;
    }
}

// Adds a stroke to a set: to its store when it has one, else to its vector.
bool putStroke(StrokeSet& set, Stroke& s) {
    if (s.empty()) return true;
    if (set.store) return set.store->add(s);
    set.strokes.push_back(std::move(s));
    return true;
}

// Calls fn(stroke) for every stroke of a stored or in-memory set, in order.
template <typename F>
Status forEachStroke(const StrokeSet& set, F fn) {
    if (set.store) {
        StrokeStore::Reader r;
        Status st = set.store->open(r);
        if (!st.ok()) return st;
        Stroke s;
        while (r.next(s)) fn(s);
        if (r.failed()) return makeError(ErrorCode::IoError, "The working file of the drawing could not be read");
        return Status::Ok();
    }
    for (const Stroke& s : set.strokes) fn(s);
    return Status::Ok();
}

// Follows 8-connected mark pixels into polylines and hands each to `emit`.
// `mask` is consumed (visited pixels are cleared). A chain longer than
// `maxPoints` is handed over in pieces that share their end points, so that
// no single stroke outgrows the working memory; the drawn line is the same.
template <typename F>
void traceChains(GrayImage& mask, size_t maxPoints, F emit) {
    const int w = mask.width(), h = mask.height();
    static const int nx[8] = {1, 0, -1, 0, 1, -1, -1, 1}, ny[8] = {0, 1, 0, -1, 1, 1, -1, -1};   // 4-neighbours first
    const size_t cap = std::max<size_t>(maxPoints, 8);
    // Walks on from (x, y) until the chain ends (false) or `s` is full (true).
    auto walk = [&](int& x, int& y, Stroke& s, size_t limit) {
        for (;;) {
            if (s.size() >= limit) return true;
            bool moved = false;
            for (int k = 0; k < 8; k++) {
                int xx = x + nx[k], yy = y + ny[k];
                if (xx < 0 || yy < 0 || xx >= w || yy >= h || mask.at(xx, yy) != 0) continue;
                mask.at(xx, yy) = 255;
                s.push_back(Pt(static_cast<float>(xx) + 0.5f, static_cast<float>(yy) + 0.5f));
                x = xx;
                y = yy;
                moved = true;
                break;
            }
            if (!moved) return false;
        }
    };
    // Hands over the rest of a chain in pieces, each starting where the last ended.
    auto pieces = [&](int x, int y, Stroke& s) {
        while (walk(x, y, s, cap)) {
            const Pt last = s.back();
            emit(s);
            s.clear();
            s.push_back(last);
        }
        if (s.size() > 1) emit(s);
    };
    Stroke fwd, back, s;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            if (mask.at(x, y) != 0) continue;
            mask.at(x, y) = 255;
            const Pt seed(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f);
            fwd.clear();
            back.clear();
            fwd.push_back(seed);
            int fx = x, fy = y, bx = x, by = y;
            if (walk(fx, fy, fwd, cap)) {            // long: forward in pieces, then the other direction
                const Pt last = fwd.back();
                emit(fwd);
                fwd.clear();
                fwd.push_back(last);
                pieces(fx, fy, fwd);
                back.push_back(seed);
                pieces(bx, by, back);
                continue;
            }
            if (walk(bx, by, back, cap - std::min(cap - 1, fwd.size()))) {   // the other direction is the long one
                emit(fwd);
                s.clear();
                s.push_back(seed);
                s.insert(s.end(), back.begin(), back.end());
                const Pt last = s.back();
                emit(s);
                s.clear();
                s.push_back(last);
                pieces(bx, by, s);
                continue;
            }
            s.assign(back.rbegin(), back.rend());
            s.insert(s.end(), fwd.begin(), fwd.end());
            emit(s);
        }
}

float strokeLength(const Stroke& s) {
    float l = 0;
    for (size_t i = 1; i < s.size(); i++) l += dist(s[i - 1], s[i]);
    return l;
}
}  // namespace

void simplifyStroke(const Stroke& in, float tolerance, Stroke& out) {
    if (in.size() < 3 || tolerance <= 0) {
        out = in;
        return;
    }
    std::vector<char> keep(in.size(), 0);
    keep.front() = keep.back() = 1;
    std::vector<std::pair<size_t, size_t>> stack;
    stack.emplace_back(0, in.size() - 1);
    while (!stack.empty()) {
        size_t a = stack.back().first, b = stack.back().second;
        stack.pop_back();
        float worst = 0;
        size_t idx = a;
        for (size_t i = a + 1; i < b; i++) {
            float d = segDist(in[i], in[a], in[b]);
            if (d > worst) { worst = d; idx = i; }
        }
        if (worst > tolerance) {
            keep[idx] = 1;
            stack.emplace_back(a, idx);
            stack.emplace_back(idx, b);
        }
    }
    Stroke res;
    for (size_t i = 0; i < in.size(); i++)
        if (keep[i]) res.push_back(in[i]);
    out.swap(res);
}

Status rasterFromMask(const GrayImage& mask, int direction, int spacing, int amplitudePercent, StrokeSet& out) {
    if (mask.empty()) return makeError(ErrorCode::InvalidArgument, "Raster drawing needs a converted image");
    return rasterGenerated(mask, true, direction, spacing, amplitudePercent, out);
}

Status rasterFromTone(const GrayImage& tone, int direction, int spacing, int amplitudePercent, StrokeSet& out) {
    if (tone.empty()) return makeError(ErrorCode::InvalidArgument, "Raster drawing needs an image");
    return rasterGenerated(tone, false, direction, spacing, amplitudePercent, out);
}

namespace {
// The tour of a connected path, built one band of rows at a time. A band
// holds at most `bandPoints` marks, so the ordering structures stay within
// the working memory whatever the number of marks; with room for all marks
// there is one band and the tour is the plain nearest-neighbour tour.
struct BandedTour {
    MarkSource src;
    std::vector<std::pair<int, int>> bands;   // row ranges
    std::vector<uint32_t> bandCount;          // marks per band
    size_t band = 0;                          // next band to order
    bool small = false;                       // mark numbers fit 16 bits
    std::vector<uint16_t> order16;
    std::vector<uint32_t> order32;
    size_t next = 0;
    Pt cursor{0, 0};
    int window = 0, passes = 0;
    Progress* progress = nullptr;
    uint64_t total = 0, done = 0;

    size_t size() const { return small ? order16.size() : order32.size(); }
    uint32_t id(size_t i) const { return small ? order16[i] : order32[i]; }
    bool nextBand() {
        while (band < bands.size()) {
            const std::pair<int, int> rows = bands[band];
            const size_t n = bandCount[band];
            band++;
            next = 0;
            if (n == 0) continue;
            if (small) {
                nearestNeighbourOrder(src, rows.first, rows.second, n, cursor, order16, progress);
                if (window) twoOptWindow(src, order16, window, passes, progress);
            } else {
                nearestNeighbourOrder(src, rows.first, rows.second, n, cursor, order32, progress);
                if (window) twoOptWindow(src, order32, window, passes, progress);
            }
            if (size() == 0) continue;
            cursor = src.at(id(size() - 1));
            return true;
        }
        std::vector<uint16_t>().swap(order16);
        std::vector<uint32_t>().swap(order32);
        return false;
    }
};
}  // namespace

Status connectedPath(const Converted& c, int quality, uint32_t seed, size_t bandPoints, StrokeSet& out, Progress* progress) {
    (void)seed;
    out.strokes.clear();
    out.store.reset();
    out.ordered = true;
    std::shared_ptr<BandedTour> tour = std::make_shared<BandedTour>();
    MarkSource& src = tour->src;
    src.c = &c;
    src.setSize(c.tone.width(), c.tone.height());
    if (!c.dots.empty()) {
        src.dots = true;
    } else if (!c.hasMask()) {
        return makeError(ErrorCode::Unsupported, "A connected path needs dots or a converted image");
    }
    if (src.w <= 0 || src.h <= 0) return makeError(ErrorCode::InvalidArgument, "No converted image");
    // Marks per row decide where the bands are cut.
    std::vector<uint32_t> perRow(static_cast<size_t>(src.h), 0);
    size_t big = 0;
    if (src.dots) {
        for (size_t i = 0; i < c.dots.size(); i++) {
            perRow[static_cast<size_t>(src.rowOf(static_cast<uint32_t>(i)))]++;
            big += clampT(static_cast<int>(c.dots[i].r * 8.0f + 0.5f), 1, 255) >= 8;
        }
    } else {
        for (int y = 0; y < src.h; y++)
            for (int x = 0; x < src.w; x++) perRow[static_cast<size_t>(y)] += c.mask.at(x, y) == 0;
    }
    const size_t limit = std::max<size_t>(bandPoints, 64);
    uint32_t inBand = 0;
    int row0 = 0;
    for (int y = 0; y < src.h; y++) {
        const uint32_t r = perRow[static_cast<size_t>(y)];
        if (inBand > 0 && static_cast<size_t>(inBand) + r > limit) {
            tour->bands.emplace_back(row0, y);
            tour->bandCount.push_back(inBand);
            row0 = y;
            inBand = 0;
        }
        inBand += r;
        tour->total += r;
    }
    tour->bands.emplace_back(row0, src.h);
    tour->bandCount.push_back(inBand);
    if (tour->total == 0) return Status::Ok();
    tour->small = src.maxId() <= 65536;
    tour->window = quality == 0 ? 80 : (quality == 1 ? 40 : 0);
    tour->passes = quality == 0 ? 4 : 2;
    tour->progress = progress;
    out.estimatedPoints = static_cast<size_t>(tour->total) + big * 6;
    // The tour is handed to the planner in pieces, band after band, so the
    // points of the whole drawing never exist in memory at once.
    out.generator = [tour](Stroke& path) {
        path.clear();
        if (tour->next >= tour->size()) {
            if (tour->progress && tour->progress->cancelled()) return false;
            if (!tour->nextBand()) return false;
        }
        const size_t end = std::min(tour->size(), tour->next + 48);
        for (; tour->next < end; tour->next++, tour->done++) {
            const uint32_t id = tour->id(tour->next);
            const Pt p = tour->src.at(id);
            path.push_back(p);
            if (!tour->src.dots) continue;
            float r = static_cast<float>(clampT(static_cast<int>(tour->src.c->dots[id].r * 8.0f + 0.5f), 1, 255)) / 8.0f;
            if (r >= 1.0f) {   // halftone dot: a small diamond around the centre shows its size
                float k = r * 0.8f;
                path.push_back(Pt(p.x + k, p.y));
                path.push_back(Pt(p.x, p.y + k));
                path.push_back(Pt(p.x - k, p.y));
                path.push_back(Pt(p.x, p.y - k));
                path.push_back(Pt(p.x + k, p.y));
                path.push_back(p);
            }
        }
        if (tour->progress && tour->total) tour->progress->set(static_cast<int>(tour->done * 100 / tour->total));
        return true;
    };
    return Status::Ok();
}

Status traceOutlines(const GrayImage& mask, bool maskIsEdges, int simplifyTenths, int minLength, StrokeSet& out, size_t maxStrokePoints) {
    if (mask.empty()) return makeError(ErrorCode::InvalidArgument, "Outline drawing needs a converted image");
    out.strokes.clear();
    out.ordered = false;
    GrayImage work;
    if (maskIsEdges) {
        work = mask;
    } else {
        // Boundary pixels: marks with at least one 4-neighbour that is empty.
        if (!work.create(mask.width(), mask.height())) return makeError(ErrorCode::OutOfMemory, "Not enough memory to trace outlines");
        for (int y = 0; y < mask.height(); y++)
            for (int x = 0; x < mask.width(); x++) {
                if (mask.at(x, y) != 0) continue;
                if (mask.get(x - 1, y) != 0 || mask.get(x + 1, y) != 0 || mask.get(x, y - 1) != 0 || mask.get(x, y + 1) != 0) work.at(x, y) = 0;
            }
    }
    if (work.empty()) return makeError(ErrorCode::OutOfMemory, "Not enough memory to trace outlines");
    // Each chain is filtered, simplified and stored as soon as it is traced.
    Stroke s;
    bool ok = true;
    traceChains(work, maxStrokePoints, [&](Stroke& ch) {
        if (!ok || strokeLength(ch) < static_cast<float>(minLength)) return;
        simplifyStroke(ch, static_cast<float>(simplifyTenths) / 10.0f, s);
        if (s.size() >= 2) ok = putStroke(out, s);
    });
    if (!ok && out.store) return out.store->failure();
    return Status::Ok();
}

Status crosshatch(const GrayImage& tone, int layers, int baseAngleDeg, int spacing, bool adaptive, int tonePercent, StrokeSet& out) {
    if (tone.empty()) return makeError(ErrorCode::InvalidArgument, "Crosshatching needs an image");
    out.strokes.clear();
    // Unordered: the planner joins the hatch lines into one line that goes
    // back over the hatching (where layers cross) instead of joining row
    // ends straight across blank paper (SOT-DRAW-002, REQ-CHAT-20261206-001).
    out.ordered = false;
    const float w = static_cast<float>(tone.width()), h = static_cast<float>(tone.height());
    const int L = clampT(layers, 1, 4);
    static const int offsets[4] = {0, 90, 45, 135};
    const float balance = 2.0f * (1.0f - static_cast<float>(tonePercent) / 100.0f);   // 1.0 at 50 %
    const float diag = std::hypot(w, h);
    int lineNo = 0;
    for (int layer = 0; layer < L; layer++) {
        const float ang = static_cast<float>(baseAngleDeg + offsets[layer]) * kPi / 180.0f;
        const float dx = std::cos(ang), dy = std::sin(ang);       // along the line
        const float px = -dy, py = dx;                            // across the lines
        const float limit = clampT(static_cast<float>(layer + 1) / static_cast<float>(L + 1) * balance, 0.05f, 0.95f);
        const float extra = limit + 0.5f * (1.0f - limit);        // adaptive in-between lines
        const float step = static_cast<float>(clampT(spacing, 2, 64)) * (adaptive ? 0.5f : 1.0f);
        int k = 0;
        for (float off = -diag * 0.5f; off <= diag * 0.5f; off += step, k++) {
            const bool between = adaptive && (k & 1);
            const float need = between ? extra : limit;
            std::vector<Stroke> segs;
            Stroke run;
            for (float t = -diag * 0.5f; t <= diag * 0.5f; t += 1.0f) {
                float x = w * 0.5f + px * off + dx * t, y = h * 0.5f + py * off + dy * t;
                bool inside = x >= 0 && y >= 0 && x <= w - 1 && y <= h - 1;
                bool dark = inside && (1.0f - tone.sample(x, y) / 255.0f) > need;
                if (dark) {
                    if (run.empty()) run.push_back(Pt(x, y));
                    else if (run.size() == 1) run.push_back(Pt(x, y));
                    else run.back() = Pt(x, y);
                } else if (!run.empty()) {
                    if (run.size() == 2 && dist(run[0], run[1]) >= 2.0f) segs.push_back(run);
                    run.clear();
                }
            }
            if (run.size() == 2 && dist(run[0], run[1]) >= 2.0f) segs.push_back(run);
            if (segs.empty()) continue;
            if (lineNo++ & 1) {   // alternate the direction line by line (kept: the stored order is the route's tie-break)
                std::reverse(segs.begin(), segs.end());
                for (auto& s : segs) std::reverse(s.begin(), s.end());
            }
            for (auto& s : segs)
                if (!putStroke(out, s)) return out.store->failure();
        }
    }
    return Status::Ok();
}

Status roughenStrokes(const StrokeSet& in, int passes, int irregularityPercent, uint32_t seed, float maxX, float maxY, StrokeSet& out) {
    out.strokes.clear();
    out.ordered = in.ordered;
    const float amp = static_cast<float>(irregularityPercent) / 100.0f * 1.6f;
    const int P = clampT(passes, 1, 6);
    size_t si = 0;
    bool ok = true;
    Stroke s;
    Status st = forEachStroke(in, [&](const Stroke& src) {
        for (int pass = 0; pass < P && ok; pass++) {
            Rng rng((static_cast<uint64_t>(seed) << 32) ^ (static_cast<uint64_t>(si) * 7919u + static_cast<uint64_t>(pass) + 1u));
            s.clear();
            for (size_t i = 0; i < src.size(); i++) {
                // Long segments get intermediate points so the wobble shows.
                if (i > 0) {
                    float d = dist(src[i - 1], src[i]);
                    int extra = static_cast<int>(d / 6.0f);
                    for (int e = 1; e <= extra; e++) {
                        float t = static_cast<float>(e) / static_cast<float>(extra + 1);
                        s.push_back(Pt(src[i - 1].x + (src[i].x - src[i - 1].x) * t + static_cast<float>(rng.range(-amp, amp)),
                                       src[i - 1].y + (src[i].y - src[i - 1].y) * t + static_cast<float>(rng.range(-amp, amp))));
                    }
                }
                s.push_back(Pt(src[i].x + static_cast<float>(rng.range(-amp, amp)), src[i].y + static_cast<float>(rng.range(-amp, amp))));
            }
            for (auto& p : s) {
                p.x = clampT(p.x, 0.0f, maxX);
                p.y = clampT(p.y, 0.0f, maxY);
            }
            if (pass & 1) std::reverse(s.begin(), s.end());   // back and forth, like a hand
            ok = putStroke(out, s);
        }
        si++;
    });
    if (!st.ok()) return st;
    if (!ok && out.store) return out.store->failure();
    return Status::Ok();
}

Status generateStrokes(const Converted& c, const ConversionSettings& s, const ResourceLimits& limits,
                       std::vector<StrokeSet>& out, Progress* progress, const StrokeScratch* scratch) {
    out.clear();
    if (c.tone.empty()) return makeError(ErrorCode::InvalidArgument, "No converted image");
    if (!isCompatible(c.algorithm, s.style()))
        return makeError(ErrorCode::Unsupported, std::string(styleLabel(s.style())) + " cannot draw the output of " + algorithmLabel(c.algorithm));
    const float maxX = static_cast<float>(c.tone.width()), maxY = static_cast<float>(c.tone.height());
    Status st;
    const size_t unlimited = static_cast<size_t>(-1);
    // What the working memory allows: the longest single stroke and the
    // marks a connected path orders at a time (about 8 bytes each).
    const size_t work = limits.workBudget();
    const size_t strokeCap = work == unlimited ? unlimited : clampT<size_t>(work / 96, 64, 4096);
    const size_t bandPoints = work == unlimited ? unlimited : std::max<size_t>(work / 2 / 8, 256);
    // Every set keeps its strokes in a store: in memory while small, in a
    // scratch file beyond that.
    int setNo = 0;
    auto newSet = [&](StrokeSet& set) {
        set = StrokeSet();
        set.store = std::make_shared<StrokeStore>();
        set.store->begin(scratch ? scratch->fs : nullptr, scratch ? scratch->prefix + std::to_string(setNo++) + ".scratch" : std::string(), limits.strokeMemoryBytes);
    };
    auto keep = [&](StrokeSet& set) -> Status {
        Status f = set.store ? set.store->finish() : Status::Ok();
        if (f.ok()) out.push_back(std::move(set));
        return f;
    };

    // Edges for the styles that need outlines: the Contour mask, else detected from tone.
    auto edgeSet = [&](int thresholdScalePercent, StrokeSet& edges) -> Status {
        GrayImage em;
        if (c.algorithm == Algorithm::Contour && thresholdScalePercent == 100) {
            em = c.mask;
        } else {
            int thr = clampT(s.get(Param::EdgeThreshold) * thresholdScalePercent / 100, 5, 250);
            Status e = detectEdges(c.tone, thr, s.get(Param::EdgeBlur), em, progress);
            if (!e.ok()) return e;
        }
        Status e = traceOutlines(em, true, s.get(Param::ContourSimplify), s.get(Param::ContourMinLength), edges, strokeCap);
        return e.ok() && edges.store ? edges.store->finish() : e;
    };

    StrokeSet set;
    switch (s.style()) {
        case Style::Raster:
            st = c.hasMask() ? rasterFromMask(c.mask, s.get(Param::RasterDirection), s.get(Param::RasterSpacing), s.get(Param::RasterAmplitude), set)
                             : rasterFromTone(c.tone, s.get(Param::RasterDirection), s.get(Param::RasterSpacing), s.get(Param::RasterAmplitude), set);
            if (st.ok()) out.push_back(std::move(set));
            break;
        case Style::Connected:
            st = connectedPath(c, s.get(Param::Quality), static_cast<uint32_t>(s.get(Param::Seed)), bandPoints, set, progress);
            if (st.ok()) out.push_back(std::move(set));
            break;
        case Style::Outline:
            newSet(set);
            st = traceOutlines(c.mask, c.algorithm == Algorithm::Contour, s.get(Param::ContourSimplify), s.get(Param::ContourMinLength), set, strokeCap);
            if (st.ok()) st = keep(set);
            break;
        case Style::Crosshatch:
            newSet(set);
            st = crosshatch(c.tone, s.get(Param::HatchLayers), s.get(Param::HatchAngle), s.get(Param::HatchSpacing),
                            s.get(Param::HatchAdaptive) != 0, s.get(Param::HatchTone), set);
            if (st.ok()) st = keep(set);
            break;
        case Style::Sketch: {
            // Outline density 0..100 maps to an edge threshold of 160..60 % of the setting.
            if (s.get(Param::OutlineDensity) > 0) {
                StrokeSet edges, rough;
                newSet(edges);
                st = edgeSet(160 - s.get(Param::OutlineDensity), edges);
                if (!st.ok()) break;
                newSet(rough);
                st = roughenStrokes(edges, s.get(Param::SketchPasses), s.get(Param::SketchIrregularity), static_cast<uint32_t>(s.get(Param::Seed)), maxX, maxY, rough);
                if (!st.ok()) break;
                rough.ordered = false;
                edges = StrokeSet();   // the plain edges are no longer needed: their store is released
                st = keep(rough);
                if (!st.ok()) break;
            }
            if (s.get(Param::ShadingDensity) > 0) {
                StrokeSet hatch, roughHatch;
                int spacing = clampT(14 - s.get(Param::ShadingDensity) / 10, 3, 14);
                newSet(hatch);
                st = crosshatch(c.tone, 1, 50, spacing, false, 35, hatch);
                if (st.ok()) st = hatch.store->finish();
                if (!st.ok()) break;
                newSet(roughHatch);
                st = roughenStrokes(hatch, 1, s.get(Param::SketchIrregularity), static_cast<uint32_t>(s.get(Param::Seed)) + 17u, maxX, maxY, roughHatch);
                if (!st.ok()) break;
                roughHatch.ordered = false;   // routed over its own ink like the outlines (SOT-DRAW-002)
                hatch = StrokeSet();
                st = keep(roughHatch);
            }
            break;
        }
        case Style::OutlineShade: {
            if (s.get(Param::OutlineDensity) > 0) {
                StrokeSet edges;
                newSet(edges);
                st = edgeSet(160 - s.get(Param::OutlineDensity), edges);
                if (!st.ok()) break;
                out.push_back(std::move(edges));
            }
            if (s.get(Param::ShadingDensity) > 0) {
                StrokeSet hatch;
                // Shading density 1..100 scales the hatch spacing from 150 % to 50 %.
                int spacing = clampT(s.get(Param::HatchSpacing) * (150 - s.get(Param::ShadingDensity)) / 100, 2, 24);
                newSet(hatch);
                st = crosshatch(c.tone, s.get(Param::HatchLayers), s.get(Param::HatchAngle), spacing,
                                s.get(Param::HatchAdaptive) != 0, s.get(Param::HatchTone), hatch);
                if (st.ok()) st = keep(hatch);
            }
            break;
        }
        default:
            st = makeError(ErrorCode::Unsupported, "Unknown drawing style");
    }
    if (!st.ok()) out.clear();
    return st;
}

}  // namespace sot

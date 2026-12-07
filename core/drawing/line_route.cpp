// Sketch-O-Tron — the route of the on-device line drawing (see line_route.h).
//
// The port follows evidence/VER-000090/proto.py route_postman / euler /
// route_tiled step by step. Where the prototype's libraries leave an order
// open, it is fixed here (and in tests/unit/line_route/make_fixtures.py,
// which patches the prototype the same way): merged ends are numbered by
// their smallest end, nearest neighbours come by (squared distance, index),
// Dijkstra settles nodes by (distance, index) and keeps the first
// predecessor of a shortest way. The prototype's Kruskal over a sorted list
// of join candidates is Borůvka here (the same tree under the same strict
// order, without the list), its sorted list of pair candidates a merge of
// each odd node's own candidates, made again when needed. The tile split
// works on a grid of counts instead of exact medians (no list of
// midpoints), and the tile centres are the grid's.
#include "drawing/line_route.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <new>
#include <type_traits>
#include <utility>

#include "common/arena.h"
#include "common/util.h"
#include "drawing/line_drawing.h"
#include "drawing/stroke_store.h"

namespace sot {
namespace {

constexpr uint16_t kNone = 0xFFFF;
constexpr double kPaperWeight = 1.0, kTimeWeight = 0.05;
constexpr double kInf = std::numeric_limits<double>::infinity();
constexpr size_t kMaxPartStrokes = 16000;   // ends and nodes are numbered in 16 bits
constexpr size_t kRecordPoints = 64;
constexpr int kGridCells = 1024;              // most cells of a grid
constexpr size_t kBatchRegions = 16;          // most regions counted in one pass

Status cancelledStatus() { return Status(ErrorCode::Cancelled, "Processing was cancelled"); }
Status tooLarge() { return Status(ErrorCode::OutOfMemory, "A tile of the route does not fit the memory given"); }
Status readFailed() { return Status(ErrorCode::IoError, "The strokes could not be read back"); }

// ---- memory taken from the route's budget -------------------------------------------------

class Budget {
public:
    explicit Budget(size_t limit) : limit_(limit) {}
    bool take(size_t b) {
        // memory held only to save time (StrokeCache) is given back before anything is refused
        while (b > limit_ || used_ > limit_ - b)
            if (!short_ || !short_(shortCtx_)) return false;
        used_ += b;
        peak_ = std::max(peak_, used_);
        return true;
    }
    void give(size_t b) { used_ -= std::min(b, used_); }
    size_t peak() const { return peak_; }
    size_t room() const { return used_ < limit_ ? limit_ - used_ : 0; }
    // Memory held only to save time is given back (true: some was).
    bool reclaim() { return short_ && short_(shortCtx_); }
    // Called when a take() does not fit: true when it gave memory back (then the take is tried again).
    void onShort(bool (*fn)(void*), void* ctx) {
        short_ = fn;
        shortCtx_ = ctx;
    }

private:
    size_t limit_, used_ = 0, peak_ = 0;
    bool (*short_)(void*) = nullptr;
    void* shortCtx_ = nullptr;
};

// A fixed array of plain values taken from a Budget (not initialised).
template <typename T>
class Buf {
    static_assert(std::is_trivially_copyable<T>::value && std::is_trivially_destructible<T>::value, "Buf holds plain values");

public:
    Buf() = default;
    Buf(const Buf&) = delete;
    Buf& operator=(const Buf&) = delete;
    ~Buf() { release(); }
    // aside: from the thread's scratch arena, at its far end, or not at all
    // (a cache: never the heap's memory, and no hole among the other blocks once given back).
    bool alloc(Budget& b, size_t n, bool aside = false) {
        release();
        if (n == 0) n = 1;
        if (!b.take(charge(n))) return false;
        // Plain values: raw memory, from the scratch arena when the thread holds one
        // (common/arena.h); when the arena is full, a cache in it makes room first,
        // then the heap.
        p_ = static_cast<T*>(scratchAllocateInArena(n * sizeof(T), aside));
        while (!p_ && !aside && b.reclaim()) p_ = static_cast<T*>(scratchAllocateInArena(n * sizeof(T)));
        if (!p_ && !aside) p_ = static_cast<T*>(scratchAllocate(n * sizeof(T)));
        if (!p_) {
            b.give(charge(n));
            return false;
        }
        n_ = n;
        b_ = &b;
        return true;
    }
    void release() {
        if (!p_) return;
        scratchFree(p_);
        b_->give(charge(n_));
        p_ = nullptr;
        n_ = 0;
    }
    void swap(Buf& o) {
        std::swap(p_, o.p_);
        std::swap(n_, o.n_);
        std::swap(b_, o.b_);
    }
    void fill(const T& v) { std::fill(p_, p_ + n_, v); }
    T& operator[](size_t i) { return p_[i]; }
    const T& operator[](size_t i) const { return p_[i]; }
    T* data() { return p_; }
    const T* data() const { return p_; }
    size_t capacity() const { return p_ ? n_ : 0; }

private:
    static size_t charge(size_t n) { return (n * sizeof(T) + 7) / 8 * 8 + 8; }   // as the heap charges a block
    T* p_ = nullptr;
    size_t n_ = 0;
    Budget* b_ = nullptr;
};

// A Buf with a length; it grows by half (holding the old block while it copies).
template <typename T>
class Vec {
public:
    bool reserve(Budget& b, size_t n) {
        if (n <= buf_.capacity()) return true;
        Buf<T> next;
        if (!next.alloc(b, n)) return false;
        if (size_) std::memcpy(next.data(), buf_.data(), size_ * sizeof(T));
        buf_.swap(next);
        return true;
    }
    bool push(Budget& b, const T& v) {
        if (size_ == buf_.capacity() && !reserve(b, std::max<size_t>(8, size_ + size_ / 2))) return false;
        buf_[size_++] = v;
        return true;
    }
    void release() {
        buf_.release();
        size_ = 0;
    }
    void clear() { size_ = 0; }
    void resize(size_t n) { size_ = n; }   // within the capacity
    size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
    T& operator[](size_t i) { return buf_[i]; }
    const T& operator[](size_t i) const { return buf_[i]; }
    T* begin() { return buf_.data(); }
    T* end() { return buf_.data() + size_; }

private:
    Buf<T> buf_;
    size_t size_ = 0;
};

// numpy's float32 sum (pairwise: blocks of up to 128 with 8 accumulators),
// so a stroke's length equals the prototype's V.polylen.
template <typename F>
float pairwiseSum(const F& a, size_t from, size_t n) {
    if (n < 8) {
        float r = 0.f;
        for (size_t i = 0; i < n; i++) r += a(from + i);
        return r;
    }
    if (n <= 128) {
        float r[8];
        for (size_t j = 0; j < 8; j++) r[j] = a(from + j);
        size_t i = 8;
        for (; i < n - (n % 8); i += 8)
            for (size_t j = 0; j < 8; j++) r[j] += a(from + i + j);
        float res = ((r[0] + r[1]) + (r[2] + r[3])) + ((r[4] + r[5]) + (r[6] + r[7]));
        for (; i < n; i++) res += a(from + i);
        return res;
    }
    size_t n2 = n / 2;
    n2 -= n2 % 8;
    return pairwiseSum(a, from, n2) + pairwiseSum(a, from + n2, n - n2);
}

float polylen(const Stroke& s) {
    if (s.size() < 2) return 0.f;
    return pairwiseSum([&s](size_t i) { return std::hypot(s[i + 1].x - s[i].x, s[i + 1].y - s[i].y); }, 0, s.size() - 1);
}

int eighths(float v) { return static_cast<int>(std::lround(v * kStrokeIrScale)); }

// Union-find whose root is the smallest member (the partition does not
// depend on the order of the joins, nor do the roots).
struct MinUnion {
    uint16_t* p;
    uint16_t find(uint16_t a) const {
        uint16_t r = a;
        while (p[r] != r) r = p[r];
        while (p[a] != r) {
            const uint16_t n = p[a];
            p[a] = r;
            a = n;
        }
        return r;
    }
    bool join(uint16_t a, uint16_t b) const {
        a = find(a);
        b = find(b);
        if (a == b) return false;
        if (a < b) p[b] = a;
        else p[a] = b;
        return true;
    }
};

// ---- nearest nodes ---------------------------------------------------------------------------

class NodeGrid {
public:
    bool build(Budget& b, const float* px, const float* py, size_t n, int w, int h) {
        px_ = px;
        py_ = py;
        double cell = std::max(1.0, std::sqrt(std::max(1.0, static_cast<double>(w) * h) * 2.0 / static_cast<double>(std::max<size_t>(1, n))));
        for (;;) {
            gw_ = static_cast<int>(std::floor(w / cell)) + 1;
            gh_ = static_cast<int>(std::floor(h / cell)) + 1;
            if (gw_ * gh_ <= kGridCells) break;
            cell *= 1.25;
        }
        cell_ = cell;
        if (!head_.alloc(b, static_cast<size_t>(gw_ * gh_)) || !next_.alloc(b, n)) return false;
        head_.fill(kNone);
        for (size_t i = n; i-- > 0;) {
            const int c = cellOf(px[i], py[i]);
            next_[i] = head_[static_cast<size_t>(c)];
            head_[static_cast<size_t>(c)] = static_cast<uint16_t>(i);
        }
        return true;
    }
    void release() {
        head_.release();
        next_.release();
    }

    // The k nearest nodes with ok(i) to (x, y), by (squared distance,
    // index), into idx / d2; returns how many there are.
    template <typename Ok>
    int nearest(double x, double y, int k, const Ok& ok, uint16_t* idx, double* d2) const {
        int found = 0;
        const int cx = clampT(static_cast<int>(x / cell_), 0, gw_ - 1), cy = clampT(static_cast<int>(y / cell_), 0, gh_ - 1);
        for (int r = 0;; r++) {
            const int x0 = cx - r, x1 = cx + r, y0 = cy - r, y1 = cy + r;
            if (r > 0 && x0 < 0 && y0 < 0 && x1 >= gw_ && y1 >= gh_) break;
            for (int gy = std::max(0, y0); gy <= std::min(gh_ - 1, y1); gy++) {
                if (gy == y0 || gy == y1) {
                    for (int gx = std::max(0, x0); gx <= std::min(gw_ - 1, x1); gx++) visit(gx, gy, x, y, k, ok, idx, d2, found);
                } else {
                    if (x0 >= 0) visit(x0, gy, x, y, k, ok, idx, d2, found);
                    if (x1 < gw_ && x1 != x0) visit(x1, gy, x, y, k, ok, idx, d2, found);
                }
            }
            if (found == k) {
                // nodes outside the block searched are at least this far away
                double m = kInf;
                if (x0 > 0) m = std::min(m, x - x0 * cell_);
                if (x1 < gw_ - 1) m = std::min(m, (x1 + 1) * cell_ - x);
                if (y0 > 0) m = std::min(m, y - y0 * cell_);
                if (y1 < gh_ - 1) m = std::min(m, (y1 + 1) * cell_ - y);
                if (m == kInf || (m > 0 && m * m > d2[k - 1])) break;
            }
        }
        return found;
    }

private:
    int cellOf(float x, float y) const {
        const int gx = clampT(static_cast<int>(x / cell_), 0, gw_ - 1), gy = clampT(static_cast<int>(y / cell_), 0, gh_ - 1);
        return gy * gw_ + gx;
    }
    template <typename Ok>
    void visit(int gx, int gy, double x, double y, int k, const Ok& ok, uint16_t* idx, double* d2, int& found) const {
        for (uint16_t i = head_[static_cast<size_t>(gy * gw_ + gx)]; i != kNone; i = next_[i]) {
            if (!ok(i)) continue;
            const double dx = static_cast<double>(px_[i]) - x, dy = static_cast<double>(py_[i]) - y;
            const double d = dx * dx + dy * dy;
            if (found == k && (d > d2[k - 1] || (d == d2[k - 1] && i > idx[k - 1]))) continue;
            int j = found < k ? found++ : k - 1;
            while (j > 0 && (d2[j - 1] > d || (d2[j - 1] == d && idx[j - 1] > i))) {
                d2[j] = d2[j - 1];
                idx[j] = idx[j - 1];
                j--;
            }
            d2[j] = d;
            idx[j] = i;
        }
    }
    const float* px_ = nullptr;
    const float* py_ = nullptr;
    int gw_ = 1, gh_ = 1;
    double cell_ = 1;
    Buf<uint16_t> head_, next_;
};

// ---- ink: where a join may run without a new line -------------------------------------------
//
// The route keeps, one bit per cell of the ink map, where the drawing has ink:
// every stroke (drawn or still to come) and every join drawn. A join between
// two points goes back over that ink wherever ink connects them (REQ-CHAT-
// 20261206-001): InkPath finds the path over inked cells; only where none
// exists is a straight bridge drawn over blank paper.

// Length of the straight segment a -> b over cells without ink, sampled every
// half cell.
double blankLength(const InkMap& ink, const Pt& a, const Pt& b) {
    const double len = std::hypot(static_cast<double>(b.x) - a.x, static_cast<double>(b.y) - a.y);
    if (ink.width() <= 0 || len <= 0) return len;
    const int n = std::max(1, static_cast<int>(std::ceil(len / (0.5 * ink.cell()))));
    int bare = 0;
    for (int i = 0; i < n; i++) {
        const double t = (i + 0.5) / n;
        const int x = clampT(static_cast<int>(a.x + (b.x - a.x) * t), 0, ink.width() - 1);
        const int y = clampT(static_cast<int>(a.y + (b.y - a.y) * t), 0, ink.height() - 1);
        if (!ink.dark(x, y)) bare++;
    }
    return len * bare / n;
}

// Marks the cells a segment passes through as ink.
void markInk(InkMap& ink, const Pt& a, const Pt& b) {
    if (ink.width() <= 0) return;
    const double len = std::hypot(static_cast<double>(b.x) - a.x, static_cast<double>(b.y) - a.y);
    const int n = std::max(1, static_cast<int>(std::ceil(len / (0.5 * ink.cell()))));
    for (int i = 0; i <= n; i++) {
        const double t = static_cast<double>(i) / n;
        ink.markPixel(clampT(static_cast<int>(a.x + (b.x - a.x) * t), 0, ink.width() - 1),
                      clampT(static_cast<int>(a.y + (b.y - a.y) * t), 0, ink.height() - 1));
    }
}

// A path over ink: a breadth-first search over the inked cells (8
// neighbours) of a window around the two ends, its cells then pulled
// straight wherever the straight line stays on inked cells. The window has
// at most `cells` cells; a larger one is searched on coarser cells (each the
// union of f x f cells of the map). Its memory is taken while it is open:
// when a tile has made its graph's parts and when it is entered, not while
// the graph's searches hold theirs.
class InkPath {
public:
    InkPath(const InkMap& ink, size_t cells) : ink_(ink), cap_(std::max<size_t>(64, std::min<size_t>(cells, 0xFFFE))) {}
    bool open(Budget& b) {
        if (ready()) return true;
        if (state_.alloc(b, cap_) && queue_.alloc(b, cap_)) return true;   // a cell is queued once at most: the frontier never overflows
        close();
        return false;
    }
    void close() {
        state_.release();
        queue_.release();
    }
    bool ready() const { return state_.capacity() > 0 && queue_.capacity() > 0 && ink_.width() > 0; }

    // A path over ink from a to b (both themselves anywhere): true with its
    // inner points in `out` (a and b not included), every segment of it on
    // inked cells of the map (blankLength() 0). Searched in a window around
    // the ends (a quarter of their distance around them, then their
    // distance, then the whole map); a window too large for the memory is
    // searched on coarser cells first, and each step between two of its
    // cells is then found on the map's own cells (or the way is refused).
    bool find(const Pt& a, const Pt& b, Vec<Pt>& out, Budget& budget) {
        out.clear();
        if (!ready()) return false;
        if (straightOnInk(a, b)) return true;
        gw_ = (ink_.width() + ink_.cell() - 1) / ink_.cell();
        gh_ = (ink_.height() + ink_.cell() - 1) / ink_.cell();
        int ax, ay, bx, by;
        cellOf(a, ax, ay);
        cellOf(b, bx, by);
        const int span = std::max(std::abs(ax - bx), std::abs(ay - by));
        const int pads[3] = {std::max(8, (span + 3) / 4), std::max(16, span), std::max(gw_, gh_)};
        for (int attempt = 0; attempt < 3; attempt++) {
            int f = 1;
            for (; f <= 64; f *= 2)
                if (window(ax, ay, bx, by, pads[attempt], f)) break;
            if (f > 64) return false;
            const int found = search(a, b, ax, ay, bx, by, out, budget);
            if (found == 1) return f_ == 1 || refine(a, b, out, budget);
            if (found == 0) return false;
            const bool whole = x0_ == 0 && y0_ == 0 && (x0_ + ww_) * f_ >= gw_ && (y0_ + wh_) * f_ >= gh_;
            if (whole) return false;
        }
        return false;
    }

private:
    void cellOf(const Pt& p, int& x, int& y) const {
        x = clampT(static_cast<int>(p.x) / ink_.cell(), 0, gw_ - 1);
        y = clampT(static_cast<int>(p.y) / ink_.cell(), 0, gh_ - 1);
    }
    // The window around cells (ax, ay) and (bx, by), `pad` map cells more on
    // each side, on cells of f x f map cells: false when it has more than cap_.
    bool window(int ax, int ay, int bx, int by, int pad, int f) {
        x0_ = std::max(0, std::min(ax, bx) - pad) / f;
        y0_ = std::max(0, std::min(ay, by) - pad) / f;
        const int x1 = std::min(gw_ - 1, std::max(ax, bx) + pad) / f, y1 = std::min(gh_ - 1, std::max(ay, by) + pad) / f;
        ww_ = x1 - x0_ + 1;
        wh_ = y1 - y0_ + 1;
        f_ = f;
        return static_cast<size_t>(ww_) * static_cast<size_t>(wh_) <= cap_;
    }
    // A path found on coarse cells: its points (inked map cells of its
    // coarse cells) joined on the map's own cells, in a small window around
    // each step, then pulled straight. False when a step has no path there.
    bool refine(const Pt& a, const Pt& b, Vec<Pt>& out, Budget& budget) {
        Vec<Pt> coarse, part, fine;
        const bool ok = [&] {
            if (!coarse.reserve(budget, out.size() + 1)) return false;
            for (size_t i = 0; i < out.size(); i++) (void)coarse.push(budget, out[i]);
            out.clear();
            Pt p = a;
            for (size_t k = 0; k <= coarse.size(); k++) {
                const Pt q = k < coarse.size() ? coarse[k] : b;
                if (!straightOnInk(p, q)) {
                    int px, py, qx, qy;
                    cellOf(p, px, py);
                    cellOf(q, qx, qy);
                    int r = -1;
                    for (int pad = 2; pad <= 16 && r < 0; pad *= 2) {
                        if (!window(px, py, qx, qy, pad, 1)) break;
                        part.clear();
                        r = search(p, q, px, py, qx, qy, part, budget);
                    }
                    if (r != 1) return false;
                    for (size_t i = 0; i < part.size(); i++)
                        if (!fine.push(budget, part[i])) return false;
                }
                if (k < coarse.size() && !fine.push(budget, q)) return false;
                p = q;
            }
            // pulled straight over the whole way: from each anchor to the farthest point (of the next 64) on ink
            Pt anchor = a;
            size_t i = 0;
            while (i < fine.size()) {
                size_t best = i;
                for (size_t j = i; j < fine.size() && j < i + 64; j++)
                    if (straightOnInk(anchor, fine[j])) best = j;
                if (best + 1 >= fine.size() && straightOnInk(anchor, b)) break;
                anchor = fine[best];
                if (!out.push(budget, anchor)) return false;
                i = best + 1;
            }
            return true;
        }();
        coarse.release();
        part.release();
        fine.release();
        return ok;
    }
    // One window: 1 found (out filled), 0 found nothing and nothing will be found (memory), -1 not reached.
    int search(const Pt& a, const Pt& b, int ax, int ay, int bx, int by, Vec<Pt>& out, Budget& budget) {
        const int s = (ay / f_ - y0_) * ww_ + (ax / f_ - x0_), t = (by / f_ - y0_) * ww_ + (bx / f_ - x0_);
        if (s == t) return f_ > 1 || straightOnInk(a, b) ? 1 : -1;   // one cell: on it (a coarse one: refine() looks closer)
        const size_t n = static_cast<size_t>(ww_) * static_cast<size_t>(wh_);
        std::fill(state_.data(), state_.data() + n, static_cast<uint8_t>(0));
        // breadth first from s; state: bit 3 seen, bits 0-1 the step that reached it
        const size_t qcap = queue_.capacity();
        size_t qh = 0, qn = 0;
        queue_[0] = static_cast<uint16_t>(s);
        qn = 1;
        state_[static_cast<size_t>(s)] = 8;
        bool reached = false;
        while (qn && !reached) {
            const int c = queue_[qh];
            qh = (qh + 1) % qcap;
            qn--;
            const int cx = c % ww_, cy = c / ww_;
            for (int d = 0; d < 4; d++) {   // the four sides: the straight line between two cells' centres stays on them
                const int nx = cx + kDx[d], ny = cy + kDy[d];
                if (nx < 0 || ny < 0 || nx >= ww_ || ny >= wh_) continue;
                const int nc = ny * ww_ + nx;
                if (state_[static_cast<size_t>(nc)]) continue;
                if (nc != t && !inked(nx, ny)) continue;
                state_[static_cast<size_t>(nc)] = static_cast<uint8_t>(8 | d);
                if (nc == t) {
                    reached = true;
                    break;
                }
                if (qn == qcap) return 0;   // cannot happen: a cell is queued once
                queue_[(qh + qn) % qcap] = static_cast<uint16_t>(nc);
                qn++;
            }
        }
        if (!reached) return -1;
        // the cells from t back to s, as centres in the map's pixels (the queue is free now)
        size_t m = 0;
        for (int c = t; c != s;) {
            const int d = state_[static_cast<size_t>(c)] & 7;
            c -= kDx[d] + kDy[d] * ww_;
            if (c == s) break;
            if (m == qcap) return 0;
            queue_[m++] = static_cast<uint16_t>(c);
        }
        if (f_ > 1) {
            // coarse cells: their points, for refine() to join on the map's cells
            for (size_t i = m; i > 0; i--)
                if (!out.push(budget, centre(queue_[i - 1]))) return 0;
            return 1;
        }
        // pulled straight: from each anchor to the farthest cell the straight line reaches over ink
        Pt anchor = a;
        size_t i = m;   // the cells run from queue_[m - 1] (next to s) down to queue_[0] (next to t)
        while (i > 0) {
            size_t best = i - 1;
            for (size_t j = i - 1, k = 0;; j--, k++) {
                if (k >= 64) break;
                if (straightOnInk(anchor, centre(queue_[j]))) best = j;
                if (j == 0) break;
            }
            if (straightOnInk(anchor, b) && best == 0) break;
            anchor = centre(queue_[best]);
            if (!out.push(budget, anchor)) return 0;
            i = best;
        }
        return 1;
    }

    bool inked(int x, int y) const {   // a window cell: any map cell of its f x f
        const int mx0 = (x0_ + x) * f_, my0 = (y0_ + y) * f_;
        for (int yy = my0; yy < std::min(my0 + f_, gh_); yy++)
            for (int xx = mx0; xx < std::min(mx0 + f_, gw_); xx++)
                if (ink_.dark(xx * ink_.cell(), yy * ink_.cell())) return true;
        return false;
    }
    // A window cell's point: the centre of its map cell, or of a coarse
    // cell the inked map cell nearest its centre.
    Pt centre(int c) const {
        const int wx = x0_ + c % ww_, wy = y0_ + c / ww_;
        int mx = wx * f_ + f_ / 2, my = wy * f_ + f_ / 2;
        if (f_ > 1) {
            int best = 1 << 30;
            for (int yy = wy * f_; yy < std::min((wy + 1) * f_, gh_); yy++)
                for (int xx = wx * f_; xx < std::min((wx + 1) * f_, gw_); xx++) {
                    const int d = (2 * xx + 1 - (2 * wx + 1) * f_) * (2 * xx + 1 - (2 * wx + 1) * f_) + (2 * yy + 1 - (2 * wy + 1) * f_) * (2 * yy + 1 - (2 * wy + 1) * f_);
                    if (d < best && ink_.dark(xx * ink_.cell(), yy * ink_.cell())) {
                        best = d;
                        mx = xx;
                        my = yy;
                    }
                }
        }
        const double cx = (mx + 0.5) * ink_.cell(), cy = (my + 0.5) * ink_.cell();
        return Pt(static_cast<float>(std::min(cx, static_cast<double>(ink_.width()))), static_cast<float>(std::min(cy, static_cast<double>(ink_.height()))));
    }
    // On ink as blankLength() samples it (the map's own cells).
    bool straightOnInk(const Pt& p, const Pt& q) const { return blankLength(ink_, p, q) <= 0; }
    static constexpr int kDx[8] = {1, -1, 0, 0, 1, 1, -1, -1};
    static constexpr int kDy[8] = {0, 0, 1, -1, 1, -1, 1, -1};
    const InkMap& ink_;
    size_t cap_;
    Buf<uint8_t> state_;
    Buf<uint16_t> queue_;
    int f_ = 1, x0_ = 0, y0_ = 0, ww_ = 1, wh_ = 1, gw_ = 1, gh_ = 1;
};
constexpr int InkPath::kDx[8];
constexpr int InkPath::kDy[8];

// ---- one tile ------------------------------------------------------------------------------------

struct Cand {   // a pair candidate of odd node a: (c, a, b) as the prototype sorts them
    double c;
    uint16_t a, b;
    uint8_t kind;   // 0 retrace (the only kind: odd ends are never paired by a straight join)
    uint8_t rank;   // its place in a's own sorted list
};
bool candLess(const Cand& x, const Cand& y) {
    if (x.c != y.c) return x.c < y.c;
    if (x.a != y.a) return x.a < y.a;
    if (x.b != y.b) return x.b < y.b;
    return x.kind < y.kind;
}

struct Pair {
    double c;
    uint16_t a, b;   // a < b
    uint8_t kind;
};
bool pairLess(const Pair& x, const Pair& y) {
    if (x.c != y.c) return x.c < y.c;
    if (x.a != y.a) return x.a < y.a;
    if (x.b != y.b) return x.b < y.b;
    return x.kind < y.kind;
}

// Where a contact cuts a stroke: at u (segment index + fraction), onto node.
struct Cut {
    uint16_t stroke, node;
    float u;
};
bool cutLess(const Cut& x, const Cut& y) {
    if (x.stroke != y.stroke) return x.stroke < y.stroke;
    if (x.u != y.u) return x.u < y.u;
    return x.node < y.node;
}

// Closest points of segments p0-p1 and q0-q1 (Ericson, Real-Time Collision
// Detection 5.1.9): their squared distance, with s and t along each.
double segmentDistance2(const Pt& p0, const Pt& p1, const Pt& q0, const Pt& q1, double& s, double& t) {
    const double d1x = p1.x - p0.x, d1y = p1.y - p0.y, d2x = q1.x - q0.x, d2y = q1.y - q0.y, rx = p0.x - q0.x, ry = p0.y - q0.y;
    const double a = d1x * d1x + d1y * d1y, e = d2x * d2x + d2y * d2y, f = d2x * rx + d2y * ry;
    if (a <= 1e-12 && e <= 1e-12) {
        s = t = 0;
    } else if (a <= 1e-12) {
        s = 0;
        t = clampT(f / e, 0.0, 1.0);
    } else {
        const double c = d1x * rx + d1y * ry;
        if (e <= 1e-12) {
            t = 0;
            s = clampT(-c / a, 0.0, 1.0);
        } else {
            const double b = d1x * d2x + d1y * d2y, den = a * e - b * b;
            s = den > 1e-12 ? clampT((b * f - c * e) / den, 0.0, 1.0) : 0.0;
            t = (b * s + f) / e;
            if (t < 0) {
                t = 0;
                s = clampT(-c / a, 0.0, 1.0);
            } else if (t > 1) {
                t = 1;
                s = clampT((b - c) / a, 0.0, 1.0);
            }
        }
    }
    const double dx = p0.x + d1x * s - (q0.x + d2x * t), dy = p0.y + d1y * s - (q0.y + d2y * t);
    return dx * dx + dy * dy;
}

// The point of a polyline at u (segment index + fraction).
Pt pointAt(const Stroke& s, double u) {
    if (u <= 0) return s.front();
    const size_t i = static_cast<size_t>(u);
    if (i + 1 >= s.size()) return s.back();
    const double t = u - static_cast<double>(i);
    if (t <= 0) return s[i];
    return Pt(static_cast<float>(s[i].x + (s[i + 1].x - s[i].x) * t), static_cast<float>(s[i].y + (s[i + 1].y - s[i].y) * t));
}

// Length of a polyline from u0 to u1.
double lengthBetween(const Stroke& s, double u0, double u1) {
    if (u1 <= u0 || s.size() < 2) return 0;
    const size_t i0 = static_cast<size_t>(u0), i1 = std::min(static_cast<size_t>(u1), s.size() - 1);
    double L = 0;
    Pt prev = pointAt(s, u0);
    for (size_t k = i0 + 1; k <= i1; k++) {
        L += std::hypot(static_cast<double>(s[k].x) - prev.x, static_cast<double>(s[k].y) - prev.y);
        prev = s[k];
    }
    const Pt last = pointAt(s, u1);
    L += std::hypot(static_cast<double>(last.x) - prev.x, static_cast<double>(last.y) - prev.y);
    return L;
}

// The strokes of a tile as they were read, kept so that a stroke read again
// comes from memory. The store is a scratch file on the device (on the
// memory card, where each read is a seek and a read), and the contact sweep
// reads each stroke beside each of its neighbours: about sixteen reads a
// stroke without this (the line drawing took 77 s instead of 30 s on the
// board, REQ-CRASH-20261206-001). Points are kept as the store keeps them,
// 1/8 pixel in 16 bits, so what comes back is exactly what the store gives.
// A ring of points, the oldest stroke out first. It takes only memory the
// tile does not use, only in the thread's scratch arena (never the heap's;
// without an arena there is no cache), and gives half of it back each time
// the budget or the arena is short (Budget::onShort, Buf::alloc): it never
// makes a tile not fit.
class StrokeCache {
public:
    StrokeCache() = default;
    StrokeCache(const StrokeCache&) = delete;
    StrokeCache& operator=(const StrokeCache&) = delete;
    ~StrokeCache() { close(); }
    // Room for strokes 0..n-1, at most `bytes` of points.
    void open(Budget& b, size_t n, size_t bytes) {
        close();
        const size_t points = std::min<size_t>(bytes / (2 * sizeof(int16_t)), kAbsent - 1);
        if (points < 64 || n == 0 || n >= kAbsent) return;
        b_ = &b;
        opening_ = true;
        const bool ok = at_.alloc(b, n, true) && queue_.alloc(b, n, true) && ring_.alloc(b, 2 * points, true);
        opening_ = false;
        if (!ok) {
            close();
            return;
        }
        n_ = n;
        cap_ = points;
        at_.fill(kAbsent);
        b.onShort(&StrokeCache::drop, this);
    }
    void close() {
        if (b_) b_->onShort(nullptr, nullptr);
        ring_.release();
        queue_.release();
        at_.release();
        b_ = nullptr;
        n_ = cap_ = head_ = held_ = write_ = 0;
    }
    bool isOpen() const { return cap_ > 0; }
    // Stroke k (of `count` points) when it is held.
    bool get(size_t k, size_t count, Stroke& out) const {
        if (k >= n_ || at_[k] == kAbsent) return false;
        out.resize(count);
        const int16_t* q = ring_.data() + 2 * static_cast<size_t>(at_[k]);
        for (size_t i = 0; i < count; i++) out[i] = Pt(static_cast<float>(q[2 * i]) / kStrokeIrScale, static_cast<float>(q[2 * i + 1]) / kStrokeIrScale);
        return true;
    }
    // Stroke k as the store gave it; not kept when it does not fit or its values do not.
    void put(size_t k, const Stroke& s) {
        const size_t c = s.size();
        if (k >= n_ || at_[k] != kAbsent || c == 0 || c > cap_) return;
        for (const Pt& p : s)
            if (!exact(p.x) || !exact(p.y)) return;
        if (write_ + c > cap_) {   // round to the start: the strokes after the head (the oldest) go
            while (held_ && at_[queue_[head_]] >= write_) evict();
            write_ = 0;
        }
        while (held_ && at_[queue_[head_]] >= write_ && at_[queue_[head_]] < write_ + c) evict();
        int16_t* q = ring_.data() + 2 * write_;
        for (size_t i = 0; i < c; i++) {
            q[2 * i] = static_cast<int16_t>(std::lround(s[i].x * kStrokeIrScale));
            q[2 * i + 1] = static_cast<int16_t>(std::lround(s[i].y * kStrokeIrScale));
        }
        at_[k] = static_cast<uint16_t>(write_);
        queue_[(head_ + held_) % n_] = static_cast<uint16_t>(k);
        held_++;
        write_ += c;
    }

private:
    static constexpr uint16_t kAbsent = 0xFFFF;
    static bool exact(float v) {
        const float r = std::nearbyint(v * kStrokeIrScale);
        return std::fabs(r) <= 32767.0f && r / kStrokeIrScale == v;
    }
    void evict() {
        at_[queue_[head_]] = kAbsent;
        head_ = (head_ + 1) % n_;
        held_--;
    }
    // The budget is short: half the ring is given back (what it held is
    // forgotten), all of it when it is small.
    static bool drop(void* self) {
        StrokeCache* c = static_cast<StrokeCache*>(self);
        if (c->opening_ || !c->isOpen()) return false;
        const size_t half = c->cap_ / 2;
        c->ring_.release();
        c->opening_ = true;
        const bool ok = half >= 64 && c->ring_.alloc(*c->b_, 2 * half, true);
        c->opening_ = false;
        if (!ok) {
            c->close();
            return true;
        }
        c->cap_ = half;
        c->at_.fill(kAbsent);
        c->head_ = c->held_ = c->write_ = 0;
        return true;
    }
    Budget* b_ = nullptr;
    Buf<uint16_t> at_;      // per stroke: its first point in the ring, or kAbsent
    Buf<uint16_t> queue_;   // the strokes held, oldest first (a ring from head_)
    Buf<int16_t> ring_;     // x, y of the points held
    size_t n_ = 0, cap_ = 0, head_ = 0, held_ = 0, write_ = 0;
    bool opening_ = false;
};

class TileRouter {
public:
    TileRouter(StrokeStore::Reader& rd, InkMap& ink, InkPath* paths, const LineRouteOptions& o, int w, int h, Budget& b, Progress* p)
        : rd_(rd), ink_(ink), paths_(paths), o_(o), w_(w), h_(h), b_(b), p_(p) {}
    ~TileRouter() {
        if (paths_) paths_->close();   // a tile that stopped early gives the ink paths' memory back too
        b_.give(ptsCharged_ + otherCharged_);
    }

    // Routes the strokes at off[0..count) (compacted in place to the drawable
    // ones). Nothing is emitted unless everything fitted the budget.
    Status route(uint32_t* off, size_t count, const Pt* entry, const std::function<bool(const Pt&)>& emit, LineTileStats& st);

private:
    bool cancelled(size_t i) const { return p_ && (i & 63) == 0 && p_->cancelled(); }
    // the stroke buffers' memory, counted after they grew
    bool trackPts() {
        const size_t cap = pts_.capacity() * sizeof(Pt);
        if (cap > ptsCharged_) {
            if (!b_.take(cap - ptsCharged_)) return false;
            ptsCharged_ = cap;
        }
        const size_t other = other_.capacity() * sizeof(Pt);
        if (other > otherCharged_) {
            if (!b_.take(other - otherCharged_)) return false;
            otherCharged_ = other;
        }
        return true;
    }
    // stroke k (of the drawable ones), from the cache when it holds it
    bool load(uint16_t k, Stroke& into) {
        if (cache_.get(k, snp_[k], into)) return trackPts();
        reads_++;
        if (!rd_.loadAt(off_[k], into) || !trackPts()) return false;
        cache_.put(k, into);
        return true;
    }
    // the cache takes at most a quarter of what the budget has left, 8 KB at most
    void openCache(size_t n) { cache_.open(b_, n, std::min<size_t>(8192, b_.room() / 4)); }
    // A bridge's cost: the blank paper it crosses, and a little for its length.
    double cost(uint16_t a, uint16_t b) const {
        const Pt pa(px_[a], py_[a]), pb(px_[b], py_[b]);
        return kPaperWeight * blankLength(ink_, pa, pb) + kTimeWeight * std::hypot(static_cast<double>(px_[b]) - px_[a], static_cast<double>(py_[b]) - py_[a]);
    }
    uint16_t endA(size_t e) const { return e < base_ ? ea_[e] : ea_[copy_[e - base_]]; }
    uint16_t endB(size_t e) const { return e < base_ ? eb_[e] : eb_[copy_[e - base_]]; }
    // Length of an edge of the graph the pairs are found on (pieces of strokes and bridges).
    float edgeLen(size_t e) const { return len_[e]; }

    Status build(uint32_t* off, size_t count);
    Status contacts(Buf<int16_t>& box, Vec<Pt>& made);
    Status pieces();
    Status components();
    Status joins();
    Status pairs(const Pt* entry);
    Status retrace();
    Status walk(const Pt* entry, const std::function<bool(const Pt&)>& emit);

public:
    double blank_ = 0;         // blank paper the bridges and the way in cross
    double bridgeLength_ = 0;  // length of the bridges and the way in
    bool firstLine_ = false;   // the tile the line starts with (no way in)
    double retraced_ = 0;      // length drawn a second time
    size_t bridges_ = 0;       // bridges drawn (joins of parts and the way in, when not over ink)
    size_t contacts_ = 0;      // strokes cut where they touch another
    size_t gaps_ = 0;          // parts joined across a narrow gap (counted as bridges over blank paper)
    size_t reads_ = 0;         // strokes read from the store (not from the cache)

private:
    // Dijkstra over the pieces and bridges (edges < gEdges_), settling one node at a time.
    bool dijkstraAlloc();
    void dijkstraStart(uint16_t s);
    uint16_t dijkstraNext(double& d);
    void heapUp(size_t i);
    void heapDown(size_t i);
    bool heapBefore(uint16_t u, uint16_t v) const { return dist_[u] < dist_[v] || (dist_[u] == dist_[v] && u < v); }

    // pair candidates of odd node a among the nodes still to pair
    int candidates(uint16_t a, Cand* out);
    // the points of edge e (a piece or a bridge), in the walk's direction, after its first
    bool emitEdge(size_t e, bool forward, const std::function<bool(const Pt&)>& put);

    StrokeStore::Reader& rd_;
    InkMap& ink_;
    InkPath* paths_;
    const LineRouteOptions& o_;
    int w_, h_;
    Budget& b_;
    Progress* p_;
    StrokeCache cache_;   // destroyed (its memory given back) before ptsCharged_ is
    Stroke pts_, other_;
    size_t ptsCharged_ = 0, otherCharged_ = 0;

    const uint32_t* off_ = nullptr;
    size_t n_ = 0;          // strokes
    size_t N_ = 0;          // nodes
    size_t P_ = 0;          // pieces of strokes (edges 0 .. P-1)
    size_t ncomp_ = 0;
    size_t maxPoints_ = 0;
    Buf<float> slen_;       // per stroke: its length
    Buf<uint16_t> snp_;     // per stroke: its points
    Buf<uint16_t> send_;    // per stroke: its two end nodes
    Vec<Cut> cuts_;         // contacts, sorted by stroke and place
    Buf<float> px_, py_;    // node positions
    Buf<uint16_t> comp_;    // per node: its part before the joins
    Buf<uint16_t> pk_;      // per piece: its stroke
    Buf<float> pu0_, pu1_;  // per piece: where it starts and ends on the stroke
    Buf<float> len_;        // per edge: its length
    Buf<uint16_t> ea_, eb_;  // edges' nodes: pieces, then bridges
    size_t edges_ = 0;      // edges in ea_/eb_
    size_t gEdges_ = 0;     // pieces + bridges: the graph of the retraces
    size_t base_ = 0;       // first retraced edge (= edges_ when they are added)
    Vec<uint16_t> copy_;    // retraced edges: the edge drawn again
    Vec<uint32_t> bStart_;  // per bridge: its first inner point in bPts_ (and one past the last)
    Vec<uint8_t> bBlank_;   // per bridge: 1 when it crosses blank paper (no ink connects its ends), counted
    Vec<Pt> bPts_;          // the bridges' inner points (a bridge over ink follows it)
    Vec<Pair> pairs_;
    Buf<uint16_t> deg_;
    NodeGrid grid_;

    // graph of the retraces (CSR over edges < gEdges_, without loops)
    Buf<uint32_t> gStart_;
    Buf<uint16_t> gAdj_;
    // Dijkstra
    Buf<double> dist_;
    Buf<uint16_t> pred_, heap_, where_;
    Buf<uint32_t> stamp_;
    uint32_t run_ = 0;
    size_t heapN_ = 0;
    double limit_ = 0;
    // pairing
    Buf<uint16_t> matched_;
    Buf<uint8_t> inTodo_;
    size_t todoN_ = 0;
    int per_ = 1;
};

constexpr uint16_t kSettled = 0xFFFE;

Status TileRouter::route(uint32_t* off, size_t count, const Pt* entry, const std::function<bool(const Pt&)>& emit, LineTileStats& st) {
    firstLine_ = entry == nullptr;
    Status s = build(off, count);
    if (!s.ok() || n_ == 0) return s;
    st.edgesDrawn = n_;
    st.nodes = N_;
    if (!(s = components()).ok()) return s;
    st.components = ncomp_;
    if (!(s = joins()).ok()) return s;
    if (!(s = pairs(entry)).ok()) return s;
    for (size_t i = 0; i < N_; i++) st.odd += deg_[i] & 1;
    if (!(s = retrace()).ok()) return s;
    st.retraced = copy_.size();
    st.edgesTotal = edges_ + copy_.size();
    st.joins = edges_ - P_;
    s = walk(entry, emit);
    st.paper = blank_;
    st.bridges = bridges_;
    st.bridgeLength = bridgeLength_;
    st.retracedLength = retraced_;
    st.contacts = contacts_;
    st.gaps = gaps_;
    return s;
}

// Reads the strokes, merges their ends into nodes, cuts them where they touch
// one another (a contact is a node), and makes the pieces between the nodes.
Status TileRouter::build(uint32_t* off, size_t count) {
    // ends (1/8 pixel) and boxes (1/8 pixel); strokes shorter than 0.001 pixel are dropped
    Buf<int16_t> ex, ey, box;
    if (!slen_.alloc(b_, count) || !snp_.alloc(b_, count) || !ex.alloc(b_, 2 * count) || !ey.alloc(b_, 2 * count) || !box.alloc(b_, 4 * count))
        return tooLarge();
    size_t n = 0;
    openCache(count);
    for (size_t k = 0; k < count; k++) {
        if (cancelled(k)) return cancelledStatus();
        reads_++;
        if (!rd_.loadAt(off[k], pts_)) return readFailed();
        if (!trackPts()) return tooLarge();
        if (pts_.size() < 2 || pts_.size() > 0xFFFF) continue;
        const float L = polylen(pts_);
        if (static_cast<double>(L) < 1e-3) continue;
        cache_.put(n, pts_);
        maxPoints_ = std::max(maxPoints_, pts_.size());
        off[n] = off[k];
        slen_[n] = L;
        snp_[n] = static_cast<uint16_t>(pts_.size());
        ex[2 * n] = static_cast<int16_t>(eighths(pts_.front().x));
        ey[2 * n] = static_cast<int16_t>(eighths(pts_.front().y));
        ex[2 * n + 1] = static_cast<int16_t>(eighths(pts_.back().x));
        ey[2 * n + 1] = static_cast<int16_t>(eighths(pts_.back().y));
        float x0 = pts_[0].x, y0 = pts_[0].y, x1 = x0, y1 = y0;
        for (const Pt& q : pts_) {
            x0 = std::min(x0, q.x);
            y0 = std::min(y0, q.y);
            x1 = std::max(x1, q.x);
            y1 = std::max(y1, q.y);
        }
        box[4 * n] = static_cast<int16_t>(std::floor(x0 * kStrokeIrScale));
        box[4 * n + 1] = static_cast<int16_t>(std::floor(y0 * kStrokeIrScale));
        box[4 * n + 2] = static_cast<int16_t>(std::ceil(x1 * kStrokeIrScale));
        box[4 * n + 3] = static_cast<int16_t>(std::ceil(y1 * kStrokeIrScale));
        n++;
    }
    off_ = off;
    n_ = n;
    if (n == 0) return Status::Ok();
    const size_t ends = 2 * n;
    // ends within one pixel are one node (pairs found along x)
    Buf<uint16_t> parent, order;
    if (!parent.alloc(b_, ends) || !order.alloc(b_, ends)) return tooLarge();
    for (size_t i = 0; i < ends; i++) {
        parent[i] = static_cast<uint16_t>(i);
        order[i] = static_cast<uint16_t>(i);
    }
    std::sort(order.data(), order.data() + ends, [&](uint16_t a, uint16_t b) { return ex[a] != ex[b] ? ex[a] < ex[b] : a < b; });
    MinUnion u{parent.data()};
    for (size_t i = 0; i < ends; i++) {
        const uint16_t a = order[i];
        for (size_t j = i + 1; j < ends && ex[order[j]] - ex[a] <= 8; j++) {
            const uint16_t b = order[j];
            const int dx = ex[b] - ex[a], dy = ey[b] - ey[a];
            if (dx * dx + dy * dy <= 64) u.join(a, b);
        }
    }
    order.release();
    // nodes numbered by their smallest end; parent[] becomes the node of each end
    for (size_t i = 0; i < ends; i++) parent[i] = u.find(static_cast<uint16_t>(i));   // every end straight to its root
    size_t N = 0;
    for (size_t i = 0; i < ends; i++) parent[i] = parent[i] == i ? static_cast<uint16_t>(N++) : parent[parent[i]];
    N_ = N;
    if (!send_.alloc(b_, ends)) return tooLarge();
    for (size_t i = 0; i < ends; i++) send_[i] = parent[i];
    parent.release();
    Vec<Pt> made;   // the contact nodes' positions (nodes N_ ...)
    Status s = contacts(box, made);
    if (!s.ok()) return s;
    box.release();
    // the second stroke's buffer is only for the contacts: given back now
    Stroke().swap(other_);
    b_.give(otherCharged_);
    otherCharged_ = 0;
    // positions: the mean of the ends, then the contacts
    {
        const size_t Nall = N_ + made.size();
        if (!px_.alloc(b_, Nall) || !py_.alloc(b_, Nall)) return tooLarge();
        Buf<int32_t> sx, sy;
        Buf<uint16_t> cnt;
        if (!sx.alloc(b_, N) || !sy.alloc(b_, N) || !cnt.alloc(b_, N)) return tooLarge();
        sx.fill(0);
        sy.fill(0);
        cnt.fill(0);
        for (size_t i = 0; i < ends; i++) {
            sx[send_[i]] += ex[i];
            sy[send_[i]] += ey[i];
            cnt[send_[i]]++;
        }
        for (size_t i = 0; i < N; i++) {
            px_[i] = static_cast<float>(static_cast<double>(sx[i]) / kStrokeIrScale / cnt[i]);
            py_[i] = static_cast<float>(static_cast<double>(sy[i]) / kStrokeIrScale / cnt[i]);
        }
        for (size_t i = 0; i < made.size(); i++) {
            px_[N + i] = made[i].x;
            py_[N + i] = made[i].y;
        }
        N_ = Nall;
    }
    ex.release();
    ey.release();
    made.release();
    return pieces();
}

// Where strokes touch one another away from their ends (they cross, or one's
// end lies on the other, within o_.contact pixels), both are cut there and
// the cuts are one node, so that the graph is connected wherever the ink is.
// The strokes are compared pairwise where their boxes overlap. Every contact
// that connects what was apart is kept; of the others (shortcuts for the
// retraces) at most a quarter as many as there are strokes.
Status TileRouter::contacts(Buf<int16_t>& box, Vec<Pt>& made) {
    const double eps = std::max(0.25, o_.contact), eps2 = eps * eps;
    const int pad = static_cast<int>(std::ceil(eps * kStrokeIrScale));
    const size_t optionalCap = n_ / 4, nodeCap = kNone - 2;
    size_t optional = 0;
    // the parts so far (union-find over the nodes; grows with the contact nodes)
    Vec<uint16_t> part;
    if (!part.reserve(b_, N_ + 16)) return tooLarge();
    for (size_t i = 0; i < N_; i++) (void)part.push(b_, static_cast<uint16_t>(i));
    for (size_t k = 0; k < n_; k++) MinUnion{part.begin()}.join(send_[2 * k], send_[2 * k + 1]);
    Buf<uint16_t> order;
    if (!order.alloc(b_, n_)) return tooLarge();
    for (size_t k = 0; k < n_; k++) order[k] = static_cast<uint16_t>(k);
    std::sort(order.data(), order.data() + n_, [&](uint16_t a, uint16_t b) { return box[4 * a] != box[4 * b] ? box[4 * a] < box[4 * b] : a < b; });
    if (!cache_.isOpen()) openCache(n_);   // the sweeps read each stroke beside each of its neighbours
    size_t checks = 0;
    for (size_t oi = 0; oi < n_; oi++) {
        const uint16_t i = order[oi];
        bool loadedI = false;
        for (size_t oj = oi + 1; oj < n_; oj++) {
            const uint16_t j = order[oj];
            if (box[4 * j] > box[4 * i + 2] + pad) break;
            if (box[4 * j + 1] > box[4 * i + 3] + pad || box[4 * j + 3] < box[4 * i + 1] - pad) continue;
            if (cancelled(++checks)) return cancelledStatus();
            if (!loadedI) {
                if (!load(i, pts_)) return rd_.failed() ? readFailed() : tooLarge();
                loadedI = true;
            }
            if (!load(j, other_)) return rd_.failed() ? readFailed() : tooLarge();
            const Stroke& A = pts_;
            const Stroke& B = other_;
            const float bx0 = static_cast<float>(box[4 * j]) / kStrokeIrScale - static_cast<float>(eps), bx1 = static_cast<float>(box[4 * j + 2]) / kStrokeIrScale + static_cast<float>(eps);
            const float by0 = static_cast<float>(box[4 * j + 1]) / kStrokeIrScale - static_cast<float>(eps), by1 = static_cast<float>(box[4 * j + 3]) / kStrokeIrScale + static_cast<float>(eps);
            Pt lastHit;
            bool haveLast = false;
            for (size_t a = 0; a + 1 < A.size(); a++) {
                const Pt &p0 = A[a], &p1 = A[a + 1];
                if (std::max(p0.x, p1.x) < bx0 || std::min(p0.x, p1.x) > bx1 || std::max(p0.y, p1.y) < by0 || std::min(p0.y, p1.y) > by1) continue;
                for (size_t c = 0; c + 1 < B.size(); c++) {
                    const Pt &q0 = B[c], &q1 = B[c + 1];
                    if (std::max(q0.x, q1.x) < std::min(p0.x, p1.x) - eps || std::min(q0.x, q1.x) > std::max(p0.x, p1.x) + eps ||
                        std::max(q0.y, q1.y) < std::min(p0.y, p1.y) - eps || std::min(q0.y, q1.y) > std::max(p0.y, p1.y) + eps)
                        continue;
                    double sa, tb;
                    if (segmentDistance2(p0, p1, q0, q1, sa, tb) > eps2) continue;
                    const Pt pa(static_cast<float>(p0.x + (p1.x - p0.x) * sa), static_cast<float>(p0.y + (p1.y - p0.y) * sa));
                    const Pt pb(static_cast<float>(q0.x + (q1.x - q0.x) * tb), static_cast<float>(q0.y + (q1.y - q0.y) * tb));
                    // one contact for a run of touching segments (strokes that run together)
                    if (haveLast && dist(lastHit, pa) < 4 * eps) continue;
                    lastHit = pa;
                    haveLast = true;
                    // a contact at a stroke's end is that end's node
                    double ua = static_cast<double>(a) + sa, ub = static_cast<double>(c) + tb;
                    int na = -1, nb = -1;
                    if (dist(pa, A.front()) <= eps) na = send_[2 * i], ua = 0;
                    else if (dist(pa, A.back()) <= eps) na = send_[2 * i + 1], ua = static_cast<double>(A.size() - 1);
                    if (dist(pb, B.front()) <= eps) nb = send_[2 * j], ub = 0;
                    else if (dist(pb, B.back()) <= eps) nb = send_[2 * j + 1], ub = static_cast<double>(B.size() - 1);
                    if (na >= 0 && na == nb) continue;
                    const uint16_t ra = MinUnion{part.begin()}.find(na >= 0 ? static_cast<uint16_t>(na) : send_[2 * i]);
                    const uint16_t rb = MinUnion{part.begin()}.find(nb >= 0 ? static_cast<uint16_t>(nb) : send_[2 * j]);
                    const bool connects = ra != rb;
                    if (!connects && optional >= optionalCap) continue;
                    uint16_t node;
                    if (na >= 0) node = static_cast<uint16_t>(na);
                    else if (nb >= 0) node = static_cast<uint16_t>(nb);
                    else {
                        if (part.size() >= nodeCap) continue;
                        node = static_cast<uint16_t>(part.size());
                        if (!part.push(b_, node) || !made.push(b_, Pt((pa.x + pb.x) * 0.5f, (pa.y + pb.y) * 0.5f))) return tooLarge();
                    }
                    if (na >= 0 && nb >= 0) {
                        // two ends: one node (B's end cut onto A's end node)
                        if (!cuts_.push(b_, Cut{j, node, static_cast<float>(ub)})) return tooLarge();
                    } else {
                        if (na < 0 && !cuts_.push(b_, Cut{i, node, static_cast<float>(ua)})) return tooLarge();
                        if (nb < 0 && !cuts_.push(b_, Cut{j, node, static_cast<float>(ub)})) return tooLarge();
                    }
                    const MinUnion u{part.begin()};
                    u.join(node, ra);
                    u.join(node, rb);
                    if (!connects) optional++;
                    contacts_++;
                }
            }
        }
    }
    // Parts that nearly touch (strokes traced from one line of the picture
    // that the tracer left apart, a hatch ending short of its outline, a
    // ray beside its sun) are joined across the gap at their closest points:
    // the line jumps the gap there (counted as blank paper, the shortest
    // bridge between the two) and goes on over the strokes, instead of a
    // bridge between two stroke ends or a way over the ink map's cells,
    // which strays from the strokes by up to a cell.
    // Passes of growing reach (o_.gap, then 1.5 times more up to
    // o_.gapReach): a part is joined to a near one first, and each pass
    // sweeps only the pairs of strokes still apart. Parts farther apart are
    // bridged by joins().
    const double reach = std::max(o_.gap, o_.gapReach);
    for (double near = o_.gap; o_.gap > eps; near = std::min(reach, near * 1.5)) {
        const double near2 = near * near;
        const int npad = static_cast<int>(std::ceil(near * kStrokeIrScale));
        {
            // one sweep: each pair of strokes of different parts it meets is joined at its closest points
            for (size_t oi = 0; oi < n_; oi++) {
                const uint16_t i = order[oi];
                bool loadedI = false;
                for (size_t oj = oi + 1; oj < n_; oj++) {
                    const uint16_t j = order[oj];
                    if (box[4 * j] > box[4 * i + 2] + npad) break;
                    if (box[4 * j + 1] > box[4 * i + 3] + npad || box[4 * j + 3] < box[4 * i + 1] - npad) continue;
                    const MinUnion u{part.begin()};
                    if (u.find(send_[2 * i]) == u.find(send_[2 * j])) continue;
                    if (cancelled(++checks)) return cancelledStatus();
                    if (!loadedI) {
                        if (!load(i, pts_)) return rd_.failed() ? readFailed() : tooLarge();
                        loadedI = true;
                    }
                    if (!load(j, other_)) return rd_.failed() ? readFailed() : tooLarge();
                    const Stroke& A = pts_;
                    const Stroke& B = other_;
                    double best = near2, bua = 0, bub = 0;
                    bool found = false;
                    for (size_t a = 0; a + 1 < A.size(); a++) {
                        const Pt &p0 = A[a], &p1 = A[a + 1];
                        for (size_t c = 0; c + 1 < B.size(); c++) {
                            const Pt &q0 = B[c], &q1 = B[c + 1];
                            if (std::max(q0.x, q1.x) < std::min(p0.x, p1.x) - near || std::min(q0.x, q1.x) > std::max(p0.x, p1.x) + near ||
                                std::max(q0.y, q1.y) < std::min(p0.y, p1.y) - near || std::min(q0.y, q1.y) > std::max(p0.y, p1.y) + near)
                                continue;
                            double sa, tb;
                            const double d2 = segmentDistance2(p0, p1, q0, q1, sa, tb);
                            if (d2 < best) {
                                best = d2;
                                bua = static_cast<double>(a) + sa;
                                bub = static_cast<double>(c) + tb;
                                found = true;
                            }
                        }
                    }
                    if (!found) continue;
                    // the two closest points become nodes (a stroke's end is its node), joined as one
                    const Pt pa = pointAt(A, bua), pb = pointAt(B, bub);
                    int na = -1, nb = -1;
                    if (dist(pa, A.front()) <= eps) na = send_[2 * i], bua = 0;
                    else if (dist(pa, A.back()) <= eps) na = send_[2 * i + 1], bua = static_cast<double>(A.size() - 1);
                    if (dist(pb, B.front()) <= eps) nb = send_[2 * j], bub = 0;
                    else if (dist(pb, B.back()) <= eps) nb = send_[2 * j + 1], bub = static_cast<double>(B.size() - 1);
                    uint16_t node;
                    if (na >= 0) node = static_cast<uint16_t>(na);
                    else if (nb >= 0) node = static_cast<uint16_t>(nb);
                    else {
                        if (part.size() >= nodeCap) continue;
                        node = static_cast<uint16_t>(part.size());
                        if (!part.push(b_, node) || !made.push(b_, Pt((pa.x + pb.x) * 0.5f, (pa.y + pb.y) * 0.5f))) return tooLarge();
                    }
                    if (na < 0 && !cuts_.push(b_, Cut{i, node, static_cast<float>(bua)})) return tooLarge();
                    if (nb < 0 && !cuts_.push(b_, Cut{j, node, static_cast<float>(bub)})) return tooLarge();
                    if (na >= 0 && nb >= 0 && !cuts_.push(b_, Cut{j, node, static_cast<float>(bub)})) return tooLarge();
                    const uint16_t ra = MinUnion{part.begin()}.find(send_[2 * i]), rb = MinUnion{part.begin()}.find(send_[2 * j]);
                    const MinUnion uu{part.begin()};
                    uu.join(node, ra);
                    uu.join(node, rb);
                    const double g = std::sqrt(best);
                    if (g > eps) {
                        // the jump across the gap: blank paper, counted
                        gaps_++;
                        bridges_++;
                        bridgeLength_ += g;
                        blank_ += g;
                    }
                    contacts_++;
                }
            }
        }
        if (near >= reach) break;
    }
    // The line's very start: the point of the strokes with the best way in
    // (o_.entryCost) is made a node, so a tile whose line is closed (an
    // outline) starts there instead of at a stroke's end.
    if (firstLine_ && o_.entryCost && part.size() < nodeCap) {
        double best = kInf;
        uint16_t bs = 0;
        size_t bi = 0;
        for (size_t k = 0; k < n_; k++) {
            if (!load(static_cast<uint16_t>(k), pts_)) return rd_.failed() ? readFailed() : tooLarge();
            for (size_t i = 0; i < pts_.size(); i++) {
                const double c = o_.entryCost(pts_[i]);
                if (c < best) {
                    best = c;
                    bs = static_cast<uint16_t>(k);
                    bi = i;
                }
            }
        }
        if (best < kInf && load(bs, pts_) && bi > 0 && bi + 1 < pts_.size() && dist(pts_[bi], pts_.front()) > 1.0f && dist(pts_[bi], pts_.back()) > 1.0f) {
            const uint16_t node = static_cast<uint16_t>(part.size());
            if (!part.push(b_, node) || !made.push(b_, pts_[bi]) || !cuts_.push(b_, Cut{bs, node, static_cast<float>(bi)})) return tooLarge();
        }
    }
    std::sort(cuts_.begin(), cuts_.end(), cutLess);
    return Status::Ok();
}

// The pieces: each stroke cut at its contacts. A cut at a stroke's end (two
// ends that touch) makes that end's node the cut's: the nodes are merged.
Status TileRouter::pieces() {
    // nodes merged where a cut lies on a stroke's end, or two cuts lie on one place
    Buf<uint16_t> same;
    if (!same.alloc(b_, N_)) return tooLarge();
    for (size_t i = 0; i < N_; i++) same[i] = static_cast<uint16_t>(i);
    MinUnion u{same.data()};
    size_t pieces = 0;
    for (size_t k = 0, c = 0; k < n_; k++) {
        const double end = static_cast<double>(snp_[k] - 1);
        double at = 0;
        uint16_t from = send_[2 * k];
        for (; c < cuts_.size() && cuts_[c].stroke == k; c++) {
            const Cut& q = cuts_[c];
            if (q.u <= 1e-6) {
                u.join(from, q.node);
                continue;
            }
            if (q.u >= end - 1e-6) {
                u.join(send_[2 * k + 1], q.node);
                continue;
            }
            if (q.u - at <= 1e-6) {
                u.join(from, q.node);
                continue;
            }
            pieces++;
            at = q.u;
            from = q.node;
        }
        pieces++;
    }
    // renumber the merged nodes by their smallest member
    Buf<uint16_t> to;
    if (!to.alloc(b_, N_)) return tooLarge();
    size_t N = 0;
    for (size_t i = 0; i < N_; i++) {
        const uint16_t r = u.find(static_cast<uint16_t>(i));
        to[i] = r == i ? static_cast<uint16_t>(N++) : to[r];
    }
    for (size_t i = 0; i < N_; i++)
        if (u.find(static_cast<uint16_t>(i)) == i) {
            px_[to[i]] = px_[i];
            py_[to[i]] = py_[i];
        }
    // pieces (room for the bridges, fewer than N)
    P_ = pieces;
    const size_t edgeRoom = P_ + N + 1;
    if (edgeRoom >= kNone) return tooLarge();
    if (!pk_.alloc(b_, P_) || !pu0_.alloc(b_, P_) || !pu1_.alloc(b_, P_) || !len_.alloc(b_, edgeRoom) || !ea_.alloc(b_, edgeRoom) || !eb_.alloc(b_, edgeRoom))
        return tooLarge();
    size_t e = 0;
    for (size_t k = 0, c = 0; k < n_; k++) {
        const double end = static_cast<double>(snp_[k] - 1);
        double at = 0;
        uint16_t from = to[send_[2 * k]];
        const bool cut = c < cuts_.size() && cuts_[c].stroke == k;
        if (cut && !load(static_cast<uint16_t>(k), pts_)) return rd_.failed() ? readFailed() : tooLarge();
        for (; c < cuts_.size() && cuts_[c].stroke == k; c++) {
            const Cut& q = cuts_[c];
            if (q.u <= 1e-6 || q.u >= end - 1e-6 || q.u - at <= 1e-6) continue;
            pk_[e] = static_cast<uint16_t>(k);
            pu0_[e] = static_cast<float>(at);
            pu1_[e] = q.u;
            len_[e] = static_cast<float>(lengthBetween(pts_, at, q.u));
            ea_[e] = from;
            eb_[e] = to[q.node];
            e++;
            at = q.u;
            from = to[q.node];
        }
        pk_[e] = static_cast<uint16_t>(k);
        pu0_[e] = static_cast<float>(at);
        pu1_[e] = static_cast<float>(end);
        len_[e] = at == 0 ? slen_[k] : static_cast<float>(lengthBetween(pts_, at, end));
        ea_[e] = from;
        eb_[e] = to[send_[2 * k + 1]];
        e++;
    }
    N_ = N;
    edges_ = P_;
    cuts_.release();
    send_.release();
    slen_.release();
    return Status::Ok();
}

Status TileRouter::components() {
    Buf<uint16_t> p;
    if (!p.alloc(b_, N_) || !comp_.alloc(b_, N_)) return tooLarge();
    for (size_t i = 0; i < N_; i++) p[i] = static_cast<uint16_t>(i);
    MinUnion u{p.data()};
    for (size_t e = 0; e < P_; e++) u.join(ea_[e], eb_[e]);
    size_t c = 0;
    for (size_t i = 0; i < N_; i++) {
        const uint16_t r = u.find(static_cast<uint16_t>(i));
        comp_[i] = r == i ? static_cast<uint16_t>(c++) : comp_[r];   // p[] is not changed here
    }
    ncomp_ = c;
    return Status::Ok();
}

// The parts that no ink connects in this tile are joined by the bridges that
// cross the least blank paper (a minimum spanning tree over each node's 12
// nearest, then the smallest group joined to its cheapest neighbour until one
// is left). A bridge goes over ink when ink outside the tile connects its ends
// (InkPath); only otherwise is it a straight line over blank paper.
Status TileRouter::joins() {
    if (!grid_.build(b_, px_.data(), py_.data(), N_, w_, h_)) return tooLarge();
    Buf<uint16_t> cuP;
    if (!cuP.alloc(b_, ncomp_)) return tooLarge();
    for (size_t i = 0; i < ncomp_; i++) cuP[i] = static_cast<uint16_t>(i);
    MinUnion cu{cuP.data()};
    Vec<uint32_t> found;   // joins (a << 16 | b)
    const int k = static_cast<int>(std::min<size_t>(12, N_));
    if (k > 1 && ncomp_ > 1) {
        struct Best {
            double c;
            uint16_t a, b;
        };
        Buf<Best> best;
        uint16_t nb[12];
        double nd[12];
        if (!best.alloc(b_, ncomp_)) return tooLarge();
        for (;;) {   // Borůvka: each part's cheapest candidate, round after round
            for (size_t i = 0; i < ncomp_; i++) best[i] = Best{kInf, kNone, kNone};
            for (size_t a = 0; a < N_; a++) {
                if (cancelled(a)) return cancelledStatus();
                const uint16_t ra = cu.find(comp_[a]);
                const int m = grid_.nearest(px_[a], py_[a], k, [](uint16_t) { return true; }, nb, nd);
                for (int j = 0; j < m; j++) {
                    const uint16_t bb = nb[j];
                    if (comp_[a] == comp_[bb]) continue;
                    const uint16_t rb = cu.find(comp_[bb]);
                    if (ra == rb) continue;
                    const double c = cost(static_cast<uint16_t>(a), bb);
                    const Best cand{c, static_cast<uint16_t>(a), bb};
                    auto less = [](const Best& x, const Best& y) {
                        return x.c != y.c ? x.c < y.c : (x.a != y.a ? x.a < y.a : x.b < y.b);
                    };
                    if (best[ra].a == kNone || less(cand, best[ra])) best[ra] = cand;
                    if (best[rb].a == kNone || less(cand, best[rb])) best[rb] = cand;
                }
            }
            bool any = false;
            for (size_t r = 0; r < ncomp_; r++) {
                if (best[r].a == kNone) continue;
                if (cu.join(comp_[best[r].a], comp_[best[r].b])) {
                    if (!found.push(b_, (static_cast<uint32_t>(best[r].a) << 16) | best[r].b)) return tooLarge();
                    any = true;
                }
            }
            if (!any) break;
        }
    }
    // groups still apart: the smallest (first on a tie) joined to its cheapest neighbour
    {
        Buf<uint16_t> next, gKey, gHead, gTail, gSize, gOrder;
        size_t groups = 0;
        if (!next.alloc(b_, N_) || !gKey.alloc(b_, ncomp_) || !gHead.alloc(b_, ncomp_) || !gTail.alloc(b_, ncomp_) ||
            !gSize.alloc(b_, ncomp_) || !gOrder.alloc(b_, ncomp_))
            return tooLarge();
        Buf<uint16_t> slotOf;   // group slot of a root
        if (!slotOf.alloc(b_, ncomp_)) return tooLarge();
        slotOf.fill(kNone);
        for (size_t a = 0; a < N_; a++) {
            const uint16_t r = cu.find(comp_[a]);
            uint16_t g = slotOf[r];
            if (g == kNone) {
                g = static_cast<uint16_t>(groups);
                slotOf[r] = g;
                gKey[g] = r;
                gHead[g] = gTail[g] = static_cast<uint16_t>(a);
                gSize[g] = 0;
                gOrder[groups] = g;
                groups++;
            } else {
                next[gTail[g]] = static_cast<uint16_t>(a);
                gTail[g] = static_cast<uint16_t>(a);
            }
            next[a] = kNone;
            gSize[g]++;
        }
        size_t live = groups;
        Buf<uint16_t> nb;
        Buf<double> nd;
        while (live > 1) {
            if (p_ && p_->cancelled()) return cancelledStatus();
            size_t pick = 0;
            for (size_t i = 1; i < live; i++)
                if (gSize[gOrder[i]] < gSize[gOrder[pick]]) pick = i;
            const uint16_t g = gOrder[pick];
            const uint16_t key = gKey[g];
            uint16_t ba = kNone, bb = kNone;
            double bc = kInf;
            for (size_t kk = 32;; kk *= 4) {
                const size_t kq = std::min(kk, N_);
                if (!nb.alloc(b_, kq) || !nd.alloc(b_, kq)) return tooLarge();
                for (uint16_t a = gHead[g]; a != kNone; a = next[a]) {
                    const int m = grid_.nearest(px_[a], py_[a], static_cast<int>(kq), [](uint16_t) { return true; }, nb.data(), nd.data());
                    for (int j = 0; j < m; j++) {
                        if (cu.find(comp_[nb[static_cast<size_t>(j)]]) == key) continue;
                        const double c = cost(a, nb[static_cast<size_t>(j)]);
                        if (ba == kNone || c < bc) {
                            bc = c;
                            ba = a;
                            bb = nb[static_cast<size_t>(j)];
                        }
                    }
                }
                if (ba != kNone || kq >= N_) break;
            }
            nb.release();
            nd.release();
            if (ba == kNone) break;
            if (!found.push(b_, (static_cast<uint32_t>(ba) << 16) | bb)) return tooLarge();
            const uint16_t gb = slotOf[cu.find(comp_[bb])];
            cu.join(key, gKey[gb]);
            next[gTail[g]] = gHead[gb];
            gTail[g] = gTail[gb];
            gSize[g] = static_cast<uint16_t>(gSize[g] + gSize[gb]);
            const uint16_t root = cu.find(key);
            slotOf[gKey[g]] = kNone;
            slotOf[gKey[gb]] = kNone;
            gKey[g] = root;
            slotOf[root] = g;
            size_t w = 0;
            for (size_t i = 0; i < live; i++)
                if (gOrder[i] != g && gOrder[i] != gb) gOrder[w++] = gOrder[i];
            gOrder[w++] = g;
            live = w;
        }
    }
    // the bridges, in the order of their cost; each over ink where ink connects its ends
    {
        Buf<double> c;
        Buf<uint16_t> ord;
        if (!c.alloc(b_, found.size()) || !ord.alloc(b_, found.size())) return tooLarge();
        for (size_t i = 0; i < found.size(); i++) {
            c[i] = cost(static_cast<uint16_t>(found[i] >> 16), static_cast<uint16_t>(found[i] & 0xFFFF));
            ord[i] = static_cast<uint16_t>(i);
        }
        std::sort(ord.data(), ord.data() + found.size(), [&](uint16_t x, uint16_t y) {
            if (c[x] != c[y]) return c[x] < c[y];
            return found[x] < found[y];
        });
        if (!bStart_.reserve(b_, found.size() + 1) || !bBlank_.reserve(b_, found.size() + 1)) return tooLarge();
        // the ink paths' memory: a tile that cannot have it is routed in parts, its bridges never made straight for want of it
        if (paths_ && !found.empty() && !paths_->open(b_)) return tooLarge();
        Vec<Pt> way;
        for (size_t i = 0; i < found.size(); i++) {
            const uint32_t f = found[ord[i]];
            const uint16_t a = static_cast<uint16_t>(f >> 16), b = static_cast<uint16_t>(f & 0xFFFF);
            const Pt pa(px_[a], py_[a]), pb(px_[b], py_[b]);
            if (!bStart_.push(b_, static_cast<uint32_t>(bPts_.size()))) return tooLarge();
            double L = dist(pa, pb);
            const double blank = blankLength(ink_, pa, pb);
            const bool overInk = blank > 0 && paths_ && paths_->find(pa, pb, way, b_);
            if (!bBlank_.push(b_, blank > 0 && !overInk ? 1 : 0)) return tooLarge();
            if (blank > 0 && !overInk) {
                bridges_++;
                bridgeLength_ += L;
            }
            if (overInk) {
                L = 0;
                Pt prev = pa;
                for (size_t q = 0; q < way.size(); q++) {
                    if (!bPts_.push(b_, way[q])) return tooLarge();
                    L += dist(prev, way[q]);
                    prev = way[q];
                }
                L += dist(prev, pb);
            }
            ea_[edges_] = a;
            eb_[edges_] = b;
            len_[edges_] = static_cast<float>(L);
            edges_++;
        }
        if (!bStart_.push(b_, static_cast<uint32_t>(bPts_.size()))) return tooLarge();
        way.release();
        if (paths_) paths_->close();
    }
    gEdges_ = edges_;
    return Status::Ok();
}

bool TileRouter::dijkstraAlloc() {
    // the graph: every piece and bridge, loops left out
    if (!gStart_.alloc(b_, N_ + 1)) return false;
    gStart_.fill(0);
    size_t m = 0;
    for (size_t e = 0; e < gEdges_; e++) {
        if (ea_[e] == eb_[e]) continue;
        gStart_[ea_[e] + 1u]++;
        gStart_[eb_[e] + 1u]++;
        m += 2;
    }
    for (size_t i = 0; i < N_; i++) gStart_[i + 1] += gStart_[i];
    if (!gAdj_.alloc(b_, m)) return false;
    {
        Buf<uint32_t> at;
        if (!at.alloc(b_, N_)) return false;
        for (size_t i = 0; i < N_; i++) at[i] = gStart_[i];
        for (size_t e = 0; e < gEdges_; e++) {
            if (ea_[e] == eb_[e]) continue;
            gAdj_[at[ea_[e]]++] = static_cast<uint16_t>(e);
            gAdj_[at[eb_[e]]++] = static_cast<uint16_t>(e);
        }
    }
    if (!dist_.alloc(b_, N_) || !pred_.alloc(b_, N_) || !heap_.alloc(b_, N_) || !where_.alloc(b_, N_) || !stamp_.alloc(b_, N_))
        return false;
    stamp_.fill(0);
    run_ = 0;
    return true;
}

void TileRouter::dijkstraStart(uint16_t s) {
    if (++run_ == 0) {
        stamp_.fill(0);
        run_ = 1;
    }
    heapN_ = 0;
    stamp_[s] = run_;
    dist_[s] = 0;
    pred_[s] = kNone;
    heap_[0] = s;
    where_[s] = 0;
    heapN_ = 1;
}

void TileRouter::heapUp(size_t i) {
    const uint16_t v = heap_[i];
    while (i > 0) {
        const size_t p = (i - 1) / 2;
        if (!heapBefore(v, heap_[p])) break;
        heap_[i] = heap_[p];
        where_[heap_[i]] = static_cast<uint16_t>(i);
        i = p;
    }
    heap_[i] = v;
    where_[v] = static_cast<uint16_t>(i);
}

void TileRouter::heapDown(size_t i) {
    const uint16_t v = heap_[i];
    for (;;) {
        size_t c = 2 * i + 1;
        if (c >= heapN_) break;
        if (c + 1 < heapN_ && heapBefore(heap_[c + 1], heap_[c])) c++;
        if (!heapBefore(heap_[c], v)) break;
        heap_[i] = heap_[c];
        where_[heap_[i]] = static_cast<uint16_t>(i);
        i = c;
    }
    heap_[i] = v;
    where_[v] = static_cast<uint16_t>(i);
}

// The next node settled (by distance, then index) within the limit, or kNone.
uint16_t TileRouter::dijkstraNext(double& d) {
    if (heapN_ == 0) return kNone;
    const uint16_t u = heap_[0];
    heapN_--;
    if (heapN_) {
        heap_[0] = heap_[heapN_];
        where_[heap_[0]] = 0;
        heapDown(0);
    }
    where_[u] = kSettled;
    d = dist_[u];
    for (uint32_t k = gStart_[u]; k < gStart_[u + 1u]; k++) {
        const uint16_t e = gAdj_[k];
        const uint16_t v = ea_[e] == u ? eb_[e] : ea_[e];
        const double nd = d + (static_cast<double>(edgeLen(e)) + 1e-6);
        if (nd > limit_) continue;
        if (stamp_[v] != run_) {
            stamp_[v] = run_;
            dist_[v] = nd;
            pred_[v] = u;
            heap_[heapN_] = v;
            where_[v] = static_cast<uint16_t>(heapN_);
            heapN_++;
            heapUp(heapN_ - 1);
        } else if (where_[v] != kSettled && nd < dist_[v]) {
            dist_[v] = nd;
            pred_[v] = u;
            heapUp(where_[v]);
        }
    }
    return u;
}

// Odd node a's candidates among the nodes to pair: its per_ nearest along the lines.
int TileRouter::candidates(uint16_t a, Cand* out) {
    int m = 0;
    const int k2 = static_cast<int>(std::min<size_t>(static_cast<size_t>(per_), todoN_ - 1));
    if (k2 >= 1) {
        dijkstraStart(a);
        double d;
        int got = 0;
        for (uint16_t v; got < k2 && (v = dijkstraNext(d)) != kNone;) {
            if (v == a || !inTodo_[v]) continue;
            out[m++] = Cand{kTimeWeight * d, a, v, 0, 0};
            got++;
        }
    }
    std::sort(out, out + m, candLess);
    for (int i = 0; i < m; i++) out[i].rank = static_cast<uint8_t>(i);
    return m;
}

// The odd nodes paired, each pair by going back along the lines (a retrace),
// cheapest first: first within o_.reach, then however far; the pair left open.
Status TileRouter::pairs(const Pt* entry) {
    if (!deg_.alloc(b_, N_)) return tooLarge();
    deg_.fill(0);
    for (size_t e = 0; e < edges_; e++) {
        deg_[ea_[e]]++;
        deg_[eb_[e]]++;
    }
    Buf<uint16_t> todo;
    size_t odd = 0;
    for (size_t i = 0; i < N_; i++) odd += deg_[i] & 1;
    if (!todo.alloc(b_, odd) || !matched_.alloc(b_, N_) || !inTodo_.alloc(b_, N_)) return tooLarge();
    matched_.fill(kNone);
    inTodo_.fill(0);
    size_t t = 0;
    for (size_t i = 0; i < N_; i++)
        if (deg_[i] & 1) todo[t++] = static_cast<uint16_t>(i);
    todoN_ = t;
    per_ = clampT(o_.candidates, 1, 8);
    if (!dijkstraAlloc()) return tooLarge();
    if (!pairs_.reserve(b_, odd / 2 + 1)) return tooLarge();
    auto match = [&](const Cand& c) {
        matched_[c.a] = c.b;
        matched_[c.b] = c.a;
        return pairs_.push(b_, Pair{c.c, std::min(c.a, c.b), std::max(c.a, c.b), c.kind});
    };
    {
        Buf<Cand> heap;
        Cand list[16];
        if (!heap.alloc(b_, std::max<size_t>(1, odd))) return tooLarge();
        auto after = [](const Cand& x, const Cand& y) { return candLess(y, x); };
        // rounds within the reach, then rounds without a limit until every odd node is paired
        // (the graph is connected: its parts are joined)
        limit_ = o_.reach;
        for (int round = 0; todoN_ >= 2; round++) {
            if (p_ && p_->cancelled()) return cancelledStatus();
            if (round == 6) limit_ = kInf;
            for (size_t i = 0; i < todoN_; i++) inTodo_[todo[i]] = 1;
            size_t hn = 0;
            for (size_t i = 0; i < todoN_; i++) {
                if (cancelled(i)) return cancelledStatus();
                if (candidates(todo[i], list) > 0) heap[hn++] = list[0];
            }
            std::make_heap(heap.data(), heap.data() + hn, after);
            size_t pops = 0;
            while (hn) {
                if (cancelled(++pops)) return cancelledStatus();
                std::pop_heap(heap.data(), heap.data() + hn, after);
                const Cand c = heap[--hn];
                if (matched_[c.a] != kNone) continue;
                if (matched_[c.b] != kNone) {
                    const int m = candidates(c.a, list);
                    if (c.rank + 1 < m) {
                        heap[hn++] = list[c.rank + 1];
                        std::push_heap(heap.data(), heap.data() + hn, after);
                    }
                    continue;
                }
                if (!match(c)) return tooLarge();
            }
            for (size_t i = 0; i < todoN_; i++) inTodo_[todo[i]] = 0;
            size_t r = 0;
            for (size_t i = 0; i < todoN_; i++)
                if (matched_[todo[i]] == kNone) todo[r++] = todo[i];
            if (r == todoN_) {
                if (limit_ == kInf) return Status(ErrorCode::InvalidState, "The route could not pair the ends of a part along its lines");
                limit_ = kInf;
            }
            todoN_ = r;
        }
    }
    inTodo_.release();
    todo.release();
    // most expensive first; the first is left open (for a later tile: the cheapest way in)
    std::sort(pairs_.begin(), pairs_.end(), [](const Pair& x, const Pair& y) { return pairLess(y, x); });
    if (entry && !pairs_.empty()) {
        size_t bestK = 0;
        double bestC = kInf;
        bool have = false;
        for (size_t kk = 0; kk < std::min<size_t>(64, pairs_.size()); kk++) {
            for (const uint16_t nd : {pairs_[kk].a, pairs_[kk].b}) {
                const Pt pn(px_[nd], py_[nd]);
                const double c = kPaperWeight * blankLength(ink_, *entry, pn) + kTimeWeight * dist(*entry, pn) - pairs_[kk].c;
                if (!have || c < bestC) {
                    have = true;
                    bestC = c;
                    bestK = kk;
                }
            }
        }
        std::rotate(pairs_.begin(), pairs_.begin() + bestK, pairs_.begin() + bestK + 1);
    }
    base_ = edges_;
    return Status::Ok();
}

// The retraced pairs: the way along the lines drawn again, edge by edge.
Status TileRouter::retrace() {
    limit_ = kInf;
    for (size_t i = 1; i < pairs_.size(); i++) {
        if (cancelled(i)) return cancelledStatus();
        const Pair& q = pairs_[i];
        dijkstraStart(q.a);
        double d;
        bool reached = false;
        for (uint16_t v; (v = dijkstraNext(d)) != kNone;)
            if (v == q.b) {
                reached = true;
                break;
            }
        if (!reached) return Status(ErrorCode::InvalidState, "The route found no way back along the lines");
        for (uint16_t cur = q.b; cur != q.a;) {
            const uint16_t prv = pred_[cur];
            if (prv == kNone) break;
            // the shortest edge between them (the first of equal ones)
            uint16_t be = kNone;
            float bl = 0;
            for (uint32_t k = gStart_[cur]; k < gStart_[cur + 1u]; k++) {
                const uint16_t e = gAdj_[k];
                if ((ea_[e] == prv && eb_[e] == cur) || (ea_[e] == cur && eb_[e] == prv)) {
                    const float L = edgeLen(e);
                    if (be == kNone || L < bl || (L == bl && e < be)) {
                        be = e;
                        bl = L;
                    }
                }
            }
            if (be == kNone || !copy_.push(b_, be)) return be == kNone ? Status(ErrorCode::InvalidState, "The route lost an edge of a retrace") : tooLarge();
            retraced_ += bl;
            cur = prv;
        }
    }
    return Status::Ok();
}

// The points of edge e after its first, in the walk's direction.
bool TileRouter::emitEdge(size_t e, bool forward, const std::function<bool(const Pt&)>& put) {
    const size_t orig = e < base_ ? e : copy_[e - base_];
    const uint16_t a = ea_[orig], b = eb_[orig];
    if (orig < P_) {
        if (!load(pk_[orig], pts_)) return false;
        const double u0 = pu0_[orig], u1 = pu1_[orig];
        const size_t i0 = static_cast<size_t>(u0) + 1, i1 = static_cast<size_t>(std::ceil(u1));   // inner points [i0, i1)
        if (forward) {
            if (!put(pointAt(pts_, u0))) return false;
            for (size_t k = i0; k < i1 && k < pts_.size(); k++)
                if (!put(pts_[k])) return false;
            return put(pointAt(pts_, u1));
        }
        if (!put(pointAt(pts_, u1))) return false;
        for (size_t k = std::min(i1, pts_.size()); k-- > i0;)
            if (!put(pts_[k])) return false;
        return put(pointAt(pts_, u0));
    }
    // a bridge: its inner points (over ink), then its far end
    const size_t k = orig - P_;
    const uint32_t s0 = bStart_[k], s1 = bStart_[k + 1];
    const Pt pa(px_[a], py_[a]), pb(px_[b], py_[b]);
    Pt prev = forward ? pa : pb;
    const bool first = e < base_;   // drawn the first time: marked as ink
    const bool straight = bBlank_[k] != 0;   // a bridge over blank paper, counted
    auto step = [&](const Pt& q) {
        if (first) {
            if (straight) blank_ += blankLength(ink_, prev, q);
            markInk(ink_, prev, q);
        }
        prev = q;
        return put(q);
    };
    if (!put(prev)) return false;
    if (forward) {
        for (uint32_t q = s0; q < s1; q++)
            if (!step(bPts_[q])) return false;
        return step(pb);
    }
    for (uint32_t q = s1; q-- > s0;)
        if (!step(bPts_[q])) return false;
    return step(pa);
}

// The Euler walk (Hierholzer, from the open end nearer the way in or the
// border) and the line; the way in from the line before goes over ink where
// ink connects it.
Status TileRouter::walk(const Pt* entry, const std::function<bool(const Pt&)>& emit) {
    // what the walk does not need goes first
    gStart_.release();
    gAdj_.release();
    dist_.release();
    pred_.release();
    heap_.release();
    where_.release();
    stamp_.release();
    matched_.release();
    grid_.release();
    comp_.release();
    const size_t E = edges_ + copy_.size();
    if (E >= kNone) return tooLarge();
    // start
    uint16_t start = 0;
    auto border = [&](uint16_t v) {
        if (o_.entryCost) return o_.entryCost(Pt(px_[v], py_[v]));
        return std::min(std::min(static_cast<double>(px_[v]), static_cast<double>(py_[v])),
                        std::min(w_ - static_cast<double>(px_[v]), h_ - static_cast<double>(py_[v])));
    };
    if (!pairs_.empty()) {
        const uint16_t a = pairs_[0].a, b = pairs_[0].b;
        double da, db;
        if (entry) {
            da = std::hypot(static_cast<double>(px_[a]) - entry->x, static_cast<double>(py_[a]) - entry->y);
            db = std::hypot(static_cast<double>(px_[b]) - entry->x, static_cast<double>(py_[b]) - entry->y);
        } else {
            da = border(a);
            db = border(b);
        }
        start = da <= db ? a : b;
    } else {
        double best = kInf;
        for (size_t v = 0; v < N_; v++) {
            const double d = entry ? std::hypot(static_cast<double>(px_[v]) - entry->x, static_cast<double>(py_[v]) - entry->y)
                                   : border(static_cast<uint16_t>(v));
            if (d < best) {
                best = d;
                start = static_cast<uint16_t>(v);
            }
        }
    }
    pairs_.release();
    deg_.release();
    // the way in from where the line stands: over ink where ink connects them, else a bridge
    const Pt startPt(px_[start], py_[start]);
    Vec<Pt> way;
    bool wayBridge = false;
    if (entry) {
        const double blank = blankLength(ink_, *entry, startPt);
        if (blank > 0 && paths_) {
            if (!paths_->open(b_)) return tooLarge();
            if (!paths_->find(*entry, startPt, way, b_)) wayBridge = true;
            paths_->close();
        } else if (blank > 0) {
            wayBridge = true;
        }
        if (wayBridge) {
            way.clear();
            bridges_++;
            bridgeLength_ += dist(*entry, startPt);
        }
    }
    // adjacency of every edge, in edge order
    Buf<uint32_t> aStart, ptr;
    Buf<uint16_t> adj;
    Buf<uint32_t> steps;   // the stack from the front, the walk from the back: (node << 16 | edge)
    Buf<uint8_t> used;
    if (!aStart.alloc(b_, N_ + 1) || !ptr.alloc(b_, N_)) return tooLarge();
    aStart.fill(0);
    size_t m = 0;
    for (size_t e = 0; e < E; e++) {
        const uint16_t a = endA(e), b = endB(e);
        aStart[a + 1u]++;
        m++;
        if (b != a) {
            aStart[b + 1u]++;
            m++;
        }
    }
    for (size_t i = 0; i < N_; i++) aStart[i + 1] += aStart[i];
    if (!adj.alloc(b_, m) || !steps.alloc(b_, E + 1) || !used.alloc(b_, E / 8 + 1)) return tooLarge();
    for (size_t i = 0; i < N_; i++) ptr[i] = aStart[i];
    for (size_t e = 0; e < E; e++) {
        const uint16_t a = endA(e), b = endB(e);
        adj[ptr[a]++] = static_cast<uint16_t>(e);
        if (b != a) adj[ptr[b]++] = static_cast<uint16_t>(e);
    }
    for (size_t i = 0; i < N_; i++) ptr[i] = aStart[i];
    used.fill(0);
    // the points of the longest stroke fit without growing while the line is written
    try {
        pts_.reserve(maxPoints_);
    } catch (const std::bad_alloc&) {
        return tooLarge();
    }
    if (!trackPts()) return tooLarge();
    size_t sp = 0, wp = E + 1;   // stack steps[0..sp), walk steps[wp..E]
    steps[sp++] = (static_cast<uint32_t>(start) << 16) | kNone;
    size_t it = 0;
    while (sp) {
        if (cancelled(++it)) return cancelledStatus();
        const uint16_t v = static_cast<uint16_t>(steps[sp - 1] >> 16);
        while (ptr[v] < aStart[v + 1u] && (used[adj[ptr[v]] >> 3] & (1u << (adj[ptr[v]] & 7)))) ptr[v]++;
        if (ptr[v] == aStart[v + 1u]) {
            steps[--wp] = steps[--sp];
        } else {
            const uint16_t e = adj[ptr[v]];
            used[e >> 3] = static_cast<uint8_t>(used[e >> 3] | (1u << (e & 7)));
            const uint16_t a = endA(e), b = endB(e);
            steps[sp++] = (static_cast<uint32_t>(a == v ? b : a) << 16) | e;
        }
    }
    adj.release();
    ptr.release();
    aStart.release();
    used.release();
    if (!cache_.isOpen()) openCache(n_);   // given back to a stage before: the walk reads each stroke once more
    // the line: the way in, the start, then each edge's points in the walk's direction
    // (consecutive points closer than 1e-4 are one)
    Pt prevPt;
    bool havePrev = false;
    auto put = [&](const Pt& q) {
        const bool keep = !havePrev || std::fabs(q.x - prevPt.x) > 1e-4f || std::fabs(q.y - prevPt.y) > 1e-4f;
        prevPt = q;
        havePrev = true;
        return !keep || emit(q);
    };
    if (entry) {
        Pt prev = *entry;
        auto step = [&](const Pt& q) {
            if (wayBridge) blank_ += blankLength(ink_, prev, q);   // over ink (the way's cells) is not counted
            markInk(ink_, prev, q);
            prev = q;
            return put(q);
        };
        for (size_t q = 0; q < way.size(); q++)
            if (!step(way[q])) return Status(ErrorCode::IoError, "The route could not be written");
        if (!step(startPt)) return Status(ErrorCode::IoError, "The route could not be written");
    } else if (!put(startPt)) {
        return Status(ErrorCode::IoError, "The route could not be written");
    }
    way.release();
    uint16_t prev = start;
    for (size_t i = wp + 1; i <= E; i++) {
        const uint16_t v = static_cast<uint16_t>(steps[i] >> 16), e = static_cast<uint16_t>(steps[i] & 0xFFFF);
        const bool forward = endA(e) == prev;
        if (!emitEdge(e, forward, put)) return rd_.failed() ? readFailed() : Status(ErrorCode::IoError, "The route could not be written");
        prev = v;
        if (cancelled(i)) return cancelledStatus();
    }
    return Status::Ok();
}

// ---- the line written to the ordered store ----------------------------------------------------

class LineWriter {
public:
    LineWriter(const std::function<bool(const Stroke&)>& out, LineRouteStats& st) : out_(out), st_(st) {}
    void frame(int w, int h, float ox, float oy) {
        w_ = static_cast<float>(w);
        h_ = static_cast<float>(h);
        ox_ = ox;
        oy_ = oy;
    }
    bool init(Budget& b) {
        if (!b.take((kRecordPoints + 1) * sizeof(Pt) + 16)) return false;
        try {
            rec_.reserve(kRecordPoints + 1);
        } catch (const std::bad_alloc&) {
            return false;
        }
        return true;
    }
    // A point of the line, kept in the frame (a hatch run may end a quarter
    // pixel beyond it).
    bool add(const Pt& q) {
        const Pt p(clampT(q.x, 0.0f, w_), clampT(q.y, 0.0f, h_));
        if (rec_.size() == kRecordPoints) {
            if (!flush()) return false;
            rec_.push_back(last_);
        }
        if (any_) st_.length += std::hypot(static_cast<double>(p.x) - last_.x, static_cast<double>(p.y) - last_.y);
        rec_.push_back(p);
        last_ = p;
        any_ = true;
        st_.points++;
        return true;
    }
    bool finish() { return rec_.empty() || flush(); }
    bool any() const { return any_; }
    const Pt& last() const { return last_; }

private:
    const std::function<bool(const Stroke&)>& out_;
    // A record goes out in the larger frame (the offset); the route goes on in its own.
    bool flush() {
        for (Pt& p : rec_) {
            p.x += ox_;
            p.y += oy_;
        }
        const bool ok = out_(rec_);
        rec_.clear();
        return ok;
    }

    LineRouteStats& st_;
    Stroke rec_;
    Pt last_;
    float w_ = 0, h_ = 0, ox_ = 0, oy_ = 0;
    bool any_ = false;
};

// A stroke read for a moment (its points on the heap, as the tiles' are),
// the vector's capacity charged to the budget.
class ChargedStroke {
public:
    explicit ChargedStroke(Budget& b) : b_(b) {}
    ~ChargedStroke() { b_.give(charged_); }
    ChargedStroke(const ChargedStroke&) = delete;
    ChargedStroke& operator=(const ChargedStroke&) = delete;
    // Room for n points, charged before it is taken.
    bool reserve(size_t n) {
        const size_t want = n * sizeof(Pt);
        if (want <= charged_) return true;
        if (!b_.take(want - charged_)) return false;
        charged_ = want;
        try {
            k.reserve(n);
        } catch (const std::bad_alloc&) {
            return false;
        }
        return true;
    }
    // What the vector has grown to since, charged after the fact (false: over the budget).
    bool track() {
        const size_t cap = k.capacity() * sizeof(Pt);
        if (cap <= charged_) return true;
        if (!b_.take(cap - charged_)) return false;
        charged_ = cap;
        return true;
    }
    Stroke k;

private:
    Budget& b_;
    size_t charged_ = 0;
};

// The route's ink map made again from the strokes: one bit per cell of the
// map's cell (o.inkCell pixels for a map not made yet, its memory then taken
// from the budget), every segment of every stroke marked.
Status markStrokes(StrokeStore::Reader& rd, int w, int h, InkMap& ink, const LineRouteOptions& o, Budget& budget, Progress* p) {
    const int cell = ink.width() > 0 ? ink.cell() : std::max(1, o.inkCell);
    const bool own = ink.width() <= 0;
    if (own && !budget.take(BitImage::bytesFor((w + cell - 1) / cell, (h + cell - 1) / cell) + 16)) return tooLarge();
    if (!ink.create(w, h, cell)) return tooLarge();
    rd.rewind();
    ChargedStroke cs(budget);
    Stroke& k = cs.k;
    StrokeInfo info;
    size_t i = 0;
    while (rd.nextInfo(info)) {
        if (p && (++i & 255) == 0 && p->cancelled()) return cancelledStatus();
        if (!cs.reserve(info.count)) return tooLarge();
        if (!rd.load(info, k)) break;
        if (k.size() == 1) markInk(ink, k[0], k[0]);
        for (size_t q = 1; q < k.size(); q++) markInk(ink, k[q - 1], k[q]);
    }
    if (rd.failed()) return readFailed();
    return Status::Ok();
}

// The cells an ink path's window may have (three bytes each while it is
// open): a twenty-fourth of the route's memory, within o.pathCells.
size_t pathCells(const LineRouteOptions& o) {
    return clampT<size_t>(o.memoryBytes / 24, 256, static_cast<size_t>(std::max(256, o.pathCells)));
}

// ---- the tiles ---------------------------------------------------------------------------------

struct Leaf {
    int16_t x0, y0, x1, y1;   // box of the midpoints, 1/16 pixel, [x0, x1) x [y0, y1)
    int16_t cx, cy;           // centre of its strokes (from the grid), 1/16 pixel
    uint32_t count;
};

struct Region {
    int16_t x0, y0, x1, y1;
};

bool inside(const Leaf& l, int mx, int my) { return mx >= l.x0 && mx < l.x1 && my >= l.y0 && my < l.y1; }
bool inside(const Region& r, int mx, int my) { return mx >= r.x0 && mx < r.x1 && my >= r.y0 && my < r.y1; }

// A stroke's midpoint in 1/16 pixel, kept in the frame (a hatch run may end
// a quarter pixel beyond it).
void midOf(const StrokeInfo& s, int w, int h, int& mx, int& my) {
    mx = clampT(eighths(s.first.x) + eighths(s.last.x), 0, 16 * w);
    my = clampT(eighths(s.first.y) + eighths(s.last.y), 0, 16 * h);
}

// A list of tiles (or of the regions that hold them) and which are routed.
struct TileList {
    Vec<Leaf> leaves;
    Buf<uint8_t> visited;   // a bit per leaf
    bool done(size_t i) const { return (visited[i >> 3] >> (i & 7)) & 1u; }
    void mark(size_t i) { visited[i >> 3] = static_cast<uint8_t>(visited[i >> 3] | (1u << (i & 7))); }
    void release() {
        leaves.release();
        visited.release();
    }
};

class Router {
public:
    Router(const StrokeStore& in, InkMap& ink, const LineRouteOptions& o, const std::function<bool(const Stroke&)>& out, LineRouteStats& st, Progress* p)
        : in_(in), ink_(ink), o_(o), budget_(o.memoryBytes), st_(st), p_(p), writer_(out, st), paths_(ink, pathCells(o)) {}
    Status run();

private:
    struct Grid {   // a counting grid over a region
        Region r;
        int gx, gy, cw, ch;
        size_t base;   // first count
    };
    Status split(const Region& root, uint32_t n, int cap, TileList& out);
    Status splitCells(const Grid& g, const uint32_t* counts, int c0, int c1, int r0, int r1, uint32_t n, int cap, Vec<Leaf>& out,
                      Vec<Region>& refine);
    bool addLeaf(const Grid& g, const uint32_t* counts, int c0, int c1, int r0, int r1, uint32_t n, Vec<Leaf>& out);
    size_t nearest(const TileList& list) const;
    Status routeTile(TileList& list, size_t t);
    Status gather(TileList& list, size_t t);
    Status routePart(size_t start, size_t n);
    Status routeOnce(uint32_t* off, size_t n, bool& outOfMemory);
    size_t halve(size_t start, size_t n);
    void pass() {
        st_.passes++;
        rd_.rewind();
    }

    const StrokeStore& in_;
    InkMap& ink_;
    const LineRouteOptions& o_;
    Budget budget_;
    LineRouteStats& st_;
    Progress* p_;
    LineWriter writer_;
    InkPath paths_;
    StrokeStore::Reader rd_;
    int w_ = 0, h_ = 0;
    int gridCells_ = kGridCells;
    double cx_ = 0, cy_ = 0;   // where the line stands (the corner before it starts)
    uint32_t curDone_ = 0;     // strokes of the current tile routed
    uint64_t routed_ = 0;      // strokes routed (gathered) in all
    // the gathered strokes of a batch of tiles
    struct Slice {
        uint32_t tile, start, count;
    };
    Vec<Slice> batch_;
    const TileList* batchList_ = nullptr;
    Buf<uint32_t> gathered_;
    size_t tooMany_ = static_cast<size_t>(-1);   // the fewest strokes of a part that did not fit
    Buf<uint16_t> gatheredMid_;   // per gathered stroke: its ends' midpoint (x, y; 1/16 pixel), to halve a part without reading it
    size_t gatherCap_ = 0;
};

// The tiles are found in two levels when there are many: regions (as many
// as an eighth of the memory holds as a list) visited nearest first, and in
// each region its tiles, nearest first. With few strokes a region is a tile.
Status Router::run() {
    Status s = in_.open(rd_);
    if (!s.ok()) return s;
    w_ = o_.frameWidth > 0 ? o_.frameWidth : in_.frameWidth();
    h_ = o_.frameHeight > 0 ? o_.frameHeight : in_.frameHeight();
    if (w_ <= 0 || h_ <= 0 || w_ > 2000 || h_ > 2000) return makeError(ErrorCode::InvalidArgument, "The strokes have no working frame");
    writer_.frame(w_, h_, o_.offsetX, o_.offsetY);
    if (!writer_.init(budget_)) return tooLarge();
    if (in_.empty()) return Status::Ok();
    // where the ink is: every stroke (the joins are added as they are drawn)
    if (!o_.inkGiven && !(s = markStrokes(rd_, w_, h_, ink_, o_, budget_, p_)).ok()) return s;
    if (o_.inkGiven && ink_.width() <= 0) return makeError(ErrorCode::InvalidArgument, "The route was given no ink map");
    if (o_.entry) {
        cx_ = o_.entry->x;
        cy_ = o_.entry->y;
    }
    st_.passes++;

    // counting grids: a sixteenth of the memory (64 to 1024 cells)
    gridCells_ = static_cast<int>(std::min<size_t>(kGridCells, std::max<size_t>(64, o_.memoryBytes / 16 / sizeof(uint32_t))));
    const uint32_t all = in_.count();
    const size_t regionsMax = clampT<size_t>(o_.memoryBytes / 8 / sizeof(Leaf), 8, 4096);
    const uint64_t byRegions = (4ull * all + regionsMax - 1) / regionsMax;
    const int regionCap = static_cast<int>(std::min<uint64_t>(0x7FFFFFFF, std::max<uint64_t>(static_cast<uint64_t>(o_.tileCap), byRegions)));
    const Region root{0, 0, static_cast<int16_t>(16 * w_ + 1), static_cast<int16_t>(16 * h_ + 1)};
    TileList regions;
    if (!(s = split(root, all, regionCap, regions)).ok()) return s;
    // the gathering buffer: a part's strokes at least, an eighth of the memory if more
    const size_t part = std::min<size_t>(kMaxPartStrokes, std::max<size_t>(1, static_cast<size_t>(o_.tileCap) / 2));
    gatherCap_ = std::max(part, std::min<size_t>(kMaxPartStrokes, o_.memoryBytes / 8 / (sizeof(uint32_t) + 2 * sizeof(uint16_t))));
    if (!gathered_.alloc(budget_, gatherCap_) || !gatheredMid_.alloc(budget_, 2 * gatherCap_)) return tooLarge();
    for (size_t r; (r = nearest(regions)) < regions.leaves.size();) {
        const Leaf reg = regions.leaves[r];
        if (2ull * reg.count <= static_cast<uint64_t>(o_.tileCap)) {
            if (!(s = routeTile(regions, r)).ok()) return s;
        } else {
            batch_.clear();
            batchList_ = nullptr;
            TileList tiles;
            if (!(s = split(Region{reg.x0, reg.y0, reg.x1, reg.y1}, reg.count, o_.tileCap, tiles)).ok()) return s;
            for (size_t t; (t = nearest(tiles)) < tiles.leaves.size();)
                if (!(s = routeTile(tiles, t)).ok()) return s;
            batch_.clear();
            batchList_ = nullptr;
        }
        regions.mark(r);
    }
    if (!writer_.finish()) return Status(ErrorCode::IoError, "The route could not be written");
    st_.peakBytes = budget_.peak();
    return Status::Ok();
}

// The tile not yet routed whose centre is nearest where the line stands.
size_t Router::nearest(const TileList& list) const {
    size_t t = list.leaves.size();
    double best = kInf;
    for (size_t i = 0; i < list.leaves.size(); i++) {
        if (list.done(i)) continue;
        const double d = std::hypot(list.leaves[i].cx / 16.0 - cx_, list.leaves[i].cy / 16.0 - cy_);
        if (d < best) {
            best = d;
            t = i;
        }
    }
    return t;
}

// A tile's strokes, gathered, routed in parts of what the buffer holds.
Status Router::routeTile(TileList& list, size_t t) {
    Status s;
    st_.tiles++;
    curDone_ = 0;
    while (curDone_ < list.leaves[t].count) {
        size_t sl = batch_.size();
        if (batchList_ == &list)
            for (size_t i = 0; i < batch_.size(); i++)
                if (batch_[i].tile == t && batch_[i].count) sl = i;
        if (sl == batch_.size()) {
            if (!(s = gather(list, t)).ok()) return s;
            sl = 0;
        }
        Slice& slice = batch_[sl];
        if (slice.count == 0) return Status(ErrorCode::InvalidState, "The route lost strokes of a tile");
        if (!(s = routePart(slice.start, slice.count)).ok()) return s;
        curDone_ += slice.count;
        routed_ += slice.count;
        if (p_) p_->set(static_cast<int>(routed_ * 100 / std::max<uint64_t>(in_.count(), 1)));
        slice.count = 0;
        if (p_ && p_->cancelled()) return cancelledStatus();
    }
    list.mark(t);
    if (writer_.any()) {
        cx_ = writer_.last().x;
        cy_ = writer_.last().y;
    }
    return Status::Ok();
}

// Tiles: a region counted on a grid (one pass over the heads for up to 16
// regions), split at the median cell of the longer side until a part holds
// at most `cap` ends; a single cell holding more is counted again on a
// finer grid.
Status Router::split(const Region& root, uint32_t all, int cap, TileList& out) {
    out.release();
    if (2ull * all <= static_cast<uint64_t>(cap) || all <= 1) {
        const Leaf one{root.x0, root.y0, root.x1, root.y1, static_cast<int16_t>((root.x0 + root.x1) / 2), static_cast<int16_t>((root.y0 + root.y1) / 2), all};
        if (!out.leaves.push(budget_, one)) return tooLarge();
    } else {
        Vec<Region> pending, refine;
        if (!pending.push(budget_, root)) return tooLarge();
        while (!pending.empty()) {
            if (p_ && p_->cancelled()) return cancelledStatus();
            const size_t nb = std::min(pending.size(), std::min(kBatchRegions, static_cast<size_t>(gridCells_ / 16)));
            const int cellsEach = gridCells_ / static_cast<int>(nb);
            Grid grids[kBatchRegions];
            size_t cells = 0;
            for (size_t i = 0; i < nb; i++) {
                Grid& g = grids[i];
                g.r = pending[pending.size() - nb + i];
                const int rw = g.r.x1 - g.r.x0, rh = g.r.y1 - g.r.y0;
                const int gx = clampT(static_cast<int>(std::lround(std::sqrt(static_cast<double>(cellsEach) * rw / rh))), 1, std::min(rw, cellsEach));
                const int gy = clampT(cellsEach / gx, 1, rh);
                g.cw = (rw + gx - 1) / gx;
                g.ch = (rh + gy - 1) / gy;
                g.gx = (rw + g.cw - 1) / g.cw;
                g.gy = (rh + g.ch - 1) / g.ch;
                g.base = cells;
                cells += static_cast<size_t>(g.gx) * static_cast<size_t>(g.gy);
            }
            pending.resize(pending.size() - nb);
            Buf<uint32_t> counts;
            if (!counts.alloc(budget_, cells)) return tooLarge();
            counts.fill(0);
            pass();
            StrokeInfo si;
            size_t k = 0;
            while (rd_.nextInfo(si)) {
                if (p_ && (++k & 1023) == 0 && p_->cancelled()) return cancelledStatus();
                int mx, my;
                midOf(si, w_, h_, mx, my);
                for (size_t i = 0; i < nb; i++) {
                    const Grid& g = grids[i];
                    if (!inside(g.r, mx, my)) continue;
                    counts[g.base + static_cast<size_t>((my - g.r.y0) / g.ch) * static_cast<size_t>(g.gx) + static_cast<size_t>((mx - g.r.x0) / g.cw)]++;
                    break;
                }
            }
            if (rd_.failed()) return readFailed();
            refine.clear();
            for (size_t i = 0; i < nb; i++) {
                const Grid& g = grids[i];
                uint32_t n = 0;
                for (size_t c = 0; c < static_cast<size_t>(g.gx * g.gy); c++) n += counts[g.base + c];
                if (n == 0) continue;
                Status s = splitCells(g, counts.data() + g.base, 0, g.gx, 0, g.gy, n, cap, out.leaves, refine);
                if (!s.ok()) return s;
            }
            counts.release();
            for (size_t i = 0; i < refine.size(); i++)
                if (!pending.push(budget_, refine[i])) return tooLarge();
        }
    }
    if (!out.visited.alloc(budget_, out.leaves.size() / 8 + 1)) return tooLarge();
    out.visited.fill(0);
    return Status::Ok();
}

bool Router::addLeaf(const Grid& g, const uint32_t* counts, int c0, int c1, int r0, int r1, uint32_t n, Vec<Leaf>& out) {
    if (n == 0) return true;
    double sx = 0, sy = 0;
    for (int r = r0; r < r1; r++)
        for (int c = c0; c < c1; c++) {
            const uint32_t k = counts[static_cast<size_t>(r * g.gx + c)];
            if (!k) continue;
            const double x = std::min<double>(g.r.x0 + (c + 0.5) * g.cw, g.r.x1);
            const double y = std::min<double>(g.r.y0 + (r + 0.5) * g.ch, g.r.y1);
            sx += k * x;
            sy += k * y;
        }
    Leaf l;
    l.x0 = static_cast<int16_t>(g.r.x0 + c0 * g.cw);
    l.y0 = static_cast<int16_t>(g.r.y0 + r0 * g.ch);
    l.x1 = static_cast<int16_t>(std::min(g.r.x0 + c1 * g.cw, static_cast<int>(g.r.x1)));
    l.y1 = static_cast<int16_t>(std::min(g.r.y0 + r1 * g.ch, static_cast<int>(g.r.y1)));
    l.cx = static_cast<int16_t>(std::lround(sx / n));
    l.cy = static_cast<int16_t>(std::lround(sy / n));
    l.count = n;
    return out.push(budget_, l);
}

Status Router::splitCells(const Grid& g, const uint32_t* counts, int c0, int c1, int r0, int r1, uint32_t n, int cap, Vec<Leaf>& out,
                          Vec<Region>& refine) {
    if (2ull * n <= static_cast<uint64_t>(cap) || n <= 1) return addLeaf(g, counts, c0, c1, r0, r1, n, out) ? Status::Ok() : tooLarge();
    const int ex = std::min(g.r.x0 + c1 * g.cw, static_cast<int>(g.r.x1)) - (g.r.x0 + c0 * g.cw);
    const int ey = std::min(g.r.y0 + r1 * g.ch, static_cast<int>(g.r.y1)) - (g.r.y0 + r0 * g.ch);
    for (int attempt = 0; attempt < 2; attempt++) {
        const bool alongX = (ex >= ey) == (attempt == 0);
        const int lo = alongX ? c0 : r0, hi = alongX ? c1 : r1;
        if (hi - lo < 2) continue;
        auto slab = [&](int i) {
            uint32_t s = 0;
            if (alongX)
                for (int r = r0; r < r1; r++) s += counts[static_cast<size_t>(r * g.gx + i)];
            else
                for (int c = c0; c < c1; c++) s += counts[static_cast<size_t>(i * g.gx + c)];
            return s;
        };
        // the first slab where at least half the strokes lie at or before it
        const uint32_t target = (n + 1) / 2;
        uint32_t cum = 0, before = 0;
        int m = lo;
        for (; m < hi; m++) {
            before = cum;
            cum += slab(m);
            if (cum >= target) break;
        }
        uint32_t left = cum;
        if (left == n) {   // nothing after it: split before it if anything lies there
            if (before == 0) continue;
            m--;
            left = before;
        }
        Status s = alongX ? splitCells(g, counts, c0, m + 1, r0, r1, left, cap, out, refine)
                          : splitCells(g, counts, c0, c1, r0, m + 1, left, cap, out, refine);
        if (!s.ok()) return s;
        return alongX ? splitCells(g, counts, m + 1, c1, r0, r1, n - left, cap, out, refine)
                      : splitCells(g, counts, c0, c1, m + 1, r1, n - left, cap, out, refine);
    }
    // all in one cell: counted again on a finer grid, unless every midpoint is the same
    for (int r = r0; r < r1; r++)
        for (int c = c0; c < c1; c++) {
            if (!counts[static_cast<size_t>(r * g.gx + c)]) continue;
            Region cell{static_cast<int16_t>(g.r.x0 + c * g.cw), static_cast<int16_t>(g.r.y0 + r * g.ch),
                        static_cast<int16_t>(std::min(g.r.x0 + (c + 1) * g.cw, static_cast<int>(g.r.x1))),
                        static_cast<int16_t>(std::min(g.r.y0 + (r + 1) * g.ch, static_cast<int>(g.r.y1)))};
            if (cell.x1 - cell.x0 <= 1 && cell.y1 - cell.y0 <= 1) return addLeaf(g, counts, c, c + 1, r, r + 1, n, out) ? Status::Ok() : tooLarge();
            return refine.push(budget_, cell) ? Status::Ok() : tooLarge();
        }
    return Status::Ok();
}

// Reads the heads once and keeps the offsets of tile t's next strokes and of
// the tiles of the same list nearest it that fit too.
Status Router::gather(TileList& list, size_t t) {
    batch_.clear();
    batchList_ = &list;
    size_t used = 0;
    auto addTile = [&](size_t i, size_t count) {
        if (!batch_.push(budget_, Slice{static_cast<uint32_t>(i), static_cast<uint32_t>(used), static_cast<uint32_t>(count)})) return false;
        used += count;
        return true;
    };
    const Leaf& lt = list.leaves[t];
    if (!addTile(t, std::min<size_t>(lt.count - curDone_, gatherCap_))) return tooLarge();
    for (;;) {   // then the nearest others that fit whole
        size_t pick = list.leaves.size();
        double best = kInf;
        for (size_t i = 0; i < list.leaves.size(); i++) {
            const Leaf& l = list.leaves[i];
            if (list.done(i) || i == t || l.count + used > gatherCap_) continue;
            bool in = false;
            for (size_t j = 0; j < batch_.size(); j++) in = in || batch_[j].tile == i;
            if (in) continue;
            const double d = std::hypot(static_cast<double>(l.cx - lt.cx), static_cast<double>(l.cy - lt.cy));
            if (d < best) {
                best = d;
                pick = i;
            }
        }
        if (pick == list.leaves.size()) break;
        if (!addTile(pick, list.leaves[pick].count)) return tooLarge();
    }
    // the pass: the strokes of each tile in order, the ones already routed skipped
    Buf<uint32_t> seen;
    if (!seen.alloc(budget_, batch_.size())) return tooLarge();
    seen.fill(0);
    for (size_t j = 0; j < batch_.size(); j++) batch_[j].count = 0;
    pass();
    StrokeInfo si;
    size_t k = 0;
    while (rd_.nextInfo(si)) {
        if (p_ && (++k & 1023) == 0 && p_->cancelled()) return cancelledStatus();
        int mx, my;
        midOf(si, w_, h_, mx, my);
        for (size_t j = 0; j < batch_.size(); j++) {
            const Leaf& l = list.leaves[batch_[j].tile];
            if (!inside(l, mx, my)) continue;
            const uint32_t idx = seen[j]++;
            const size_t room = (j + 1 < batch_.size() ? batch_[j + 1].start : used) - batch_[j].start;
            if (idx >= (batch_[j].tile == t ? curDone_ : 0) && batch_[j].count < room) {
                const size_t at = batch_[j].start + batch_[j].count++;
                gathered_[at] = si.offset;
                gatheredMid_[2 * at] = static_cast<uint16_t>(mx);
                gatheredMid_[2 * at + 1] = static_cast<uint16_t>(my);
            }
            break;
        }
    }
    if (rd_.failed()) return readFailed();
    return Status::Ok();
}

// One part of a tile: routed at once when it fits the memory; else in two
// halves in space, each entered from where the line stands, and so on. The
// parts still to route are a list, not recursion: the stack stays the same
// however often a part is halved (the device's conversion task has 12 KB;
// three halvings deep, the recursion of before overflowed it,
// REQ-CRASH-20261206-001).
Status Router::routePart(size_t start, size_t n) {
    struct Range {
        size_t start, n;
    };
    // A part waits for each halving above it: as many as log2(n) + 1. The
    // list is on this frame, which lies under the tile's route and under
    // every read and write the route makes, so it is no longer than a part
    // can need: 24 entries hold 23 halvings one inside another, a part of
    // eight million strokes down to single ones, and a part has at most as
    // many strokes as a tile's memory holds (40 entries before: 128 bytes
    // more on the device's stack, REQ-CHAT-20261206-009).
    constexpr size_t kMostWaiting = 24;
    Range todo[kMostWaiting];
    size_t waiting = 0;
    todo[waiting++] = Range{start, n};
    while (waiting) {
        const Range r = todo[--waiting];
        // A part half as large again as one that did not fit is halved
        // without trying: each attempt reads its strokes and works on them
        // until the memory runs out (the strict route needs more memory a
        // stroke than the tiers' tile sizes were set for). Not a part as large
        // as that one: parts of the same count differ in what they need, and
        // each part more is another bridge (on the device model, 4.2 reads a
        // stroke so, 3.3 with every part as large halved, 9.3 with none; the
        // blank paper at Tier 1 is that of every part tried, at Tier 5 5 %
        // more, against 8 %).
        bool outOfMemory = tooMany_ != static_cast<size_t>(-1) && 2 * r.n >= 3 * tooMany_ && waiting + 2 <= kMostWaiting;
        Status s;
        if (!outOfMemory) {
            s = routeOnce(gathered_.data() + r.start, r.n, outOfMemory);
            if (!outOfMemory) {
                if (!s.ok()) return s;
                continue;
            }
            tooMany_ = std::min(tooMany_, r.n);
        }
        if (r.n < 2 || waiting + 2 > kMostWaiting) return s;
        st_.parts++;
        const size_t h = halve(r.start, r.n);
        todo[waiting++] = Range{r.start + h, r.n - h};   // the second half after the first
        todo[waiting++] = Range{r.start, h};
    }
    return Status::Ok();
}

// The strokes off[0..n) routed as one tile. outOfMemory: they did not fit
// the memory and nothing was drawn (the part may be halved).
Status Router::routeOnce(uint32_t* off, size_t n, bool& outOfMemory) {
    outOfMemory = false;
    TileRouter tr(rd_, ink_, &paths_, o_, w_, h_, budget_, p_);
    LineTileStats ts;
    const Pt entry = writer_.any() ? writer_.last() : (o_.entry ? *o_.entry : Pt());
    bool emitted = false;
    Status s;
    try {
        s = tr.route(off, n, writer_.any() || o_.entry ? &entry : nullptr, [&](const Pt& q) {
            emitted = true;
            return writer_.add(q);
        }, ts);
    } catch (const std::bad_alloc&) {
        s = tooLarge();
    }
    st_.reads += tr.reads_;
    if (!s.ok()) {
        outOfMemory = s.code == ErrorCode::OutOfMemory && !emitted;
        return s;
    }
    st_.strokes += ts.edgesDrawn;
    st_.nodesMax = std::max(st_.nodesMax, ts.nodes);
    st_.oddMax = std::max(st_.oddMax, ts.odd);
    st_.edgesMax = std::max(st_.edgesMax, ts.edgesTotal);
    st_.componentsMax = std::max(st_.componentsMax, ts.components);
    st_.retraced += ts.retraced;
    st_.joins += ts.joins;
    st_.paper += ts.paper;
    st_.bridges += ts.bridges;
    st_.bridgeLength += ts.bridgeLength;
    st_.retracedLength += ts.retracedLength;
    st_.contacts += ts.contacts;
    st_.gaps += ts.gaps;
    return s;
}

// The gathered strokes [start, start + n) in two halves in space, in place:
// ordered along the longer side of their ends' midpoints' box (as the
// halving of before ordered them: by the midpoint, then by the stroke's
// place in the store), the first n / 2 the first half. The midpoints were
// noted when the strokes were gathered and the order is a heap sort in
// place: nothing is read and nothing is held (the sort keys of before, 8
// bytes a stroke, did not fit when the memory was short and the part was
// refused, REQ-CRASH-20261206-001).
size_t Router::halve(size_t start, size_t n) {
    uint32_t* off = gathered_.data() + start;
    uint16_t* mid = gatheredMid_.data() + 2 * start;
    int x0 = 0x7FFFFFFF, y0 = 0x7FFFFFFF, x1 = -1, y1 = -1;
    for (size_t i = 0; i < n; i++) {
        x0 = std::min<int>(x0, mid[2 * i]);
        x1 = std::max<int>(x1, mid[2 * i]);
        y0 = std::min<int>(y0, mid[2 * i + 1]);
        y1 = std::max<int>(y1, mid[2 * i + 1]);
    }
    const size_t axis = x1 - x0 >= y1 - y0 ? 0 : 1;
    auto key = [&](size_t i) { return (static_cast<uint64_t>(mid[2 * i + axis]) << 32) | off[i]; };
    auto swapAt = [&](size_t a, size_t b) {
        std::swap(off[a], off[b]);
        std::swap(mid[2 * a], mid[2 * b]);
        std::swap(mid[2 * a + 1], mid[2 * b + 1]);
    };
    auto sift = [&](size_t root, size_t end) {   // the heap [0, end) with the largest key at 0
        for (size_t child; (child = 2 * root + 1) < end; root = child) {
            if (child + 1 < end && key(child + 1) > key(child)) child++;
            if (key(root) >= key(child)) return;
            swapAt(root, child);
        }
    };
    for (size_t i = n / 2; i-- > 0;) sift(i, n);
    for (size_t end = n; end > 1; end--) {
        swapAt(0, end - 1);
        sift(0, end - 1);
    }
    return n / 2;
}

}  // namespace

size_t lineRouteMemory(const LineTier& tier, const InkMap& ink) {
    const size_t outside = ink.bytes() + 16 + 512;   // the map's block; the reader's stream and the calls' captures
    return tier.needs > outside ? tier.needs - outside : 0;
}

Status routeLineDrawing(const StrokeStore& in, InkMap& ink, const LineRouteOptions& opt, const std::function<bool(const Stroke&)>& out,
                        LineRouteStats* stats, Progress* progress) {
    LineRouteStats local;
    LineRouteStats& st = stats ? *stats : local;
    st = LineRouteStats();
    Router r(in, ink, opt, out, st, progress);
    return r.run();
}

Status routeLineDrawing(const StrokeStore& in, InkMap& ink, const LineRouteOptions& opt, StrokeStore& out, LineRouteStats* stats,
                        Progress* progress) {
    const std::function<bool(const Stroke&)> add = [&out](const Stroke& r) { return out.add(r); };
    return routeLineDrawing(in, ink, opt, add, stats, progress);
}

void markInkLine(InkMap& ink, const Pt& a, const Pt& b) { markInk(ink, a, b); }

double blankPaper(const InkMap& ink, const Pt& a, const Pt& b) { return blankLength(ink, a, b); }

Status inkWay(const InkMap& ink, const Pt& a, const Pt& b, size_t cells, std::vector<Pt>& out, bool& overInk) {
    out.clear();
    overInk = false;
    if (blankLength(ink, a, b) <= 0) {
        overInk = true;   // the straight line is on ink
        return Status::Ok();
    }
    Budget budget(static_cast<size_t>(-1));
    InkPath paths(ink, cells);
    if (!paths.open(budget)) return tooLarge();
    Vec<Pt> way;
    overInk = paths.find(a, b, way, budget);
    try {
        if (overInk) out.assign(way.begin(), way.begin() + way.size());
    } catch (const std::bad_alloc&) {
        return tooLarge();
    }
    return Status::Ok();
}

Status routeLineTile(const StrokeStore& in, uint32_t* offsets, size_t count, InkMap& ink, const LineRouteOptions& opt,
                     const Pt* entry, const std::function<bool(const Pt&)>& emit, LineTileStats* stats, Progress* progress) {
    StrokeStore::Reader rd;
    Status s = in.open(rd);
    if (!s.ok()) return s;
    if (count > kMaxPartStrokes) return tooLarge();
    Budget budget(opt.memoryBytes);
    const int w = opt.frameWidth > 0 ? opt.frameWidth : in.frameWidth(), h = opt.frameHeight > 0 ? opt.frameHeight : in.frameHeight();
    if (w <= 0 || h <= 0 || w > 2000 || h > 2000) return makeError(ErrorCode::InvalidArgument, "The strokes have no working frame");
    if (!(s = markStrokes(rd, w, h, ink, opt, budget, progress)).ok()) return s;
    InkPath paths(ink, pathCells(opt));
    LineTileStats local;
    TileRouter tr(rd, ink, &paths, opt, w, h, budget, progress);
    try {
        return tr.route(offsets, count, entry, emit, stats ? *stats : local);
    } catch (const std::bad_alloc&) {
        return tooLarge();
    }
}

}  // namespace sot

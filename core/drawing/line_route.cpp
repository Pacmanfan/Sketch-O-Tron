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
        if (b > limit_ || used_ > limit_ - b) return false;
        used_ += b;
        peak_ = std::max(peak_, used_);
        return true;
    }
    void give(size_t b) { used_ -= std::min(b, used_); }
    size_t peak() const { return peak_; }

private:
    size_t limit_, used_ = 0, peak_ = 0;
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
    bool alloc(Budget& b, size_t n) {
        release();
        if (n == 0) n = 1;
        if (!b.take(charge(n))) return false;
        // Plain values: raw memory, from the scratch arena when the thread holds one (common/arena.h).
        p_ = static_cast<T*>(scratchAllocate(n * sizeof(T)));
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

// ---- one tile ------------------------------------------------------------------------------------

struct Cand {   // a pair candidate of odd node a: (c, a, b, kind) as the prototype sorts them
    double c;
    uint16_t a, b;
    uint8_t kind;   // 0 retrace, 1 straight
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

class TileRouter {
public:
    TileRouter(StrokeStore::Reader& rd, const InkMap& ink, const LineRouteOptions& o, int w, int h, Budget& b, Progress* p)
        : rd_(rd), ink_(ink), o_(o), w_(w), h_(h), b_(b), p_(p) {}
    ~TileRouter() { b_.give(ptsCharged_); }

    // Routes the strokes at off[0..count) (compacted in place to the drawable
    // ones). Nothing is emitted unless everything fitted the budget.
    Status route(uint32_t* off, size_t count, const Pt* entry, const std::function<bool(const Pt&)>& emit, LineTileStats& st);

private:
    bool cancelled(size_t i) const { return p_ && (i & 63) == 0 && p_->cancelled(); }
    // the stroke buffer's memory, counted after it grew
    bool trackPts() {
        const size_t cap = pts_.capacity() * sizeof(Pt);
        if (cap <= ptsCharged_) return true;
        if (!b_.take(cap - ptsCharged_)) return false;
        ptsCharged_ = cap;
        return true;
    }
    double cost(uint16_t a, uint16_t b) const {
        const double ax = px_[a], ay = py_[a], bx = px_[b], by = py_[b];
        return kPaperWeight * ink_.paper(ax, ay, bx, by) + kTimeWeight * std::hypot(bx - ax, by - ay);
    }
    uint16_t endA(size_t e) const { return e < base_ ? ea_[e] : ea_[copy_[e - base_]]; }
    uint16_t endB(size_t e) const { return e < base_ ? eb_[e] : eb_[copy_[e - base_]]; }
    // V.polylen of an edge of the graph the pairs are found on (strokes and joins)
    float edgeLen(size_t e) const {
        if (e < n_) return len_[e];
        return std::hypot(px_[eb_[e]] - px_[ea_[e]], py_[eb_[e]] - py_[ea_[e]]);
    }

    Status build(uint32_t* off, size_t count);
    Status components();
    Status joins();
    Status pairs(const Pt* entry);
    Status retrace();
    Status walk(const Pt* entry, const std::function<bool(const Pt&)>& emit);

public:
    double paper_ = 0;   // bare paper the joins of the line cross

private:
    // Dijkstra over the strokes and joins (edges < gEdges_), settling one node at a time.
    bool dijkstraAlloc();
    void dijkstraStart(uint16_t s);
    uint16_t dijkstraNext(double& d);
    void heapUp(size_t i);
    void heapDown(size_t i);
    bool heapBefore(uint16_t u, uint16_t v) const { return dist_[u] < dist_[v] || (dist_[u] == dist_[v] && u < v); }

    // pair candidates of odd node a among the nodes still to pair
    int candidates(uint16_t a, Cand* out);

    StrokeStore::Reader& rd_;
    const InkMap& ink_;
    const LineRouteOptions& o_;
    int w_, h_;
    Budget& b_;
    Progress* p_;
    Stroke pts_;
    size_t ptsCharged_ = 0;

    const uint32_t* off_ = nullptr;
    size_t n_ = 0;          // strokes (edges 0 .. n-1)
    size_t N_ = 0;          // nodes
    size_t ncomp_ = 0;
    size_t maxPoints_ = 0;
    Buf<float> len_;        // per stroke
    Buf<float> px_, py_;    // node positions
    Buf<uint16_t> comp_;    // per node: its part before the joins
    Buf<uint16_t> ea_, eb_;  // edges' nodes: strokes, joins, pair joins
    size_t edges_ = 0;      // edges in ea_/eb_
    size_t gEdges_ = 0;     // strokes + joins: the graph of the retraces
    size_t base_ = 0;       // first retraced edge (= edges_ when they are added)
    Vec<uint16_t> copy_;    // retraced edges: the edge drawn again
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
    int per_ = 1, kStraight_ = 1;
};

constexpr uint16_t kSettled = 0xFFFE;

Status TileRouter::route(uint32_t* off, size_t count, const Pt* entry, const std::function<bool(const Pt&)>& emit, LineTileStats& st) {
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
    s = walk(entry, emit);
    st.paper = paper_;
    return s;
}

// Reads the strokes, merges their ends into nodes, makes the stroke edges.
Status TileRouter::build(uint32_t* off, size_t count) {
    // lengths and ends (1/8 pixel); strokes the prototype leaves out are dropped
    Buf<int16_t> ex, ey;
    if (!len_.alloc(b_, count) || !ex.alloc(b_, 2 * count) || !ey.alloc(b_, 2 * count)) return tooLarge();
    size_t n = 0;
    for (size_t k = 0; k < count; k++) {
        if (cancelled(k)) return cancelledStatus();
        if (!rd_.loadAt(off[k], pts_)) return readFailed();
        if (!trackPts()) return tooLarge();
        if (pts_.size() < 2) continue;
        const float L = polylen(pts_);
        if (static_cast<double>(L) < 1e-3) continue;
        maxPoints_ = std::max(maxPoints_, pts_.size());
        off[n] = off[k];
        len_[n] = L;
        ex[2 * n] = static_cast<int16_t>(eighths(pts_.front().x));
        ey[2 * n] = static_cast<int16_t>(eighths(pts_.front().y));
        ex[2 * n + 1] = static_cast<int16_t>(eighths(pts_.back().x));
        ey[2 * n + 1] = static_cast<int16_t>(eighths(pts_.back().y));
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
    // positions: the mean of the ends
    {
        Buf<int32_t> sx, sy;
        Buf<uint16_t> cnt;
        if (!sx.alloc(b_, N) || !sy.alloc(b_, N) || !cnt.alloc(b_, N)) return tooLarge();
        sx.fill(0);
        sy.fill(0);
        cnt.fill(0);
        for (size_t i = 0; i < ends; i++) {
            sx[parent[i]] += ex[i];
            sy[parent[i]] += ey[i];
            cnt[parent[i]]++;
        }
        ex.release();
        ey.release();
        if (!px_.alloc(b_, N) || !py_.alloc(b_, N)) return tooLarge();
        for (size_t i = 0; i < N; i++) {
            px_[i] = static_cast<float>(static_cast<double>(sx[i]) / kStrokeIrScale / cnt[i]);
            py_[i] = static_cast<float>(static_cast<double>(sy[i]) / kStrokeIrScale / cnt[i]);
        }
    }
    // stroke edges (room for the joins, fewer than N, and the pair joins, at most N / 2)
    if (!ea_.alloc(b_, n + N + N / 2 + 1) || !eb_.alloc(b_, n + N + N / 2 + 1)) return tooLarge();
    for (size_t k = 0; k < n; k++) {
        ea_[k] = parent[2 * k];
        eb_[k] = parent[2 * k + 1];
    }
    edges_ = n;
    return Status::Ok();
}

Status TileRouter::components() {
    Buf<uint16_t> p;
    if (!p.alloc(b_, N_) || !comp_.alloc(b_, N_)) return tooLarge();
    for (size_t i = 0; i < N_; i++) p[i] = static_cast<uint16_t>(i);
    MinUnion u{p.data()};
    for (size_t e = 0; e < n_; e++) u.join(ea_[e], eb_[e]);
    size_t c = 0;
    for (size_t i = 0; i < N_; i++) {
        const uint16_t r = u.find(static_cast<uint16_t>(i));
        comp_[i] = r == i ? static_cast<uint16_t>(c++) : comp_[r];   // p[] is not changed here
    }
    ncomp_ = c;
    return Status::Ok();
}

// The cheapest joins between the parts (the prototype's Kruskal over each
// node's 12 nearest, then the smallest group joined to its cheapest
// neighbour until one is left).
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
        // in the order Kruskal took them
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
                return found[x] < found[y];   // (a, b)
            });
            Buf<uint32_t> sorted;
            if (!sorted.alloc(b_, found.size())) return tooLarge();
            for (size_t i = 0; i < found.size(); i++) sorted[i] = found[ord[i]];
            for (size_t i = 0; i < found.size(); i++) found[i] = sorted[i];
        }
    }
    // groups still apart: the smallest (first on a tie) joined to its cheapest neighbour
    {
        // groups in the prototype's dict order, members in its list order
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
        size_t live = groups;   // gOrder[0..live) in dict order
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
            // merged = ga's members then gb's, appended at the end of the order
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
    for (size_t i = 0; i < found.size(); i++) {
        ea_[edges_] = static_cast<uint16_t>(found[i] >> 16);
        eb_[edges_] = static_cast<uint16_t>(found[i] & 0xFFFF);
        edges_++;
    }
    gEdges_ = edges_;
    return Status::Ok();
}

bool TileRouter::dijkstraAlloc() {
    // the graph: every stroke and join, loops left out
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

// Odd node a's candidates among the nodes to pair, sorted as the prototype's
// list sorts them: its per nearest along the lines, then its straight ones.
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
    if (todoN_ > 1) {
        const int kq = static_cast<int>(std::min<size_t>(static_cast<size_t>(kStraight_), todoN_));
        uint16_t nb[8];
        double nd[8];
        const int c = grid_.nearest(px_[a], py_[a], kq, [this](uint16_t i) { return inTodo_[i] != 0; }, nb, nd);
        for (int j = 0; j < c; j++)
            if (nb[j] != a) out[m++] = Cand{cost(a, nb[j]), a, nb[j], 1, 0};
    }
    std::sort(out, out + m, candLess);
    for (int i = 0; i < m; i++) out[i].rank = static_cast<uint8_t>(i);
    return m;
}

// The odd nodes paired: retrace or straight join, cheapest first; the pair
// left open; the straight pair joins added.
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
    kStraight_ = std::min(8, per_);
    limit_ = o_.reach;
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
        for (int round = 0; round < 6 && todoN_ >= 2; round++) {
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
            const bool progress = r != todoN_;
            todoN_ = r;
            if (!progress) break;
        }
    }
    // what is left: each to its nearest, straight
    {
        size_t left = 0;
        for (size_t i = 0; i < N_; i++)
            if ((deg_[i] & 1) && matched_[i] == kNone) todo[left++] = static_cast<uint16_t>(i);
        Vec<Pair> near;
        while (left > 1) {
            if (p_ && p_->cancelled()) return cancelledStatus();
            for (size_t i = 0; i < left; i++) inTodo_[todo[i]] = 1;
            near.clear();
            for (size_t i = 0; i < left; i++) {
                const uint16_t a = todo[i];
                uint16_t nb[2];
                double nd[2];
                const int c = grid_.nearest(px_[a], py_[a], 2, [this](uint16_t v) { return inTodo_[v] != 0; }, nb, nd);
                if (c < 2 || nb[1] == a) continue;
                const uint16_t b = nb[1];
                if (!near.push(b_, Pair{cost(a, b), std::min(a, b), std::max(a, b), 1})) return tooLarge();
            }
            for (size_t i = 0; i < left; i++) inTodo_[todo[i]] = 0;
            std::sort(near.begin(), near.end(), pairLess);
            size_t matchedNow = 0;
            for (size_t i = 0; i < near.size(); i++) {
                const Pair& q = near[i];
                if (matched_[q.a] != kNone || matched_[q.b] != kNone) continue;
                if (!match(Cand{q.c, q.a, q.b, 1, 0})) return tooLarge();
                matchedNow++;
            }
            if (!matchedNow) {
                const uint16_t a = todo[0], b = todo[1];
                if (!match(Cand{cost(a, b), std::min(a, b), std::max(a, b), 1, 0})) return tooLarge();
            }
            size_t r = 0;
            for (size_t i = 0; i < left; i++)
                if (matched_[todo[i]] == kNone) todo[r++] = todo[i];
            left = r;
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
                const double ex = entry->x, ey = entry->y, bx = px_[nd], by = py_[nd];
                const double c = kPaperWeight * ink_.paper(ex, ey, bx, by) + kTimeWeight * std::hypot(bx - ex, by - ey) - pairs_[kk].c;
                if (!have || c < bestC) {
                    have = true;
                    bestC = c;
                    bestK = kk;
                }
            }
        }
        std::rotate(pairs_.begin(), pairs_.begin() + bestK, pairs_.begin() + bestK + 1);
    }
    for (size_t i = 1; i < pairs_.size(); i++) {
        if (pairs_[i].kind != 1) continue;
        ea_[edges_] = pairs_[i].a;
        eb_[edges_] = pairs_[i].b;
        edges_++;
    }
    base_ = edges_;
    return Status::Ok();
}

// The retraced pairs: the way along the lines drawn again, edge by edge.
Status TileRouter::retrace() {
    for (size_t i = 1; i < pairs_.size(); i++) {
        if (cancelled(i)) return cancelledStatus();
        const Pair& q = pairs_[i];
        if (q.kind != 0) continue;
        dijkstraStart(q.a);
        double d;
        bool reached = false;
        for (uint16_t v; (v = dijkstraNext(d)) != kNone;)
            if (v == q.b) {
                reached = true;
                break;
            }
        if (!reached) continue;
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
            cur = prv;
        }
    }
    return Status::Ok();
}

// The Euler walk (Hierholzer, from the open end nearer the way in or the
// border) and the line.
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
    len_.release();
    const size_t E = edges_ + copy_.size();
    if (E >= kNone) return tooLarge();
    // start
    uint16_t start = 0;
    auto border = [&](uint16_t v) {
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
    // the line: the start, then each edge's points in the walk's direction
    // (consecutive points closer than 1e-4 are one)
    Pt prevPt;
    bool havePrev = false;
    auto put = [&](const Pt& q) {
        const bool keep = !havePrev || std::fabs(q.x - prevPt.x) > 1e-4f || std::fabs(q.y - prevPt.y) > 1e-4f;
        prevPt = q;
        havePrev = true;
        return !keep || emit(q);
    };
    if (!put(Pt(px_[start], py_[start]))) return Status(ErrorCode::IoError, "The route could not be written");
    uint16_t prev = start;
    for (size_t i = wp + 1; i <= E; i++) {
        const uint16_t v = static_cast<uint16_t>(steps[i] >> 16), e = static_cast<uint16_t>(steps[i] & 0xFFFF);
        const size_t orig = e < base_ ? e : copy_[e - base_];
        const bool forward = endA(e) == prev;
        if (orig < n_) {
            if (!rd_.loadAt(off_[orig], pts_)) return readFailed();
            const size_t np = pts_.size();
            for (size_t k = 0; k < np; k++)
                if (!put(pts_[forward ? k : np - 1 - k])) return Status(ErrorCode::IoError, "The route could not be written");
        } else {
            const uint16_t a = ea_[orig], b = eb_[orig];
            const Pt pa(px_[a], py_[a]), pb(px_[b], py_[b]);
            paper_ += ink_.paper(pa, pb);
            if (!put(forward ? pa : pb) || !put(forward ? pb : pa)) return Status(ErrorCode::IoError, "The route could not be written");
        }
        prev = v;
        if (cancelled(i)) return cancelledStatus();
    }
    return Status::Ok();
}

// ---- the line written to the ordered store ----------------------------------------------------

class LineWriter {
public:
    LineWriter(StrokeStore& out, const InkMap& ink, LineRouteStats& st) : out_(out), ink_(ink), st_(st) {}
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
        if (any_) {
            st_.length += std::hypot(static_cast<double>(p.x) - last_.x, static_cast<double>(p.y) - last_.y);
            if (tileStart_) st_.paper += ink_.paper(last_, p);   // the way from the tile before
        }
        tileStart_ = false;
        rec_.push_back(p);
        last_ = p;
        any_ = true;
        st_.points++;
        return true;
    }
    void newTile() { tileStart_ = true; }
    bool finish() { return rec_.empty() || flush(); }
    bool any() const { return any_; }
    const Pt& last() const { return last_; }

private:
    StrokeStore& out_;
    // A record goes out in the larger frame (the offset); the route goes on in its own.
    bool flush() {
        for (Pt& p : rec_) {
            p.x += ox_;
            p.y += oy_;
        }
        const bool ok = out_.add(rec_);
        rec_.clear();
        return ok;
    }

    const InkMap& ink_;
    LineRouteStats& st_;
    Stroke rec_;
    Pt last_;
    float w_ = 0, h_ = 0, ox_ = 0, oy_ = 0;
    bool any_ = false, tileStart_ = false;
};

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
    Router(const StrokeStore& in, const InkMap& ink, const LineRouteOptions& o, StrokeStore& out, LineRouteStats& st, Progress* p)
        : in_(in), ink_(ink), o_(o), budget_(o.memoryBytes), st_(st), p_(p), writer_(out, ink, st) {}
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
    Status routePart(uint32_t* off, size_t n);
    void pass() {
        st_.passes++;
        rd_.rewind();
    }

    const StrokeStore& in_;
    const InkMap& ink_;
    const LineRouteOptions& o_;
    Budget budget_;
    LineRouteStats& st_;
    Progress* p_;
    LineWriter writer_;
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
    size_t gatherCap_ = 0;
};

// The tiles are found in two levels when there are many: regions (as many
// as an eighth of the memory holds as a list) visited nearest first, and in
// each region its tiles, nearest first. With few strokes a region is a tile.
Status Router::run() {
    Status s = in_.open(rd_);
    if (!s.ok()) return s;
    w_ = in_.frameWidth();
    h_ = in_.frameHeight();
    if (w_ <= 0 || h_ <= 0 || w_ > 2000 || h_ > 2000) return makeError(ErrorCode::InvalidArgument, "The strokes have no working frame");
    writer_.frame(w_, h_, o_.offsetX, o_.offsetY);
    if (!writer_.init(budget_)) return tooLarge();
    if (in_.empty()) return Status::Ok();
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
    gatherCap_ = std::max(part, std::min<size_t>(kMaxPartStrokes, o_.memoryBytes / 8 / sizeof(uint32_t)));
    if (!gathered_.alloc(budget_, gatherCap_)) return tooLarge();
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
        if (!(s = routePart(gathered_.data() + slice.start, slice.count)).ok()) return s;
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
            if (idx >= (batch_[j].tile == t ? curDone_ : 0) && batch_[j].count < room) gathered_[batch_[j].start + batch_[j].count++] = si.offset;
            break;
        }
    }
    if (rd_.failed()) return readFailed();
    return Status::Ok();
}

// One part of a tile; when it does not fit, its two halves (in the order of
// the IR), each entered from where the line stands.
Status Router::routePart(uint32_t* off, size_t n) {
    Status s;
    {
        TileRouter tr(rd_, ink_, o_, w_, h_, budget_, p_);
        LineTileStats ts;
        const Pt entry = writer_.last();
        bool emitted = false;
        writer_.newTile();
        try {
            s = tr.route(off, n, writer_.any() ? &entry : nullptr, [&](const Pt& q) {
                emitted = true;
                return writer_.add(q);
            }, ts);
        } catch (const std::bad_alloc&) {
            s = tooLarge();
        }
        if (s.ok()) {
            st_.strokes += ts.edgesDrawn;
            st_.nodesMax = std::max(st_.nodesMax, ts.nodes);
            st_.oddMax = std::max(st_.oddMax, ts.odd);
            st_.edgesMax = std::max(st_.edgesMax, ts.edgesTotal);
            st_.componentsMax = std::max(st_.componentsMax, ts.components);
            st_.retraced += ts.retraced;
            st_.joins += ts.edgesTotal - ts.edgesDrawn - ts.retraced;
            st_.paper += ts.paper;
            return s;
        }
        if (s.code != ErrorCode::OutOfMemory || emitted || n < 2) return s;
    }
    st_.parts++;
    const size_t h = n / 2;
    s = routePart(off, h);
    if (!s.ok()) return s;
    return routePart(off + h, n - h);
}

}  // namespace

size_t lineRouteMemory(const LineTier& tier, const InkMap& ink) {
    const size_t outside = ink.bytes() + 16 + 512;   // the map's block; the reader's stream and the calls' captures
    return tier.needs > outside ? tier.needs - outside : 0;
}

Status routeLineDrawing(const StrokeStore& in, const InkMap& ink, const LineRouteOptions& opt, StrokeStore& out, LineRouteStats* stats,
                        Progress* progress) {
    LineRouteStats local;
    LineRouteStats& st = stats ? *stats : local;
    st = LineRouteStats();
    Router r(in, ink, opt, out, st, progress);
    return r.run();
}

Status routeLineTile(const StrokeStore& in, uint32_t* offsets, size_t count, const InkMap& ink, const LineRouteOptions& opt,
                     const Pt* entry, const std::function<bool(const Pt&)>& emit, LineTileStats* stats, Progress* progress) {
    StrokeStore::Reader rd;
    Status s = in.open(rd);
    if (!s.ok()) return s;
    if (count > kMaxPartStrokes) return tooLarge();
    Budget budget(opt.memoryBytes);
    LineTileStats local;
    TileRouter tr(rd, ink, opt, in.frameWidth(), in.frameHeight(), budget, progress);
    try {
        return tr.route(offsets, count, entry, emit, stats ? *stats : local);
    } catch (const std::bad_alloc&) {
        return tooLarge();
    }
}

}  // namespace sot

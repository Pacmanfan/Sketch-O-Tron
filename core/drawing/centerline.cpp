#include "drawing/centerline.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace sot {

namespace {

const Status kCancelled(ErrorCode::Cancelled, "Processing was cancelled");

// ---- Zhang-Suen ---------------------------------------------------------------------

// Removal flags of one row for one sub-iteration, decided from the image as
// it is (rows y-1, y, y+1 not yet changed by this sub-iteration).
void zsRow(const BitImage& m, int y, int step, std::vector<uint8_t>& rem, bool& any) {
    std::fill(rem.begin(), rem.end(), 0);
    const int w = m.width();
    const uint8_t* r = m.row(y);
    for (int xb = 0; xb < static_cast<int>(m.stride()); xb++) {
        if (!r[xb]) continue;
        for (int bit = 0; bit < 8; bit++) {
            if (!((r[xb] >> bit) & 1)) continue;
            const int x = xb * 8 + bit;
            if (x >= w) break;
            const int p2 = m.get(x, y - 1), p3 = m.get(x + 1, y - 1), p4 = m.get(x + 1, y), p5 = m.get(x + 1, y + 1);
            const int p6 = m.get(x, y + 1), p7 = m.get(x - 1, y + 1), p8 = m.get(x - 1, y), p9 = m.get(x - 1, y - 1);
            const int b = p2 + p3 + p4 + p5 + p6 + p7 + p8 + p9;
            if (b < 2 || b > 6) continue;
            const int seq[9] = {p2, p3, p4, p5, p6, p7, p8, p9, p2};
            int a = 0;
            for (int i = 0; i < 8; i++) a += (seq[i] == 0 && seq[i + 1] == 1) ? 1 : 0;
            if (a != 1) continue;
            const bool cond = step == 0 ? (p2 * p4 * p6 == 0 && p4 * p6 * p8 == 0) : (p2 * p4 * p8 == 0 && p2 * p6 * p8 == 0);
            if (!cond) continue;
            rem[static_cast<size_t>(x >> 3)] |= static_cast<uint8_t>(1u << (x & 7));
            any = true;
        }
    }
}

void applyRemovals(BitImage& m, int y, const std::vector<uint8_t>& rem) {
    uint8_t* r = m.row(y);
    for (size_t i = 0; i < rem.size(); i++) r[i] &= static_cast<uint8_t>(~rem[i]);
}

// ---- tracing ------------------------------------------------------------------------

// Neighbour offsets (dy, dx) in vectorize.py's order.
const int kNB[8][2] = {{-1, -1}, {-1, 0}, {-1, 1}, {0, -1}, {0, 1}, {1, -1}, {1, 0}, {1, 1}};


class Tracer {
public:
    Tracer(const BitImage& s, const CenterlineOptions& o, const std::function<bool(const Stroke&)>& emit, CenterlineStats& st)
        : s_(s), o_(o), emit_(emit), st_(st), w_(s.width()), h_(s.height()) {}

    bool on(int x, int y) const { return s_.get(x, y); }
    uint32_t key(int x, int y) const { return static_cast<uint32_t>(y) * static_cast<uint32_t>(w_) + static_cast<uint32_t>(x); }

    // The 8-connected neighbours, a diagonal one only where neither pixel
    // beside it is set (the staircase rule); keys in kNB order.
    int nbrs(int x, int y, uint32_t* out) const {
        int n = 0;
        for (const auto& d : kNB) {
            const int yy = y + d[0], xx = x + d[1];
            if (!on(xx, yy)) continue;
            if (d[0] && d[1] && (on(x + d[1], y) || on(x, y + d[0]))) continue;
            out[n++] = key(xx, yy);
        }
        return n;
    }
    int nbrs(uint32_t k, uint32_t* out) const { return nbrs(static_cast<int>(k % static_cast<uint32_t>(w_)), static_cast<int>(k / static_cast<uint32_t>(w_)), out); }
    // A node is a pixel with other than two neighbours: decided from the
    // skeleton itself, so no list of nodes is kept.
    bool isNode(uint32_t k) const {
        uint32_t tmp[8];
        return nbrs(k, tmp) != 2;
    }
    int degree(uint32_t k) const {
        uint32_t tmp[8];
        return nbrs(k, tmp);
    }

    Status run(Progress* progress) {
        uint32_t nb[8];
        size_t pixels = 0, nodes = 0;
        // 1. chains walked from every node, nodes in raster order
        for (int y = 0; y < h_; y++) {
            if (progress && (y & 15) == 0 && progress->cancelled()) return kCancelled;
            for (int x = 0; x < w_; x++) {
                if (!on(x, y)) continue;
                pixels++;
                const int na = nbrs(x, y, nb);
                if (na == 2) continue;
                nodes++;
                const uint32_t a = key(x, y);
                uint32_t an[8];
                std::copy(nb, nb + na, an);
                for (int i = 0; i < na; i++) {
                    // walked once to decide, then again into the chain buffer (sized exactly)
                    const size_t len = walk(a, an[i], false);
                    const uint32_t end = last_;
                    bool keep;
                    if (end == a && len > 2) keep = an[i] < beforeLast_;   // a loop through one node, kept one way
                    else if (isNode(end)) keep = a < end;                 // walked from the other end too
                    else keep = true;
                    if (!keep) continue;
                    reserve(len);
                    walk(a, an[i], true);
                    if (!finish()) return kCancelled;
                }
            }
        }
        st_.skeletonPixels = pixels;
        st_.nodes = nodes;
        // 3. closed loops without a node, each from its first pixel in raster order
        for (int y = 0; y < h_; y++) {
            if (progress && (y & 15) == 0 && progress->cancelled()) return kCancelled;
            for (int x = 0; x < w_; x++) {
                if (!on(x, y)) continue;
                const uint32_t start = key(x, y);
                uint32_t n[8];
                if (nbrs(x, y, n) != 2 || isNode(start)) continue;
                if (!(n[0] < n[1])) continue;
                const size_t len = loop(start, n[0], false);
                if (!len) continue;
                reserve(len);
                loop(start, n[0], true);
                if (!finish()) return kCancelled;
            }
        }
        return Status::Ok();
    }

private:
    // The chain from node a through its neighbour b, up to the next node (or
    // back to a). Returns its pixel count; with `store` it is in path_.
    size_t walk(uint32_t a, uint32_t b, bool store) {
        if (store) {
            path_.clear();
            path_.push_back(a);
            path_.push_back(b);
        }
        size_t n = 2;
        uint32_t prev = a, cur = b;
        while (!isNode(cur)) {
            uint32_t c[8];
            const int nc = nbrs(cur, c);
            bool found = false;
            for (int k = 0; k < nc; k++)
                if (c[k] != prev) {
                    prev = cur;
                    cur = c[k];
                    found = true;
                    break;
                }
            if (!found) break;
            n++;
            if (store) path_.push_back(cur);
            if (cur == a) break;
        }
        last_ = cur;
        beforeLast_ = prev;
        return n;
    }
    // A closed loop without a node through `start` (its first pixel in raster
    // order) and its neighbour `first`: its pixel count, or 0 when it is not
    // such a loop or `start` is not its first pixel.
    size_t loop(uint32_t start, uint32_t first, bool store) {
        if (store) {
            path_.clear();
            path_.push_back(start);
            path_.push_back(first);
        }
        size_t n = 2;
        uint32_t prev = start, cur = first;
        while (cur != start) {
            if (isNode(cur) || cur < start) return 0;
            uint32_t c[8];
            const int nc = nbrs(cur, c);
            uint32_t next = 0;
            bool found = false;
            for (int k = 0; k < nc; k++)
                if (c[k] != prev) {
                    next = c[k];
                    found = true;
                    break;
                }
            if (!found) return 0;
            prev = cur;
            cur = next;
            n++;
            if (store) path_.push_back(cur);
        }
        return n;
    }
    void reserve(size_t n) {
        if (path_.capacity() >= n) return;
        std::vector<uint32_t>().swap(path_);   // the old buffer goes before the new one comes
        path_.reserve(n);
    }
    static uint32_t pack(int x16, int y16) { return static_cast<uint32_t>(static_cast<uint16_t>(x16)) | (static_cast<uint32_t>(static_cast<uint16_t>(y16)) << 16); }
    static int qx(uint32_t v) { return static_cast<int16_t>(v & 0xFFFFu); }
    static int qy(uint32_t v) { return static_cast<int16_t>(v >> 16); }

    // The spur filter, then smoothing and simplification of path_.
    bool finish() {
        const size_t n = path_.size();
        const int da = degree(path_.front()), db = degree(path_.back());
        const bool endsFree = da == 1 || db == 1, endsJoined = da >= 3 || db >= 3;
        if (endsFree && endsJoined && static_cast<double>(n) < o_.spur) return true;
        st_.chains++;
        st_.longestChain = std::max(st_.longestChain, n);
        // pixel keys become points in sixteenths of a pixel, in place
        for (size_t i = 0; i < n; i++) {
            const uint32_t k = path_[i];
            path_[i] = pack(static_cast<int>(k % static_cast<uint32_t>(w_)) * 16, static_cast<int>(k / static_cast<uint32_t>(w_)) * 16);
        }
        // A chain longer than the simplification's 16-bit indices (never at the
        // working sizes of the device) is handled in pieces sharing their ends.
        const size_t piece = 65535;
        for (size_t i = 0;;) {
            const size_t m = std::min(piece, n - i);
            if (!piece_(i, m)) return false;
            if (i + m >= n) return true;
            i += m - 1;
        }
    }

    bool piece_(size_t from, size_t n) {
        uint32_t* q = path_.data() + from;
        // smoothing, exact in sixteenths: two passes of (a + 2b + c) / 4
        if (n >= 4) {
            for (int pass = 0; pass < 2; pass++) {
                uint32_t prev = q[0];
                for (size_t i = 1; i + 1 < n; i++) {
                    const uint32_t cur = q[i];
                    q[i] = pack((qx(prev) + 2 * qx(cur) + qx(q[i + 1])) / 4, (qy(prev) + 2 * qy(cur) + qy(q[i + 1])) / 4);
                    prev = cur;
                }
            }
        }
        out_.clear();
        if (n < 3) {
            for (size_t i = 0; i < n; i++) out_.emplace_back(static_cast<float>(qx(q[i])) / 16.0f, static_cast<float>(qy(q[i])) / 16.0f);
        } else {
            dp(q, n);
        }
        if (out_.size() < 2) return true;
        double len = 0;
        for (size_t i = 1; i < out_.size(); i++) len += std::hypot(static_cast<double>(out_[i].x - out_[i - 1].x), static_cast<double>(out_[i].y - out_[i - 1].y));
        if (len < o_.minLen) return true;
        st_.strokes++;
        return emit_(out_);
    }

    void dp(const uint32_t* q, size_t n);

    const BitImage& s_;
    const CenterlineOptions& o_;
    const std::function<bool(const Stroke&)>& emit_;
    CenterlineStats& st_;
    int w_, h_;
    std::vector<uint32_t> path_;
    uint32_t last_ = 0, beforeLast_ = 0;
    std::vector<uint16_t> dst_;
    std::vector<std::pair<int, int>> stack_;
    Stroke out_;

};

// OpenCV's approxPolyDP_ (modules/imgproc/src/approx.cpp, 4.x) over a point
// accessor, writing indices of the source points. Returns the point count.
template <typename Get>
int approxPolyDPIdx(Get get, int count0, bool isClosed0, double eps, std::vector<uint16_t>& dstIdx,
                    std::vector<std::pair<int, int>>& stack) {
    struct P {
        float x, y;
    };
    int initIters = 3;
    std::pair<int, int> slice(0, 0), rightSlice(0, 0);
    P startPt{-1000000.0f, -1000000.0f}, endPt{0, 0}, pt{0, 0};
    int i = 0, pos = 0, wpos, count = count0, newCount = 0;
    int startIdx = 0;
    bool isClosed = isClosed0;
    bool leEps = false;
    stack.clear();
    dstIdx.assign(static_cast<size_t>(count0) + 1, 0);
    if (count == 0) return 0;
    auto at = [&](int k) {
        float x, y;
        get(k, x, y);
        return P{x, y};
    };
    auto readPt = [&](P& p, int& ps, int& idx) {
        p = at(ps);
        idx = ps;
        if (++ps >= count) ps = 0;
    };
    eps *= eps;
    if (!isClosed) {
        rightSlice.first = count;
        endPt = at(0);
        startPt = at(count - 1);
        if (startPt.x != endPt.x || startPt.y != endPt.y) {
            slice.first = 0;
            slice.second = count - 1;
            stack.push_back(slice);
        } else {
            isClosed = true;
            initIters = 1;
        }
    }
    if (isClosed) {
        rightSlice.first = 0;
        for (i = 0; i < initIters; i++) {
            double maxDist = 0;
            pos = (pos + rightSlice.first) % count;
            readPt(startPt, pos, startIdx);
            for (int j = 1; j < count; j++) {
                int dummy;
                readPt(pt, pos, dummy);
                const double dx = pt.x - startPt.x, dy = pt.y - startPt.y;
                const double dist = dx * dx + dy * dy;
                if (dist > maxDist) {
                    maxDist = dist;
                    rightSlice.first = j;
                }
            }
            leEps = maxDist <= eps;
        }
        if (!leEps) {
            rightSlice.second = slice.first = pos % count;
            slice.second = rightSlice.first = (rightSlice.first + slice.first) % count;
            stack.push_back(rightSlice);
            stack.push_back(slice);
        } else {
            dstIdx[static_cast<size_t>(newCount++)] = static_cast<uint16_t>(startIdx);
        }
    }
    while (!stack.empty()) {
        slice = stack.back();
        stack.pop_back();
        endPt = at(slice.second);
        pos = slice.first;
        readPt(startPt, pos, startIdx);
        if (pos != slice.second) {
            const double dx = static_cast<double>(endPt.x - startPt.x), dy = static_cast<double>(endPt.y - startPt.y);
            const double segLen2 = dx * dx + dy * dy;
            double maxD = 0;
            while (pos != slice.second) {
                int idx;
                readPt(pt, pos, idx);
                const double projection = static_cast<double>(pt.x - startPt.x) * dx + static_cast<double>(pt.y - startPt.y) * dy;
                double d2;
                if (projection < 0) {
                    d2 = (static_cast<double>(pt.x - startPt.x) * static_cast<double>(pt.x - startPt.x) +
                          static_cast<double>(pt.y - startPt.y) * static_cast<double>(pt.y - startPt.y)) * segLen2;
                } else if (projection > segLen2) {
                    d2 = (static_cast<double>(pt.x - endPt.x) * static_cast<double>(pt.x - endPt.x) +
                          static_cast<double>(pt.y - endPt.y) * static_cast<double>(pt.y - endPt.y)) * segLen2;
                } else {
                    const double dist = static_cast<double>(pt.y - startPt.y) * dx - static_cast<double>(pt.x - startPt.x) * dy;
                    d2 = dist * dist;
                }
                if (d2 > maxD) {
                    maxD = d2;
                    rightSlice.first = (pos + count - 1) % count;
                }
            }
            leEps = !(maxD > eps * segLen2);
        } else {
            leEps = true;
            startPt = at(slice.first);
            startIdx = slice.first;
        }
        if (leEps) {
            dstIdx[static_cast<size_t>(newCount++)] = static_cast<uint16_t>(startIdx);
        } else {
            rightSlice.second = slice.second;
            slice.second = rightSlice.first;
            stack.push_back(rightSlice);
            stack.push_back(slice);
        }
    }
    if (!isClosed) dstIdx[static_cast<size_t>(newCount++)] = static_cast<uint16_t>(count - 1);

    // the final clean-up of nearly straight points
    isClosed = isClosed0;
    count = newCount;
    pos = isClosed ? count - 1 : 0;
    auto readDst = [&](int& ps) {
        const int v = dstIdx[static_cast<size_t>(ps)];
        if (++ps >= count) ps = 0;
        return v;
    };
    int startI = readDst(pos);
    wpos = pos;
    int ptI = readDst(pos);
    for (i = !isClosed; i < count - !isClosed && newCount > 2; i++) {
        const int endI = readDst(pos);
        const P s = at(startI), p = at(ptI), e = at(endI);
        const double dx = static_cast<double>(e.x - s.x), dy = static_cast<double>(e.y - s.y);
        const double dist = std::fabs(static_cast<double>(p.x - s.x) * dy - static_cast<double>(p.y - s.y) * dx);
        const double inner = static_cast<double>(p.x - s.x) * static_cast<double>(e.x - p.x) + static_cast<double>(p.y - s.y) * static_cast<double>(e.y - p.y);
        if (dist * dist <= 0.5 * eps * (dx * dx + dy * dy) && (dx != 0 || dy != 0) && inner >= 0) {
            newCount--;
            dstIdx[static_cast<size_t>(wpos)] = static_cast<uint16_t>(endI);
            startI = endI;
            if (++wpos >= count) wpos = 0;
            ptI = readDst(pos);
            i++;
            continue;
        }
        dstIdx[static_cast<size_t>(wpos)] = static_cast<uint16_t>(ptI);
        startI = ptI;
        if (++wpos >= count) wpos = 0;
        ptI = endI;
    }
    if (!isClosed) dstIdx[static_cast<size_t>(wpos)] = static_cast<uint16_t>(ptI);
    return newCount;
}

void Tracer::dp(const uint32_t* q, size_t n) {
    const int k = approxPolyDPIdx([q](int i, float& x, float& y) {
                                      x = static_cast<float>(qx(q[i])) / 16.0f;
                                      y = static_cast<float>(qy(q[i])) / 16.0f;
                                  },
                                  static_cast<int>(n), false, o_.eps, dst_, stack_);
    for (int i = 0; i < k; i++) {
        const uint32_t p = q[dst_[static_cast<size_t>(i)]];
        out_.emplace_back(static_cast<float>(qx(p)) / 16.0f, static_cast<float>(qy(p)) / 16.0f);
    }
}

}  // namespace

bool thinZhangSuen(BitImage& m, Progress* progress) {
    if (m.empty()) return true;
    const int h = m.height();
    std::vector<uint8_t> prev(m.stride()), cur(m.stride());
    for (;;) {
        bool changed = false;
        for (int step = 0; step < 2; step++) {
            for (int y = 0; y < h; y++) {
                if (progress && (y & 31) == 0 && progress->cancelled()) return false;
                zsRow(m, y, step, cur, changed);
                if (y > 0) applyRemovals(m, y - 1, prev);
                std::swap(prev, cur);
            }
            applyRemovals(m, h - 1, prev);
        }
        if (!changed) return true;
    }
}

Status traceCenterlines(const BitImage& skeleton, const CenterlineOptions& opt, const std::function<bool(const Stroke&)>& emit,
                        CenterlineStats* stats, Progress* progress) {
    CenterlineStats local;
    CenterlineStats& st = stats ? *stats : local;
    st = CenterlineStats();
    if (skeleton.empty()) return Status::Ok();
    if (skeleton.width() > 2047 || skeleton.height() > 2047)
        return makeError(ErrorCode::TooLarge, "The line image is too large to trace");
    Tracer t(skeleton, opt, emit, st);
    return t.run(progress);
}

void smoothChain(Stroke& p, int passes) {
    const size_t n = p.size();
    if (n < 4) return;
    for (int pass = 0; pass < passes; pass++) {
        Pt prev = p[0];
        for (size_t i = 1; i + 1 < n; i++) {
            const Pt cur = p[i];
            p[i] = Pt((prev.x + 2.0f * cur.x + p[i + 1].x) / 4.0f, (prev.y + 2.0f * cur.y + p[i + 1].y) / 4.0f);
            prev = cur;
        }
    }
}

void approxPolyDP(const Stroke& in, double eps, bool closed, Stroke& out) {
    out.clear();
    if (in.size() < 3) {
        out = in;
        return;
    }
    if (in.size() > 65535) {   // beyond the 16-bit indices: kept as it is
        out = in;
        return;
    }
    std::vector<uint16_t> idx;
    std::vector<std::pair<int, int>> stack;
    const int k = approxPolyDPIdx([&in](int i, float& x, float& y) {
                                      x = in[static_cast<size_t>(i)].x;
                                      y = in[static_cast<size_t>(i)].y;
                                  },
                                  static_cast<int>(in.size()), closed, eps, idx, stack);
    for (int i = 0; i < k; i++) out.push_back(in[idx[static_cast<size_t>(i)]]);
}

}  // namespace sot

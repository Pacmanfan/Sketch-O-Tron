#include "drawing/line_drawing.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "common/arena.h"
#include "common/util.h"
#include "drawing/centerline.h"
#include "drawing/stroke_store.h"

namespace sot {

namespace {

const Status kCancelled(ErrorCode::Cancelled, "Processing was cancelled");

Status oom() { return makeError(ErrorCode::OutOfMemory, "Not enough memory for the line drawing"); }

// ---- the Gaussian of the prototype's gblur(mode "q8") -------------------------------
// Kernel to 3 sigma, Q12 weights (rounded half to even, the centre takes the
// remainder), 8-bit results, replicated borders. Under sigma 0.15 there is no blur.
struct Kernel {
    int R = 0;
    ScratchVector<int32_t> w;
    bool identity = true;
};

Kernel makeKernel(double sigma) {
    Kernel k;
    if (sigma < 0.15) return k;
    k.identity = false;
    k.R = std::max(1, static_cast<int>(std::ceil(3 * sigma)));
    ScratchVector<double> g(static_cast<size_t>(2 * k.R + 1));
    double sum = 0;
    for (int i = -k.R; i <= k.R; i++) {
        g[static_cast<size_t>(i + k.R)] = std::exp(-static_cast<double>(i * i) / (2 * sigma * sigma));
        sum += g[static_cast<size_t>(i + k.R)];
    }
    k.w.resize(g.size());
    int64_t total = 0;
    for (size_t i = 0; i < g.size(); i++) {
        k.w[i] = static_cast<int32_t>(std::nearbyint(g[i] / sum * 4096.0));
        total += k.w[i];
    }
    k.w[static_cast<size_t>(k.R)] += static_cast<int32_t>(4096 - total);
    return k;
}

// Rows of the blurred picture, made in a band: a ring of 2R + 1 rows blurred
// across, the asked row then blurred down. Rows are asked mostly in order.
class BandBlur {
public:
    bool init(const uint8_t* src, int w, int h, int stride, double sigma) {
        src_ = src;
        w_ = w;
        h_ = h;
        stride_ = stride;
        k_ = makeKernel(sigma);
        if (k_.identity) return true;
        const size_t n = static_cast<size_t>(2 * k_.R + 1);
        ring_.assign(n * static_cast<size_t>(w), 0);
        held_.assign(n, -1);
        out_[0].assign(static_cast<size_t>(w), 0);
        out_[1].assign(static_cast<size_t>(w), 0);
        return true;
    }
    // The blurred source row y (0 <= y < h).
    const uint8_t* row(int y) {
        if (k_.identity) return src_ + static_cast<size_t>(y) * static_cast<size_t>(stride_);
        for (int i = 0; i < 2; i++)
            if (outY_[i] == y) return out_[i].data();
        const int slot = next_;
        next_ ^= 1;
        uint8_t* o = out_[slot].data();
        const int R = k_.R, n = 2 * R + 1;
        const uint8_t* rows[64];
        for (int i = 0; i < n; i++) rows[i] = across(clampT(y - R + i, 0, h_ - 1));
        for (int x = 0; x < w_; x++) {
            int32_t acc = 0;
            for (int i = 0; i < n; i++) acc += k_.w[static_cast<size_t>(i)] * rows[i][x];
            o[x] = static_cast<uint8_t>((acc + 2048) >> 12);
        }
        outY_[slot] = y;
        return o;
    }
    size_t bytes() const { return ring_.size() + out_[0].size() + out_[1].size(); }

private:
    // Source row r blurred across (cached in the ring).
    const uint8_t* across(int r) {
        const int n = 2 * k_.R + 1;
        const int slot = r % n;
        uint8_t* d = ring_.data() + static_cast<size_t>(slot) * static_cast<size_t>(w_);
        if (held_[static_cast<size_t>(slot)] == r) return d;
        const uint8_t* s = src_ + static_cast<size_t>(r) * static_cast<size_t>(stride_);
        const int R = k_.R;
        for (int x = 0; x < w_; x++) {
            int32_t acc = 0;
            for (int i = 0; i < n; i++) acc += k_.w[static_cast<size_t>(i)] * s[clampT(x - R + i, 0, w_ - 1)];
            d[x] = static_cast<uint8_t>((acc + 2048) >> 12);
        }
        held_[static_cast<size_t>(slot)] = r;
        return d;
    }
    const uint8_t* src_ = nullptr;
    int w_ = 0, h_ = 0, stride_ = 0;
    Kernel k_;
    ScratchVector<uint8_t> ring_;
    ScratchVector<int> held_;
    ScratchVector<uint8_t> out_[2];
    int outY_[2] = {-1, -1};
    int next_ = 0;
};

// OpenCV's INTER_LINEAR resize of a float image (src value = byte / 255),
// one output pixel at a time from two blurred source rows: the same
// coefficients and the same order of operations as cv::resize.
class Bilinear {
public:
    void init(int sw, int sh, int dw, int dh) {
        sw_ = sw;
        sh_ = sh;
        sx_ = 1.0 / (static_cast<double>(dw) / sw);
        sy_ = 1.0 / (static_cast<double>(dh) / sh);
        for (int i = 0; i < 256; i++) lut_[i] = static_cast<float>(i / 255.0);
    }
    // The source column of output column dx and its weight (no table: a
    // table at the working width would cost 6 bytes a column).
    void colOf(int dx, int& s, float& fx) const {
        fx = static_cast<float>((dx + 0.5) * sx_ - 0.5);
        s = static_cast<int>(std::floor(fx));
        fx -= static_cast<float>(s);
        if (s < 0) {
            fx = 0;
            s = 0;
        }
        if (s >= sw_ - 1) {
            fx = 0;
            s = sw_ - 1;
        }
    }
    // The source rows of output row dy and their weights.
    void rowOf(int dy, int& r0, int& r1, float& b0, float& b1) const {
        float fy = static_cast<float>((dy + 0.5) * sy_ - 0.5);
        const int s = static_cast<int>(std::floor(fy));
        fy -= static_cast<float>(s);
        r0 = clampT(s, 0, sh_ - 1);
        r1 = clampT(s + 1, 0, sh_ - 1);
        b0 = 1.f - fy;
        b1 = fy;
    }
    float at(const uint8_t* S0, const uint8_t* S1, float b0, float b1, int s, float fx) const {
        float t0, t1;
        if (s >= sw_ - 1) {
            t0 = lut_[S0[s]];
            t1 = lut_[S1[s]];
        } else {
            const float a0 = 1.f - fx, a1 = fx;
            t0 = lut_[S0[s]] * a0 + lut_[S0[s + 1]] * a1;
            t1 = lut_[S1[s]] * a0 + lut_[S1[s + 1]] * a1;
        }
        return t0 * b0 + t1 * b1;
    }

private:
    int sw_ = 0, sh_ = 0;
    double sx_ = 1, sy_ = 1;
    float lut_[256];
};

double polyLength(const Stroke& s) {
    double l = 0;
    for (size_t i = 1; i < s.size(); i++) l += std::hypot(static_cast<double>(s[i].x - s[i - 1].x), static_cast<double>(s[i].y - s[i - 1].y));
    return l;
}

}  // namespace

// ---- tiers -------------------------------------------------------------------------

const std::vector<LineTier>& lineTiers() {
    static const std::vector<LineTier> t = {
        // Stages A-C measured on the host (line_drawing_stages_fit_each_tier, nine
        // pictures, 2026-12-05): 28,328 / 28,328 / 17,744 / 10,608 / 7,032 bytes.
        {1, 1.0, 1024, 4, 2, 44u * 1024u, 31u * 1024u},
        {2, 1.0, 384, 2, 2, 31u * 1024u, 31u * 1024u},
        {3, 0.75, 384, 2, 4, 19u * 1024u, 19u * 1024u},
        {4, 0.5, 256, 2, 4, 13u * 1024u, 12u * 1024u},
        {5, 160.0 / 519.0, 64, 2, 8, 7u * 1024u, 7u * 1024u},
    };
    return t;
}

const LineTier* chooseLineTier(size_t budget) { return chooseLineTier(budget, budget); }

const LineTier* chooseLineTier(size_t strokesBudget, size_t routeBudget) {
    for (const auto& t : lineTiers())
        if (strokesBudget == static_cast<size_t>(-1) || (t.strokeNeeds <= strokesBudget && t.needs <= routeBudget)) return &t;
    return nullptr;
}

void lineWorkingSize(int srcW, int srcH, double K, double innerW, double innerH, int& w, int& h) {
    const double s = std::min(innerW * K / srcW, innerH * K / srcH);
    w = std::max(1, static_cast<int>(std::nearbyint(srcW * s)));
    h = std::max(1, static_cast<int>(std::nearbyint(srcH * s)));
}

// ---- ink map ------------------------------------------------------------------------

bool InkMap::create(int w, int h, int cell) {
    w_ = w;
    h_ = h;
    cell_ = std::max(1, cell);
    return bits_.create((w + cell_ - 1) / cell_, (h + cell_ - 1) / cell_);
}

double InkMap::paper(double ax, double ay, double bx, double by) const {
    const double len = std::hypot(bx - ax, by - ay);
    if (w_ <= 0) return len;
    int bare = 0;
    const double step = 1.0 / 23.0;
    for (int i = 0; i < 24; i++) {
        const double t = i == 23 ? 1.0 : i * step;
        const int x = clampT(static_cast<int>(std::nearbyint(ax + (bx - ax) * t)), 0, w_ - 1);
        const int y = clampT(static_cast<int>(std::nearbyint(ay + (by - ay) * t)), 0, h_ - 1);
        if (!dark(x, y)) bare++;
    }
    return bare / 24.0 * len;
}

// ---- stage A: XDoG lines ------------------------------------------------------------

Status lineEdgeMask(const uint8_t* src, int srcW, int srcH, int stride, int w, int h, double K, const LineDrawingParams& prm,
                    BitImage& out, Progress* progress) {
    const double sc = static_cast<double>(w) / srcW;   // working pixels per source pixel
    BandBlur g1, g2;
    g1.init(src, srcW, srcH, stride, prm.sigma * K / sc);
    g2.init(src, srcW, srcH, stride, prm.sigma * prm.kRatio * K / sc);
    Bilinear up;
    up.init(srcW, srcH, w, h);
    if (!out.create(w, h)) return oom();
    const float T = static_cast<float>(prm.eps + std::atanh(prm.edge - 1.0) / prm.phi);
    const float c1 = static_cast<float>(1 + prm.p), c2 = static_cast<float>(prm.p);
    for (int y = 0; y < h; y++) {
        if (progress && (y & 7) == 0 && progress->cancelled()) return kCancelled;
        int r0, r1;
        float b0, b1;
        up.rowOf(y, r0, r1, b0, b1);
        const uint8_t* a0 = g1.row(r0);
        const uint8_t* a1 = g1.row(r1);
        const uint8_t* c0 = g2.row(r0);
        const uint8_t* cc1 = g2.row(r1);
        for (int x = 0; x < w; x++) {
            int sx;
            float fx;
            up.colOf(x, sx, fx);
            const float v1 = up.at(a0, a1, b0, b1, sx, fx), v2 = up.at(c0, cc1, b0, b1, sx, fx);
            const float d = c1 * v1 - c2 * v2;
            if (d < T) out.set(x, y);
        }
    }
    return Status::Ok();
}

// ---- specks -------------------------------------------------------------------------

bool removeSpecks(BitImage& m, double minArea, Progress* progress) {
    if (minArea <= 1.0) return true;   // every component has at least one pixel
    const size_t A = static_cast<size_t>(std::ceil(minArea));
    ScratchVector<uint32_t> seen, stack;
    const int w = m.width(), h = m.height();
    auto has = [&](uint32_t k) { return std::find(seen.begin(), seen.end(), k) != seen.end(); };
    for (int y = 0; y < h; y++) {
        if (progress && (y & 15) == 0 && progress->cancelled()) return false;
        for (int x = 0; x < w; x++) {
            if (!m.get(x, y)) continue;
            // a component's first pixel in raster order has no set W, NW, N or NE neighbour
            if (m.get(x - 1, y) || m.get(x - 1, y - 1) || m.get(x, y - 1) || m.get(x + 1, y - 1)) continue;
            seen.clear();
            stack.clear();
            const uint32_t k0 = static_cast<uint32_t>(y) * static_cast<uint32_t>(w) + static_cast<uint32_t>(x);
            seen.push_back(k0);
            stack.push_back(k0);
            bool big = A <= 1;
            while (!stack.empty() && !big) {
                const uint32_t k = stack.back();
                stack.pop_back();
                const int cx = static_cast<int>(k % static_cast<uint32_t>(w)), cy = static_cast<int>(k / static_cast<uint32_t>(w));
                for (int dy = -1; dy <= 1 && !big; dy++)
                    for (int dx = -1; dx <= 1; dx++) {
                        const int xx = cx + dx, yy = cy + dy;
                        if (!m.get(xx, yy)) continue;
                        const uint32_t kk = static_cast<uint32_t>(yy) * static_cast<uint32_t>(w) + static_cast<uint32_t>(xx);
                        if (has(kk)) continue;
                        seen.push_back(kk);
                        stack.push_back(kk);
                        if (seen.size() >= A) {
                            big = true;
                            break;
                        }
                    }
            }
            if (!big)
                for (uint32_t k : seen) m.reset(static_cast<int>(k % static_cast<uint32_t>(w)), static_cast<int>(k / static_cast<uint32_t>(w)));
        }
    }
    return true;
}

// ---- stage C: tone ------------------------------------------------------------------

Status lineToneMask(const uint8_t* src, int srcW, int srcH, int stride, int w, int h, double K, const LineDrawingParams& prm,
                    double level, BitImage& out, Progress* progress) {
    const double sc = static_cast<double>(w) / srcW;
    BandBlur g;
    g.init(src, srcW, srcH, stride, prm.toneBlur * K / sc);
    Bilinear up;
    up.init(srcW, srcH, w, h);
    if (!out.create(w, h)) return oom();
    const float L = static_cast<float>(level);
    for (int y = 0; y < h; y++) {
        if (progress && (y & 7) == 0 && progress->cancelled()) return kCancelled;
        int r0, r1;
        float b0, b1;
        up.rowOf(y, r0, r1, b0, b1);
        const uint8_t* a0 = g.row(r0);
        const uint8_t* a1 = g.row(r1);
        for (int x = 0; x < w; x++) {
            int sx;
            float fx;
            up.colOf(x, sx, fx);
            if (up.at(a0, a1, b0, b1, sx, fx) < L) out.set(x, y);
        }
    }
    const double s = prm.spacing * K * prm.island;
    if (!removeSpecks(out, s * s, progress)) return kCancelled;
    return Status::Ok();
}

// The hatching of tools/vectorize and the prototype's hatch_stream: lines
// at spacing/2 + k * spacing along the normal, sampled every half pixel;
// a run inside the mask of at least minRun becomes a stroke; then, line
// pair by line pair, each run's end (serpentine: forward on even lines) is
// joined to the nearest free start on the next line within joinReach
// spacings whose segment stays inside the mask.
bool hatchMask(const BitImage& mask, double spacing, double angleDeg, double minRun, double joinReach,
               const std::function<bool(const Stroke&)>& emit, Progress* progress) {
    const int W = mask.width(), H = mask.height();
    if (W <= 0 || H <= 0 || spacing <= 0) return true;
    const double t = angleDeg * 3.14159265358979323846 / 180.0;
    const double d0 = std::cos(t), d1 = std::sin(t), n0 = -std::sin(t), n1 = std::cos(t);
    const double cx[4] = {0, static_cast<double>(W), 0, static_cast<double>(W)}, cy[4] = {0, 0, static_cast<double>(H), static_cast<double>(H)};
    double pnMin = 1e300, pnMax = -1e300, pdMin = 1e300, pdMax = -1e300;
    for (int i = 0; i < 4; i++) {
        const double pn = cx[i] * n0 + cy[i] * n1, pd = cx[i] * d0 + cy[i] * d1;
        pnMin = std::min(pnMin, pn);
        pnMax = std::max(pnMax, pn);
        pdMin = std::min(pdMin, pd);
        pdMax = std::max(pdMax, pd);
    }
    // numpy.arange(pdMin, pdMax, 0.5)
    const size_t nts = static_cast<size_t>(std::max(0.0, std::ceil((pdMax - pdMin) / 0.5)));
    const double second = pdMin + 0.5, delta = second - pdMin;
    auto ts = [&](size_t i) { return i == 0 ? pdMin : (i == 1 ? second : pdMin + static_cast<double>(i) * delta); };
    struct Run {
        double ax, ay, bx, by;
    };
    auto runsOf = [&](double off, ScratchVector<Run>& runs) {
        runs.clear();
        size_t a = 0;
        bool in = false;
        for (size_t i = 0; i <= nts; i++) {
            bool inside = false;
            if (i < nts) {
                const double x = off * n0 + ts(i) * d0, y = off * n1 + ts(i) * d1;
                const int xi = static_cast<int>(std::nearbyint(x)), yi = static_cast<int>(std::nearbyint(y));
                inside = xi >= 0 && xi < W && yi >= 0 && yi < H && mask.get(xi, yi);
            }
            if (inside && !in) {
                a = i;
                in = true;
            } else if (!inside && in) {
                in = false;
                if (static_cast<double>(i - a) * 0.5 >= minRun) {
                    const size_t b = i - 1;
                    runs.push_back({off * n0 + ts(a) * d0, off * n1 + ts(a) * d1, off * n0 + ts(b) * d0, off * n1 + ts(b) * d1});
                }
            }
        }
    };
    ScratchVector<double> offs;
    for (double off = pnMin + spacing / 2; off < pnMax; off += spacing) offs.push_back(off);
    ScratchVector<Run> cur, nxt;
    Stroke st(2);
    // the runs, line by line
    for (size_t li = 0; li < offs.size(); li++) {
        if (progress && (li & 7) == 0 && progress->cancelled()) return false;
        runsOf(offs[li], cur);
        for (const Run& r : cur) {
            st[0] = Pt(static_cast<float>(r.ax), static_cast<float>(r.ay));
            st[1] = Pt(static_cast<float>(r.bx), static_cast<float>(r.by));
            if (!emit(st)) return false;
        }
    }
    // the joins, line pair by line pair
    auto insideSeg = [&](double px, double py, double qx, double qy) {
        const int m = std::max(2, static_cast<int>(std::hypot(qx - px, qy - py) * 2));
        const double step = 1.0 / (m - 1);
        for (int i = 0; i < m; i++) {
            const double s = i == m - 1 ? 1.0 : i * step;
            const int xx = static_cast<int>(std::nearbyint(px + (qx - px) * s)), yy = static_cast<int>(std::nearbyint(py + (qy - py) * s));
            if (!(xx >= 0 && xx < W && yy >= 0 && yy < H && mask.get(xx, yy))) return false;
        }
        return true;
    };
    if (!offs.empty()) runsOf(offs[0], cur);
    ScratchVector<size_t> order;
    ScratchVector<char> taken;
    for (size_t li = 0; li + 1 < offs.size(); li++) {
        if (progress && (li & 7) == 0 && progress->cancelled()) return false;
        runsOf(offs[li + 1], nxt);
        const bool fwd = li % 2 == 0;
        order.resize(cur.size());
        for (size_t i = 0; i < cur.size(); i++) order[i] = i;
        auto endX = [&](size_t i) { return fwd ? cur[i].bx : cur[i].ax; };
        auto endY = [&](size_t i) { return fwd ? cur[i].by : cur[i].ay; };
        std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
            if (endY(a) != endY(b)) return endY(a) < endY(b);
            return endX(a) < endX(b);
        });
        taken.assign(nxt.size(), 0);
        for (size_t i : order) {
            const double ex = endX(i), ey = endY(i);
            long best = -1;
            double bd = 0;
            for (size_t j = 0; j < nxt.size(); j++) {
                if (taken[j]) continue;
                const double sx = fwd ? nxt[j].bx : nxt[j].ax, sy = fwd ? nxt[j].by : nxt[j].ay;
                const double dd = std::hypot(sx - ex, sy - ey);
                if (dd <= spacing * joinReach && (best < 0 || dd < bd) && insideSeg(ex, ey, sx, sy)) {
                    best = static_cast<long>(j);
                    bd = dd;
                }
            }
            if (best >= 0) {
                taken[static_cast<size_t>(best)] = 1;
                const Run& r = nxt[static_cast<size_t>(best)];
                st[0] = Pt(static_cast<float>(ex), static_cast<float>(ey));
                st[1] = Pt(static_cast<float>(fwd ? r.bx : r.ax), static_cast<float>(fwd ? r.by : r.ay));
                if (!emit(st)) return false;
            }
        }
        std::swap(cur, nxt);
    }
    return true;
}

// ---- ink map ------------------------------------------------------------------------

Status lineInkMap(const uint8_t* src, int srcW, int srcH, int stride, int w, int h, double K, const LineDrawingParams& prm,
                  double cellUnits, InkMap& out, Progress* progress) {
    // The picture at the working size (bilinear, rounded to bytes), blurred
    // there with a ring of rows, dark below inkDark, widened by an ellipse
    // of half the stylus line, marked on cells of cellUnits.
    const int cell = std::max(1, static_cast<int>(std::nearbyint(cellUnits * K)));
    if (!out.create(w, h, cell)) return oom();
    Bilinear up;
    up.init(srcW, srcH, w, h);
    const Kernel k = makeKernel(prm.inkBlur * K);
    const int R = k.identity ? 0 : k.R, n = 2 * R + 1;
    ScratchVector<uint8_t> ring(static_cast<size_t>(n) * static_cast<size_t>(w)), held(static_cast<size_t>(n), 0);
    ScratchVector<int> heldRow(static_cast<size_t>(n), -1);
    ScratchVector<uint8_t> line(static_cast<size_t>(w));
    // the structuring element: cv2's ellipse of radius rr (none under half a pixel)
    const double r = prm.inkLine * K / 2;
    ScratchVector<int> span;   // half-width of each row of the ellipse
    if (r >= 0.5) {
        const int rr = std::max(1, static_cast<int>(std::nearbyint(r)));
        // cv::getStructuringElement(MORPH_ELLIPSE, (2rr+1, 2rr+1))
        const double inv_r2 = 1.0 / (static_cast<double>(rr) * rr);
        for (int i = 0; i < 2 * rr + 1; i++) {
            const int dy = i - rr;
            int j1 = 0, j2 = 0;
            if (std::abs(dy) <= rr) {
                const int dx = static_cast<int>(std::nearbyint(rr * std::sqrt((static_cast<double>(rr) * rr - dy * dy) * inv_r2)));
                j1 = std::max(rr - dx, 0);
                j2 = std::min(rr + dx + 1, 2 * rr + 1);
            }
            span.push_back(j2 > j1 ? (j2 - j1) / 2 : -1);
        }
    } else {
        span.push_back(0);
    }
    const int sr = static_cast<int>(span.size()) / 2;
    auto workingRow = [&](int y) -> const uint8_t* {   // picture row y at the working size, blurred across
        const int slot = y % n;
        uint8_t* d = ring.data() + static_cast<size_t>(slot) * static_cast<size_t>(w);
        if (heldRow[static_cast<size_t>(slot)] == y) return d;
        int r0, r1;
        float b0, b1;
        up.rowOf(y, r0, r1, b0, b1);
        const uint8_t* S0 = src + static_cast<size_t>(r0) * static_cast<size_t>(stride);
        const uint8_t* S1 = src + static_cast<size_t>(r1) * static_cast<size_t>(stride);
        for (int x = 0; x < w; x++) {
            int sx;
            float fx;
            up.colOf(x, sx, fx);
            const float v = clampT(up.at(S0, S1, b0, b1, sx, fx), 0.0f, 1.0f);
            line[static_cast<size_t>(x)] = static_cast<uint8_t>(std::nearbyint(v * 255.0f));
        }
        if (k.identity) {
            std::copy(line.begin(), line.end(), d);
        } else {
            for (int x = 0; x < w; x++) {
                int32_t acc = 0;
                for (int i = 0; i < n; i++) acc += k.w[static_cast<size_t>(i)] * line[static_cast<size_t>(clampT(x - R + i, 0, w - 1))];
                d[x] = static_cast<uint8_t>((acc + 2048) >> 12);
            }
        }
        heldRow[static_cast<size_t>(slot)] = y;
        return d;
    };
    const float dark = static_cast<float>(prm.inkDark);
    const uint8_t* rows[64];
    for (int y = 0; y < h; y++) {
        if (progress && (y & 7) == 0 && progress->cancelled()) return kCancelled;
        for (int i = 0; i < n; i++) rows[i] = workingRow(clampT(y - R + i, 0, h - 1));
        for (int x = 0; x < w; x++) {
            float v;
            if (k.identity) {   // (never at the tiers: inkBlur * K >= 0.15)
                v = rows[0][x] / 255.0f;
            } else {
                int32_t acc = 0;
                for (int i = 0; i < n; i++) acc += k.w[static_cast<size_t>(i)] * rows[i][x];
                v = static_cast<float>(((acc + 2048) >> 12) / 255.0);
            }
            if (!(v < dark)) continue;
            for (int i = 0; i < static_cast<int>(span.size()); i++) {
                if (span[static_cast<size_t>(i)] < 0) continue;
                const int yy = y + i - sr;
                for (int dx = -span[static_cast<size_t>(i)]; dx <= span[static_cast<size_t>(i)]; dx++) out.markPixel(x + dx, yy);
            }
        }
    }
    return Status::Ok();
}

// ---- stages A-C ---------------------------------------------------------------------

Status lineDrawingStrokes(const uint8_t* src, int srcW, int srcH, int stride, int w, int h, const LineTier& tier,
                          const LineDrawingParams& prm, StrokeStore& out, InkMap& ink,
                          LineDrawingStats* stats, Progress* progress) {
    LineDrawingStats local;
    LineDrawingStats& st = stats ? *stats : local;
    st = LineDrawingStats();
    st.w = w;
    st.h = h;
    if (!src || srcW < 1 || srcH < 1 || w < 1 || h < 1) return makeError(ErrorCode::InvalidArgument, "No picture to draw");
    out.describe(w, h, false);   // the working frame, for the route (before the first stroke only)
    const double K = tier.K;
    auto setProgress = [&](int p) {
        if (progress) progress->set(p);
    };
    auto add = [&](const Stroke& s) {
        if (s.size() < 2 || polyLength(s) < 1e-3) return true;   // nothing the route could draw
        st.points += s.size();
        return out.add(s);
    };
    Status s;
    {   // A + B
        BitImage edge;
        s = lineEdgeMask(src, srcW, srcH, stride, w, h, K, prm, edge, progress);
        if (!s.ok()) return s;
        if (!removeSpecks(edge, (prm.speck * K) * (prm.speck * K), progress)) return kCancelled;
        st.edgePixels = edge.count();
        setProgress(25);
        if (!thinZhangSuen(edge, progress)) return kCancelled;
        setProgress(40);
        CenterlineOptions co;
        co.spur = prm.spur * K;
        co.eps = prm.simplify * K;
        co.minLen = prm.minLen * K;
        CenterlineStats cs;
        s = traceCenterlines(edge, co, [&](const Stroke& k) {
            st.lineStrokes++;
            return add(k);
        }, &cs, progress);
        st.skeletonPixels = cs.skeletonPixels;
        st.nodes = cs.nodes;
        st.longestChain = cs.longestChain;
        if (!s.ok()) return s.code == ErrorCode::Cancelled && !out.failure().ok() ? out.failure() : s;
    }
    setProgress(55);
    for (int i = 0; i < 2; i++) {   // C
        BitImage tone;
        s = lineToneMask(src, srcW, srcH, stride, w, h, K, prm, prm.levels[i], tone, progress);
        if (!s.ok()) return s;
        const bool ok = hatchMask(tone, prm.spacing * K, prm.angle + i * prm.angleStep, prm.minRun * K, prm.joinReach, [&](const Stroke& k) {
            st.hatchStrokes++;
            return add(k);
        }, progress);
        if (!ok) return !out.failure().ok() ? out.failure() : kCancelled;
        setProgress(75 + 10 * i);
    }
    // the ink map, for the route
    s = lineInkMap(src, srcW, srcH, stride, w, h, K, prm, tier.inkCell, ink, progress);
    if (!s.ok()) return s;
    setProgress(100);
    return Status::Ok();
}

}  // namespace sot

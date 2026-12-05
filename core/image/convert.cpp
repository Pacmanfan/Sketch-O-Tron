#include "image/convert.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>

#include "common/util.h"

namespace sot {

namespace {
const Status kCancelled(ErrorCode::Cancelled, "Processing was cancelled");
Status oom() { return makeError(ErrorCode::OutOfMemory, "Not enough memory to process the image at this detail level"); }

void fillDisc(GrayImage& mask, float cx, float cy, float r) {
    int x0 = static_cast<int>(std::floor(cx - r)), x1 = static_cast<int>(std::ceil(cx + r));
    int y0 = static_cast<int>(std::floor(cy - r)), y1 = static_cast<int>(std::ceil(cy + r));
    for (int y = y0; y <= y1; y++) {
        if (y < 0 || y >= mask.height()) continue;
        for (int x = x0; x <= x1; x++) {
            if (x < 0 || x >= mask.width()) continue;
            float dx = static_cast<float>(x) + 0.5f - cx, dy = static_cast<float>(y) + 0.5f - cy;
            if (dx * dx + dy * dy <= r * r) mask.at(x, y) = 0;
        }
    }
}
}  // namespace

// Area-averaging resample of the rectangle (sx0, sy0, sw, sh) of `src`
// into the rectangle (dx0, dy0, dw, dh) of `dst`, with the source optionally
// rotated by quarter turns. Works straight from the stored artwork into the
// working canvas, so framing needs no intermediate image.
static void resampleInto(const GrayImage& src, int quarterTurns, double sx0, double sy0, double sw, double sh,
                         GrayImage& dst, int dx0, int dy0, int dw, int dh) {
    // Rotated view of the source: (u, v) in rotated coordinates -> source pixel.
    const int W = src.width(), H = src.height();
    auto pixel = [&](int u, int v) -> int {
        switch (quarterTurns & 3) {
            case 1: return src.at(clampT(v, 0, W - 1), clampT(H - 1 - u, 0, H - 1));
            case 2: return src.at(clampT(W - 1 - u, 0, W - 1), clampT(H - 1 - v, 0, H - 1));
            case 3: return src.at(clampT(W - 1 - v, 0, W - 1), clampT(u, 0, H - 1));
            default: return src.at(clampT(u, 0, W - 1), clampT(v, 0, H - 1));
        }
    };
    const double fx = sw / dw, fy = sh / dh;
    for (int y = 0; y < dh; y++) {
        const double v0 = sy0 + y * fy, v1 = sy0 + (y + 1) * fy;
        const int iv0 = static_cast<int>(std::floor(v0)), iv1 = std::max(iv0 + 1, static_cast<int>(std::ceil(v1)));
        for (int x = 0; x < dw; x++) {
            const double u0 = sx0 + x * fx, u1 = sx0 + (x + 1) * fx;
            const int iu0 = static_cast<int>(std::floor(u0)), iu1 = std::max(iu0 + 1, static_cast<int>(std::ceil(u1)));
            double sum = 0, wsum = 0;
            for (int vv = iv0; vv < iv1; vv++) {
                double wy = std::min<double>(vv + 1, v1) - std::max<double>(vv, v0);
                if (wy <= 0) wy = 1e-6;
                for (int uu = iu0; uu < iu1; uu++) {
                    double wx = std::min<double>(uu + 1, u1) - std::max<double>(uu, u0);
                    if (wx <= 0) wx = 1e-6;
                    sum += pixel(uu, vv) * wx * wy;
                    wsum += wx * wy;
                }
            }
            dst.at(dx0 + x, dy0 + y) = static_cast<uint8_t>(clampT(static_cast<int>(sum / wsum + 0.5), 0, 255));
        }
    }
}

FrameFit fitFrame(int srcW, int srcH, const ConversionSettings& s, double boxW, double boxH) {
    FrameFit f;
    srcW = std::max(srcW, 1);
    srcH = std::max(srcH, 1);
    // Crop rectangle in source pixels (percent of the source), kept inside the image.
    const int cx = clampT(srcW * s.get(Param::CropX) / 100, 0, srcW - 1);
    const int cy = clampT(srcH * s.get(Param::CropY) / 100, 0, srcH - 1);
    const int cw = clampT(srcW * s.get(Param::CropW) / 100, 1, srcW - cx);
    const int ch = clampT(srcH * s.get(Param::CropH) / 100, 1, srcH - cy);
    // The same rectangle in the rotated view.
    f.quarterTurns = s.get(Param::Rotation) & 3;
    switch (f.quarterTurns) {
        case 1: f.rx = srcH - cy - ch; f.ry = cx; f.rw = ch; f.rh = cw; break;
        case 2: f.rx = srcW - cx - cw; f.ry = srcH - cy - ch; f.rw = cw; f.rh = ch; break;
        case 3: f.rx = cy; f.ry = srcW - cx - cw; f.rw = ch; f.rh = cw; break;
        default: f.rx = cx; f.ry = cy; f.rw = cw; f.rh = ch; break;
    }
    const double scale = std::min(boxW / f.rw, boxH / f.rh) * s.get(Param::Scale) / 100.0;   // box units per source pixel
    f.w = f.rw * scale;
    f.h = f.rh * scale;
    // A scale above 100 % zooms in: only the visible centre is shown.
    if (f.w > boxW) {
        const double visible = boxW / scale;
        f.rx += (f.rw - visible) / 2;
        f.rw = visible;
        f.w = boxW;
    }
    if (f.h > boxH) {
        const double visible = boxH / scale;
        f.ry += (f.rh - visible) / 2;
        f.rh = visible;
        f.h = boxH;
    }
    return f;
}

FramePlacement framePlacement(int srcW, int srcH, const ConversionSettings& s, double aspect, const ResourceLimits& limits) {
    FramePlacement p;
    p.canvasW = std::min(workingWidthForDetail(s.get(Param::Detail)), limits.maxWorkingWidth);
    p.canvasH = std::max(8, static_cast<int>(std::lround(p.canvasW / aspect)));
    const FrameFit f = fitFrame(srcW, srcH, s, p.canvasW, p.canvasH);
    p.w = clampT(static_cast<int>(std::lround(f.w)), 1, p.canvasW);
    p.h = clampT(static_cast<int>(std::lround(f.h)), 1, p.canvasH);
    p.x = (p.canvasW - p.w) / 2;
    p.y = (p.canvasH - p.h) / 2;
    return p;
}

Status frameImage(const GrayImage& source, const ConversionSettings& s, double aspect,
                  const ResourceLimits& limits, GrayImage& out) {
    if (source.empty()) return makeError(ErrorCode::InvalidArgument, "No image to convert");
    if (aspect < 0.2 || aspect > 5.0) return makeError(ErrorCode::InvalidArgument, "Invalid drawing proportions");
    const FramePlacement p = framePlacement(source.width(), source.height(), s, aspect, limits);
    const FrameFit f = fitFrame(source.width(), source.height(), s, p.canvasW, p.canvasH);
    GrayImage canvas;
    if (!canvas.create(p.canvasW, p.canvasH, 255)) return oom();
    resampleInto(source, f.quarterTurns, f.rx, f.ry, f.rw, f.rh, canvas, p.x, p.y, p.w, p.h);
    out = std::move(canvas);
    return Status::Ok();
}

void applyAdjustments(GrayImage& img, const ConversionSettings& s) {
    if (img.empty()) return;
    uint8_t lut[256];
    const double b = s.get(Param::Brightness) * 1.275;          // +-100 -> +-127.5 levels
    const double c255 = s.get(Param::Contrast) * 2.55;
    const double cf = (259.0 * (c255 + 255.0)) / (255.0 * (259.0 - c255));
    const double g = s.get(Param::Gamma) / 100.0;
    const bool inv = s.get(Param::Invert) != 0;
    for (int i = 0; i < 256; i++) {
        double v = i + b;
        v = cf * (v - 128.0) + 128.0;
        v = clampT(v, 0.0, 255.0);
        v = 255.0 * std::pow(v / 255.0, 1.0 / g);
        if (inv) v = 255.0 - v;
        lut[i] = static_cast<uint8_t>(clampT(static_cast<int>(v + 0.5), 0, 255));
    }
    uint8_t* p = img.data();
    for (size_t i = 0, n = img.size(); i < n; i++) p[i] = lut[p[i]];
}

Status prepareWorkingImage(const GrayImage& source, const ConversionSettings& s, double aspect,
                           const ResourceLimits& limits, GrayImage& out) {
    Status st = frameImage(source, s, aspect, limits, out);
    if (st.ok()) applyAdjustments(out, s);
    return st;
}

Status thresholdImage(const GrayImage& tone, int threshold, GrayImage& mask) {
    GrayImage m;
    if (!m.create(tone.width(), tone.height())) return oom();
    for (size_t i = 0, n = tone.size(); i < n; i++) m.data()[i] = tone.data()[i] < threshold ? 0 : 255;
    mask = std::move(m);
    return Status::Ok();
}

Status floydSteinberg(const GrayImage& tone, int threshold, int strengthPercent, GrayImage& mask, Progress* progress) {
    const int w = tone.width(), h = tone.height();
    GrayImage m;
    if (!m.create(w, h)) return oom();
    // Two rows of integer error (scaled by 16) keep memory at O(width).
    std::vector<int> errBuf(static_cast<size_t>(w + 2) * 2, 0);
    int* cur = errBuf.data() + 1;
    int* next = errBuf.data() + (w + 2) + 1;
    const int strength = clampT(strengthPercent, 0, 100);
    for (int y = 0; y < h; y++) {
        if (progress) {
            if (progress->cancelled()) return kCancelled;
            progress->set(y * 100 / h);
        }
        for (int x = -1; x <= w; x++) next[x] = 0;
        const bool ltr = (y & 1) == 0;   // serpentine scan avoids directional artifacts
        for (int i = 0; i < w; i++) {
            int x = ltr ? i : w - 1 - i;
            int v = tone.at(x, y) * 16 + cur[x];
            int o = v < threshold * 16 ? 0 : 255;
            m.at(x, y) = static_cast<uint8_t>(o);
            int e = (v - o * 16) * strength / 100;
            int d = ltr ? 1 : -1;
            cur[x + d] += e * 7 / 16;
            next[x - d] += e * 3 / 16;
            next[x] += e * 5 / 16;
            next[x + d] += e * 1 / 16;
        }
        std::swap(cur, next);
    }
    mask = std::move(m);
    return Status::Ok();
}

Status bayerDither(const GrayImage& tone, int threshold, int sizeIndex, int spreadPercent, GrayImage& mask) {
    static const uint8_t b2[4] = {0, 2, 3, 1};
    static const uint8_t b4[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    static uint8_t b8[64];
    static bool b8init = false;
    if (!b8init) {
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++) b8[y * 8 + x] = static_cast<uint8_t>(4 * b4[(y % 4) * 4 + (x % 4)] + b2[(y / 4) * 2 + (x / 4)]);
        b8init = true;
    }
    const int n = sizeIndex <= 0 ? 2 : (sizeIndex == 1 ? 4 : 8);
    const uint8_t* m = n == 2 ? b2 : (n == 4 ? b4 : b8);
    GrayImage out;
    if (!out.create(tone.width(), tone.height())) return oom();
    const int cells = n * n;
    for (int y = 0; y < tone.height(); y++) {
        for (int x = 0; x < tone.width(); x++) {
            // Matrix value centred on the threshold; spread scales the pattern depth.
            int offset = ((2 * m[(y % n) * n + (x % n)] + 1) * 255 / (2 * cells) - 127) * spreadPercent / 100;
            out.at(x, y) = tone.at(x, y) < threshold + offset ? 0 : 255;
        }
    }
    mask = std::move(out);
    return Status::Ok();
}

Status halftone(const GrayImage& tone, int spacing, int dotPercent, int pattern, GrayImage& mask, std::vector<Dot>& dots) {
    const int w = tone.width(), h = tone.height();
    GrayImage m;
    if (!m.create(w, h)) return oom();
    dots.clear();
    const int s = clampT(spacing, 2, 64);
    const float scale = static_cast<float>(dotPercent) / 100.0f;
    auto cellDarkness = [&](int cx, int cy) {
        long sum = 0;
        int cnt = 0;
        for (int y = cy - s / 2; y < cy - s / 2 + s; y++)
            for (int x = cx - s / 2; x < cx - s / 2 + s; x++) {
                sum += tone.get(x, y);
                cnt++;
            }
        return 1.0f - static_cast<float>(sum) / (255.0f * static_cast<float>(cnt));
    };
    if (pattern == 2) {   // lines: thickness follows local darkness
        for (int cy = s / 2; cy < h + s; cy += s) {
            for (int x = 0; x < w; x++) {
                float d = cellDarkness(x, cy);
                float half = d * static_cast<float>(s) * 0.5f * scale;
                if (half < 0.3f) continue;
                for (int y = cy - s / 2; y <= cy + s / 2; y++) {
                    if (y < 0 || y >= h) continue;
                    if (std::fabs(static_cast<float>(y) + 0.5f - static_cast<float>(cy)) <= half) m.at(x, y) = 0;
                }
            }
        }
        mask = std::move(m);
        return Status::Ok();
    }
    dots.reserve(static_cast<size_t>(h / s + 1) * static_cast<size_t>(w / s + 2));   // one block, no growth by doubling
    int row = 0;
    for (int cy = s / 2; cy < h; cy += s, row++) {
        int off = (pattern == 1 && (row & 1)) ? s / 2 : 0;
        for (int cx = s / 2 - off; cx < w + s / 2; cx += s) {
            if (cx < 0 || cx >= w) continue;
            float d = cellDarkness(cx, cy);
            float r = scale * static_cast<float>(s) * 0.5f * std::sqrt(d) * 1.1f;
            if (r < 0.4f) continue;
            Dot dot;
            dot.x = static_cast<float>(cx) + 0.5f;
            dot.y = static_cast<float>(cy) + 0.5f;
            dot.r = r;
            dots.push_back(dot);
            fillDisc(m, dot.x, dot.y, r);
        }
    }
    mask = std::move(m);
    return Status::Ok();
}

Status stipple(const GrayImage& tone, int densityPercent, int minSpacing, int distribution, int threshold,
               uint32_t seed, size_t maxPoints, GrayImage& mask, std::vector<Dot>& dots, Progress* progress, bool compact, size_t* wanted) {
    const int w = tone.width(), h = tone.height();
    GrayImage m;
    if (!m.create(w, h)) return oom();
    dots.clear();
    double darkSum = 0;
    for (size_t i = 0, n = tone.size(); i < n; i++) darkSum += 255 - tone.data()[i];
    const double meanDark = darkSum / (255.0 * static_cast<double>(tone.size()));
    const double spacing = clampT(minSpacing, 1, 64);
    // Target count: the density is the share of the "ink area" that gets a point.
    size_t target = static_cast<size_t>(densityPercent / 100.0 * static_cast<double>(tone.size()) * meanDark * 0.5);
    if (distribution == 1) target = static_cast<size_t>(static_cast<double>(tone.size()) / (spacing * spacing));
    if (wanted) *wanted = target;
    if (target > maxPoints) target = maxPoints;
    dots.reserve(target);   // one block of the final size instead of repeated growth
    if (target == 0) {
        mask = std::move(m);
        return Status::Ok();
    }
    // Occupancy grid (cell = spacing): index+1 of the dot in a cell, 0 = free.
    // Dense (one entry per cell) where memory is plentiful; with a working
    // memory limit a small hash table keyed by the cell takes its place. Both
    // answer the same question, so the result does not depend on the choice.
    const int gw = static_cast<int>(w / spacing) + 1, gh = static_cast<int>(h / spacing) + 1;
    struct Occupancy {
        std::vector<uint32_t> dense;
        std::vector<uint16_t> key, value;   // cell and dot index + 1 (0 = free slot), open addressing
        uint32_t get(size_t cell) const {
            if (!dense.empty()) return dense[cell];
            const size_t mask = key.size() - 1;
            for (size_t i = (cell * 2654435761u) & mask;; i = (i + 1) & mask) {
                if (!value[i]) return 0;
                if (key[i] == cell) return value[i];
            }
        }
        void set(size_t cell, uint32_t v) {
            if (!dense.empty()) {
                dense[cell] = v;
                return;
            }
            const size_t mask = key.size() - 1;
            size_t i = (cell * 2654435761u) & mask;
            while (value[i]) i = (i + 1) & mask;
            key[i] = static_cast<uint16_t>(cell);
            value[i] = static_cast<uint16_t>(v);
        }
    } grid;
    const size_t cells = static_cast<size_t>(gw) * static_cast<size_t>(gh);
    if (compact && target < 65000 && cells <= 65535) {
        size_t cap = 64;
        while (cap < target * 2 + 2) cap <<= 1;
        grid.key.assign(cap, 0);
        grid.value.assign(cap, 0);
    } else {
        grid.dense.assign(cells, 0);
    }
    Rng rng(seed);
    const size_t attempts = target * 40;
    for (size_t a = 0; a < attempts && dots.size() < target; a++) {
        if (progress && (a & 1023) == 0) {
            if (progress->cancelled()) return kCancelled;
            progress->set(static_cast<int>(dots.size() * 100 / target));
        }
        double x = rng.range(0, w), y = rng.range(0, h);
        double dark = 1.0 - tone.get(static_cast<int>(x), static_cast<int>(y)) / 255.0;
        double radius;
        if (distribution == 1) {
            if (tone.get(static_cast<int>(x), static_cast<int>(y)) >= threshold) continue;
            radius = spacing;
            rng.uniform();   // keep the sequence length independent of the mode
        } else {
            if (rng.uniform() >= dark) continue;
            radius = spacing * (0.6 + 1.8 * (1.0 - dark));
        }
        int gx = static_cast<int>(x / spacing), gy = static_cast<int>(y / spacing);
        int reach = static_cast<int>(std::ceil(radius / spacing));
        bool clash = false;
        for (int yy = gy - reach; yy <= gy + reach && !clash; yy++) {
            if (yy < 0 || yy >= gh) continue;
            for (int xx = gx - reach; xx <= gx + reach; xx++) {
                if (xx < 0 || xx >= gw) continue;
                uint32_t idx = grid.get(static_cast<size_t>(yy) * static_cast<size_t>(gw) + static_cast<size_t>(xx));
                if (!idx) continue;
                const Dot& o = dots[idx - 1];
                double dx = o.x - x, dy = o.y - y;
                if (dx * dx + dy * dy < radius * radius) { clash = true; break; }
            }
        }
        if (clash) continue;
        size_t cell = static_cast<size_t>(gy) * static_cast<size_t>(gw) + static_cast<size_t>(gx);
        if (grid.get(cell)) continue;   // one dot per cell keeps the grid exact
        Dot d;
        d.x = static_cast<float>(x);
        d.y = static_cast<float>(y);
        d.r = 0.5f;
        dots.push_back(d);
        grid.set(cell, static_cast<uint32_t>(dots.size()));
        m.at(static_cast<int>(x), static_cast<int>(y)) = 0;
    }
    mask = std::move(m);
    return Status::Ok();
}

Status detectEdges(const GrayImage& tone, int threshold, int blurPasses, GrayImage& mask, Progress* progress) {
    const int w = tone.width(), h = tone.height();
    if (w < 3 || h < 3) return makeError(ErrorCode::InvalidArgument, "The image is too small for edge detection");
    // Memory: one blurred copy (only when noise reduction is on) and the
    // output mask; gradients live in three rolling rows.
    GrayImage blurredCopy;
    const GrayImage* src = &tone;
    if (blurPasses > 0) {
        blurredCopy = tone;
        if (blurredCopy.empty()) return oom();
        std::vector<uint8_t> rowAbove(static_cast<size_t>(w)), rowCur(static_cast<size_t>(w));
        for (int pass = 0; pass < blurPasses; pass++) {   // 3x3 box blur in place
            memcpy(rowAbove.data(), &blurredCopy.at(0, 0), static_cast<size_t>(w));   // row -1 clamps to row 0
            for (int y = 0; y < h; y++) {
                memcpy(rowCur.data(), &blurredCopy.at(0, y), static_cast<size_t>(w));
                // The row below is not overwritten yet; the last row clamps to its own (saved) values.
                const uint8_t* below = y + 1 < h ? &blurredCopy.at(0, y + 1) : rowCur.data();
                for (int x = 0; x < w; x++) {
                    const int xl = std::max(x - 1, 0), xr = std::min(x + 1, w - 1);
                    int sum = rowAbove[xl] + rowAbove[x] + rowAbove[xr] + rowCur[xl] + rowCur[x] + rowCur[xr] + below[xl] + below[x] + below[xr];
                    blurredCopy.at(x, y) = static_cast<uint8_t>((sum + 4) / 9);
                }
                rowAbove.swap(rowCur);
            }
        }
        src = &blurredCopy;
    }
    GrayImage m;
    if (!m.create(w, h)) return oom();
    // Rolling gradient rows: magnitude and quantized direction for y-1, y, y+1.
    std::vector<uint8_t> mag(static_cast<size_t>(w) * 3, 0), dir(static_cast<size_t>(w) * 3, 0);
    auto gradientRow = [&](int y, uint8_t* mrow, uint8_t* drow) {
        for (int x = 0; x < w; x++) {
            auto p = [&](int dx, int dy) { return static_cast<int>(src->at(clampT(x + dx, 0, w - 1), clampT(y + dy, 0, h - 1))); };
            int gx = -p(-1, -1) - 2 * p(-1, 0) - p(-1, 1) + p(1, -1) + 2 * p(1, 0) + p(1, 1);
            int gy = -p(-1, -1) - 2 * p(0, -1) - p(1, -1) + p(-1, 1) + 2 * p(0, 1) + p(1, 1);
            int mg = static_cast<int>(std::sqrt(static_cast<double>(gx * gx + gy * gy)) / 4.0);
            mrow[x] = static_cast<uint8_t>(clampT(mg, 0, 255));
            // Gradient direction quantized to 0 (E-W), 1 (NE-SW), 2 (N-S), 3 (NW-SE).
            int ax = std::abs(gx), ay = std::abs(gy);
            drow[x] = (ay * 5 < ax * 2) ? 0 : (ax * 5 < ay * 2) ? 2 : (((gx > 0) == (gy > 0)) ? 3 : 1);
        }
    };
    static const int ox[4] = {1, 1, 0, 1}, oy[4] = {0, -1, 1, 1};
    uint8_t* rows[3] = {mag.data(), mag.data() + w, mag.data() + 2 * w};
    uint8_t* dirs[3] = {dir.data(), dir.data() + w, dir.data() + 2 * w};
    gradientRow(0, rows[1], dirs[1]);
    memset(rows[0], 0, static_cast<size_t>(w));   // above the image: no edge
    for (int y = 0; y < h; y++) {
        if (progress) {
            if (progress->cancelled()) return kCancelled;
            progress->set(y * 100 / h);
        }
        if (y + 1 < h) gradientRow(y + 1, rows[2], dirs[2]);
        else memset(rows[2], 0, static_cast<size_t>(w));
        for (int x = 0; x < w; x++) {
            const int v = rows[1][x];
            if (v < threshold) continue;
            const int d = dirs[1][x];
            const int xa = x + ox[d], xb = x - ox[d];
            const int a = (xa < 0 || xa >= w) ? 0 : rows[1 + oy[d]][xa];
            const int b = (xb < 0 || xb >= w) ? 0 : rows[1 - oy[d]][xb];
            if (v >= a && v > b) m.at(x, y) = 0;   // non-maximum suppression thins the edge
        }
        uint8_t* t = rows[0];
        rows[0] = rows[1]; rows[1] = rows[2]; rows[2] = t;
        t = dirs[0];
        dirs[0] = dirs[1]; dirs[1] = dirs[2]; dirs[2] = t;
    }
    mask = std::move(m);
    return Status::Ok();
}

Status convertImage(const GrayImage& working, const ConversionSettings& s, const ResourceLimits& limits,
                    Converted& out, Progress* progress) {
    GrayImage copy(working);
    if (!working.empty() && copy.empty()) return oom();
    return convertImage(std::move(copy), s, limits, out, progress);
}

Status convertImage(GrayImage&& owned, const ConversionSettings& s, const ResourceLimits& limits,
                    Converted& out, Progress* progress) {
    if (owned.empty()) return makeError(ErrorCode::InvalidArgument, "No image to convert");
    Converted c;
    c.algorithm = s.algorithm();
    c.tone = std::move(owned);   // the working image becomes the "before" preview: no copy
    const GrayImage& working = c.tone;
    Status st;
    switch (s.algorithm()) {
        case Algorithm::Threshold: st = thresholdImage(working, s.get(Param::Threshold), c.mask); break;
        case Algorithm::FloydSteinberg:
            st = floydSteinberg(working, s.get(Param::Threshold), s.get(Param::DitherStrength), c.mask, progress);
            break;
        case Algorithm::Bayer:
            st = bayerDither(working, s.get(Param::Threshold), s.get(Param::BayerSize), s.get(Param::BayerSpread), c.mask);
            break;
        case Algorithm::Halftone:
            st = halftone(working, s.get(Param::HalftoneSpacing), s.get(Param::HalftoneDot), s.get(Param::HalftonePattern), c.mask, c.dots);
            break;
        case Algorithm::Stipple:
        {
            // Stipple points stay in memory (a later point is tested against
            // its neighbours): with a working memory limit their number
            // follows it — about 20 bytes a point with the compact grid —
            // and a reduction is reported.
            size_t cap = limits.maxMarkPoints, wanted = 0;
            const size_t work = limits.workBudget();
            const bool compact = work != static_cast<size_t>(-1);
            if (compact) cap = std::min(cap, std::max<size_t>(work * 3 / 4 / 20, 200));
            st = stipple(working, s.get(Param::StippleDensity), s.get(Param::StippleSpacing), s.get(Param::StippleDistribution),
                         s.get(Param::Threshold), static_cast<uint32_t>(s.get(Param::Seed)), cap, c.mask, c.dots, progress, compact, &wanted);
            if (st.ok() && wanted > cap)
                c.note = "Stippling was limited to " + std::to_string(cap) + " of " + std::to_string(wanted) + " points by the free memory" +
                         (compact ? "." : " limit.");
            break;
        }
        case Algorithm::Contour:
            st = detectEdges(working, s.get(Param::EdgeThreshold), s.get(Param::EdgeBlur), c.mask, progress);
            break;
        case Algorithm::Grayscale: break;   // tone only
        case Algorithm::LineDrawing: break;   // tone only: the pipeline makes the lines from it (drawing/line_drawing.h)
        case Algorithm::Vector:   // an SVG is drawn as its lines (PipelineInput::vectorSource), never converted
            st = makeError(ErrorCode::InvalidArgument, "This picture has no lines of its own (SVG): choose another look");
            break;
        default: st = makeError(ErrorCode::Unsupported, "Unknown conversion algorithm");
    }
    if (!st.ok()) return st;
    if (progress) progress->set(100);
    out = std::move(c);
    return Status::Ok();
}

}  // namespace sot

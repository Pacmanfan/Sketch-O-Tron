#include "drawing/styles.h"

#include <algorithm>
#include <cmath>
#include <memory>

#include "common/util.h"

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

// Greedy nearest-neighbour tour over points using a bucket grid, starting
// from the point nearest to the top-left corner.
void nearestNeighbourOrder(std::vector<Pt>& pts, float w, float h) {
    const size_t n = pts.size();
    if (n < 3) return;
    const float cell = std::max(2.0f, std::sqrt(w * h / static_cast<float>(n)) * 1.5f);
    const int gw = static_cast<int>(w / cell) + 1, gh = static_cast<int>(h / cell) + 1;
    std::vector<std::vector<uint32_t>> grid(static_cast<size_t>(gw) * static_cast<size_t>(gh));
    auto cellOf = [&](const Pt& p, int& cx, int& cy) {
        cx = clampT(static_cast<int>(p.x / cell), 0, gw - 1);
        cy = clampT(static_cast<int>(p.y / cell), 0, gh - 1);
    };
    for (size_t i = 0; i < n; i++) {
        int cx, cy;
        cellOf(pts[i], cx, cy);
        grid[static_cast<size_t>(cy) * static_cast<size_t>(gw) + static_cast<size_t>(cx)].push_back(static_cast<uint32_t>(i));
    }
    std::vector<Pt> order;
    order.reserve(n);
    Pt cur(0, 0);
    for (size_t done = 0; done < n; done++) {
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
                    const auto& bucket = grid[ci];
                    for (size_t k = 0; k < bucket.size(); k++) {
                        float d = dist(cur, pts[bucket[k]]);
                        if (d < best) { best = d; bestCell = ci; bestSlot = k; found = true; }
                    }
                }
            }
        }
        auto& bucket = grid[bestCell];
        cur = pts[bucket[bestSlot]];
        order.push_back(cur);
        bucket[bestSlot] = bucket.back();
        bucket.pop_back();
    }
    pts.swap(order);
}

// 2-opt improvement restricted to a sliding window: removes crossings left
// by the greedy tour without the quadratic cost of a full pass.
void twoOptWindow(std::vector<Pt>& p, int window, int passes, Progress* progress) {
    const int n = static_cast<int>(p.size());
    for (int pass = 0; pass < passes; pass++) {
        bool improved = false;
        for (int i = 0; i + 2 < n; i++) {
            if (progress && (i & 255) == 0 && progress->cancelled()) return;
            int jmax = std::min(n - 2, i + window);
            for (int j = i + 2; j <= jmax; j++) {
                float before = dist(p[i], p[i + 1]) + dist(p[j], p[j + 1]);
                float after = dist(p[i], p[j]) + dist(p[i + 1], p[j + 1]);
                if (after + 1e-4f < before) {
                    std::reverse(p.begin() + i + 1, p.begin() + j + 1);
                    improved = true;
                }
            }
        }
        if (!improved) break;
    }
}

// Follows 8-connected mark pixels into polylines. `mask` is consumed
// (visited pixels are cleared).
void traceChains(GrayImage& mask, std::vector<Stroke>& out) {
    const int w = mask.width(), h = mask.height();
    static const int nx[8] = {1, 0, -1, 0, 1, -1, -1, 1}, ny[8] = {0, 1, 0, -1, 1, 1, -1, -1};   // 4-neighbours first
    auto walk = [&](int x, int y, Stroke& s) {
        for (;;) {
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
            if (!moved) return;
        }
    };
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            if (mask.at(x, y) != 0) continue;
            mask.at(x, y) = 255;
            Stroke fwd, back;
            fwd.push_back(Pt(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f));
            walk(x, y, fwd);
            walk(x, y, back);   // the other direction from the seed
            Stroke s(back.rbegin(), back.rend());
            s.insert(s.end(), fwd.begin(), fwd.end());
            out.push_back(std::move(s));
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

Status connectedPath(const Converted& c, int quality, uint32_t seed, size_t maxPoints, StrokeSet& out, Progress* progress) {
    out.strokes.clear();
    out.ordered = true;
    std::vector<Pt> pts;
    std::vector<float> radius;
    if (!c.dots.empty()) {
        pts.reserve(c.dots.size());
        for (const auto& d : c.dots) {
            pts.push_back(Pt(d.x, d.y));
            radius.push_back(d.r);
        }
    } else if (c.hasMask()) {
        size_t marks = 0;
        for (size_t i = 0, n = c.mask.size(); i < n; i++) marks += c.mask.data()[i] == 0;
        // Too many marks: keep an evenly spread, deterministic subset.
        const size_t budget = std::max<size_t>(16, maxPoints / 2);
        Rng rng(seed);
        for (int y = 0; y < c.mask.height(); y++)
            for (int x = 0; x < c.mask.width(); x++) {
                if (c.mask.at(x, y) != 0) continue;
                if (marks > budget && rng.uniform() * static_cast<double>(marks) >= static_cast<double>(budget)) continue;
                pts.push_back(Pt(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f));
            }
    } else {
        return makeError(ErrorCode::Unsupported, "A connected path needs dots or a converted image");
    }
    if (pts.empty()) return Status::Ok();
    if (pts.size() > maxPoints) return makeError(ErrorCode::TooLarge, "Too many points for a connected path; lower the density or detail");

    const float w = static_cast<float>(c.tone.width()), h = static_cast<float>(c.tone.height());
    // Radii travel with their points through the ordering by position lookup.
    const int gwI = c.tone.width(), ghI = c.tone.height();
    std::vector<uint8_t> radiusAt;   // dot radius in 1/8 pixel, one byte per working pixel
    if (!radius.empty()) {
        radiusAt.assign(static_cast<size_t>(gwI) * static_cast<size_t>(ghI), 4);
        for (size_t i = 0; i < pts.size(); i++) {
            int ix = clampT(static_cast<int>(pts[i].x), 0, gwI - 1), iy = clampT(static_cast<int>(pts[i].y), 0, ghI - 1);
            radiusAt[static_cast<size_t>(iy) * static_cast<size_t>(gwI) + static_cast<size_t>(ix)] = static_cast<uint8_t>(clampT(static_cast<int>(radius[i] * 8.0f + 0.5f), 1, 255));
        }
        std::vector<float>().swap(radius);
    }
    nearestNeighbourOrder(pts, w, h);
    if (progress && progress->cancelled()) return kCancelled;
    if (progress) progress->set(50);
    const int window = quality == 0 ? 80 : (quality == 1 ? 40 : 0);
    if (window) twoOptWindow(pts, window, quality == 0 ? 4 : 2, progress);
    if (progress && progress->cancelled()) return kCancelled;

    // Hand the tour to the planner in pieces, so the (float) tour and its
    // quantized copy never exist in full at the same time.
    struct Tour {
        std::vector<Pt> pts;
        std::vector<uint8_t> radiusAt;
        int gw = 0, gh = 0;
        size_t next = 0;
    };
    std::shared_ptr<Tour> tour = std::make_shared<Tour>();
    tour->pts.swap(pts);
    tour->radiusAt.swap(radiusAt);
    tour->gw = gwI;
    tour->gh = ghI;
    size_t big = 0;
    for (uint8_t r : tour->radiusAt) big += r >= 8;
    out.estimatedPoints = tour->pts.size() + big * 6;
    out.generator = [tour](Stroke& path) {
        path.clear();
        if (tour->next >= tour->pts.size()) return false;
        const size_t end = std::min(tour->pts.size(), tour->next + 48);
        for (; tour->next < end; tour->next++) {
            const Pt& p = tour->pts[tour->next];
            path.push_back(p);
            if (tour->radiusAt.empty()) continue;
            int ix = clampT(static_cast<int>(p.x), 0, tour->gw - 1), iy = clampT(static_cast<int>(p.y), 0, tour->gh - 1);
            float r = static_cast<float>(tour->radiusAt[static_cast<size_t>(iy) * static_cast<size_t>(tour->gw) + static_cast<size_t>(ix)]) / 8.0f;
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
        return true;
    };
    return Status::Ok();
}

Status traceOutlines(const GrayImage& mask, bool maskIsEdges, int simplifyTenths, int minLength, StrokeSet& out) {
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
    std::vector<Stroke> chains;
    traceChains(work, chains);
    for (auto& ch : chains) {
        if (strokeLength(ch) < static_cast<float>(minLength)) continue;
        Stroke s;
        simplifyStroke(ch, static_cast<float>(simplifyTenths) / 10.0f, s);
        if (s.size() >= 2) out.strokes.push_back(std::move(s));
    }
    return Status::Ok();
}

Status crosshatch(const GrayImage& tone, int layers, int baseAngleDeg, int spacing, bool adaptive, int tonePercent, StrokeSet& out) {
    if (tone.empty()) return makeError(ErrorCode::InvalidArgument, "Crosshatching needs an image");
    out.strokes.clear();
    out.ordered = true;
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
            if (lineNo++ & 1) {   // serpentine: alternate the direction line by line
                std::reverse(segs.begin(), segs.end());
                for (auto& s : segs) std::reverse(s.begin(), s.end());
            }
            for (auto& s : segs) out.strokes.push_back(std::move(s));
        }
    }
    return Status::Ok();
}

void roughenStrokes(const StrokeSet& in, int passes, int irregularityPercent, uint32_t seed, float maxX, float maxY, StrokeSet& out) {
    StrokeSet res;
    res.ordered = in.ordered;
    const float amp = static_cast<float>(irregularityPercent) / 100.0f * 1.6f;
    const int P = clampT(passes, 1, 6);
    for (size_t si = 0; si < in.strokes.size(); si++) {
        const Stroke& src = in.strokes[si];
        for (int pass = 0; pass < P; pass++) {
            Rng rng((static_cast<uint64_t>(seed) << 32) ^ (static_cast<uint64_t>(si) * 7919u + static_cast<uint64_t>(pass) + 1u));
            Stroke s;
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
            res.strokes.push_back(std::move(s));
        }
    }
    out = std::move(res);
}

Status generateStrokes(const Converted& c, const ConversionSettings& s, const ResourceLimits& limits,
                       std::vector<StrokeSet>& out, Progress* progress) {
    out.clear();
    if (c.tone.empty()) return makeError(ErrorCode::InvalidArgument, "No converted image");
    if (!isCompatible(c.algorithm, s.style()))
        return makeError(ErrorCode::Unsupported, std::string(styleLabel(s.style())) + " cannot draw the output of " + algorithmLabel(c.algorithm));
    const float maxX = static_cast<float>(c.tone.width()), maxY = static_cast<float>(c.tone.height());
    Status st;
    StrokeSet set;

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
        return traceOutlines(em, true, s.get(Param::ContourSimplify), s.get(Param::ContourMinLength), edges);
    };

    switch (s.style()) {
        case Style::Raster:
            st = c.hasMask() ? rasterFromMask(c.mask, s.get(Param::RasterDirection), s.get(Param::RasterSpacing), s.get(Param::RasterAmplitude), set)
                             : rasterFromTone(c.tone, s.get(Param::RasterDirection), s.get(Param::RasterSpacing), s.get(Param::RasterAmplitude), set);
            if (st.ok()) out.push_back(std::move(set));
            break;
        case Style::Connected:
            st = connectedPath(c, s.get(Param::Quality), static_cast<uint32_t>(s.get(Param::Seed)), limits.maxMarkPoints, set, progress);
            if (st.ok()) out.push_back(std::move(set));
            break;
        case Style::Outline:
            st = traceOutlines(c.mask, c.algorithm == Algorithm::Contour, s.get(Param::ContourSimplify), s.get(Param::ContourMinLength), set);
            if (st.ok()) out.push_back(std::move(set));
            break;
        case Style::Crosshatch:
            st = crosshatch(c.tone, s.get(Param::HatchLayers), s.get(Param::HatchAngle), s.get(Param::HatchSpacing),
                            s.get(Param::HatchAdaptive) != 0, s.get(Param::HatchTone), set);
            if (st.ok()) out.push_back(std::move(set));
            break;
        case Style::Sketch: {
            // Outline density 0..100 maps to an edge threshold of 160..60 % of the setting.
            if (s.get(Param::OutlineDensity) > 0) {
                StrokeSet edges, rough;
                st = edgeSet(160 - s.get(Param::OutlineDensity), edges);
                if (!st.ok()) break;
                roughenStrokes(edges, s.get(Param::SketchPasses), s.get(Param::SketchIrregularity), static_cast<uint32_t>(s.get(Param::Seed)), maxX, maxY, rough);
                rough.ordered = false;
                out.push_back(std::move(rough));
            }
            if (s.get(Param::ShadingDensity) > 0) {
                StrokeSet hatch, roughHatch;
                int spacing = clampT(14 - s.get(Param::ShadingDensity) / 10, 3, 14);
                st = crosshatch(c.tone, 1, 50, spacing, false, 35, hatch);
                if (!st.ok()) break;
                roughenStrokes(hatch, 1, s.get(Param::SketchIrregularity), static_cast<uint32_t>(s.get(Param::Seed)) + 17u, maxX, maxY, roughHatch);
                roughHatch.ordered = true;
                out.push_back(std::move(roughHatch));
            }
            break;
        }
        case Style::OutlineShade: {
            StrokeSet edges;
            if (s.get(Param::OutlineDensity) > 0) {
                st = edgeSet(160 - s.get(Param::OutlineDensity), edges);
                if (!st.ok()) break;
                out.push_back(std::move(edges));
            }
            if (s.get(Param::ShadingDensity) > 0) {
                StrokeSet hatch;
                // Shading density 1..100 scales the hatch spacing from 150 % to 50 %.
                int spacing = clampT(s.get(Param::HatchSpacing) * (150 - s.get(Param::ShadingDensity)) / 100, 2, 24);
                st = crosshatch(c.tone, s.get(Param::HatchLayers), s.get(Param::HatchAngle), spacing,
                                s.get(Param::HatchAdaptive) != 0, s.get(Param::HatchTone), hatch);
                if (!st.ok()) break;
                out.push_back(std::move(hatch));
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

// Sketch-O-Tron art lab (REQ-CHAT-20261205-003): how close does each simple-mode
// look come to the picture it draws, and which settings bring it closest?
//
// Every sample picture is drawn in every look through the device's own
// conversion pipeline (runConversionPipeline, the embedded resource limits,
// the owner's machine: 559 x 388 units, a 20-unit edge safe zone, the default
// motion settings). The planned path is rendered the way the stylus leaves it
// on the toy (a line about 0.4 mm wide, joins included) and compared with the
// picture, framed the same way:
//
//   ssim   structural similarity of the two, both slightly blurred (1.5 px of
//          the comparison grid, about 0.8 mm): shapes, edges and local tone;
//   tone   1 - mean |darkness difference| / 0.5 after a stronger blur
//          (2.5 px, about 1.3 mm): the overall light and dark at arm's length;
//          both averaged where the picture or the drawing has ink, so blank
//          paper left blank earns nothing;
//   ink    (column "edges") F1 of the ink: precision = drawn ink within 1 mm of
//          the picture's ink, recall = the picture's ink within 1 mm of drawn
//          ink. It tells a line drawn slightly beside the original (fine) from
//          a scribble over blank paper (not), which pixel measures cannot.
//   structure  correlation, at the scale of the picture's features (0.8 to
//          2.5 mm), of the drawing with what its style sets out to draw: the
//          picture's edges for line art and sketch, its tones for raster,
//          dithers, stippling and hatching, the better of the two for
//          outline + shading. It is what makes the drawing recognizable.
//   score  100 x (0.5 structure + 0.5 tone); ssim and ink are reported only.
//   gradation  correlation of the two blurred 4 px (about 2 mm) over the whole
//          area, blank paper included: whether the drawing keeps the picture's
//          order of light and dark. Structure and tone both reward a picture
//          turned into black and white; gradation keeps the middle tones of a
//          gradient, a sphere or a face from being traded for it.
//   balanced  100 x (structure + tone + gradation) / 3: the objective of the
//          searches (tune; REQ-CHAT-20261205-003, docs/audits/look-settings-evaluation.md).
//   accuracy  100 x (0.6 F1 + 0.2 tone + 0.2 structure), F1 of the fine
//          precision and recall below: the line drawing's measure (score-lines,
//          tune-lines).
//   ms     the conversion on this computer (wall clock, all threads busy in a
//          search): a proxy for the board's conversion time; the searches
//          count it with the drawing minutes (--cap-factor, --ms-factor).
//
// Finer, at one pixel per drawing unit (REQ-CHAT-20261205-016), against the
// original at full resolution: precision and recall of the ink within 0.5 mm
// (2 units: half the stylus line and a step), and chamfer_mm, the mean distance
// from the drawing's ink to the picture's and from the picture's to the
// drawing's, averaged: how far, in millimetres on the toy, a line is from
// where it belongs.
//
// The weights were chosen by comparing the rankings with the rendered sheets
// (sheet command) on line drawings, engravings and smooth tones; they are a
// measurement aid, not a model of perception.
//
// Nothing here converts images or plans paths: that is the core, as on the
// device. This file only measures the result.
//
//   sot-art-lab baseline [--out DIR]            every look at its start choices
//   sot-art-lab tune [--rounds N] [--cap MIN] [--cap-factor F] [--ms-factor F] [--skip a,b] [--objective balanced|score] [k=v ...]
//                                               coordinate search per look (Pattern, Crosshatch): from the
//                                               look's start (k=v changed), every parameter the look can
//                                               set (not the picture's brightness; --skip: kept) over its
//                                               candidates, the best kept, narrower each round; less 20
//                                               points per 100 % over the drawing-time cap (--cap minutes,
//                                               or --cap-factor x the start's) or the conversion-time cap
//                                               (--ms-factor x the start's)
//   sot-art-lab tune-lines [--tier N] [--rounds N] [--knobs a,b] [--cap-factor F] [--ms-factor F] [k=v ...]
//                                               the same for the line drawing's values (lineKnobs(): not the
//                                               ink map's or the joins', which decide what counts as blank
//                                               paper) at one tier (default 1), objective accuracy
//   sot-art-lab compare --col SPEC [--col SPEC ...] [--cols N] [--tier N] --out DIR
//                                               before and after: per picture DIR/<id>.png, the columns
//                                               tiled N across, and DIR/scores.tsv; SPEC is source, blank or
//                                               <look>[:k=v,...] (conversion parameters, or for lines the
//                                               line drawing's values); --tier: Lines at that tier
//   sot-art-lab sheet LOOK k=v ... [--out DIR]  render one setting for all samples
//   sot-art-lab analyze --bundle DIR --refs DIR --ids a,b,...
//                                               the gallery builder's analysis: every look
//                                               of every bundled picture, as TSV on stdout
//                                               (--renders DIR: each drawing as DIR/<id>-<look>.png)
//   sot-art-lab score-svg --jobs FILE           SVG line drawings (REQ-CHAT-20261205-016), drawn
//                                               through the same pipeline as the device and
//                                               scored against their originals: FILE has one
//                                               job per line, <svg> TAB <original> [TAB <png>];
//                                               TSV on stdout
//   sot-art-lab score-lines --jobs FILE [--tiers 1,3] [--paths DIR] [--threads N] [--exact-reference]
//                                               the line drawing made on the device (the Lines
//                                               look, ADR-000215) at each tier: FILE has one job
//                                               per line, <stored picture> TAB <original> (the
//                                               stored picture as the device keeps it, .gray or an
//                                               image fitted to 160 px); scored like score-svg,
//                                               with accuracy = 100 x (0.6 F1 + 0.2 tone + 0.2
//                                               structure) and the host time of each stage
//                                               (--threads 1 for times); --paths DIR writes each
//                                               planned path as DIR/<name>.tier<N>.path; a
//                                               stored file over the device's upload limit is
//                                               read as the browser reduces it;
//                                               --exact-reference: tone and structure against
//                                               the picture placed to a quarter unit, not the
//                                               framed canvas (whole canvas pixels)
//                                               --set k=v,...: the line drawing's values changed
//   sot-art-lab export-samples [--out DIR]      the four bundled samples as PNG, stored (160 px,
//                                               <name>.png) and rendered (<name>.original.png)
//   --pictures-from DIR --ids a,b,...           with baseline/tune/tune-lines/compare/sheet: use bundled
//                                               pictures (DIR/<id>.gray, else DIR/<id>.png)
//                                               instead of the samples
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "application/app.h"
#include "common/util.h"
#include "application/pipeline.h"
#include "configuration/settings.h"
#include "drawing/line_drawing.h"
#include "drawing/planner.h"
#include "drawing/svg.h"
#include "image/convert.h"
#include "image/decode.h"
#include "image/image.h"
#include "image/looks.h"
#include "image/settings.h"
#include "platform/desktop_platform.h"
#include "platform/posix_fs.h"

using namespace sot;

namespace {

// ---- the owner's machine ------------------------------------------------------
constexpr int kDrawW = 559, kDrawH = 388, kMargin = 20;
double gLineUnits = 1.6;          // stylus line width in drawing units (0.256 mm per unit)
constexpr int kSuper = 2;         // render supersampling, pixels per unit
constexpr int kCompareW = 260;    // comparison grid width (about 2 units per pixel)

struct Plane {   // darkness 0 (empty) .. 1 (black), row-major
    int w = 0, h = 0;
    std::vector<float> v;
    void make(int W, int H) { w = W; h = H; v.assign(static_cast<size_t>(W) * H, 0.f); }
    float& at(int x, int y) { return v[static_cast<size_t>(y) * w + x]; }
    float at(int x, int y) const { return v[static_cast<size_t>(y) * w + x]; }
};

Plane darknessOf(const GrayImage& g) {
    Plane p;
    p.make(g.width(), g.height());
    for (int y = 0; y < g.height(); y++)
        for (int x = 0; x < g.width(); x++) p.at(x, y) = 1.f - g.at(x, y) / 255.f;
    return p;
}

// Area-average resampling (any ratio): each output pixel is the mean of the
// input area it covers.
Plane resample(const Plane& in, int W, int H) {
    Plane out;
    out.make(W, H);
    const double fx = static_cast<double>(in.w) / W, fy = static_cast<double>(in.h) / H;
    for (int y = 0; y < H; y++) {
        const double y0 = y * fy, y1 = (y + 1) * fy;
        for (int x = 0; x < W; x++) {
            const double x0 = x * fx, x1 = (x + 1) * fx;
            double sum = 0, area = 0;
            for (int yy = static_cast<int>(y0); yy < static_cast<int>(std::ceil(y1)) && yy < in.h; yy++) {
                const double wy = std::min(y1, yy + 1.0) - std::max(y0, static_cast<double>(yy));
                if (wy <= 0) continue;
                for (int xx = static_cast<int>(x0); xx < static_cast<int>(std::ceil(x1)) && xx < in.w; xx++) {
                    const double wx = std::min(x1, xx + 1.0) - std::max(x0, static_cast<double>(xx));
                    if (wx <= 0) continue;
                    sum += in.at(xx, yy) * wx * wy;
                    area += wx * wy;
                }
            }
            out.at(x, y) = area > 0 ? static_cast<float>(sum / area) : 0.f;
        }
    }
    return out;
}

Plane blur(const Plane& in, double sigma) {
    if (sigma <= 0) return in;
    const int r = static_cast<int>(std::ceil(sigma * 3));
    std::vector<float> k(static_cast<size_t>(2 * r + 1));
    float ks = 0;
    for (int i = -r; i <= r; i++) ks += k[static_cast<size_t>(i + r)] = static_cast<float>(std::exp(-0.5 * i * i / (sigma * sigma)));
    for (auto& e : k) e /= ks;
    Plane t, o;
    t.make(in.w, in.h);
    o.make(in.w, in.h);
    for (int y = 0; y < in.h; y++)
        for (int x = 0; x < in.w; x++) {
            float s = 0;
            for (int i = -r; i <= r; i++) s += k[static_cast<size_t>(i + r)] * in.at(clampT(x + i, 0, in.w - 1), y);
            t.at(x, y) = s;
        }
    for (int y = 0; y < in.h; y++)
        for (int x = 0; x < in.w; x++) {
            float s = 0;
            for (int i = -r; i <= r; i++) s += k[static_cast<size_t>(i + r)] * t.at(x, clampT(y + i, 0, in.h - 1));
            o.at(x, y) = s;
        }
    return o;
}

// The stylus line: every segment stamped with a disk of the line width on a
// supersampled canvas; a pixel is either scraped clean or not.
Plane renderStylus(const std::vector<IPt>& path) {
    Plane c;
    c.make(kDrawW * kSuper, kDrawH * kSuper);
    const double rad = gLineUnits * kSuper / 2.0;
    const int ri = static_cast<int>(std::ceil(rad));
    auto stamp = [&](double cx, double cy) {
        for (int y = static_cast<int>(cy) - ri; y <= static_cast<int>(cy) + ri; y++)
            for (int x = static_cast<int>(cx) - ri; x <= static_cast<int>(cx) + ri; x++) {
                if (x < 0 || y < 0 || x >= c.w || y >= c.h) continue;
                const double dx = x + 0.5 - cx, dy = y + 0.5 - cy;
                if (dx * dx + dy * dy <= rad * rad) c.at(x, y) = 1.f;
            }
    };
    for (size_t i = 1; i < path.size(); i++) {
        const double ax = path[i - 1].x * kSuper, ay = path[i - 1].y * kSuper, bx = path[i].x * kSuper, by = path[i].y * kSuper;
        const double len = std::hypot(bx - ax, by - ay);
        const int n = std::max(1, static_cast<int>(std::ceil(len / 0.5)));
        for (int s = 0; s <= n; s++) stamp(ax + (bx - ax) * s / n, ay + (by - ay) * s / n);
    }
    return c;
}

// The area inside the margin, where the picture is drawn.
Plane innerArea(const Plane& full) {
    Plane o;
    const int x0 = kMargin * kSuper, y0 = kMargin * kSuper;
    o.make((kDrawW - 2 * kMargin) * kSuper, (kDrawH - 2 * kMargin) * kSuper);
    for (int y = 0; y < o.h; y++)
        for (int x = 0; x < o.w; x++) o.at(x, y) = full.at(x0 + x, y0 + y);
    return o;
}

// Where the picture or the drawing has ink (blurred darkness above 0.08): the
// measures are averaged there, so blank paper left blank is not a merit, while
// ink where the picture has none, and none where it has some, both count.
std::vector<char> inkMask(const Plane& a, const Plane& b) {
    std::vector<char> m(a.v.size());
    for (size_t i = 0; i < a.v.size(); i++) m[i] = a.v[i] > 0.08f || b.v[i] > 0.08f;
    return m;
}

double ssim(const Plane& a, const Plane& b, const std::vector<char>& mask) {
    Plane aa = a, bb = b, ab = a;
    for (size_t i = 0; i < a.v.size(); i++) {
        aa.v[i] = a.v[i] * a.v[i];
        bb.v[i] = b.v[i] * b.v[i];
        ab.v[i] = a.v[i] * b.v[i];
    }
    const Plane ma = blur(a, 1.5), mb = blur(b, 1.5), saa = blur(aa, 1.5), sbb = blur(bb, 1.5), sab = blur(ab, 1.5);
    const double c1 = 0.01 * 0.01, c2 = 0.03 * 0.03;
    double sum = 0;
    size_t n = 0;
    for (size_t i = 0; i < a.v.size(); i++) {
        if (!mask[i]) continue;
        const double mx = ma.v[i], my = mb.v[i];
        const double vx = saa.v[i] - mx * mx, vy = sbb.v[i] - my * my, cxy = sab.v[i] - mx * my;
        sum += ((2 * mx * my + c1) * (2 * cxy + c2)) / ((mx * mx + my * my + c1) * (vx + vy + c2));
        n++;
    }
    return n ? sum / static_cast<double>(n) : 1.0;
}

// Chamfer distance (3-4 weights / 3 = pixels) from every pixel to the nearest
// one set in `on`.
std::vector<float> distanceTo(const std::vector<char>& on, int w, int h) {
    const float inf = 1e9f;
    std::vector<float> d(on.size());
    for (size_t i = 0; i < on.size(); i++) d[i] = on[i] ? 0.f : inf;
    auto at = [&](int x, int y) -> float& { return d[static_cast<size_t>(y) * w + x]; };
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            float v = at(x, y);
            if (x > 0) v = std::min(v, at(x - 1, y) + 3);
            if (y > 0) v = std::min(v, at(x, y - 1) + 3);
            if (x > 0 && y > 0) v = std::min(v, at(x - 1, y - 1) + 4);
            if (x + 1 < w && y > 0) v = std::min(v, at(x + 1, y - 1) + 4);
            at(x, y) = v;
        }
    for (int y = h - 1; y >= 0; y--)
        for (int x = w - 1; x >= 0; x--) {
            float v = at(x, y);
            if (x + 1 < w) v = std::min(v, at(x + 1, y) + 3);
            if (y + 1 < h) v = std::min(v, at(x, y + 1) + 3);
            if (x + 1 < w && y + 1 < h) v = std::min(v, at(x + 1, y + 1) + 4);
            if (x > 0 && y + 1 < h) v = std::min(v, at(x - 1, y + 1) + 4);
            at(x, y) = v;
        }
    for (auto& v : d) v /= 3.f;
    return d;
}

// Ink match with a tolerance: precision = drawn ink lying within `tol` pixels
// of the picture's ink, recall = the picture's ink lying within `tol` of drawn
// ink; F1 of the two. The picture's ink is where it is darker than half; the
// drawing's where the stylus covered at least 30 % of a pixel. A line drawn
// 1 mm beside the original counts, a scribble across blank paper does not.
double inkF1(const Plane& drawn, const Plane& ref, double tol) {
    std::vector<char> di(drawn.v.size()), ri(ref.v.size());
    size_t nd = 0, nr = 0;
    for (size_t i = 0; i < drawn.v.size(); i++) {
        di[i] = drawn.v[i] >= 0.3f;
        ri[i] = ref.v[i] >= 0.5f;
        nd += di[i];
        nr += ri[i];
    }
    if (nr == 0) return nd == 0 ? 1.0 : 0.0;
    if (nd == 0) return 0.0;
    const std::vector<float> toRef = distanceTo(ri, ref.w, ref.h), toDrawn = distanceTo(di, drawn.w, drawn.h);
    size_t hitD = 0, hitR = 0;
    for (size_t i = 0; i < di.size(); i++) {
        if (di[i] && toRef[i] <= tol) hitD++;
        if (ri[i] && toDrawn[i] <= tol) hitR++;
    }
    const double precision = static_cast<double>(hitD) / static_cast<double>(nd), recall = static_cast<double>(hitR) / static_cast<double>(nr);
    return precision + recall > 0 ? 2 * precision * recall / (precision + recall) : 0.0;
}

// Structure at the scale of a picture's features: both images band-passed
// (difference of Gaussians, 1.5 and 5 comparison pixels: about 3 to 10 units,
// 0.8 to 2.5 mm), then correlated. The band removes scan-line texture (finer)
// and the overall tone (coarser), and keeps what makes a picture
// recognizable: eyes, outlines, windows. A scribble or a uniform hatch in the
// right outline correlates poorly; a raster or a line drawing that follows
// the features correlates well.
double pearson(const Plane& a, const Plane& b) {
    double ma = 0, mb = 0;
    for (size_t i = 0; i < a.v.size(); i++) {
        ma += a.v[i];
        mb += b.v[i];
    }
    if (a.v.empty()) return 0.0;
    ma /= static_cast<double>(a.v.size());
    mb /= static_cast<double>(b.v.size());
    double sab = 0, saa = 0, sbb = 0;
    for (size_t i = 0; i < a.v.size(); i++) {
        const double x = a.v[i] - ma, y = b.v[i] - mb;
        sab += x * y;
        saa += x * x;
        sbb += y * y;
    }
    return saa > 0 && sbb > 0 ? sab / std::sqrt(saa * sbb) : 0.0;
}

double bandCorrelation(const Plane& a, const Plane& b) {
    const Plane a1 = blur(a, 1.5), a2 = blur(a, 5.0), b1 = blur(b, 1.5), b2 = blur(b, 5.0);
    double sab = 0, saa = 0, sbb = 0;
    for (size_t i = 0; i < a.v.size(); i++) {
        const double x = a1.v[i] - a2.v[i], y = b1.v[i] - b2.v[i];
        sab += x * y;
        saa += x * x;
        sbb += y * y;
    }
    return saa > 0 && sbb > 0 ? sab / std::sqrt(saa * sbb) : 0.0;
}

// The picture's edges as an image: gradient magnitude of the slightly blurred
// picture, scaled so its strongest 1 % of edges are 1.
Plane edgeMap(const Plane& ref) {
    const Plane b = blur(ref, 1.0);
    Plane e;
    e.make(b.w, b.h);
    std::vector<float> mags;
    for (int y = 1; y + 1 < b.h; y++)
        for (int x = 1; x + 1 < b.w; x++) {
            const float gx = b.at(x + 1, y) - b.at(x - 1, y), gy = b.at(x, y + 1) - b.at(x, y - 1);
            e.at(x, y) = std::sqrt(gx * gx + gy * gy);
            mags.push_back(e.at(x, y));
        }
    if (mags.empty()) return e;
    std::nth_element(mags.begin(), mags.begin() + static_cast<long>(mags.size() * 99 / 100), mags.end());
    const float top = std::max(mags[mags.size() * 99 / 100], 1e-4f);
    for (auto& v : e.v) v = std::min(1.f, v / top);
    return e;
}

[[maybe_unused]] double gradientCorrelation(const Plane& a, const Plane& b) {
    auto grad = [](const Plane& p) {
        std::vector<double> g(p.v.size(), 0.0);
        for (int y = 1; y + 1 < p.h; y++)
            for (int x = 1; x + 1 < p.w; x++) {
                const double gx = p.at(x + 1, y) - p.at(x - 1, y), gy = p.at(x, y + 1) - p.at(x, y - 1);
                g[static_cast<size_t>(y) * p.w + x] = std::sqrt(gx * gx + gy * gy);
            }
        return g;
    };
    const std::vector<double> ga = grad(a), gb = grad(b);
    double ma = 0, mb = 0;
    for (size_t i = 0; i < ga.size(); i++) { ma += ga[i]; mb += gb[i]; }
    ma /= static_cast<double>(ga.size());
    mb /= static_cast<double>(gb.size());
    double sab = 0, saa = 0, sbb = 0;
    for (size_t i = 0; i < ga.size(); i++) {
        sab += (ga[i] - ma) * (gb[i] - mb);
        saa += (ga[i] - ma) * (ga[i] - ma);
        sbb += (gb[i] - mb) * (gb[i] - mb);
    }
    return saa > 0 && sbb > 0 ? sab / std::sqrt(saa * sbb) : 0.0;
}

// ---- pictures -----------------------------------------------------------------
struct Picture {
    std::string name;
    GrayImage original;   // 240 x 172, as rendered
    GrayImage stored;     // what the device keeps (160 on the long side)
};

// A bundled gallery picture as the device stores it (a gallery's <id>.gray, in
// the stored format; or a PNG through decodeImage with the device's limits),
// at the stored size, and its reference: a larger rendering of the same source
// when one is given.
bool loadBundled(const std::string& bundle, const std::string& refs, const std::string& id, Picture& p, std::string& error) {
    const ResourceLimits dev = ResourceLimits::embedded();
    std::string data;
    GrayImage decoded;
    Status st;
    if (readHostFile(bundle + "/" + id + ".gray", data)) {
        st = decodeGray(data, decoded);
    } else if (readHostFile(bundle + "/" + id + ".png", data)) {
        st = decodeImage(reinterpret_cast<const uint8_t*>(data.data()), data.size(), dev, decoded);
    } else {
        error = "missing " + bundle + "/" + id + ".gray";
        return false;
    }
    if (!st.ok()) {
        error = id + ": " + st.message;
        return false;
    }
    if (!fitWithin(decoded, dev.maxNormalizedDim, p.stored).ok()) {
        error = id + ": resize failed";
        return false;
    }
    p.name = id;
    std::string ref;
    if (!refs.empty() && readHostFile(refs + "/" + id + ".png", ref) &&
        decodeImage(reinterpret_cast<const uint8_t*>(ref.data()), ref.size(), ResourceLimits::desktop(), p.original).ok())
        return true;
    p.original = GrayImage();
    p.original.create(p.stored.width(), p.stored.height());
    memcpy(p.original.data(), p.stored.data(), p.stored.size());
    return true;
}

std::vector<std::string> gIds;
std::string gFrom, gRefs;

std::vector<Picture> pictures(const std::vector<std::string>& only) {
    std::vector<Picture> out;
    if (!gFrom.empty()) {
        for (const auto& id : gIds) {
            Picture p;
            std::string error;
            if (loadBundled(gFrom, gRefs, id, p, error))
                out.push_back(std::move(p));
            else
                fprintf(stderr, "%s\n", error.c_str());
        }
        return out;
    }
    const ResourceLimits dev = ResourceLimits::embedded();
    for (const auto& s : sampleArtworks()) {
        if (!only.empty() && std::find(only.begin(), only.end(), s.name) == only.end()) continue;
        Picture p;
        p.name = s.name;
        p.original.create(240, 172);
        s.render(p.original);
        if (!fitWithin(p.original, dev.maxNormalizedDim, p.stored).ok()) continue;
        out.push_back(std::move(p));
    }
    return out;
}

// The picture framed for the drawing area (same crop as the pipeline), as
// darkness on the comparison grid.
Plane reference(const Picture& pic, const ConversionSettings& s, int cw, int ch) {
    ConversionSettings framing = s;
    GrayImage framed;
    const double aspect = static_cast<double>(kDrawW - 2 * kMargin) / (kDrawH - 2 * kMargin);
    // Framed from the original (sharper than the stored copy); the crop is the same.
    if (!frameImage(pic.original, framing, aspect, ResourceLimits::desktop(), framed).ok()) return Plane();
    return resample(darknessOf(framed), cw, ch);
}

// The picture whole and centred in a W x H frame (one pixel per drawing
// unit), as the darkest of each unit's 4 x 4 sub-pixels: how an SVG is
// framed, and every look at its start choices (no crop, no rotation, scale
// 100 %). It is the reference of the fine measures. frameImage is limited to
// the working width (at most 280 pixels), and even at one pixel per unit an
// average loses the lines thinner than a quarter of a millimetre (the fine
// strokes of an engraving): they are lines all the same, drawn or missed.
Plane fineReference(const GrayImage& img, int W, int H) {
    constexpr int kSub = 4;
    const Plane d = darknessOf(img);
    const double f = std::min(static_cast<double>(W * kSub) / img.width(), static_cast<double>(H * kSub) / img.height());
    const int dw = std::max(1, std::min(W * kSub, static_cast<int>(std::lround(img.width() * f))));
    const int dh = std::max(1, std::min(H * kSub, static_cast<int>(std::lround(img.height() * f))));
    const Plane part = resample(d, dw, dh);
    Plane out;
    out.make(W, H);
    const int ox = (W * kSub - dw) / 2, oy = (H * kSub - dh) / 2;
    for (int y = 0; y < dh; y++)
        for (int x = 0; x < dw; x++) {
            float& cell = out.at((ox + x) / kSub, (oy + y) / kSub);
            cell = std::max(cell, part.at(x, y));
        }
    return out;
}

// The picture's darkness whole and centred in the W x H inner area to a
// quarter of a unit, on the comparison grid: the tone and structure reference
// of score-lines --exact-reference. The usual reference (reference(),
// score-svg) is the framed canvas, which holds the picture at a whole canvas
// pixel: up to half of one (1.6 units) left of and above where it belongs.
Plane exactReference(const GrayImage& img, int W, int H, int cw, int ch) {
    constexpr int kSub = 4;
    const double f = std::min(static_cast<double>(W * kSub) / img.width(), static_cast<double>(H * kSub) / img.height());
    const int dw = std::max(1, std::min(W * kSub, static_cast<int>(std::lround(img.width() * f))));
    const int dh = std::max(1, std::min(H * kSub, static_cast<int>(std::lround(img.height() * f))));
    const Plane part = resample(darknessOf(img), dw, dh);
    Plane whole;
    whole.make(W * kSub, H * kSub);
    const int ox = (W * kSub - dw) / 2, oy = (H * kSub - dh) / 2;
    for (int y = 0; y < dh; y++)
        for (int x = 0; x < dw; x++) whole.at(ox + x, oy + y) = part.at(x, y);
    return resample(whole, cw, ch);
}

bool framedWhole(const ConversionSettings& s) {
    return s.get(Param::CropX) == 0 && s.get(Param::CropY) == 0 && s.get(Param::CropW) == 100 && s.get(Param::CropH) == 100 &&
           (s.get(Param::Rotation) & 3) == 0 && s.get(Param::Scale) == 100;
}

struct Result {
    bool ok = false;
    std::string error;
    double ssim = 0, tone = 0, edges = 0, structure = 0, score = 0, minutes = 0;
    double precision = 0, recall = 0, chamferMm = 0, lengthM = 0;
    double accuracy = 0;   // 100 x (0.6 F1 + 0.2 tone + 0.2 structure): the line drawing's measure (score-lines)
    double gradation = 0;  // correlation of the light and dark at arm's length over the whole area (see measure)
    double balanced = 0;   // 100 x (structure + tone + gradation) / 3: the searches' measure (REQ-CHAT-20261205-003)
    double hostMs = 0;     // the conversion on this computer (pipeline, wall clock): a proxy for the board's
    int lineTier = 0;      // the Lines look: the tier it was drawn at
    double blankCm = 0;    // blank paper crossed by bridges, as the planner counts it (PathStats::blankLength)
    size_t points = 0, strokes = 0;
    Plane drawn;     // inner area, 1 px per unit (for sheets)
    Plane drawnHi;   // inner area, 2 px per unit (renders)
};

void measure(const std::vector<IPt>& path, const Plane& ref, const Plane& refFine, bool tones, bool edges, bool keepDrawing, Result& r);

int compareH() { return static_cast<int>(std::lround(static_cast<double>(kCompareW) * (kDrawH - 2 * kMargin) / (kDrawW - 2 * kMargin))); }

// lineParams: the line drawing's values (the Lines look; default: the
// device's); workMemory: the work memory the conversion is given (0: the
// embedded limits', 24 KiB, which draws Lines at Tier 3).
Result evaluate(const Picture& pic, const ConversionSettings& s, bool keepDrawing, const LineDrawingParams* lineParams = nullptr,
                size_t workMemory = 0) {
    Result r;
    Settings machine;   // the default motion settings are the owner's (120 / 90 units/s, 400 units/s^2)
    PipelineInput in;
    in.source = &pic.stored;
    in.settings = s;
    in.drawWidth = kDrawW;
    in.drawHeight = kDrawH;
    in.margin = kMargin;
    in.limits = ResourceLimits::embedded();
    if (workMemory) in.limits.workMemoryBytes = workMemory;
    in.kinematics = machine.motion.kinematics(qualitySpeedFactor(s.quality()));
    in.lineParams = lineParams;
    PipelineOutput out;
    const auto t0 = std::chrono::steady_clock::now();
    Status st = runConversionPipeline(in, out);
    r.hostMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    r.lineTier = out.lineTier;
    r.blankCm = out.stats.blankLength * 0.0256;
    if (!st.ok()) {
        r.error = st.message;
        return r;
    }
    r.points = out.path.size();
    r.strokes = out.stats.strokes;
    r.lengthM = out.stats.length * 0.256 / 1000.0;
    r.minutes = out.estimatedSeconds / 60.0;
    const int iw = kDrawW - 2 * kMargin, ih = kDrawH - 2 * kMargin;
    const Plane ref = reference(pic, s, kCompareW, compareH());
    const Plane refFine = framedWhole(s) ? fineReference(pic.original, iw, ih) : reference(pic, s, iw, ih);
    if (ref.v.empty() || refFine.v.empty()) {
        r.error = "framing failed";
        return r;
    }
    // The line drawing (Lines) draws outlines and hatched tones: it is compared
    // with both, as score-svg compares the PC's line drawings.
    const bool lineDrawing = s.algorithm() == Algorithm::LineDrawing;
    const bool outlines = (s.style() == Style::Outline || s.style() == Style::Sketch) && !lineDrawing;
    measure(out.path, ref, refFine, !outlines, outlines || lineDrawing || s.style() == Style::OutlineShade, keepDrawing, r);
    return r;
}

// Fine measures (see the top): precision and recall within 0.5 mm, chamfer_mm.
void fineMetrics(const Plane& inner, const Plane& refFine, Result& r) {
    const Plane drawn = resample(inner, refFine.w, refFine.h);
    std::vector<char> di(drawn.v.size()), ri(refFine.v.size());
    size_t nd = 0, nr = 0;
    for (size_t i = 0; i < di.size(); i++) {
        di[i] = drawn.v[i] >= 0.3f;
        ri[i] = refFine.v[i] >= 0.5f;
        nd += di[i];
        nr += ri[i];
    }
    if (nd == 0 || nr == 0) return;
    const std::vector<float> toRef = distanceTo(ri, refFine.w, refFine.h), toDrawn = distanceTo(di, drawn.w, drawn.h);
    const double tol = 2.0;   // drawing units: 0.5 mm, half the stylus line (0.2 mm) and a step to spare
    double hitD = 0, hitR = 0, sumD = 0, sumR = 0;
    for (size_t i = 0; i < di.size(); i++) {
        if (di[i]) {
            hitD += toRef[i] <= tol;
            sumD += toRef[i];
        }
        if (ri[i]) {
            hitR += toDrawn[i] <= tol;
            sumR += toDrawn[i];
        }
    }
    r.precision = hitD / static_cast<double>(nd);
    r.recall = hitR / static_cast<double>(nr);
    r.chamferMm = 0.256 * (sumD / static_cast<double>(nd) + sumR / static_cast<double>(nr)) / 2;
}

// Every measure of a planned path against the framed picture: `tones` compares
// the drawing's structure with the picture's tones, `edges` with its edges
// (the better of the two counts when both are set).
void measure(const std::vector<IPt>& path, const Plane& ref, const Plane& refFine, bool tones, bool edges, bool keepDrawing, Result& r) {
    const Plane inner = innerArea(renderStylus(path));
    const int cw = kCompareW, ch = compareH();
    const Plane drawn = resample(inner, cw, ch);
    const Plane d1 = blur(drawn, 1.5), r1 = blur(ref, 1.5);
    const std::vector<char> mask = inkMask(d1, r1);
    r.ssim = ssim(d1, r1, mask);
    double mae = 0;
    size_t inked = 0;
    const Plane d2 = blur(drawn, 2.5), r2 = blur(ref, 2.5);
    for (size_t i = 0; i < d2.v.size(); i++)
        if (mask[i]) {
            mae += std::fabs(d2.v[i] - r2.v[i]);
            inked++;
        }
    mae = inked ? mae / static_cast<double>(inked) : 0.0;
    r.tone = 1.0 - std::min(1.0, mae / 0.5);
    r.edges = inkF1(drawn, ref, 2.0);   // 2 comparison pixels: about 4 units, 1 mm
    // A drawing may render the picture's tones (raster, dither, hatching) or its
    // edges (line art, sketch): it is compared with both and keeps the better.
    // What the style sets out to draw: outlines (line art, sketch) are compared
    // with the picture's edges, tones (raster, dithers, stippling, hatching)
    // with its tones, outline + shading with whichever matches better. The
    // tone term then counts what an outline drawing leaves out.
    const double toneCorr = tones ? bandCorrelation(drawn, ref) : 0.0;
    const double edgeCorr = edges ? bandCorrelation(drawn, edgeMap(ref)) : 0.0;
    r.structure = std::max(0.0, std::max(toneCorr, edgeCorr));
    r.score = 100.0 * (0.5 * r.structure + 0.5 * r.tone);
    // Gradation: both blurred 4 comparison pixels (about 2 mm, the light and
    // dark seen at arm's length) and correlated over the whole drawing area,
    // blank paper included. Correlation, not difference: the toy's darkest
    // tone is not the picture's black, so what counts is that the drawing
    // keeps the picture's order of tones. Tone and structure are measured
    // where there is ink and at the scale of features; both reward a picture
    // turned into black and white (more ink where the picture is darkest,
    // sharper features), which loses every middle tone of a gradient or a
    // face. Gradation does not.
    r.gradation = std::max(0.0, pearson(blur(drawn, 4.0), blur(ref, 4.0)));
    r.balanced = 100.0 * (r.structure + r.tone + r.gradation) / 3.0;
    fineMetrics(inner, refFine, r);
    const double f1 = r.precision + r.recall > 0 ? 2 * r.precision * r.recall / (r.precision + r.recall) : 0.0;
    r.accuracy = 100.0 * (0.6 * f1 + 0.2 * r.tone + 0.2 * r.structure);
    if (keepDrawing) {
        r.drawn = resample(inner, kDrawW - 2 * kMargin, kDrawH - 2 * kMargin);
        r.drawnHi = inner;
    }
    r.ok = true;
}

// An SVG line drawing drawn as the device draws it (the vector branch of the
// pipeline, the embedded limits, the owner's machine), measured against its
// original, framed whole as the drawing is.
Result evaluateSvg(const std::string& svgPath, const std::string& originalPath, bool keepDrawing) {
    Result r;
    std::string text, data;
    if (!readHostFile(svgPath, text)) {
        r.error = "missing " + svgPath;
        return r;
    }
    GrayImage original;
    Status st = readHostFile(originalPath, data) ? (originalPath.size() > 5 && originalPath.compare(originalPath.size() - 5, 5, ".gray") == 0
                                                        ? decodeGray(data, original)
                                                        : decodeImage(reinterpret_cast<const uint8_t*>(data.data()), data.size(), ResourceLimits::desktop(), original))
                                                  : makeError(ErrorCode::NotFound, "missing " + originalPath);
    if (!st.ok()) {
        r.error = st.message;
        return r;
    }
    GrayImage stored;
    if (!fitWithin(original, ResourceLimits::embedded().maxNormalizedDim, stored).ok()) {
        r.error = "resize failed";
        return r;
    }
    Settings machine;
    const ConversionSettings s;
    StringReadStream svg(text);
    PipelineInput in;
    in.source = &stored;
    in.vectorSource = &svg;
    in.settings = s;
    in.drawWidth = kDrawW;
    in.drawHeight = kDrawH;
    in.margin = kMargin;
    in.limits = ResourceLimits::embedded();
    in.kinematics = machine.motion.kinematics(qualitySpeedFactor(s.quality()));
    PipelineOutput out;
    st = runConversionPipeline(in, out);
    if (!st.ok()) {
        r.error = st.message;
        return r;
    }
    r.points = out.path.size();
    r.strokes = out.stats.strokes;
    r.lengthM = out.stats.length * 0.256 / 1000.0;
    r.minutes = out.estimatedSeconds / 60.0;
    const double aspect = static_cast<double>(kDrawW - 2 * kMargin) / (kDrawH - 2 * kMargin);
    GrayImage framed;
    if (!frameImage(original, ConversionSettings(), aspect, ResourceLimits::desktop(), framed).ok()) {
        r.error = "framing failed";
        return r;
    }
    measure(out.path, resample(darknessOf(framed), kCompareW, compareH()), fineReference(original, kDrawW - 2 * kMargin, kDrawH - 2 * kMargin), true, true,
            keepDrawing, r);
    return r;
}

// ---- parallel evaluation ------------------------------------------------------
unsigned gThreads = 0;   // --threads; 0: every core

void parallelFor(size_t n, const std::function<void(size_t)>& fn) {
    const unsigned threads = gThreads ? gThreads : std::max(1u, std::thread::hardware_concurrency());
    std::atomic<size_t> next(0);
    std::vector<std::thread> pool;
    for (unsigned t = 0; t < threads; t++)
        pool.emplace_back([&] {
            for (size_t i = next++; i < n; i = next++) fn(i);
        });
    for (auto& th : pool) th.join();
}

struct Mean {
    double score = 0, ssim = 0, tone = 0, edges = 0, minutes = 0, maxMinutes = 0;
    double accuracy = 0, structure = 0, moves = 0, hostMs = 0, gradation = 0, balanced = 0, blankCm = 0;
    int failed = 0;
    std::string error;
};

Mean meanOf(const std::vector<Result>& rs) {
    Mean m;
    int n = 0;
    for (const auto& r : rs) {
        if (!r.ok) {
            m.failed++;
            m.error = r.error;
            continue;
        }
        n++;
        m.score += r.score;
        m.ssim += r.ssim;
        m.tone += r.tone;
        m.edges += r.edges;
        m.minutes += r.minutes;
        m.maxMinutes = std::max(m.maxMinutes, r.minutes);
        m.accuracy += r.accuracy;
        m.structure += r.structure;
        m.gradation += r.gradation;
        m.balanced += r.balanced;
        m.blankCm += r.blankCm;
        m.moves += static_cast<double>(r.points);
        m.hostMs += r.hostMs;
    }
    if (n) {
        m.score /= n;
        m.ssim /= n;
        m.tone /= n;
        m.edges /= n;
        m.minutes /= n;
        m.accuracy /= n;
        m.structure /= n;
        m.gradation /= n;
        m.balanced /= n;
        m.blankCm /= n;
        m.moves /= n;
        m.hostMs /= n;
    }
    return m;
}

// ---- output -------------------------------------------------------------------
std::string gOut = "tmp/art_lab";

void savePlane(const Plane& p, const std::string& path) {
    // The toy's look: dark-grey lines on a silver-grey screen.
    GrayImage g;
    g.create(p.w, p.h);
    for (int y = 0; y < p.h; y++)
        for (int x = 0; x < p.w; x++) g.at(x, y) = static_cast<uint8_t>(clampT(static_cast<int>(205 - 165 * p.at(x, y) + 0.5), 0, 255));
    std::string png = encodePng(g);
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return;
    fwrite(png.data(), 1, png.size(), f);
    fclose(f);
}

// One sheet per picture: the picture and its drawings, tiled 3 across at half size.
void saveSheet(const Picture& pic, const std::vector<std::pair<std::string, Result>>& tiles, const std::string& path) {
    const int tw = (kDrawW - 2 * kMargin) / 2, th = (kDrawH - 2 * kMargin) / 2, gap = 6;
    const int n = static_cast<int>(tiles.size()) + 1, cols = 3, rows = (n + cols - 1) / cols;
    Plane sheet;
    sheet.make(cols * tw + (cols + 1) * gap, rows * th + (rows + 1) * gap);
    for (auto& v : sheet.v) v = -1.f;   // marks the background below
    auto blit = [&](const Plane& p, int idx) {
        const Plane s = resample(p, tw, th);
        const int ox = gap + (idx % cols) * (tw + gap), oy = gap + (idx / cols) * (th + gap);
        for (int y = 0; y < th; y++)
            for (int x = 0; x < tw; x++) sheet.at(ox + x, oy + y) = s.at(x, y);
    };
    ConversionSettings neutral;
    blit(reference(pic, neutral, tw, th), 0);
    for (size_t i = 0; i < tiles.size(); i++)
        if (tiles[i].second.ok) blit(tiles[i].second.drawn, static_cast<int>(i) + 1);
    GrayImage g;
    g.create(sheet.w, sheet.h);
    for (int y = 0; y < sheet.h; y++)
        for (int x = 0; x < sheet.w; x++) {
            const float v = sheet.at(x, y);
            g.at(x, y) = v < 0 ? 255 : static_cast<uint8_t>(clampT(static_cast<int>(205 - 165 * v + 0.5), 0, 255));
        }
    std::string png = encodePng(g);
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return;
    fwrite(png.data(), 1, png.size(), f);
    fclose(f);
}

// ---- looks and their tunable parameters ---------------------------------------
ConversionSettings startSettings(const Look& look) {
    int choice[kLookControls];
    lookStartChoices(look, choice);
    return applyLook(look, ConversionSettings(), choice, false);   // the pictures here are raster
}

// ---- the line drawing per tier (score-lines) ------------------------------------
struct LinesRow {
    std::string name;
    int tier = 0;
    double K = 0;
    Result r;
    double accuracy = 0;   // 100 x (0.6 F1 + 0.2 tone + 0.2 structure), the design report's measure
    double frameMs = 0, linesMs = 0, routeMs = 0, planMs = 0, totalMs = 0;   // host time of each stage
    std::string note;
    LineRouteStats route;
};

struct StageClock {
    std::map<std::string, double> at;   // ms since the start, by stage name
    std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
    static void mark(const char* stage, void* ctx) {
        auto* c = static_cast<StageClock*>(ctx);
        c->at[stage] = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - c->t0).count();
    }
    double span(const char* a, const char* b) const {
        const auto i = at.find(a), j = at.find(b);
        return i != at.end() && j != at.end() ? j->second - i->second : 0.0;
    }
};

std::string baseName(const std::string& path) {
    const size_t slash = path.find_last_of('/');
    std::string n = slash == std::string::npos ? path : path.substr(slash + 1);
    const size_t dot = n.find('.');
    return dot == std::string::npos ? n : n.substr(0, dot);
}

bool loadAny(const std::string& path, const ResourceLimits& limits, GrayImage& out, std::string& error) {
    std::string data;
    if (!readHostFile(path, data)) {
        error = "missing " + path;
        return false;
    }
    const bool gray = path.size() > 5 && path.compare(path.size() - 5, 5, ".gray") == 0;
    const Status st = gray ? decodeGray(data, out) : decodeImage(reinterpret_cast<const uint8_t*>(data.data()), data.size(), limits, out);
    if (!st.ok()) error = path + ": " + st.message;
    return st.ok();
}

// The stored picture drawn with the Lines look (the line drawing made on the
// device) through the device's pipeline, with exactly the tier's work memory,
// measured against the original as score-svg measures the PC's drawings.
LinesRow evaluateLines(const std::string& storedPath, const std::string& originalPath, const LineTier& tier, const std::string& pathsDir,
                       bool exactRef, const LineDrawingParams* lineParams) {
    LinesRow row;
    row.name = baseName(storedPath);
    row.tier = tier.number;
    row.K = tier.K;
    Result& r = row.r;
    const ResourceLimits dev = ResourceLimits::embedded();
    GrayImage decoded, stored, original;
    // A file larger than the device takes is reduced as the browser reduces it
    // before sending: decoded at full size, then stored at the device's size.
    if (!loadAny(storedPath, ResourceLimits::desktop(), decoded, r.error) || !loadAny(originalPath, ResourceLimits::desktop(), original, r.error))
        return row;
    if (!fitWithin(decoded, dev.maxNormalizedDim, stored).ok()) {
        r.error = "resize failed";
        return row;
    }
    const int li = lookIndex("lines");
    if (li < 0) {
        r.error = "no Lines look";
        return row;
    }
    const ConversionSettings s = startSettings(looks()[static_cast<size_t>(li)]);
    Settings machine;
    PipelineInput in;
    in.source = &stored;
    in.settings = s;
    in.drawWidth = kDrawW;
    in.drawHeight = kDrawH;
    in.margin = kMargin;
    in.limits = dev;
    in.limits.workMemoryBytes = tier.needs;   // the tier's need: this tier and no finer
    in.kinematics = machine.motion.kinematics(qualitySpeedFactor(s.quality()));
    in.lineParams = lineParams;
    StageClock clock;
    in.trace = &StageClock::mark;
    in.traceCtx = &clock;
    PipelineOutput out;
    clock.t0 = std::chrono::steady_clock::now();
    const Status st = runConversionPipeline(in, out);
    if (!st.ok()) {
        r.error = st.message;
        return row;
    }
    if (out.lineTier != tier.number) {
        r.error = "drawn at tier " + std::to_string(out.lineTier);
        return row;
    }
    row.frameMs = clock.span("frame", "lines");
    row.linesMs = clock.span("lines", "route");
    row.routeMs = clock.span("route", "plan");
    row.planMs = clock.span("plan", "done");
    row.totalMs = clock.at.count("done") ? clock.at["done"] : 0.0;
    row.note = out.converted.note;
    row.route = out.route;
    r.points = out.path.size();
    r.strokes = out.stats.strokes;
    r.lengthM = out.stats.length * 0.256 / 1000.0;
    r.minutes = out.estimatedSeconds / 60.0;
    if (!pathsDir.empty()) {
        FILE* f = fopen((pathsDir + "/" + row.name + ".tier" + std::to_string(tier.number) + ".path").c_str(), "w");
        if (f) {
            fprintf(f, "%zu %.3f %.3f %u %.3f\n", out.path.size(), out.stats.length, out.stats.connectorLength, out.stats.strokes, r.minutes);
            for (const IPt& p : out.path) fprintf(f, "%d %d\n", static_cast<int>(p.x), static_cast<int>(p.y));
            fclose(f);
        }
    }
    const double aspect = static_cast<double>(kDrawW - 2 * kMargin) / (kDrawH - 2 * kMargin);
    GrayImage framed;
    if (!frameImage(original, ConversionSettings(), aspect, ResourceLimits::desktop(), framed).ok()) {
        r.error = "framing failed";
        return row;
    }
    const Plane toneRef = exactRef ? exactReference(original, kDrawW - 2 * kMargin, kDrawH - 2 * kMargin, kCompareW, compareH())
                                   : resample(darknessOf(framed), kCompareW, compareH());
    measure(out.path, toneRef, fineReference(original, kDrawW - 2 * kMargin, kDrawH - 2 * kMargin), true, true, false, r);
    row.accuracy = r.accuracy;
    return row;
}

std::vector<Param> tunable(const ConversionSettings& s) {
    std::vector<Param> out;
    const ParamInfo* t = paramTable();
    for (int i = 0; i < static_cast<int>(Param::Count); i++) {
        const ParamInfo& p = t[i];
        const std::string g = p.group;
        if (p.id == Param::Seed || p.id == Param::Invert || p.id == Param::Algorithm || p.id == Param::Style || p.id == Param::Quality) continue;
        // A look keeps the picture's own brightness (applyLook): no look can set it.
        if (p.id == Param::Brightness) continue;
        // The joins stay Shortest: only they are routed back over ink; Artistic
        // joins cross blank paper (SOT-DRAW-002, the no-lift rule).
        if (p.id == Param::Connect) continue;
        // Nor the path's simplification: the route's retraces must follow the
        // ink, and a larger tolerance cuts their corners across blank paper
        // (round 4 of REQ-CHAT-20261205-003: it bought drawing time that way).
        if (p.id == Param::Simplify) continue;
        if (g == "frame" && p.id != Param::Detail) continue;
        if (!paramApplies(p, s.algorithm(), s.style())) continue;
        if (p.max <= p.min) continue;
        out.push_back(p.id);
    }
    return out;
}

std::vector<int> candidates(Param id, int current, int round) {
    const ParamInfo& p = paramTable()[static_cast<int>(id)];
    std::vector<int> v;
    const int span = p.max - p.min;
    if (p.choices || span <= 6) {
        for (int x = p.min; x <= p.max; x++) v.push_back(x);
    } else {
        // round 1: across the range; later rounds: around the current value
        const int steps = 6;
        const double width = round <= 1 ? span : std::max(2.0, span / std::pow(3.0, round - 1));
        for (int i = 0; i <= steps; i++) {
            const int x = static_cast<int>(std::lround(current - width / 2 + width * i / steps));
            v.push_back(clampT(x, p.min, p.max));
        }
        if (round <= 1)
            for (int i = 0; i <= steps; i++) v.push_back(p.min + static_cast<int>(std::lround(span * static_cast<double>(i) / steps)));
    }
    v.push_back(current);
    std::sort(v.begin(), v.end());
    v.erase(std::unique(v.begin(), v.end()), v.end());
    return v;
}

// The search's objective: the mean balanced score (accuracy for the line
// drawing; --objective), less 20 points (--penalty) per 100 % that the mean drawing time exceeds capMinutes (too
// slow for an Etch A Sketch) or the mean conversion time on this computer
// exceeds capMs (too slow or too large for the board: a proxy, see the top).
double gCapMs = 1e18;
double gPenalty = 20;                    // --penalty: points per 100 % over a cap
std::string gObjective = "balanced";   // --objective balanced|score|accuracy
double objective(const Mean& m, double capMinutes) {
    if (m.failed) return -1e9;
    double o = gObjective == "score" ? m.score : gObjective == "accuracy" ? m.accuracy : m.balanced;
    if (m.minutes > capMinutes) o -= gPenalty * (m.minutes - capMinutes) / capMinutes;
    if (m.hostMs > gCapMs) o -= gPenalty * (m.hostMs - gCapMs) / gCapMs;
    return o;
}

std::vector<Result> runAll(const std::vector<Picture>& pics, const ConversionSettings& s, bool keep) {
    std::vector<Result> rs(pics.size());
    parallelFor(pics.size(), [&](size_t i) { rs[i] = evaluate(pics[i], s, keep); });
    return rs;
}

std::string describe(const ConversionSettings& s, const ConversionSettings& base) {
    std::string out;
    const ParamInfo* t = paramTable();
    for (int i = 0; i < static_cast<int>(Param::Count); i++)
        if (s.v[i] != base.v[i]) out += std::string(out.empty() ? "" : " ") + t[i].key + "=" + std::to_string(s.v[i]);
    return out.empty() ? "(unchanged)" : out;
}

int argInt(int argc, char** argv, const char* name, int def) {
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], name)) return atoi(argv[i + 1]);
    return def;
}
std::string argStr(int argc, char** argv, const char* name, const std::string& def) {
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], name)) return argv[i + 1];
    return def;
}
std::vector<std::string> argList(int argc, char** argv, const char* name) {
    std::vector<std::string> out;
    std::string s = argStr(argc, argv, name, "");
    size_t pos = 0;
    while (!s.empty() && pos <= s.size()) {
        size_t c = s.find(',', pos);
        out.push_back(s.substr(pos, c == std::string::npos ? std::string::npos : c - pos));
        if (c == std::string::npos) break;
        pos = c + 1;
    }
    return out;
}

void printRow(FILE* f, const std::string& a, const std::string& b, const Mean& m) {
    fprintf(f, "%-14s %-22s %6.1f %6.3f %6.3f %6.3f %7.1f %7.1f %6.1f %6.3f %7.0f %7.1f %6.3f %6.1f %7.2f%s\n", a.c_str(), b.c_str(), m.score, m.ssim,
            m.tone, m.edges, m.minutes, m.maxMinutes, m.accuracy, m.structure, m.moves, m.hostMs, m.gradation, m.balanced, m.blankCm,
            m.failed ? ("  FAILED x" + std::to_string(m.failed) + ": " + m.error).c_str() : "");
}
const char* kRowHeader = "%-14s %-22s %6s %6s %6s %6s %7s %7s %6s %6s %7s %7s %6s %6s %7s\n";
void printHeader(FILE* f) {
    fprintf(f, kRowHeader, "look", "picture", "score", "ssim", "tone", "edges", "min", "maxmin", "acc", "struct", "moves", "ms", "grad", "bal", "blankcm");
}

// ---- the line drawing's values (tune-lines, compare, score-lines --set) ----------
struct LineKnob {
    const char* key;
    double lo, hi;
    double& (*at)(LineDrawingParams&);
};
#define LINE_KNOB(name, member, lo, hi) LineKnob{name, lo, hi, [](LineDrawingParams& q) -> double& { return q.member; }}
const std::vector<LineKnob>& lineKnobs() {
    // What is drawn. The ink map's values (ink_blur, ink_dark, ink_line) and
    // the hatch joins' reach are not searched: they decide which joins count
    // as blank paper (the no-lift rule), not what is drawn.
    static const std::vector<LineKnob> k = {
        LINE_KNOB("sigma", sigma, 0.5, 3.0),         LINE_KNOB("k_ratio", kRatio, 1.2, 3.0),      LINE_KNOB("p", p, 5, 60),
        LINE_KNOB("eps", eps, 0.3, 1.0),             LINE_KNOB("phi", phi, 2, 30),                LINE_KNOB("edge", edge, 0.1, 0.95),
        LINE_KNOB("speck", speck, 0, 3),             LINE_KNOB("spur", spur, 0, 15),              LINE_KNOB("simplify", simplify, 0.1, 1.0),
        LINE_KNOB("min_len", minLen, 0, 4),          LINE_KNOB("level0", levels[0], 0.1, 0.6),    LINE_KNOB("level1", levels[1], 0.3, 0.9),
        LINE_KNOB("angle", angle, 0, 90),            LINE_KNOB("angle_step", angleStep, 30, 90),  LINE_KNOB("spacing", spacing, 2.0, 6.0),
        LINE_KNOB("tone_blur", toneBlur, 0.5, 3.0),  LINE_KNOB("island", island, 0.5, 5.0),       LINE_KNOB("min_run", minRun, 0.3, 4.0),
    };
    return k;
}
#undef LINE_KNOB

const LineKnob* findLineKnob(const std::string& key) {
    for (const LineKnob& k : lineKnobs())
        if (key == k.key) return &k;
    return nullptr;
}

bool lineParamsValid(LineDrawingParams q) { return q.levels[0] < q.levels[1]; }

std::string describeLine(LineDrawingParams a) {
    LineDrawingParams base;
    std::string out;
    char buf[64];
    for (const LineKnob& k : lineKnobs())
        if (std::fabs(k.at(a) - k.at(base)) > 1e-9) {
            snprintf(buf, sizeof(buf), "%s%s=%g", out.empty() ? "" : " ", k.key, k.at(a));
            out += buf;
        }
    return out;
}

// key=value: a conversion parameter (paramTable() key) or one of the line
// drawing's values (lineKnobs()).
bool setValue(const std::string& kv, ConversionSettings& s, LineDrawingParams& line, bool& lineChanged) {
    const size_t eq = kv.find('=');
    if (eq == std::string::npos) return false;
    const std::string key = kv.substr(0, eq);
    const double v = atof(kv.c_str() + eq + 1);
    if (const ParamInfo* p = findParam(key)) {
        s.set(p->id, static_cast<int>(std::lround(v)));
        return true;
    }
    if (const LineKnob* k = findLineKnob(key)) {
        k->at(line) = v;
        lineChanged = true;
        return true;
    }
    return false;
}

// One column of a comparison: "source" (the picture), "blank", or
// "<look>[:key=value,...]" (the look at its start choices, values changed).
struct Spec {
    std::string text;
    bool source = false, blank = false;
    ConversionSettings settings;
    LineDrawingParams line;
    bool lineSet = false;
};

bool parseSpec(const std::string& text, Spec& out, std::string& error) {
    out = Spec();
    out.text = text;
    if (text == "source") return out.source = true;
    if (text == "blank") return out.blank = true;
    const size_t colon = text.find(':');
    const std::string key = text.substr(0, colon);
    const int li = lookIndex(key.c_str());
    if (li < 0) {
        error = "unknown look " + key;
        return false;
    }
    out.settings = startSettings(looks()[static_cast<size_t>(li)]);
    for (size_t at = colon == std::string::npos ? text.size() : colon + 1; at < text.size();) {
        size_t c = text.find(',', at);
        if (c == std::string::npos) c = text.size();
        if (!setValue(text.substr(at, c - at), out.settings, out.line, out.lineSet)) {
            error = "unknown value " + text.substr(at, c - at);
            return false;
        }
        at = c + 1;
    }
    return true;
}

// Tiles of the inner area (each resampled to tw x th; nullptr: left empty),
// cols across, on the toy's grey.
void saveGrid(const std::vector<const Plane*>& tiles, int cols, int tw, int th, const std::string& path) {
    const int gap = 8, rows = (static_cast<int>(tiles.size()) + cols - 1) / cols;
    GrayImage g;
    g.create(cols * tw + (cols + 1) * gap, rows * th + (rows + 1) * gap);
    memset(g.data(), 255, g.size());
    for (size_t i = 0; i < tiles.size(); i++) {
        const int ox = gap + static_cast<int>(i % cols) * (tw + gap), oy = gap + static_cast<int>(i / cols) * (th + gap);
        const Plane t = tiles[i] && !tiles[i]->v.empty() ? resample(*tiles[i], tw, th) : Plane();
        for (int y = 0; y < th; y++)
            for (int x = 0; x < tw; x++) {
                const float v = t.v.empty() ? 0.f : t.at(x, y);
                g.at(ox + x, oy + y) = t.v.empty() ? 240 : static_cast<uint8_t>(clampT(static_cast<int>(205 - 165 * v + 0.5), 0, 255));
            }
    }
    const std::string png = encodePng(g);
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return;
    fwrite(png.data(), 1, png.size(), f);
    fclose(f);
}

const LineTier* tierByNumber(int n) {
    for (const LineTier& t : lineTiers())
        if (t.number == n) return &t;
    return nullptr;
}

// Candidate values of a line drawing value: across its range in round 1,
// then closer and closer around the current value.
std::vector<double> lineCandidates(const LineKnob& k, double current, int round) {
    std::vector<double> v;
    const double span = k.hi - k.lo;
    if (round <= 1)
        for (int i = 0; i <= 6; i++) v.push_back(k.lo + span * i / 6);
    const double width = span / std::pow(2.0, round + 1);
    for (int i = -3; i <= 3; i++) v.push_back(clampT(current + width * i / 3, k.lo, k.hi));
    std::sort(v.begin(), v.end());
    std::vector<double> out;
    for (double x : v)
        if (out.empty() || std::fabs(x - out.back()) > 1e-6 * std::max(1.0, span)) out.push_back(x);
    return out;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: sot-art-lab baseline|tune|sheet ... [--out DIR] [--pictures A,B] [--looks a,b] [--line UNITS]\n");
        return 2;
    }
    const std::string cmd = argv[1];
    gOut = argStr(argc, argv, "--out", gOut);
    gLineUnits = atof(argStr(argc, argv, "--line", "1.6").c_str());
    gIds = argList(argc, argv, "--ids");
    gFrom = argStr(argc, argv, cmd == "analyze" ? "--bundle" : "--pictures-from", "");
    gRefs = argStr(argc, argv, "--refs", "");
    gObjective = argStr(argc, argv, "--objective", cmd == "tune-lines" ? "accuracy" : "balanced");
    if (cmd != "score-lines") gThreads = static_cast<unsigned>(argInt(argc, argv, "--threads", 0));
    gPenalty = atof(argStr(argc, argv, "--penalty", "20").c_str());
    if (cmd == "analyze") {
        // id, look, ok, score, ssim, tone, edges, minutes, movements: every look at its start choices
        if (gFrom.empty() || gIds.empty()) {
            fprintf(stderr, "analyze needs --bundle DIR and --ids a,b,...\n");
            return 2;
        }
        const std::vector<Picture> pics = pictures({});
        if (pics.size() != gIds.size()) return 1;
        // Every look; Lines is the line drawing made on the device (these are the
        // stored pictures, without their SVG), at the tier of the embedded limits'
        // work memory (24 KiB: Tier 3). The gallery builder puts a picture's own
        // SVG drawing first where it has one.
        const std::vector<Look>& all = looks();
        const std::string renders = argStr(argc, argv, "--renders", "");
        if (!renders.empty()) makeHostDirs(renders);
        std::vector<Result> rs(pics.size() * all.size());
        parallelFor(rs.size(), [&](size_t i) {
            rs[i] = evaluate(pics[i / all.size()], startSettings(all[i % all.size()]), !renders.empty());
            if (!renders.empty() && rs[i].ok) {
                savePlane(rs[i].drawnHi, renders + "/" + pics[i / all.size()].name + "-" + all[i % all.size()].key + ".png");
                rs[i].drawn = rs[i].drawnHi = Plane();
            }
        });
        printf("id\tlook\tok\tscore\tssim\ttone\tedges\tstructure\tminutes\tmovements\tprecision\trecall\tchamfer_mm\tlength_m\terror\n");
        for (size_t i = 0; i < rs.size(); i++) {
            const Result& r = rs[i];
            printf("%s\t%s\t%d\t%.2f\t%.4f\t%.4f\t%.4f\t%.4f\t%.2f\t%zu\t%.4f\t%.4f\t%.3f\t%.2f\t%s\n", pics[i / all.size()].name.c_str(),
                   all[i % all.size()].key, r.ok ? 1 : 0, r.score, r.ssim, r.tone, r.edges, r.structure, r.minutes, r.points, r.precision, r.recall,
                   r.chamferMm, r.lengthM, r.error.c_str());
        }
        return 0;
    }
    if (cmd == "score-lines") {
        const std::string jobsPath = argStr(argc, argv, "--jobs", "");
        std::string jobsText;
        if (jobsPath.empty() || !readHostFile(jobsPath, jobsText)) {
            fprintf(stderr, "score-lines needs --jobs FILE (<stored picture> TAB <original> per line)\n");
            return 2;
        }
        gThreads = static_cast<unsigned>(argInt(argc, argv, "--threads", 0));
        const std::string pathsDir = argStr(argc, argv, "--paths", "");
        if (!pathsDir.empty()) makeHostDirs(pathsDir);
        bool exactRef = false;
        for (int a = 2; a < argc; a++) exactRef = exactRef || std::string(argv[a]) == "--exact-reference";
        // --set key=value,...: the line drawing's values (lineKnobs()) in place of the device's
        LineDrawingParams lineValues;
        ConversionSettings ignored;
        bool lineSet = false;
        for (const std::string& kv : argList(argc, argv, "--set"))
            if (!setValue(kv, ignored, lineValues, lineSet)) fprintf(stderr, "ignored: %s\n", kv.c_str());
        std::vector<const LineTier*> tiers;
        const std::vector<std::string> want = argList(argc, argv, "--tiers");
        for (const LineTier& t : lineTiers())
            if (want.empty() || std::find(want.begin(), want.end(), std::to_string(t.number)) != want.end()) tiers.push_back(&t);
        std::vector<std::pair<std::string, std::string>> jobs;
        for (size_t at = 0; at < jobsText.size();) {
            size_t end = jobsText.find('\n', at);
            if (end == std::string::npos) end = jobsText.size();
            const std::string line = jobsText.substr(at, end - at);
            at = end + 1;
            const size_t t = line.find('\t');
            if (t != std::string::npos) jobs.emplace_back(line.substr(0, t), line.substr(t + 1));
        }
        std::vector<LinesRow> rows(jobs.size() * tiers.size());
        parallelFor(rows.size(), [&](size_t i) {
            const auto& j = jobs[i / tiers.size()];
            rows[i] = evaluateLines(j.first, j.second, *tiers[i % tiers.size()], pathsDir, exactRef, lineSet ? &lineValues : nullptr);
        });
        printf("name\ttier\tK\tok\taccuracy\tscore\tprecision\trecall\tchamfer_mm\ttone\tstructure\tminutes\tmovements\tlength_m\tstrokes"
               "\tframe_ms\tlines_ms\troute_ms\tplan_ms\ttotal_ms\ttiles\tparts\tjoins\tretraced\troute_paper_cm\tnote\terror\n");
        for (const LinesRow& w : rows) {
            const Result& r = w.r;
            printf("%s\t%d\t%.4f\t%d\t%.2f\t%.2f\t%.4f\t%.4f\t%.3f\t%.4f\t%.4f\t%.2f\t%zu\t%.2f\t%zu\t%.1f\t%.1f\t%.1f\t%.1f\t%.1f\t%zu\t%zu\t%zu\t%zu\t%.1f\t%s\t%s\n",
                   w.name.c_str(), w.tier, w.K, r.ok ? 1 : 0, w.accuracy, r.score, r.precision, r.recall, r.chamferMm, r.tone, r.structure, r.minutes,
                   r.points, r.lengthM, r.strokes, w.frameMs, w.linesMs, w.routeMs, w.planMs, w.totalMs, w.route.tiles, w.route.parts, w.route.joins,
                   w.route.retraced, w.K > 0 ? w.route.paper / w.K * 0.0256 : 0.0, w.note.c_str(), r.error.c_str());
        }
        return 0;
    }
    if (cmd == "export-samples") {
        // The bundled samples as the device stores them (160 px wide) and as
        // rendered (240 x 172), for the benchmark and score-lines.
        makeHostDirs(gOut);
        const ResourceLimits dev = ResourceLimits::embedded();
        for (const auto& sample : sampleArtworks()) {
            GrayImage original, stored;
            original.create(240, 172);
            sample.render(original);
            if (!fitWithin(original, dev.maxNormalizedDim, stored).ok()) return 1;
            for (const auto& out : {std::make_pair(std::string(".png"), &stored), std::make_pair(std::string(".original.png"), &original)}) {
                const std::string png = encodePng(*out.second);
                FILE* f = fopen((gOut + "/" + sample.name + out.first).c_str(), "wb");
                if (!f) return 1;
                fwrite(png.data(), 1, png.size(), f);
                fclose(f);
            }
        }
        return 0;
    }
    if (cmd == "score-svg") {
        const std::string jobsPath = argStr(argc, argv, "--jobs", "");
        std::string jobsText;
        if (jobsPath.empty() || !readHostFile(jobsPath, jobsText)) {
            fprintf(stderr, "score-svg needs --jobs FILE (<svg> TAB <original> [TAB <png>] per line)\n");
            return 2;
        }
        std::vector<std::vector<std::string>> jobs;
        for (size_t at = 0; at < jobsText.size();) {
            size_t end = jobsText.find('\n', at);
            if (end == std::string::npos) end = jobsText.size();
            const std::string line = jobsText.substr(at, end - at);
            at = end + 1;
            if (line.empty()) continue;
            std::vector<std::string> f;
            for (size_t p = 0;;) {
                const size_t t = line.find('\t', p);
                f.push_back(line.substr(p, t == std::string::npos ? std::string::npos : t - p));
                if (t == std::string::npos) break;
                p = t + 1;
            }
            if (f.size() >= 2) jobs.push_back(f);
        }
        std::vector<Result> rs(jobs.size());
        parallelFor(rs.size(), [&](size_t i) {
            const bool png = jobs[i].size() >= 3 && !jobs[i][2].empty();
            rs[i] = evaluateSvg(jobs[i][0], jobs[i][1], png);
            if (png && rs[i].ok) savePlane(rs[i].drawnHi, jobs[i][2]);
            rs[i].drawn = rs[i].drawnHi = Plane();
        });
        printf("svg\tok\tscore\tssim\ttone\tedges\tstructure\tprecision\trecall\tchamfer_mm\tminutes\tmovements\tlength_m\tstrokes\terror\n");
        for (size_t i = 0; i < rs.size(); i++) {
            const Result& r = rs[i];
            printf("%s\t%d\t%.2f\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%.3f\t%.2f\t%zu\t%.2f\t%zu\t%s\n", jobs[i][0].c_str(), r.ok ? 1 : 0, r.score, r.ssim,
                   r.tone, r.edges, r.structure, r.precision, r.recall, r.chamferMm, r.minutes, r.points, r.lengthM, r.strokes, r.error.c_str());
        }
        return 0;
    }
    makeHostDirs(gOut);
    const std::vector<Picture> pics = pictures(argList(argc, argv, "--pictures"));
    const std::vector<std::string> onlyLooks = argList(argc, argv, "--looks");
    // The pictures here are raster; the "lines" look (an SVG's own lines,
    // measured by score-svg, or the line drawing) is not tuned here.
    auto wanted = [&](const Look& l) {
        return !l.ownSvg && (onlyLooks.empty() || std::find(onlyLooks.begin(), onlyLooks.end(), l.key) != onlyLooks.end());
    };
    printHeader(stdout);

    if (cmd == "baseline" || cmd == "sheet") {
        // sheet: one look with explicit values, e.g. sheet photo contrast=20 raster_spacing=2
        std::map<std::string, std::vector<std::pair<std::string, Result>>> perPicture;
        for (const Look& look : looks()) {
            if (!wanted(look)) continue;
            ConversionSettings s = startSettings(look);
            if (cmd == "sheet") {
                for (int i = 2; i < argc; i++) {
                    const char* eq = strchr(argv[i], '=');
                    if (!eq || argv[i][0] == '-') continue;
                    const ParamInfo* p = findParam(std::string(static_cast<const char*>(argv[i]), eq));
                    if (p) s.set(p->id, atoi(eq + 1));
                }
            }
            const std::vector<Result> rs = runAll(pics, s, true);
            for (size_t i = 0; i < pics.size(); i++) {
                Mean one = meanOf({rs[i]});
                printRow(stdout, look.key, pics[i].name, one);
                perPicture[pics[i].name].push_back({look.key, rs[i]});
            }
            printRow(stdout, look.key, "MEAN", meanOf(rs));
            fflush(stdout);
        }
        for (const auto& pic : pics) saveSheet(pic, perPicture[pic.name], gOut + "/" + pic.name + ".png");
        return 0;
    }

    // Start values for tune (key=value after the command, as for sheet) and
    // the caps relative to the start: --cap-factor F (drawing minutes),
    // --ms-factor F (conversion time on this computer).
    auto startOverrides = [&](ConversionSettings& s0, LineDrawingParams& l0) {
        bool lineChanged = false;
        for (int i = 2; i < argc; i++)
            if (argv[i][0] != '-' && strchr(argv[i], '=') && (i == 2 || argv[i - 1][0] != '-' || !strcmp(argv[i - 1], "--")))
                if (!setValue(argv[i], s0, l0, lineChanged)) fprintf(stderr, "ignored: %s\n", argv[i]);
    };
    const double capFactor = atof(argStr(argc, argv, "--cap-factor", "0").c_str());
    const double msFactor = atof(argStr(argc, argv, "--ms-factor", "0").c_str());

    if (cmd == "tune") {
        // Coordinate search per look: every tunable parameter in turn over its
        // candidates (all pictures each), the best kept; rounds narrow the
        // candidates around the current values; stops when a round finds nothing.
        const int rounds = argInt(argc, argv, "--rounds", 3);
        double cap = atof(argStr(argc, argv, "--cap", "30").c_str());
        FILE* log = fopen((gOut + "/tune.txt").c_str(), "w");
        for (const Look& look : looks()) {
            if (!wanted(look)) continue;
            const ConversionSettings preset = startSettings(look);
            ConversionSettings best = preset;
            LineDrawingParams unused;
            startOverrides(best, unused);
            Mean bestMean = meanOf(runAll(pics, best, false));
            if (capFactor > 0) cap = capFactor * bestMean.minutes;
            if (msFactor > 0) gCapMs = msFactor * bestMean.hostMs;
            double bestObj = objective(bestMean, cap);
            printRow(stdout, look.key, "start", bestMean);
            if (log) printRow(log, look.key, "start", bestMean);
            // --skip a,b: parameters kept at their start values (e.g. the tone curve)
            const std::vector<std::string> skip = argList(argc, argv, "--skip");
            std::vector<Param> params;
            for (Param id : tunable(preset))
                if (std::find(skip.begin(), skip.end(), paramTable()[static_cast<int>(id)].key) == skip.end()) params.push_back(id);
            for (int round = 1; round <= rounds; round++) {
                bool improved = false;
                for (Param id : params) {
                    const std::vector<int> vals = candidates(id, best.get(id), round);
                    std::vector<ConversionSettings> trial(vals.size(), best);
                    for (size_t k = 0; k < vals.size(); k++) trial[k].set(id, vals[k]);
                    // every (candidate, picture) pair in parallel
                    std::vector<Result> rs(vals.size() * pics.size());
                    parallelFor(rs.size(), [&](size_t i) { rs[i] = evaluate(pics[i % pics.size()], trial[i / pics.size()], false); });
                    for (size_t k = 0; k < vals.size(); k++) {
                        const Mean m = meanOf(std::vector<Result>(rs.begin() + static_cast<long>(k * pics.size()), rs.begin() + static_cast<long>((k + 1) * pics.size())));
                        const double o = objective(m, cap);
                        if (o > bestObj + 0.05) {
                            bestObj = o;
                            bestMean = m;
                            best = trial[k];
                            improved = true;
                        }
                    }
                }
                const std::string label = "round " + std::to_string(round);
                printRow(stdout, look.key, label, bestMean);
                printf("    %s\n", describe(best, preset).c_str());
                if (log) {
                    printRow(log, look.key, label, bestMean);
                    fprintf(log, "    %s\n", describe(best, preset).c_str());
                }
                fflush(stdout);
                if (!improved) break;
            }
            printf("best %s: %s\n", look.key, describe(best, preset).c_str());
            if (log) fprintf(log, "best %s: %s\n", look.key, describe(best, preset).c_str());
            // Sheets of the result.
            const std::vector<Result> rs = runAll(pics, best, true);
            for (size_t i = 0; i < pics.size(); i++) {
                printRow(stdout, look.key, "  " + pics[i].name, meanOf({rs[i]}));
                if (log) printRow(log, look.key, "  " + pics[i].name, meanOf({rs[i]}));
                savePlane(rs[i].drawn, gOut + "/" + std::string(look.key) + "-" + pics[i].name + ".png");
            }
            if (log) fflush(log);
        }
        if (log) fclose(log);
        return 0;
    }

    if (cmd == "tune-lines") {
        // The same search for the Lines look's line drawing (the device's,
        // for pictures without their own SVG): its values (lineKnobs(), or
        // --knobs a,b) at one tier (--tier N, default 1), the objective the
        // line drawing's accuracy (score-lines).
        const int rounds = argInt(argc, argv, "--rounds", 3);
        const LineTier* tier = tierByNumber(argInt(argc, argv, "--tier", 1));
        const int li = lookIndex("lines");
        if (!tier || li < 0) {
            fprintf(stderr, "no such tier\n");
            return 2;
        }
        const ConversionSettings s = startSettings(looks()[static_cast<size_t>(li)]);
        std::vector<const LineKnob*> knobs;
        const std::vector<std::string> onlyKnobs = argList(argc, argv, "--knobs");
        for (const LineKnob& k : lineKnobs())
            if (onlyKnobs.empty() || std::find(onlyKnobs.begin(), onlyKnobs.end(), k.key) != onlyKnobs.end()) knobs.push_back(&k);
        auto runLines = [&](const std::vector<LineDrawingParams>& trial) {
            std::vector<Result> rs(trial.size() * pics.size());
            parallelFor(rs.size(), [&](size_t i) {
                rs[i] = evaluate(pics[i % pics.size()], s, false, &trial[i / pics.size()], tier->needs);
                if (rs[i].ok && rs[i].lineTier != tier->number) {
                    rs[i].ok = false;
                    rs[i].error = "drawn at tier " + std::to_string(rs[i].lineTier);
                }
            });
            return rs;
        };
        FILE* log = fopen((gOut + "/tune-lines.txt").c_str(), "w");
        LineDrawingParams best;
        ConversionSettings unused;
        startOverrides(unused, best);
        Mean bestMean = meanOf(runLines({best}));
        double cap = atof(argStr(argc, argv, "--cap", "60").c_str());
        if (capFactor > 0) cap = capFactor * bestMean.minutes;
        if (msFactor > 0) gCapMs = msFactor * bestMean.hostMs;
        double bestObj = objective(bestMean, cap);
        printRow(stdout, "lines", "start", bestMean);
        if (log) printRow(log, "lines", "start", bestMean);
        for (int round = 1; round <= rounds; round++) {
            bool improved = false;
            for (const LineKnob* k : knobs) {
                std::vector<LineDrawingParams> trial;
                for (double v : lineCandidates(*k, k->at(best), round)) {
                    LineDrawingParams q = best;
                    k->at(q) = v;
                    if (lineParamsValid(q)) trial.push_back(q);
                }
                const std::vector<Result> rs = runLines(trial);
                for (size_t t = 0; t < trial.size(); t++) {
                    const Mean m = meanOf(std::vector<Result>(rs.begin() + static_cast<long>(t * pics.size()), rs.begin() + static_cast<long>((t + 1) * pics.size())));
                    const double o = objective(m, cap);
                    if (o > bestObj + 0.05) {
                        bestObj = o;
                        bestMean = m;
                        best = trial[t];
                        improved = true;
                    }
                }
            }
            const std::string label = "round " + std::to_string(round);
            printRow(stdout, "lines", label, bestMean);
            printf("    %s\n", describeLine(best).c_str());
            if (log) {
                printRow(log, "lines", label, bestMean);
                fprintf(log, "    %s\n", describeLine(best).c_str());
            }
            fflush(stdout);
            if (!improved) break;
        }
        printf("best lines: %s\n", describeLine(best).c_str());
        if (log) fprintf(log, "best lines: %s\n", describeLine(best).c_str());
        const std::vector<Result> rs = runLines({best});
        for (size_t i = 0; i < pics.size(); i++) {
            printRow(stdout, "lines", "  " + pics[i].name, meanOf({rs[i]}));
            if (log) printRow(log, "lines", "  " + pics[i].name, meanOf({rs[i]}));
        }
        if (log) fclose(log);
        return 0;
    }

    if (cmd == "compare") {
        // Before and after: one picture per PNG, the columns given by --col SPEC
        // (repeated; see parseSpec), --cols across; scores.tsv beside them.
        std::vector<Spec> specs;
        for (int i = 2; i + 1 < argc; i++)
            if (!strcmp(argv[i], "--col")) {
                Spec sp;
                std::string error;
                if (!parseSpec(argv[i + 1], sp, error)) {
                    fprintf(stderr, "%s\n", error.c_str());
                    return 2;
                }
                specs.push_back(sp);
            }
        const int cols = std::max(1, argInt(argc, argv, "--cols", static_cast<int>(specs.size())));
        const LineTier* tier = tierByNumber(argInt(argc, argv, "--tier", 0));
        std::vector<Result> rs(pics.size() * specs.size());
        parallelFor(rs.size(), [&](size_t i) {
            const Spec& sp = specs[i % specs.size()];
            if (sp.source || sp.blank) return;
            const bool lines = sp.settings.algorithm() == Algorithm::LineDrawing;
            rs[i] = evaluate(pics[i / specs.size()], sp.settings, true, lines ? &sp.line : nullptr, lines && tier ? tier->needs : 0);
        });
        const int tw = kDrawW - 2 * kMargin, th = kDrawH - 2 * kMargin;
        FILE* tsv = fopen((gOut + "/scores.tsv").c_str(), "w");
        if (tsv)
            fprintf(tsv, "picture\tcolumn\tok\tscore\tbalanced\taccuracy\tstructure\ttone\tgradation\tprecision\trecall\tminutes\tmovements\thost_ms\ttier"
                         "\tblank_cm\terror\n");
        for (size_t p = 0; p < pics.size(); p++) {
            const Plane ref = reference(pics[p], ConversionSettings(), tw, th);
            std::vector<const Plane*> tiles;
            for (size_t c = 0; c < specs.size(); c++) {
                const Result& r = rs[p * specs.size() + c];
                tiles.push_back(specs[c].source ? &ref : specs[c].blank || !r.ok ? nullptr : &r.drawn);
                if (tsv && !specs[c].source && !specs[c].blank)
                    fprintf(tsv, "%s\t%s\t%d\t%.2f\t%.2f\t%.2f\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%.2f\t%zu\t%.1f\t%d\t%.2f\t%s\n", pics[p].name.c_str(),
                            specs[c].text.c_str(), r.ok ? 1 : 0, r.score, r.balanced, r.accuracy, r.structure, r.tone, r.gradation, r.precision, r.recall,
                            r.minutes, r.points, r.hostMs, r.lineTier, r.blankCm, r.error.c_str());
            }
            saveGrid(tiles, cols, tw, th, gOut + "/" + pics[p].name + ".png");
        }
        if (tsv) fclose(tsv);
        for (size_t c = 0; c < specs.size(); c++) {
            if (specs[c].source || specs[c].blank) continue;
            std::vector<Result> col;
            for (size_t p = 0; p < pics.size(); p++) col.push_back(rs[p * specs.size() + c]);
            printRow(stdout, specs[c].text.substr(0, 14), "MEAN", meanOf(col));
        }
        return 0;
    }
    fprintf(stderr, "unknown command %s\n", cmd.c_str());
    return 2;
}

// The no-lift join rule, measured (SOT-DRAW-002, SOT-IMG-007;
// REQ-CHAT-20261206-001).
//
// An Etch A Sketch cannot lift its stylus: every join between strokes is
// drawn, and a join over paper that no line covers is a stray line. This file
// measures, independently of the router, how much new line a planned drawing
// puts on blank paper:
//   * the content: the strokes the look makes before any join (the line
//     drawing's stages A-C, the style's strokes, an SVG's shapes), made again
//     here from what the pipeline returns;
//   * the path: what the pipeline plans, in drawing units;
//   * the path is walked in order; a part of it farther than R from the
//     content and from the path drawn before it is new line on blank paper.
//     R = 0.75 unit (about half the stylus line of 1.6 units) plus the
//     planner's simplification tolerance in units (a drawn stroke may stray
//     that far from its stroke).
// Blank paper is reported in three parts: the way in (before the path first
// reaches the content), along the border of the area inside the margin
// (within one unit of it, or in the margin), and inside the picture: the
// joins' stray lines, which the rule forbids where an ink path exists.
//
// SOT_JOIN_REPORT=<file> runs the whole set (the nine regression pictures in
// each look, the vector gallery's SVGs, the gallery's line drawings and its
// own line art, Lines at Tier 1 and Tier 5) and writes it as TSV; without it
// a small set runs.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "alloc_track.h"
#include "application/pipeline.h"
#include "common/util.h"
#include "configuration/settings.h"
#include "drawing/line_drawing.h"
#include "drawing/planner.h"
#include "drawing/stroke_store.h"
#include "drawing/styles.h"
#include "drawing/svg.h"
#include "fixtures.h"
#include "image/convert.h"
#include "image/decode.h"
#include "image/looks.h"
#include "platform/posix_fs.h"
#include "stack_probe.h"
#include "test.h"

using namespace sot;
using namespace sot_test;

namespace {

constexpr int kDrawW = 559, kDrawH = 388, kMargin = 20;   // the owner's machine
constexpr int kRes = 4;                                   // coverage cells per drawing unit
constexpr double kStep = 0.25;                            // sampling step along the path, units

using Poly = std::vector<std::pair<double, double>>;      // a content stroke in drawing units

// Which cells of the drawing area are within R of the content (bit 0) or of
// the path drawn so far (bit 1).
class Coverage {
public:
    Coverage(int w, int h) : w_(w * kRes + 1), h_(h * kRes + 1), c_(static_cast<size_t>(w_) * static_cast<size_t>(h_), 0) {}
    void stamp(double ax, double ay, double bx, double by, double r, uint8_t bit) {
        const int x0 = std::max(0, static_cast<int>(std::floor((std::min(ax, bx) - r) * kRes)));
        const int x1 = std::min(w_ - 1, static_cast<int>(std::ceil((std::max(ax, bx) + r) * kRes)));
        const int y0 = std::max(0, static_cast<int>(std::floor((std::min(ay, by) - r) * kRes)));
        const int y1 = std::min(h_ - 1, static_cast<int>(std::ceil((std::max(ay, by) + r) * kRes)));
        const double dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy, r2 = r * r;
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++) {
                const double px = static_cast<double>(x) / kRes, py = static_cast<double>(y) / kRes;
                const double t = l2 > 0 ? clampT(((px - ax) * dx + (py - ay) * dy) / l2, 0.0, 1.0) : 0.0;
                const double qx = ax + t * dx - px, qy = ay + t * dy - py;
                if (qx * qx + qy * qy <= r2) c_[static_cast<size_t>(y) * static_cast<size_t>(w_) + static_cast<size_t>(x)] |= bit;
            }
    }
    uint8_t at(double x, double y) const {
        const int xi = clampT(static_cast<int>(std::lround(x * kRes)), 0, w_ - 1), yi = clampT(static_cast<int>(std::lround(y * kRes)), 0, h_ - 1);
        return c_[static_cast<size_t>(yi) * static_cast<size_t>(w_) + static_cast<size_t>(xi)];
    }

private:
    int w_, h_;
    std::vector<uint8_t> c_;
};

struct JoinFigures {
    double length = 0;    // the whole path, units
    double blank = 0;     // new line on blank paper inside the picture, after the way in
    double wayIn = 0;     // blank paper before the path first reaches the content (inside the area)
    double border = 0;    // blank paper within one unit of the area's border, or in the margin
    size_t points = 0;
    double seconds = 0;   // the pipeline's estimate
    size_t heapPeak = 0;  // host heap peak of the conversion (64-bit figures)
};

JoinFigures measureJoins(const std::vector<Poly>& content, const std::vector<IPt>& path, double r) {
    Coverage cov(kDrawW, kDrawH);
    for (const Poly& s : content) {
        if (s.size() == 1) cov.stamp(s[0].first, s[0].second, s[0].first, s[0].second, r, 1);
        for (size_t i = 1; i < s.size(); i++) cov.stamp(s[i - 1].first, s[i - 1].second, s[i].first, s[i].second, r, 1);
    }
    JoinFigures f;
    f.points = path.size();
    bool reached = false;
    const double lo = kMargin + 1, hiX = kDrawW - kMargin - 1, hiY = kDrawH - kMargin - 1;
    for (size_t i = 1; i < path.size(); i++) {
        const double ax = path[i - 1].x, ay = path[i - 1].y, bx = path[i].x, by = path[i].y;
        const double len = std::hypot(bx - ax, by - ay);
        f.length += len;
        if (len <= 0) continue;
        const int n = std::max(1, static_cast<int>(std::ceil(len / kStep)));
        const double part = len / n;
        for (int k = 0; k < n; k++) {
            const double t = (k + 0.5) / n, x = ax + (bx - ax) * t, y = ay + (by - ay) * t;
            const uint8_t c = cov.at(x, y);
            if (c & 1) reached = true;
            if (c) continue;
            if (x <= lo || y <= lo || x >= hiX || y >= hiY) f.border += part;
            else if (!reached) f.wayIn += part;
            else f.blank += part;
        }
        cov.stamp(ax, ay, bx, by, r, 2);
    }
    return f;
}

// A converted drawing and its content, as the device's pipeline makes it.
struct JoinCase {
    std::string look, picture;
    Status status;
    PipelineOutput out;
    std::vector<Poly> content;
    double r = 1.25;
    JoinFigures fig;
};

PipelineInput machineInput(const GrayImage& source, const ConversionSettings& s) {
    PipelineInput in;
    in.source = &source;
    in.settings = s;
    in.drawWidth = kDrawW;
    in.drawHeight = kDrawH;
    in.margin = kMargin;
    in.limits = ResourceLimits::embedded();
    Settings machine;   // the owner's motion settings
    in.kinematics = machine.motion.kinematics(qualitySpeedFactor(s.quality()));
    return in;
}

double innerW() { return kDrawW - 2 * kMargin; }
double innerH() { return kDrawH - 2 * kMargin; }

// The planner's simplification tolerance in drawing units for a frame of workW pixels.
double toleranceUnits(const ConversionSettings& s, int workW, double K) {
    const double tenths = K > 0 && s.get(Param::Simplify) > 0 ? static_cast<double>(std::max(1L, std::lround(s.get(Param::Simplify) * K)))
                                                              : static_cast<double>(s.get(Param::Simplify));
    return tenths / 10.0 * qualityToleranceFactor(s.quality()) * innerW() / workW;
}

void addStore(const StrokeStore& store, double ox, double oy, double sx, double sy, std::vector<Poly>& out) {
    StrokeStore::Reader rd;
    if (!store.open(rd).ok()) return;
    Stroke k;
    while (rd.next(k)) {
        Poly p;
        for (const Pt& q : k) p.emplace_back(kMargin + (q.x + ox) * sx, kMargin + (q.y + oy) * sy);
        out.push_back(p);
    }
}

// Lines: the strokes of stages A-C at the tier the pipeline chose, placed as the route places them.
void linesContent(const GrayImage& source, JoinCase& c, const ConversionSettings& s) {
    ConversionSettings framing = s;
    framing.set(Param::Detail, kLineDrawingDetail);
    const ResourceLimits limits = ResourceLimits::embedded();
    const double aspect = innerW() / innerH();
    const FramePlacement place = framePlacement(source.width(), source.height(), framing, aspect, limits);
    const FrameFit fit = fitFrame(source.width(), source.height(), framing, innerW(), innerH());
    const LineTier& tier = lineTiers()[static_cast<size_t>(c.out.lineTier - 1)];
    const int workW = std::max(1, static_cast<int>(std::lround(innerW() * tier.K)));
    const int workH = std::max(1, static_cast<int>(std::lround(innerH() * tier.K)));
    const int w = clampT(static_cast<int>(std::lround(fit.w * workW / innerW())), 1, workW);
    const int h = clampT(static_cast<int>(std::lround(fit.h * workH / innerH())), 1, workH);
    const GrayImage& canvas = c.out.converted.tone;
    REQUIRE(canvas.width() == place.canvasW && canvas.height() == place.canvasH);
    StrokeStore raw;
    raw.begin(nullptr, "", 0);
    InkMap ink;
    REQUIRE_OK(lineDrawingStrokes(canvas.data() + static_cast<size_t>(place.y) * static_cast<size_t>(canvas.width()) + static_cast<size_t>(place.x),
                                  place.w, place.h, canvas.width(), w, h, tier, LineDrawingParams(), raw, ink));
    REQUIRE_OK(raw.finish());
    addStore(raw, (workW - w) / 2.0 + 0.5, (workH - h) / 2.0 + 0.5, innerW() / workW, innerH() / workH, c.content);
    c.r = 0.75 + toleranceUnits(s, workW, tier.K);
}

// Every other look: the style's strokes of the converted image.
void styleContent(JoinCase& c, const ConversionSettings& s) {
    ResourceLimits limits = ResourceLimits::embedded();
    limits.strokeMemoryBytes = static_cast<size_t>(-1);
    std::vector<StrokeSet> sets;
    REQUIRE_OK(generateStrokes(c.out.converted, s, limits, sets));
    const int workW = c.out.converted.tone.width(), workH = c.out.converted.tone.height();
    const double sx = innerW() / workW, sy = innerH() / workH;
    for (auto& set : sets) {
        if (set.generator) {
            Stroke k;
            while (set.generator(k)) {
                Poly p;
                for (const Pt& q : k) p.emplace_back(kMargin + q.x * sx, kMargin + q.y * sy);
                c.content.push_back(p);
            }
        } else if (set.store) {
            addStore(*set.store, 0, 0, sx, sy, c.content);
        } else {
            for (const Stroke& k : set.strokes) {
                Poly p;
                for (const Pt& q : k) p.emplace_back(kMargin + q.x * sx, kMargin + q.y * sy);
                c.content.push_back(p);
            }
        }
    }
    c.r = 0.75 + toleranceUnits(s, workW, 0);
}

GrayImage regressionPicture(const std::string& name) {
    std::string file;
    GrayImage full, stored;
    if (!readHostFile(std::string(SOT_SOURCE_DIR) + "/tests/image_regression/images/" + name + ".png", file)) return stored;
    if (!decodeImage(reinterpret_cast<const uint8_t*>(file.data()), file.size(), ResourceLimits::desktop(), full).ok()) return stored;
    if (!fitWithin(full, ResourceLimits::embedded().maxNormalizedDim, stored).ok()) return GrayImage();
    return stored;
}

// A picture of the gallery as the device stores it (160 pixels on the long
// side): the owner's photographs from examples/artwork, the vector pictures
// rasterized.
GrayImage galleryPicture(const std::string& id) {
    std::string file;
    GrayImage full, stored;
    if (readHostFile(std::string(SOT_SOURCE_DIR) + "/examples/artwork/" + id + ".jpeg", file)) {
        if (!decodeImage(reinterpret_cast<const uint8_t*>(file.data()), file.size(), ResourceLimits::desktop(), full).ok()) return stored;
        if (!fitWithin(full, ResourceLimits::embedded().maxNormalizedDim, stored).ok()) return GrayImage();
        return stored;
    }
    if (!readHostFile(std::string(SOT_SOURCE_DIR) + "/examples/gallery/vector/" + id + ".svg", file)) return stored;
    StringReadStream rs(file);
    if (!renderSvg(rs, ResourceLimits::embedded().maxNormalizedDim, 20000, stored).ok()) return GrayImage();
    return stored;
}

// A picture in one of the three looks; Lines at `tier` (its work memory).
// `workMemory`, when not 0, is the work memory of the other looks (the
// device's: the free heap less a reserve, at most its largest block).
JoinCase convertLook(const std::string& picture, const GrayImage& source, size_t lookIndex, int tier, size_t workMemory = 0) {
    JoinCase c;
    const Look& look = looks()[lookIndex];
    c.look = look.key;
    if (lookIndex == 0) c.look += "-t" + std::to_string(tier);
    c.picture = picture;
    int start[kLookControls];
    lookStartChoices(look, start);
    const ConversionSettings s = applyLook(look, ConversionSettings(), start, false);
    PipelineInput in = machineInput(source, s);
    if (lookIndex == 0) in.limits.workMemoryBytes = lineTiers()[static_cast<size_t>(tier - 1)].needs;
    else if (workMemory) in.limits.workMemoryBytes = workMemory;
    heapResetPeak();
    const size_t base = heapLive();
    c.status = runConversionPipeline(in, c.out);
    c.fig.heapPeak = heapPeak() - base;
    if (!c.status.ok()) return c;
    if (lookIndex == 0) linesContent(source, c, s);
    else styleContent(c, s);
    const size_t peak = c.fig.heapPeak;
    c.fig = measureJoins(c.content, c.out.path, c.r);
    c.fig.seconds = c.out.estimatedSeconds;
    c.fig.heapPeak = peak;
    return c;
}

// An SVG drawn as its own lines (an upload: the planner orders its shapes
// unless it says data-sot-order="as-written").
JoinCase convertSvg(const std::string& name, const std::string& text) {
    JoinCase c;
    c.look = "vector";
    c.picture = name;
    GrayImage stored;
    {
        StringReadStream rs(text);
        c.status = renderSvg(rs, ResourceLimits::embedded().maxNormalizedDim, 20000, stored);
        if (!c.status.ok()) return c;
    }
    int start[kLookControls];
    lookStartChoices(looks()[0], start);
    const ConversionSettings s = applyLook(looks()[0], ConversionSettings(), start, true);
    StringReadStream svg(text);
    PipelineInput in = machineInput(stored, s);
    in.vectorSource = &svg;
    heapResetPeak();
    const size_t base = heapLive();
    c.status = runConversionPipeline(in, c.out);
    const size_t peak = heapPeak() - base;
    if (!c.status.ok()) return c;
    // The shapes, mapped as the pipeline maps them into the area inside the margin.
    const double w = innerW(), h = innerH();
    double sc = 1, ox = 0, oy = 0;
    SvgReadOptions opt;
    opt.onFrame = [&](const SvgFrame& f) {
        sc = std::min(w / f.w, h / f.h);
        ox = (w - f.w * sc) / 2 - f.x * sc;
        oy = (h - f.h * sc) / 2 - f.y * sc;
        return 0.25 / sc;
    };
    opt.onStroke = [&](const Stroke& st) {
        Poly p;
        for (const Pt& q : st)
            p.emplace_back(kMargin + clampT(static_cast<double>(static_cast<float>(q.x * sc + ox)), 0.0, w),
                           kMargin + clampT(static_cast<double>(static_cast<float>(q.y * sc + oy)), 0.0, h));
        c.content.push_back(p);
        return true;
    };
    c.status = readSvgText(text, opt);
    if (!c.status.ok()) return c;
    c.r = 0.75 + toleranceUnits(s, kDrawW - 2 * kMargin, 0);
    c.fig = measureJoins(c.content, c.out.path, c.r);
    c.fig.seconds = c.out.estimatedSeconds;
    c.fig.heapPeak = peak;
    return c;
}

const char* kPictures[] = {"portrait", "landscape", "photo_detail", "logo", "line_drawing", "geometric", "high_contrast", "low_contrast", "fine_texture"};
// The vector gallery's SVGs (the planner orders their shapes). spirograph is
// left out: the device refuses it (a shape of more than maxSvgShapePoints).
const char* kVectors[] = {"cafe-wall", "cal-alignment", "cal-checker", "cal-circles", "cal-gradient", "cal-lines", "cal-resolution", "f1-jet", "mandala"};
// The owner's 24 SVG line drawings (examples/gallery/svg, tools/vectorize):
// routed beforehand and drawn as written.
const char* kGallery[] = {"ancient-tree", "bird-tessellation", "butterfly", "cat", "celtic-knot", "city-skyline", "eagle", "elephant",
                          "fern", "flower-of-life", "full-moon", "gothic-cathedral", "impossible-triangle", "lone-tree", "owl", "pagoda",
                          "pinecone", "pocket-watch", "profile", "roses", "saturn", "seashell", "spaceship", "stone-bridge"};

// The gallery's own line art (SOT-GAL-008; examples/gallery/make_line_art.py,
// REQ-CHAT-20261206-006): each is one line, written in the order it is
// drawn, that starts at the corner of the area inside the margin.
const char* kLineArt[] = {"house", "maze", "sailboat", "lighthouse", "steam-locomotive", "vintage-car", "hot-air-balloon", "biplane",
                          "eiffel-tower", "big-ben", "golden-gate-bridge", "mount-fuji", "snowflake", "christmas-tree", "jack-o-lantern", "heart"};

// Every point after the origin inside the area within the margin.
size_t outsideMargin(const std::vector<IPt>& path) {
    size_t n = 0;
    for (size_t i = 1; i < path.size(); i++)
        if (path[i].x < kMargin || path[i].y < kMargin || path[i].x > kDrawW - kMargin || path[i].y > kDrawH - kMargin) n++;
    return n;
}

void report(FILE* out, const JoinCase& c) {
    const LineRouteStats& r = c.out.route;
    if (!c.status.ok()) {
        printf("    %-12s %-14s %s\n", c.look.c_str(), c.picture.c_str(), c.status.message.c_str());
        if (out) fprintf(out, "%s\t%s\terror\t%s\n", c.look.c_str(), c.picture.c_str(), c.status.message.c_str());
        return;
    }
    printf("    %-12s %-19s path %8.0f u  blank %7.1f u (counted %7.1f u, %3u bridges)  way-in %6.1f u  border %6.1f u  %6zu pts  %6.1f min  heap %6zu B  route: %zu tiles %zu contacts %zu gaps %zu retraced\n",
           c.look.c_str(), c.picture.c_str(), c.fig.length, c.fig.blank, c.out.stats.blankLength, c.out.stats.bridges, c.fig.wayIn, c.fig.border, c.fig.points,
           c.fig.seconds / 60.0, c.fig.heapPeak, r.tiles, r.contacts, r.gaps, r.retraced);
    if (out)
        fprintf(out, "%s\t%s\t%.1f\t%.2f\t%.2f\t%.2f\t%zu\t%.2f\t%zu\t%zu\t%zu\t%zu\t%zu\t%zu\t%.2f\t%.2f\t%u\n", c.look.c_str(), c.picture.c_str(), c.fig.length,
                c.fig.blank, c.fig.wayIn, c.fig.border, c.fig.points, c.fig.seconds / 60.0, c.fig.heapPeak, r.joins, r.retraced, r.tiles, r.parts,
                r.peakBytes, c.r, c.out.stats.blankLength, c.out.stats.bridges);
}

// What the rule promises: the blank paper the path crosses inside the
// picture is the planner's own count (bridges between parts no ink
// connects), within what the ink map's cells and the simplification let a
// way over ink stray: 1 % of the path (the most measured: 0.9 %, Lines at
// Tier 5 on the line drawing). The way in (along the border) is apart.
// `cell`: the ink map's cell in working pixels when it is coarser than one
// (the planner's map takes a quarter of the work memory, inkCellFor: at the
// least work memory, 6 KB, a 160-pixel picture's map is in 2-pixel cells and
// a way over its ink strays further: 1 % of the path a pixel of cell).
void checkCounted(const JoinCase& c, int cell = 1) {
    if (!c.status.ok()) return;
    const double slack = 0.01 * cell * c.fig.length + 25;
    if (c.fig.blank > c.out.stats.blankLength + slack)
        fail(__FILE__, __LINE__, c.look + " / " + c.picture + ": " + std::to_string(c.fig.blank) + " u of blank paper, counted " +
                                     std::to_string(c.out.stats.blankLength));
}

// An unordered set planned on the owner's machine: strokes in the area
// inside the margin (frame 519 x 348, one unit a pixel), the path, its
// statistics and its blank paper as measured above (R 0.75 unit).
struct Planned {
    std::vector<IPt> path;
    PathStats stats;
    JoinFigures fig;
};
Planned planUnordered(const std::vector<Stroke>& strokes) {
    StrokeSet set;
    set.ordered = false;
    set.strokes = strokes;
    std::vector<StrokeSet> sets = {set};
    PlanOptions opt;
    opt.drawWidth = kDrawW;
    opt.drawHeight = kDrawH;
    opt.margin = kMargin;
    opt.simplifyTenths = 0;
    Planned p;
    const Status st = planPath(sets, kDrawW - 2 * kMargin, kDrawH - 2 * kMargin, opt, p.path, p.stats);
    CHECK_OK(st);
    std::vector<Poly> content;
    for (const Stroke& k : strokes) {
        Poly q;
        for (const Pt& v : k) q.emplace_back(kMargin + v.x, kMargin + v.y);
        content.push_back(q);
    }
    p.fig = measureJoins(content, p.path, 0.75);
    return p;
}

}  // namespace

// A connected drawing (a comb: a spine, teeth on it, one crossing it) has
// twelve odd ends: they are paired by going back over the teeth, and no new
// line touches blank paper; nothing is counted as crossed.
TEST(join_rule_a_connected_drawing_crosses_no_blank_paper) {
    std::vector<Stroke> comb = {{Pt(100, 200), Pt(400, 200)}, {Pt(130, 250), Pt(150, 150)}};
    for (int i = 0; i < 5; i++) comb.push_back({Pt(static_cast<float>(180 + 50 * i), 200), Pt(static_cast<float>(180 + 50 * i), static_cast<float>(120 + 15 * i))});
    const Planned p = planUnordered(comb);
    CHECK_EQ(p.stats.bridges, 0u);
    CHECK_NEAR(p.stats.blankLength, 0.0, 1e-9);
    CHECK(p.fig.blank < 1.0);                 // the path's integer units only
    CHECK(p.stats.connectorLength > 300);     // the teeth gone back over
    CHECK_EQ(outsideMargin(p.path), 0u);
}

// Parts no ink connects are joined by one bridge, counted: two outlines 100
// units apart (their stroke ends face each other: parts farther apart than
// 12 units are bridged between stroke ends and contacts, docs/
// KNOWN_LIMITATIONS.md), and a ray ending 6 units short of an outline,
// joined at the closest points.
TEST(join_rule_disconnected_parts_are_joined_by_the_shortest_counted_bridge) {
    const std::vector<Stroke> squares = {{Pt(150, 125), Pt(150, 150), Pt(100, 150), Pt(100, 100), Pt(150, 100), Pt(150, 125)},
                                         {Pt(250, 125), Pt(250, 110), Pt(300, 110), Pt(300, 140), Pt(250, 140), Pt(250, 125)}};
    Planned p = planUnordered(squares);
    CHECK_EQ(p.stats.bridges, 1u);
    CHECK_NEAR(p.stats.blankLength, 100.0, 2.0);
    CHECK(p.fig.blank <= p.stats.blankLength + 2.0);
    CHECK(p.fig.blank >= p.stats.blankLength - 4.0);
    const std::vector<Stroke> ray = {{Pt(100, 100), Pt(150, 100), Pt(150, 150), Pt(100, 150), Pt(100, 100)}, {Pt(156, 125), Pt(190, 125)}};
    p = planUnordered(ray);
    CHECK_EQ(p.stats.bridges, 1u);
    CHECK_NEAR(p.stats.blankLength, 6.0, 1.0);
    CHECK(p.fig.blank <= p.stats.blankLength + 2.0);
    CHECK_EQ(outsideMargin(p.path), 0u);
}

// The figures of record: how much new line each look's joins draw on blank
// paper, the path length and the drawing time (docs/IMAGE_PROCESSING.md
// section 8). With SOT_JOIN_REPORT the whole set, else three pictures.
TEST(join_rule_blank_paper_of_every_look_is_measured) {
    const char* file = getenv("SOT_JOIN_REPORT");
    FILE* out = file ? fopen(file, "w") : nullptr;
    if (out)
        fprintf(out, "look\tpicture\tlength_u\tblank_u\tway_in_u\tborder_u\tpoints\tminutes\theap_peak_B\tjoins\tretraced\ttiles\tparts\troute_peak_B\tradius_u\tcounted_blank_u\tbridges\n");
    const size_t pictures = out ? sizeof(kPictures) / sizeof(kPictures[0]) : 3;
    for (size_t i = 0; i < pictures; i++) {
        const GrayImage src = regressionPicture(kPictures[i]);
        REQUIRE(!src.empty());
        for (size_t look = 0; look < looks().size(); look++)
            for (int tier : {1, 5}) {
                if (look != 0 && tier != 1) continue;
                if (!out && tier != 1) continue;
                const JoinCase c = convertLook(kPictures[i], src, look, tier);
                CHECK_OK(c.status);   // every look converts under the device's limits
                report(out, c);
                CHECK_EQ(outsideMargin(c.out.path), 0u);
                checkCounted(c);
            }
    }
    const size_t vectors = out ? sizeof(kVectors) / sizeof(kVectors[0]) : 2;
    for (size_t i = 0; i < vectors; i++) {
        std::string text;
        REQUIRE(readHostFile(std::string(SOT_SOURCE_DIR) + "/examples/gallery/vector/" + kVectors[i] + ".svg", text));
        const JoinCase c = convertSvg(kVectors[i], text);
        CHECK_OK(c.status);
        report(out, c);
        CHECK_EQ(outsideMargin(c.out.path), 0u);
        checkCounted(c);
    }
    const size_t gallery = out ? sizeof(kGallery) / sizeof(kGallery[0]) : 3;
    for (size_t i = 0; i < gallery; i++) {
        std::string text;
        REQUIRE(readHostFile(std::string(SOT_SOURCE_DIR) + "/examples/gallery/svg/" + kGallery[i] + ".svg", text));
        JoinCase c = convertSvg(kGallery[i], text);
        c.look = "gallery";
        CHECK_OK(c.status);
        report(out, c);
        CHECK_EQ(outsideMargin(c.out.path), 0u);
    }
    // The gallery's own line art is checked by its own test below; the report holds its figures too.
    for (size_t i = 0; out && i < sizeof(kLineArt) / sizeof(kLineArt[0]); i++) {
        std::string text;
        REQUIRE(readHostFile(std::string(SOT_SOURCE_DIR) + "/examples/gallery/svg/" + kLineArt[i] + ".svg", text));
        JoinCase c = convertSvg(kLineArt[i], text);
        c.look = "line-art";
        report(out, c);
    }
    if (out) fclose(out);
}

// The gallery's own line art (SOT-GAL-008): what the device's pipeline makes
// of each of the sixteen pictures on the owner's machine. Each is drawn as it
// is written, so the planner joins nothing: no bridge, no blank paper counted,
// and the independent measure above finds no new line off the picture's own
// lines (the path is rounded to whole units and simplified: a few units of
// it may stray past R, 0.1 % of the path at the most). The picture's frame
// lies on the border of the area inside the margin and the line starts at
// its corner, where the stylus enters: there is no way in across the
// picture. Every point is inside the margin, and the drawing takes 10 to 25
// minutes by the pipeline's estimate, as the owner asked.
TEST(join_rule_the_gallerys_own_line_art_is_one_line_inside_the_margin_in_10_to_25_minutes) {
    for (const char* id : kLineArt) {
        std::string text;
        REQUIRE(readHostFile(std::string(SOT_SOURCE_DIR) + "/examples/gallery/svg/" + id + ".svg", text));
        JoinCase c = convertSvg(id, text);
        c.look = "line-art";
        CHECK_OK(c.status);   // under the device's limits
        report(nullptr, c);
        if (!c.status.ok()) continue;
        const std::string what = std::string(id) + ": ";
        if (outsideMargin(c.out.path) != 0) fail(__FILE__, __LINE__, what + std::to_string(outsideMargin(c.out.path)) + " points outside the margin");
        if (c.out.stats.bridges != 0 || c.out.stats.blankLength > 1e-9)
            fail(__FILE__, __LINE__, what + std::to_string(c.out.stats.bridges) + " bridges, " + std::to_string(c.out.stats.blankLength) + " u of blank paper counted");
        if (c.fig.blank > 0.001 * c.fig.length) fail(__FILE__, __LINE__, what + std::to_string(c.fig.blank) + " u of new line off the picture's lines");
        if (c.fig.wayIn > 0.5) fail(__FILE__, __LINE__, what + "a way in of " + std::to_string(c.fig.wayIn) + " u across the picture");
        const double minutes = c.fig.seconds / 60.0;
        if (minutes < 10.0 || minutes > 25.0) fail(__FILE__, __LINE__, what + std::to_string(minutes) + " minutes, not 10 to 25");
    }
}

// The pictures of the gallery the board showed in every look, as the board
// converts them when memory is short (REQ-CRASH-20261206-001). On the board
// (214c9e0) the Crosshatch look rebooted it on Pagoda and on Cat: the route
// halved a part that did not fit its memory by calling itself, a frame of
// 880 bytes a level, and with the planner's frames the conversion task's
// stack (12,288 bytes) overflowed. Celtic Knot in Crosshatch was refused
// ("cannot be joined ... in the memory free now") at idle memory. Now:
// every look converts each picture in the least work memory the device
// gives a conversion (6 KB, Application's kMinWorkMemory; Lines at its
// smallest tier), within the margin, with its blank paper counted; and the
// stack a conversion uses does not grow when memory is short (the route
// routes in more, smaller parts, one after another). The host's frames are
// not the device's (64-bit, another compiler): the bound below is the host's
// figure with room, and the device's own figure is printed by the firmware
// after each conversion ("sot-process: stack never used").
TEST(join_rule_gallery_pictures_convert_in_every_look_in_little_memory_on_a_bounded_stack) {
    const char* ids[] = {"pagoda", "cat", "celtic-knot", "f1-jet"};
    // Host Debug and Release builds use 11.7-12.1 KB; before the fix 13.9 KB
    // at 24 KB of work memory and 16.9 KB at 13 KB.
    const size_t kHostStackBound = 13 * 1024;
    const size_t kMemories[] = {24 * 1024, 13 * 1024, 6 * 1024};
    for (const char* id : ids) {
        const GrayImage src = galleryPicture(id);
        REQUIRE(!src.empty());
        for (size_t look = 0; look < looks().size(); look++) {
            size_t first = 0;
            for (size_t m = 0; m < sizeof(kMemories) / sizeof(kMemories[0]); m++) {
                const int tier = m == 0 ? 1 : 5;   // Lines: its largest and its smallest tier
                if (look == 0 && m == 1) continue;
                JoinCase c;
                const auto t0 = std::chrono::steady_clock::now();
                const size_t stack = runOnProbedStack([&] { c = convertLook(id, src, look, tier, kMemories[m]); });
                const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
                printf("    %-12s %-10s %s %6zu B: %s, %.2f s, stack %zu B, %zu points, blank %.0f u (counted %.0f u, %u bridges), length %.0f u\n", id,
                       looks()[look].key, look == 0 ? "tier" : "work", look == 0 ? static_cast<size_t>(tier) : kMemories[m],
                       c.status.ok() ? "ok" : c.status.message.c_str(), sec, stack, c.out.path.size(), c.fig.blank, c.out.stats.blankLength,
                       c.out.stats.bridges, c.fig.length);
                CHECK_OK(c.status);
                if (!c.status.ok()) continue;
                CHECK_EQ(outsideMargin(c.out.path), 0u);
                checkCounted(c, look != 0 && kMemories[m] < 8 * 1024 ? 2 : 1);
#if !defined(__SANITIZE_ADDRESS__)
                CHECK(stack > 0);
                CHECK(stack <= kHostStackBound);
#endif
                if (m == 0) first = stack;
                else CHECK(stack <= first + 512);   // no deeper when the route splits more
            }
        }
    }
}

// The planner's refusal to join lines in the memory free now is recognised as
// such, and nothing else is: its text proposes a lower detail, which a
// picture's own SVG lines do not have, so the application says something else
// for them (REQ-CHAT-20261206-014, ADR-000229).
TEST(join_rule_a_refusal_for_want_of_memory_is_told_from_a_drawing_that_is_too_large) {
    // Two separate squares: joining them needs the route, and the route needs memory.
    const auto squares = [] {
        StrokeSet set;
        set.strokes.push_back({{20, 20}, {60, 20}, {60, 60}, {20, 60}, {20, 20}});
        set.strokes.push_back({{90, 30}, {130, 30}, {130, 70}, {90, 70}, {90, 30}});
        return std::vector<StrokeSet>{set};
    };
    PlanOptions opt;
    std::vector<IPt> path;
    PathStats stats;

    std::vector<StrokeSet> sets = squares();
    REQUIRE_OK(planPath(sets, 160, 114, opt, path, stats));
    CHECK(!isNoRoomToJoin(Status::Ok()));

    opt.routeMemoryBytes = 8;   // no route fits in that
    sets = squares();
    path.clear();
    const Status noRoom = planPath(sets, 160, 114, opt, path, stats);
    CHECK_CODE(noRoom, ErrorCode::TooLarge);
    CHECK(isNoRoomToJoin(noRoom));
    CHECK(noRoom.message.find("cannot be joined without crossing blank paper") != std::string::npos);

    opt.routeMemoryBytes = static_cast<size_t>(-1);
    opt.maxPoints = 3;          // the other TooLarge: more points than the limit
    sets = squares();
    path.clear();
    const Status tooMany = planPath(sets, 160, 114, opt, path, stats);
    CHECK_CODE(tooMany, ErrorCode::TooLarge);
    CHECK(!isNoRoomToJoin(tooMany));
}

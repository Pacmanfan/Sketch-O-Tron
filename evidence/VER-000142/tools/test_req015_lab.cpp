// REQ-CHAT-20261206-015, investigation only (never part of the sources): what
// of a conversion's result depends on the working memory. Runs only with
// SOT_REQ015=1; prints, checks nothing.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "application/app.h"
#include "application/pipeline.h"
#include "common/util.h"
#include "configuration/settings.h"
#include "drawing/line_drawing.h"
#include "drawing/planner.h"
#include "drawing/stroke_store.h"
#include "drawing/styles.h"
#include "image/decode.h"
#include "image/looks.h"
#include "fixtures.h"
#include "platform/posix_fs.h"
#include "test.h"

using namespace sot;
using namespace sot_test;

namespace {
const int kW = 559, kH = 388, kM = 20;   // the owner's machine, as tests/unit/test_join_rule.cpp
const size_t kUnlimited = static_cast<size_t>(-1);

struct Picture {
    std::string name;
    GrayImage image;
};

std::vector<Picture> pictures() {
    std::vector<Picture> v;
    v.push_back({"photo", photoImage(160, 115)});
    for (const auto& art : sampleArtworks()) {
        GrayImage big, src;
        big.create(240, 172, 255);
        art.render(big);
        (void)resizeImage(big, 160, 115, src);
        v.push_back({art.name, src});
        if (v.size() >= 3) break;
    }
    for (const char* name : {"portrait", "line_drawing", "photo_detail"}) {
        std::string file;
        if (!readHostFile(std::string(SOT_SOURCE_DIR) + "/tests/image_regression/images/" + name + ".png", file)) continue;
        GrayImage full, stored;
        if (!decodeImage(reinterpret_cast<const uint8_t*>(file.data()), file.size(), ResourceLimits::desktop(), full).ok()) continue;
        if (!fitWithin(full, 160, stored).ok()) continue;
        v.push_back({name, stored});
    }
    return v;
}

struct Combo {
    std::string name;
    ConversionSettings settings;
};

std::vector<Combo> combos() {
    std::vector<Combo> v;
    for (size_t i = 0; i < looks().size(); i++) {
        int start[kLookControls];
        lookStartChoices(looks()[i], start);
        v.push_back({std::string("look:") + looks()[i].key, applyLook(looks()[i], ConversionSettings(), start, false)});
    }
    for (const auto& p : builtinProfiles()) v.push_back({std::string("profile:") + p.name, p});
    return v;
}

// 2 x 2 cells per unit: what a set of lines covers.
struct Ink {
    int w = 0, h = 0;
    std::vector<uint8_t> bits;
    void create(int width, int height) {
        w = width * 2;
        h = height * 2;
        bits.assign(static_cast<size_t>(w) * h, 0);
    }
    void line(double x0, double y0, double x1, double y1) {
        const double d = std::hypot(x1 - x0, y1 - y0);
        const int n = std::max(1, static_cast<int>(d * 4));
        for (int i = 0; i <= n; i++) {
            const int x = static_cast<int>((x0 + (x1 - x0) * i / n) * 2), y = static_cast<int>((y0 + (y1 - y0) * i / n) * 2);
            if (x >= 0 && y >= 0 && x < w && y < h) bits[static_cast<size_t>(y) * w + x] = 1;
        }
    }
    size_t count() const { return static_cast<size_t>(std::count(bits.begin(), bits.end(), 1)); }
    // cells of this not within one cell of a cell of `o`
    size_t notIn(const Ink& o) const {
        size_t n = 0;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                if (!bits[static_cast<size_t>(y) * w + x]) continue;
                bool near = false;
                for (int dy = -1; dy <= 1 && !near; dy++)
                    for (int dx = -1; dx <= 1 && !near; dx++) {
                        const int xx = x + dx, yy = y + dy;
                        if (xx >= 0 && yy >= 0 && xx < o.w && yy < o.h && o.bits[static_cast<size_t>(yy) * o.w + xx]) near = true;
                    }
                if (!near) n++;
            }
        return n;
    }
};

struct StrokeFacts {
    bool ok = false;
    size_t sets = 0, strokes = 0, points = 0;
    double length = 0;
    uint32_t strokesCrc = 0;   // the strokes as a set: direction and order taken out
    uint32_t pointsCrc = 0;    // the points as a set
    Ink ink;
    std::string error;
};

StrokeFacts strokeFacts(const GrayImage& source, const ConversionSettings& s, size_t work, uint32_t* convertedCrc, size_t* dots, std::string* note) {
    StrokeFacts f;
    ResourceLimits limits = ResourceLimits::embedded();
    limits.workMemoryBytes = work;
    limits.strokeMemoryBytes = kUnlimited;   // the strokes in memory: only what the working memory decides is looked at
    const double aspect = static_cast<double>(kW - 2 * kM) / (kH - 2 * kM);
    GrayImage working;
    Status st = prepareWorkingImage(source, s, aspect, limits, working);
    if (!st.ok()) { f.error = st.message; return f; }
    Converted c;
    st = convertImage(working, s, limits, c);
    if (!st.ok()) { f.error = st.message; return f; }
    uint32_t crc = crc32(c.tone.data(), c.tone.size());
    if (c.hasMask()) crc = crc32(c.mask.data(), c.mask.size(), crc);
    if (!c.dots.empty()) crc = crc32(c.dots.data(), c.dots.size() * sizeof(c.dots[0]), crc);
    *convertedCrc = crc;
    *dots = c.dots.size();
    *note = c.note;
    std::vector<StrokeSet> sets;
    st = generateStrokes(c, s, limits, sets);
    if (!st.ok()) { f.error = st.message; return f; }
    f.ink.create(c.tone.width(), c.tone.height());
    std::vector<std::string> canon;
    std::vector<std::pair<float, float>> pts;
    for (auto& set : sets) {
        f.sets++;
        std::vector<Stroke> all;
        if (set.generator) {
            Stroke one;
            while (set.generator(one)) all.push_back(one);
        } else if (set.store) {
            StrokeStore::Reader r;
            if (set.store->open(r).ok()) {
                Stroke one;
                while (r.next(one)) all.push_back(one);
            }
        } else {
            all = set.strokes;
        }
        for (const Stroke& k : all) {
            f.strokes++;
            f.points += k.size();
            Stroke fwd = k, rev = k;
            std::reverse(rev.begin(), rev.end());
            const std::string a(reinterpret_cast<const char*>(fwd.data()), fwd.size() * sizeof(Pt)), b(reinterpret_cast<const char*>(rev.data()), rev.size() * sizeof(Pt));
            canon.push_back(std::min(a, b));
            for (size_t i = 0; i < k.size(); i++) {
                pts.emplace_back(k[i].x, k[i].y);
                if (i) {
                    f.length += std::hypot(k[i].x - k[i - 1].x, k[i].y - k[i - 1].y);
                    f.ink.line(k[i - 1].x, k[i - 1].y, k[i].x, k[i].y);
                }
            }
        }
    }
    std::sort(canon.begin(), canon.end());
    for (const auto& k : canon) f.strokesCrc = crc32(k.data(), k.size(), f.strokesCrc);
    std::sort(pts.begin(), pts.end());
    pts.erase(std::unique(pts.begin(), pts.end()), pts.end());
    if (!pts.empty()) f.pointsCrc = crc32(pts.data(), pts.size() * sizeof(pts[0]));
    f.ok = true;
    return f;
}

struct PathFacts {
    bool ok = false;
    std::string error, note;
    uint32_t crc = 0, convertedCrc = 0;
    PathStats stats;
    int tier = 0;
    double seconds = 0;
    Ink ink;
};

PathFacts pathFacts(const GrayImage& source, const ConversionSettings& s, size_t work) {
    PathFacts f;
    PosixFileSystem fs(scratchDir("req015"));
    (void)fs.makeDir("/tmp");
    PipelineInput in;
    in.source = &source;
    in.settings = s;
    in.drawWidth = kW;
    in.drawHeight = kH;
    in.margin = kM;
    in.limits = ResourceLimits::embedded();
    in.limits.workMemoryBytes = work;
    Settings machine;
    in.kinematics = machine.motion.kinematics(qualitySpeedFactor(s.quality()));
    in.scratchFs = &fs;
    in.scratchPrefix = "/tmp/strokes-";
    PipelineOutput out;
    const Status st = runConversionPipeline(in, out);
    if (!st.ok()) { f.error = std::string(errorCodeName(st.code)) + ": " + st.message; return f; }
    f.ok = true;
    f.note = out.converted.note;
    f.crc = crc32(out.path.data(), out.path.size() * sizeof(IPt));
    uint32_t crc = crc32(out.converted.tone.data(), out.converted.tone.size());
    if (out.converted.hasMask()) crc = crc32(out.converted.mask.data(), out.converted.mask.size(), crc);
    f.convertedCrc = crc;
    f.stats = out.stats;
    f.tier = out.lineTier;
    f.seconds = out.estimatedSeconds;
    f.ink.create(kW + 1, kH + 1);
    for (size_t i = 1; i < out.path.size(); i++) f.ink.line(out.path[i - 1].x, out.path[i - 1].y, out.path[i].x, out.path[i].y);
    return f;
}

std::string workName(size_t w) { return w == kUnlimited ? std::string("unlimited") : std::to_string(w); }
}  // namespace

TEST(req015_lab_what_the_working_memory_changes) {
    if (!getenv("SOT_REQ015")) return;
    const std::vector<size_t> works = {kUnlimited, 96000, 48000, 32000, 24576, 20000, 12000, 6144};
    const auto pics = pictures();
    const auto all = combos();
    for (const auto& pic : pics)
        for (const auto& combo : all) {
            const bool lines = combo.settings.algorithm() == Algorithm::LineDrawing;
            StrokeFacts ref;
            PathFacts pref;
            for (size_t w : works) {
                if (!lines) {
                    uint32_t cc = 0;
                    size_t dots = 0;
                    std::string note;
                    StrokeFacts f = strokeFacts(pic.image, combo.settings, w, &cc, &dots, &note);
                    if (w == kUnlimited) ref = f;
                    if (!f.ok) {
                        printf("R15 S %-12s %-28s work %9s: %s\n", pic.name.c_str(), combo.name.c_str(), workName(w).c_str(), f.error.c_str());
                    } else {
                        printf("R15 S %-12s %-28s work %9s: converted %08x dots %5zu | sets %zu strokes %5zu points %6zu length %9.2f set-crc %08x points-crc %08x "
                               "ink %6zu, not in ref %4zu, ref not in it %4zu%s%s\n",
                               pic.name.c_str(), combo.name.c_str(), workName(w).c_str(), cc, dots, f.sets, f.strokes, f.points, f.length, f.strokesCrc, f.pointsCrc,
                               f.ink.count(), ref.ok ? f.ink.notIn(ref.ink) : 0, ref.ok ? ref.ink.notIn(f.ink) : 0, note.empty() ? "" : " | note: ", note.c_str());
                    }
                }
                PathFacts a = pathFacts(pic.image, combo.settings, w), b = pathFacts(pic.image, combo.settings, w);
                if (w == kUnlimited) pref = a;
                if (!a.ok) {
                    printf("R15 P %-12s %-28s work %9s: %s\n", pic.name.c_str(), combo.name.c_str(), workName(w).c_str(), a.error.c_str());
                    continue;
                }
                printf("R15 P %-12s %-28s work %9s: twice %s | converted %08x path %08x points %6u strokes %5u length %9.1f joins %9.1f blank %7.1f bridges %3u "
                       "seconds %7.1f tier %d | ink %6zu, not in ref %5zu, ref not in it %5zu%s%s\n",
                       pic.name.c_str(), combo.name.c_str(), workName(w).c_str(), (b.ok && a.crc == b.crc && a.stats.points == b.stats.points) ? "same" : "DIFFERENT",
                       a.convertedCrc, a.crc, a.stats.points, a.stats.strokes, a.stats.length, a.stats.connectorLength, a.stats.blankLength, a.stats.bridges, a.seconds,
                       a.tier, a.ink.count(), pref.ok ? a.ink.notIn(pref.ink) : 0, pref.ok ? pref.ink.notIn(a.ink) : 0, a.note.empty() ? "" : " | note: ", a.note.c_str());
            }
        }
}

// The line drawing inside one tier: the tier's need, and more than it but less than the next finer tier's.
TEST(req015_lab_lines_inside_a_tier) {
    if (!getenv("SOT_REQ015")) return;
    const auto pics = pictures();
    int start[kLookControls];
    lookStartChoices(looks()[0], start);
    const ConversionSettings s = applyLook(looks()[0], ConversionSettings(), start, false);
    const auto& tiers = lineTiers();
    for (const auto& pic : pics)
        for (size_t t = 0; t < tiers.size(); t++) {
            const size_t lo = tiers[t].needs, hi = t == 0 ? tiers[t].needs * 4 : tiers[t - 1].needs - 1;
            for (size_t w : {lo, (lo + hi) / 2, hi}) {
                const PathFacts a = pathFacts(pic.image, s, w);
                if (!a.ok) {
                    printf("R15 L %-12s tier %zu work %7zu: %s\n", pic.name.c_str(), t + 1, w, a.error.c_str());
                    continue;
                }
                printf("R15 L %-12s tier %zu work %7zu: tier %d path %08x points %6u strokes %5u length %9.1f blank %7.1f bridges %3u%s%s\n", pic.name.c_str(),
                       t + 1, w, a.tier, a.crc, a.stats.points, a.stats.strokes, a.stats.length, a.stats.blankLength, a.stats.bridges,
                       a.note.empty() ? "" : " | note: ", a.note.c_str());
            }
        }
}

// The same Crosshatch strokes given to the route with other tile sizes, memories and ink cells: which of them
// changes the blank paper crossed.
#include "drawing/line_route.h"
TEST(req015_lab_what_makes_the_route_cross_more_blank_paper) {
    if (!getenv("SOT_REQ015")) return;
    int start[kLookControls];
    lookStartChoices(looks()[2], start);
    const ConversionSettings s = applyLook(looks()[2], ConversionSettings(), start, false);
    for (const auto& pic : pictures()) {
        ResourceLimits limits = ResourceLimits::embedded();
        limits.workMemoryBytes = kUnlimited;
        limits.strokeMemoryBytes = kUnlimited;
        GrayImage working;
        if (!prepareWorkingImage(pic.image, s, static_cast<double>(kW - 2 * kM) / (kH - 2 * kM), limits, working).ok()) continue;
        Converted c;
        if (!convertImage(working, s, limits, c).ok()) continue;
        std::vector<StrokeSet> sets;
        if (!generateStrokes(c, s, limits, sets).ok() || sets.empty() || !sets[0].store) continue;
        const int w = c.tone.width(), h = c.tone.height();
        const double perUnit = static_cast<double>(std::max(w, h)) / std::max(kW, kH);
        struct Variant {
            const char* what;
            int tileCap;
            size_t memory;
            int inkCell;
        };
        const Variant variants[] = {
            {"tiles of 1024 ends, memory unlimited, ink cell 1", 1024, kUnlimited, 1}, {"tiles of  384", 384, kUnlimited, 1},
            {"tiles of  187", 187, kUnlimited, 1},                                      {"tiles of   96", 96, kUnlimited, 1},
            {"tiles of   32", 32, kUnlimited, 1},                                       {"tiles of 1024, ink cell 2", 1024, kUnlimited, 2},
            {"tiles of 1024, ink cell 4", 1024, kUnlimited, 4},                         {"tiles of 1024, memory 24576", 1024, 24576, 1},
            {"tiles of 1024, memory 12000", 1024, 12000, 1},                            {"tiles of 1024, memory 6144", 1024, 6144, 1},
        };
        for (const Variant& v : variants) {
            LineRouteOptions ro;
            ro.frameWidth = w;
            ro.frameHeight = h;
            ro.memoryBytes = v.memory;
            ro.inkCell = v.inkCell;
            ro.tileCap = v.tileCap;
            ro.reach = 500.0 * perUnit;
            ro.gapReach = std::max(ro.gap, 12.0 * perUnit);
            InkMap ink;
            LineRouteStats st;
            size_t records = 0;
            const std::function<bool(const Stroke&)> put = [&](const Stroke&) {
                records++;
                return true;
            };
            const Status r = routeLineDrawing(*sets[0].store, ink, ro, put, &st);
            printf("R15 R %-12s %-48s: %s strokes %4zu tiles %3zu parts %3zu | blank paper %7.1f px (%7.1f units) in %3zu bridges, of them %3zu gaps; joins %3zu, "
                   "retraced %8.1f px, line %9.1f px\n",
                   pic.name.c_str(), v.what, r.ok() ? "ok" : r.message.substr(0, 30).c_str(), st.strokes, st.tiles, st.parts, st.paper, st.paper / perUnit,
                   st.bridges, st.gaps, st.joins, st.retracedLength, st.length);
        }
    }
}

// Outlines in pieces: is it the per-piece minimum length or the per-piece simplification that changes the lines?
TEST(req015_lab_why_split_outlines_differ) {
    if (!getenv("SOT_REQ015")) return;
    const ConversionSettings* lineArt = findBuiltinProfile("Line Art");
    if (!lineArt) return;
    for (const auto& pic : pictures())
        for (int variant = 0; variant < 4; variant++) {
            ConversionSettings s = *lineArt;
            if (variant & 1) s.set(Param::ContourSimplify, 0);
            if (variant & 2) s.set(Param::ContourMinLength, 2);
            StrokeFacts ref;
            for (size_t w : {kUnlimited, static_cast<size_t>(24576), static_cast<size_t>(12000), static_cast<size_t>(6144)}) {
                uint32_t cc = 0;
                size_t dots = 0;
                std::string note;
                StrokeFacts f = strokeFacts(pic.image, s, w, &cc, &dots, &note);
                if (w == kUnlimited) ref = f;
                if (!f.ok) continue;
                printf("R15 O %-12s simplify %2d min length %2d work %9s: strokes %3zu length %8.2f (%+.2f), ink not in whole %3zu, whole's ink missing %3zu\n",
                       pic.name.c_str(), s.get(Param::ContourSimplify), s.get(Param::ContourMinLength), workName(w).c_str(), f.strokes, f.length,
                       f.length - ref.length, f.ink.notIn(ref.ink), ref.ink.notIn(f.ink));
            }
        }
}

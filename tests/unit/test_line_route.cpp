// The route of the on-device line drawing (core/drawing/line_route.h;
// ADR-000215 stage D, SOT-DRAW-002): one tile of the design prototype's
// strokes (tests/unit/line_route/fixtures.txt, made by make_fixtures.py from
// evidence/VER-000090/proto.py) routed by the rule that the stylus goes back
// over ink instead of drawing over blank paper (REQ-CHAT-20261206-001: every
// stroke drawn, blank paper only on the bridges the route counts), then the
// tiled route of whole pictures: every stroke drawn, one line in the frame,
// the same result every time, memory and cancel.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <new>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "alloc_track.h"
#include "common/arena.h"
#include "common/util.h"
#include "drawing/line_drawing.h"
#include "drawing/line_route.h"
#include "drawing/stroke_store.h"
#include "fixtures.h"
#include "image/convert.h"
#include "image/decode.h"
#include "platform/posix_fs.h"
#include "test.h"

using namespace sot;
using namespace sot_test;

namespace {
struct RouteCase {
    std::string name;
    size_t first = 0, count = 0;
    int per = 1;
    bool hasEntry = false;
    Pt entry;
    std::map<std::string, size_t> stats;
    std::vector<Pt> line;
};

struct RouteFixture {
    int w = 0, h = 0, cell = 1, gw = 0, gh = 0;
    std::vector<std::string> grid;
    std::vector<Stroke> strokes;
    std::vector<RouteCase> cases;
};

RouteFixture loadFixture() {
    RouteFixture f;
    std::string text;
    if (!readHostFile(std::string(SOT_SOURCE_DIR) + "/tests/unit/line_route/fixtures.txt", text)) return f;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream ls(line);
        std::string tag;
        ls >> tag;
        if (tag == "frame") {
            ls >> f.w >> f.h >> f.cell >> f.gw >> f.gh;
            for (int y = 0; y < f.gh; y++) {
                std::getline(in, line);
                f.grid.push_back(line);
            }
        } else if (tag == "strokes") {
            size_t n;
            ls >> n;
            for (size_t i = 0; i < n; i++) {
                std::getline(in, line);
                std::istringstream ps(line);
                size_t m;
                ps >> m;
                Stroke s;
                for (size_t k = 0; k < m; k++) {
                    int x, y;
                    ps >> x >> y;
                    s.emplace_back(static_cast<float>(x) / 8.0f, static_cast<float>(y) / 8.0f);
                }
                f.strokes.push_back(s);
            }
        } else if (tag == "case") {
            RouteCase c;
            std::string ent;
            ls >> c.name >> c.first >> c.count >> c.per >> ent;
            if (ent != "-") {
                c.hasEntry = true;
                double ey;
                ls >> ey;
                c.entry = Pt(static_cast<float>(std::atof(ent.c_str())), static_cast<float>(ey));
            }
            std::getline(in, line);   // stats k=v ...
            std::istringstream ss(line.substr(6));
            std::string kv;
            while (ss >> kv) c.stats[kv.substr(0, kv.find('='))] = static_cast<size_t>(std::atol(kv.c_str() + kv.find('=') + 1));
            std::getline(in, line);   // line n
            const size_t n = static_cast<size_t>(std::atol(line.c_str() + 5));
            while (c.line.size() < n && std::getline(in, line)) {
                std::istringstream ps(line);
                double x, y;
                while (ps >> x >> y) c.line.emplace_back(static_cast<float>(x), static_cast<float>(y));
            }
            f.cases.push_back(c);
        }
    }
    return f;
}

void fixtureInk(const RouteFixture& f, InkMap& ink) {
    REQUIRE(ink.create(f.w, f.h, f.cell));
    for (int y = 0; y < f.gh; y++)
        for (int x = 0; x < f.gw; x++)
            if (f.grid[static_cast<size_t>(y)][static_cast<size_t>(x)] == '1') ink.markPixel(x * f.cell, y * f.cell);
}

// A picture of tests/image_regression/images framed into the 160 px canvas.
GrayImage regressionCanvas(const char* name) {
    std::string file;
    GrayImage full, stored, canvas;
    if (!readHostFile(std::string(SOT_SOURCE_DIR) + "/tests/image_regression/images/" + name + ".png", file)) return canvas;
    if (!decodeImage(reinterpret_cast<const uint8_t*>(file.data()), file.size(), ResourceLimits::desktop(), full).ok()) return canvas;
    if (!fitWithin(full, 160, stored).ok()) return canvas;
    ConversionSettings cs;
    if (!frameImage(stored, cs, 519.0 / 348.0, ResourceLimits::embedded(), canvas).ok()) return GrayImage();
    return canvas;
}

LineRouteOptions tierOptions(const LineTier& t) {
    LineRouteOptions o;
    o.tileCap = t.tileCap;
    o.candidates = t.candidates;
    o.reach = 500 * t.K;
    return o;
}

std::vector<Stroke> readAll(const StrokeStore& s) {
    std::vector<Stroke> out;
    StrokeStore::Reader r;
    if (!s.open(r).ok()) return out;
    Stroke k;
    while (r.next(k)) out.push_back(k);
    return out;
}

bool samePt(const Pt& a, const Pt& b) { return a.x == b.x && a.y == b.y; }

// The segments of polylines, found by position (a grid of 4 px buckets).
class SegIndex {
public:
    void add(const Pt& a, const Pt& b) {
        const size_t i = segs_.size();
        segs_.push_back(std::make_pair(a, b));
        const int x0 = static_cast<int>(std::floor(std::min(a.x, b.x) / 4)), x1 = static_cast<int>(std::floor(std::max(a.x, b.x) / 4));
        const int y0 = static_cast<int>(std::floor(std::min(a.y, b.y) / 4)), y1 = static_cast<int>(std::floor(std::max(a.y, b.y) / 4));
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++) cells_[key(x, y)].push_back(i);
    }
    void addLine(const std::vector<Pt>& l) {
        for (size_t k = 1; k < l.size(); k++) add(l[k - 1], l[k]);
    }
    // Distance from p to the nearest segment within `reach` (larger: none so near).
    double nearest(const Pt& p, double reach) const {
        double best = reach + 1;
        const int r = static_cast<int>(std::ceil(reach / 4)) + 1;
        const int cx = static_cast<int>(std::floor(p.x / 4)), cy = static_cast<int>(std::floor(p.y / 4));
        for (int y = cy - r; y <= cy + r; y++)
            for (int x = cx - r; x <= cx + r; x++) {
                auto it = cells_.find(key(x, y));
                if (it == cells_.end()) continue;
                for (size_t i : it->second) best = std::min(best, distTo(p, segs_[i].first, segs_[i].second));
            }
        return best;
    }
    // True when every point of a-b (every quarter pixel) lies within `tol` of a segment.
    bool covers(const Pt& a, const Pt& b, double tol) const {
        const int n = std::max(1, static_cast<int>(std::ceil(dist(a, b) / 0.25)));
        for (int k = 0; k <= n; k++) {
            const double t = static_cast<double>(k) / n;
            if (nearest(Pt(static_cast<float>(a.x + (b.x - a.x) * t), static_cast<float>(a.y + (b.y - a.y) * t)), tol) > tol) return false;
        }
        return true;
    }

private:
    static int64_t key(int x, int y) { return (static_cast<int64_t>(x) << 32) ^ static_cast<uint32_t>(y); }
    static double distTo(const Pt& p, const Pt& a, const Pt& b) {
        const double dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy;
        const double t = l2 > 0 ? std::max(0.0, std::min(1.0, ((p.x - a.x) * dx + (p.y - a.y) * dy) / l2)) : 0.0;
        return std::hypot(a.x + t * dx - p.x, a.y + t * dy - p.y);
    }
    std::vector<std::pair<Pt, Pt>> segs_;
    std::map<int64_t, std::vector<size_t>> cells_;
};

// Blank paper of a line: the parts (sampled every quarter pixel) farther
// than `near` from every stroke and from every part of the line drawn before.
double blankOf(const std::vector<Pt>& line, const SegIndex& strokes, double near) {
    SegIndex drawn;
    double blank = 0;
    for (size_t k = 1; k < line.size(); k++) {
        const Pt &a = line[k - 1], &b = line[k];
        const int n = std::max(1, static_cast<int>(std::ceil(dist(a, b) / 0.25)));
        for (int q = 1; q <= n; q++) {
            const double t = (q - 0.5) / n;
            const Pt p(static_cast<float>(a.x + (b.x - a.x) * t), static_cast<float>(a.y + (b.y - a.y) * t));
            if (strokes.nearest(p, near) > near && drawn.nearest(p, near) > near) blank += static_cast<double>(dist(a, b)) / static_cast<double>(n);
        }
        if (k >= 2) drawn.add(line[k - 2], line[k - 1]);   // the segment before: a segment does not cover itself
    }
    return blank;
}
int64_t key(const Pt& p) { return (static_cast<int64_t>(std::lround(p.x * 8)) << 32) | static_cast<uint32_t>(std::lround(p.y * 8)); }
}  // namespace

TEST(line_route_tile_goes_back_over_ink_and_crosses_blank_paper_only_on_its_bridges) {
    // The prototype's three tiles (each with its own candidates per odd node
    // and way in): every stroke is drawn; the only blank paper the line
    // crosses is on the bridges between parts no ink connects (the route
    // counts them), so odd ends are paired by drawing back over lines, never
    // by a new straight line; and a second run writes the same line.
    const RouteFixture f = loadFixture();
    REQUIRE(f.strokes.size() == 654u);
    REQUIRE(f.cases.size() == 3u);
    for (const auto& c : f.cases) {
        StrokeStore store;
        store.begin(nullptr, "", 0);
        store.describe(f.w, f.h, false);
        SegIndex strokes;
        for (size_t i = c.first; i < c.first + c.count; i++) {
            REQUIRE(store.add(f.strokes[i]));
            strokes.addLine(f.strokes[i]);
        }
        REQUIRE_OK(store.finish());
        std::vector<Pt> got[2];
        LineTileStats st;
        for (int run = 0; run < 2; run++) {
            std::vector<uint32_t> off;
            {
                StrokeStore::Reader r;
                REQUIRE_OK(store.open(r));
                StrokeInfo si;
                while (r.nextInfo(si)) off.push_back(si.offset);
            }
            LineRouteOptions o;
            o.candidates = c.per;
            o.reach = 500;
            InkMap ink;
            fixtureInk(f, ink);   // the picture's dark areas: the route makes its own map of the strokes from it
            st = LineTileStats();
            REQUIRE_OK(routeLineTile(store, off.data(), off.size(), ink, o, c.hasEntry ? &c.entry : nullptr, [&](const Pt& p) {
                got[run].push_back(p);
                return true;
            }, &st));
        }
        CHECK(got[0].size() == got[1].size());
        bool same = got[0].size() == got[1].size();
        for (size_t i = 0; same && i < got[0].size(); i++) same = samePt(got[0][i], got[1][i]);
        CHECK(same);
        // every stroke drawn (cut where strokes touch, each piece exactly on its stroke)
        SegIndex line;
        line.addLine(got[0]);
        size_t missing = 0;
        for (size_t i = c.first; i < c.first + c.count; i++)
            for (size_t k = 1; k < f.strokes[i].size(); k++)
                if (!line.covers(f.strokes[i][k - 1], f.strokes[i][k], 0.1)) missing++;
        CHECK_EQ(missing, 0u);
        // blank paper only where the route bridged parts (its own count); a
        // way over ink runs through the ink map's cells (2 px here), within
        // a cell of the lines
        std::vector<Pt> from = got[0];
        if (c.hasEntry) from.insert(from.begin(), c.entry);
        const double blank = blankOf(from, strokes, 1.5 + f.cell);
        CHECK(blank <= st.bridgeLength + 2.0);
        CHECK(st.paper <= st.bridgeLength + 1e-6);
        printf("    %s: %zu strokes, %zu nodes (%zu contacts), %zu parts, %zu odd, %zu retraced, %zu bridges over blank paper (%.1f px, blank %.1f px); "
               "measured blank %.1f px; %zu points\n",
               c.name.c_str(), c.count, st.nodes, st.contacts, st.components, st.odd, st.retraced, st.bridges, st.bridgeLength, st.paper, blank,
               got[0].size());
    }
}

TEST(line_route_draws_every_stroke_once_in_one_line_in_the_frame) {
    // Whole pictures at Tier 2 (tiles of 384 ends) and Tier 5 (64): every
    // segment of every stroke is in the line, the records continue one
    // another, every point lies in the frame, and a second run writes the
    // same line.
    for (const char* name : {"portrait", "geometric", "fine_texture"}) {
        const GrayImage canvas = regressionCanvas(name);
        REQUIRE(canvas.width() > 0);
        for (int tn : {2, 5}) {
            const LineTier& tier = lineTiers()[static_cast<size_t>(tn - 1)];
            int w, h;
            lineWorkingSize(canvas.width(), canvas.height(), tier.K, 519, 348, w, h);
            PosixFileSystem fs(scratchDir("line_route_once"));
            (void)fs.makeDir("/tmp");
            StrokeStore in;
            in.begin(&fs, "/tmp/in.scratch", 2048);
            InkMap ink;
            REQUIRE_OK(lineDrawingStrokes(canvas.data(), canvas.width(), canvas.height(), canvas.width(), w, h, tier, LineDrawingParams(), in, ink));
            REQUIRE_OK(in.finish());
            std::vector<Stroke> runs[2];
            LineRouteStats st;
            for (int run = 0; run < 2; run++) {
                StrokeStore out;
                out.begin(&fs, "/tmp/out.scratch", 2048);
                out.describe(w, h, true);
                REQUIRE_OK(routeLineDrawing(in, ink, tierOptions(tier), out, &st));
                REQUIRE_OK(out.finish());
                CHECK(out.ordered());
                runs[run] = readAll(out);
            }
            CHECK(runs[0].size() == runs[1].size());
            bool same = runs[0].size() == runs[1].size();
            for (size_t i = 0; same && i < runs[0].size(); i++) {
                same = runs[0][i].size() == runs[1][i].size();
                for (size_t k = 0; same && k < runs[0][i].size(); k++) same = samePt(runs[0][i][k], runs[1][i][k]);
            }
            CHECK(same);
            // one line in the frame
            std::set<std::pair<int64_t, int64_t>> segs;
            size_t outside = 0, gaps = 0, points = 0;
            for (size_t i = 0; i < runs[0].size(); i++) {
                const Stroke& r = runs[0][i];
                if (i > 0 && !samePt(r.front(), runs[0][i - 1].back())) gaps++;
                for (size_t k = 0; k < r.size(); k++) {
                    points++;
                    if (r[k].x < 0 || r[k].y < 0 || r[k].x > static_cast<float>(w) || r[k].y > static_cast<float>(h)) outside++;
                    if (k > 0) {
                        const int64_t a = key(r[k - 1]), b = key(r[k]);
                        segs.insert(std::make_pair(std::min(a, b), std::max(a, b)));
                    }
                }
            }
            CHECK_EQ(gaps, 0u);
            CHECK_EQ(outside, 0u);
            // every stroke's segments drawn (kept in the frame, as the route
            // keeps them; cut where strokes touch, each piece on its stroke)
            SegIndex drawn;
            for (const Stroke& r : runs[0]) drawn.addLine(r);
            size_t strokes = 0, missing = 0;
            auto inFrame = [&](const Pt& p) { return Pt(clampT(p.x, 0.0f, static_cast<float>(w)), clampT(p.y, 0.0f, static_cast<float>(h))); };
            for (const Stroke& s : readAll(in)) {
                strokes++;
                for (size_t k = 1; k < s.size(); k++) {
                    const Pt a = inFrame(s[k - 1]), b = inFrame(s[k]);
                    if (key(a) == key(b)) continue;
                    // the line is stored at 1/8 px; a hatch run's end a quarter pixel beyond the frame is kept on its edge
                    const bool beyond = !samePt(a, s[k - 1]) || !samePt(b, s[k]);
                    if (!segs.count(std::make_pair(std::min(key(a), key(b)), std::max(key(a), key(b)))) && !drawn.covers(a, b, beyond ? 0.35 : 0.1)) {
                        missing++;
                    }
                }
            }
            CHECK_EQ(missing, 0u);
            CHECK_EQ(st.strokes, strokes);
            printf("    %s tier %d (%d x %d): %zu strokes in %zu tiles (%zu parts), %zu passes; %zu points, length %.0f px, paper %.0f px, "
                   "%zu joins, %zu retraced; tile maxima %zu nodes, %zu odd, %zu edges; route memory %zu B\n",
                   name, tn, w, h, strokes, st.tiles, st.parts, st.passes, points, st.length, st.paper, st.joins, st.retraced, st.nodesMax,
                   st.oddMax, st.edgesMax, st.peakBytes);
        }
    }
}

TEST(line_route_memory_stays_within_the_tier) {
    // The route of the nine regression pictures at every tier under a heap
    // cap of the tier's need less the ink map (the two stroke stores' write
    // buffers, like the canvas, are outside it); a tile that does not fit
    // the route's memory is routed in parts.
    const char* names[] = {"portrait", "landscape", "photo_detail", "logo", "line_drawing", "geometric", "high_contrast", "low_contrast", "fine_texture"};
    size_t worst[5] = {0, 0, 0, 0, 0};
    double ms[5] = {0, 0, 0, 0, 0};
    for (const char* name : names) {
        const GrayImage canvas = regressionCanvas(name);
        REQUIRE(canvas.width() > 0);
        for (const auto& tier : lineTiers()) {
            int w, h;
            lineWorkingSize(canvas.width(), canvas.height(), tier.K, 519, 348, w, h);
            PosixFileSystem fs(scratchDir("line_route_mem"));
            (void)fs.makeDir("/tmp");
            StrokeStore in, out;
            in.begin(&fs, "/tmp/in.scratch", 2048);
            InkMap ink;
            REQUIRE_OK(lineDrawingStrokes(canvas.data(), canvas.width(), canvas.height(), canvas.width(), w, h, tier, LineDrawingParams(), in, ink));
            REQUIRE_OK(in.finish());
            out.begin(&fs, "/tmp/out.scratch", 2048);
            out.describe(w, h, true);
            LineRouteOptions o = tierOptions(tier);
            o.memoryBytes = lineRouteMemory(tier, ink);
            LineRouteStats st;
            Status s;
            size_t used;
            const auto t0 = std::chrono::steady_clock::now();
            {
                HeapBudget budget(tier.needs - std::min(tier.needs, ink.bytes() + 16));
                try {
                    s = routeLineDrawing(in, ink, o, out, &st);
                } catch (const std::bad_alloc&) {
                    s = Status(ErrorCode::OutOfMemory, "");
                }
                used = budget.used();
            }
            ms[tier.number - 1] += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            if (!s.ok()) printf("    %s tier %d: %s %s\n", name, tier.number, errorCodeName(s.code), s.message.c_str());
            CHECK_OK(s);
            const size_t total = used + ink.bytes() + 16;
            worst[tier.number - 1] = std::max(worst[tier.number - 1], total);
            if (getenv("SOT_MEMLAB"))
                printf("LAB %s tier %d (%d x %d): route peak %zu + ink %zu = %zu of %zu (own count %zu); %zu strokes, %zu tiles, %zu parts, %zu passes, "
                       "tile maxima %zu nodes %zu odd %zu edges\n",
                       name, tier.number, w, h, used, ink.bytes(), total, tier.needs, st.peakBytes, st.strokes, st.tiles, st.parts, st.passes,
                       st.nodesMax, st.oddMax, st.edgesMax);
            CHECK(total <= tier.needs);
        }
    }
    if (getenv("SOT_MEMLAB")) {
        printf("LAB stage D peaks per tier (with the ink map): %zu %zu %zu %zu %zu\n", worst[0], worst[1], worst[2], worst[3], worst[4]);
        printf("LAB stage D host time per tier, nine pictures: %.0f %.0f %.0f %.0f %.0f ms\n", ms[0], ms[1], ms[2], ms[3], ms[4]);
    }
}

// The route reads each stroke from the store about once (REQ-CRASH-
// 20261206-001). On the device the store is a scratch file on the memory
// card, where each read is a seek and a read: the contact sweep, which reads
// each stroke beside each of its neighbours, made the line drawing 77 s on
// the board instead of 30. With a scratch arena (as on the device) the tile
// keeps the strokes it read in a cache in the arena's far end: the line is
// the same to the point, the reads a fraction, the route's memory within its
// budget, and nothing is left in the arena. Without an arena there is no
// cache (the heap is never taken for it).
TEST(line_route_reads_each_stroke_about_once_with_an_arena) {
    for (const char* name : {"portrait", "fine_texture"}) {
        const GrayImage canvas = regressionCanvas(name);
        REQUIRE(canvas.width() > 0);
        for (int tn : {2, 4, 5}) {
            const LineTier& tier = lineTiers()[static_cast<size_t>(tn - 1)];
            int w, h;
            lineWorkingSize(canvas.width(), canvas.height(), tier.K, 519, 348, w, h);
            PosixFileSystem fs(scratchDir("line_route_reads"));
            (void)fs.makeDir("/tmp");
            StrokeStore in;
            in.begin(&fs, "/tmp/in.scratch", 2048);   // as on the device: past 2 KB, a file
            InkMap ink;
            REQUIRE_OK(lineDrawingStrokes(canvas.data(), canvas.width(), canvas.height(), canvas.width(), w, h, tier, LineDrawingParams(), in, ink));
            REQUIRE_OK(in.finish());
            LineRouteOptions o = tierOptions(tier);
            o.memoryBytes = lineRouteMemory(tier, ink);
            std::vector<Stroke> lines[2];
            LineRouteStats st[2];
            ScratchArena arena;
            REQUIRE(arena.reserve(tier.needs + 4096));
            for (int withArena = 0; withArena < 2; withArena++) {
                StrokeStore out;
                out.begin(&fs, "/tmp/out.scratch", 2048);
                out.describe(w, h, true);
                {
                    ScratchScope scope(withArena ? &arena : nullptr, ScratchArena::End::Low);
                    REQUIRE_OK(routeLineDrawing(in, ink, o, out, &st[withArena]));
                }
                REQUIRE_OK(out.finish());
                lines[withArena] = readAll(out);
            }
            bool same = lines[0].size() == lines[1].size();
            for (size_t i = 0; same && i < lines[0].size(); i++) {
                same = lines[0][i].size() == lines[1][i].size();
                for (size_t k = 0; same && k < lines[0][i].size(); k++) same = samePt(lines[0][i][k], lines[1][i][k]);
            }
            CHECK(same);
            ink.clear();   // the route made the ink map again, in the arena (the caller's map)
            CHECK_EQ(arena.used(), 0u);
            CHECK(st[1].peakBytes <= o.memoryBytes);
            printf("    %s tier %d: %zu strokes, %zu tiles (%zu parts): %zu reads without the cache, %zu with it\n", name, tn, st[1].strokes, st[1].tiles,
                   st[1].parts, st[0].reads, st[1].reads);
            CHECK(st[1].reads * 4 <= st[0].reads);
            CHECK(st[1].reads <= 4 * st[1].strokes + 64);
        }
    }
}

TEST(line_route_cancel_and_empty_sets) {
    const GrayImage canvas = regressionCanvas("portrait");
    REQUIRE(canvas.width() > 0);
    const LineTier& tier = lineTiers()[1];
    int w, h;
    lineWorkingSize(canvas.width(), canvas.height(), tier.K, 519, 348, w, h);
    StrokeStore in, out;
    in.begin(nullptr, "", 0);
    InkMap ink;
    REQUIRE_OK(lineDrawingStrokes(canvas.data(), canvas.width(), canvas.height(), canvas.width(), w, h, tier, LineDrawingParams(), in, ink));
    REQUIRE_OK(in.finish());
    Progress p;
    p.cancel = true;
    out.begin(nullptr, "", 0);
    out.describe(w, h, true);
    CHECK(routeLineDrawing(in, ink, tierOptions(tier), out, nullptr, &p).code == ErrorCode::Cancelled);
    // nothing to route: nothing written
    StrokeStore none, out2;
    none.begin(nullptr, "", 0);
    none.describe(w, h, false);
    REQUIRE_OK(none.finish());
    out2.begin(nullptr, "", 0);
    out2.describe(w, h, true);
    LineRouteStats st;
    REQUIRE_OK(routeLineDrawing(none, ink, tierOptions(tier), out2, &st));
    REQUIRE_OK(out2.finish());
    CHECK(out2.empty());
    CHECK_EQ(st.points, 0u);
    // a set without a frame is refused
    StrokeStore noFrame, out3;
    noFrame.begin(nullptr, "", 0);
    REQUIRE(noFrame.add(Stroke{Pt(1, 1), Pt(5, 5)}));
    REQUIRE_OK(noFrame.finish());
    out3.begin(nullptr, "", 0);
    CHECK(routeLineDrawing(noFrame, ink, tierOptions(tier), out3).code == ErrorCode::InvalidArgument);
}

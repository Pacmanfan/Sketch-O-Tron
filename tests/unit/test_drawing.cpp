#include <algorithm>
#include <cstring>

#include "application/pipeline.h"
#include "drawing/planner.h"
#include "drawing/styles.h"
#include "fixtures.h"
#include "jobs/path_store.h"
#include "motion/profile.h"
#include "storage/filesystem.h"
#include "test.h"

using namespace sot;
using namespace sot_test;

namespace {
const ResourceLimits kLimits = ResourceLimits::desktop();

Status pipeline(const GrayImage& src, const ConversionSettings& s, std::vector<IPt>& path, PathStats& stats, int W = 560, int H = 400,
                int margin = 0) {
    // The one pipeline (it also makes the line drawing of the Lines profile).
    PipelineInput in;
    in.source = &src;
    in.settings = s;
    in.drawWidth = W;
    in.drawHeight = H;
    in.margin = margin;
    in.limits = kLimits;
    PipelineOutput out;
    Status st = runConversionPipeline(in, out);
    path = std::move(out.path);
    stats = out.stats;
    return st;
}
}  // namespace

TEST(drawing_every_builtin_profile_produces_one_connected_path) {
    GrayImage src = photoImage(240, 172);
    for (const auto& profile : builtinProfiles()) {
        std::vector<IPt> path;
        PathStats stats;
        Status st = pipeline(src, profile, path, stats);
        if (!st.ok()) {
            sot_test::fail(__FILE__, __LINE__, profile.name + ": " + st.message);
            continue;
        }
        REQUIRE(path.size() >= 2);
        CHECK(path.front() == IPt(0, 0));                       // starts at the logical origin
        CHECK_OK(validatePathBounds(path, 560, 400));
        for (size_t i = 1; i < path.size(); i++) CHECK(path[i] != path[i - 1]);   // no zero-length movement
        CHECK_EQ(stats.movements, static_cast<uint32_t>(path.size() - 1));
        CHECK(stats.length > 0);
    }
}

TEST(drawing_margin_keeps_the_picture_inside_it_and_starts_at_the_origin) {
    GrayImage src = photoImage(240, 172);
    const int W = 588, H = 446, M = 20;
    for (const auto& profile : builtinProfiles()) {
        std::vector<IPt> path;
        PathStats stats;
        Status st = pipeline(src, profile, path, stats, W, H, M);
        if (!st.ok()) {
            sot_test::fail(__FILE__, __LINE__, profile.name + ": " + st.message);
            continue;
        }
        REQUIRE(path.size() >= 3);
        CHECK(path.front() == IPt(0, 0));                         // the origin, the area's corner
        // the first movement crosses the margin (toward (M, M); a collinear next point may absorb that corner)
        int minX = W, minY = H, maxX = 0, maxY = 0;
        for (size_t i = 1; i < path.size(); i++) {
            const int x = path[i].x, y = path[i].y;
            minX = std::min(minX, x); maxX = std::max(maxX, x);
            minY = std::min(minY, y); maxY = std::max(maxY, y);
        }
        CHECK(minX >= M && minY >= M && maxX <= W - M && maxY <= H - M);
        CHECK(maxX - minX > (W - 2 * M) / 2);                      // the picture still fills the inner area
    }
    // Without a margin the path is the one it always was.
    std::vector<IPt> a, b;
    PathStats sa, sb;
    REQUIRE_OK(pipeline(src, builtinProfiles().front(), a, sa));
    REQUIRE_OK(pipeline(src, builtinProfiles().front(), b, sb, 560, 400, 0));
    CHECK(a == b);
}

TEST(drawing_the_way_in_walks_the_border_to_the_stroke_nearest_it) {
    // REQ-CHAT-20261205-009: from the corner the path runs along the border of
    // the area to the border point nearest the first stroke, and only then goes
    // in; an unordered set's line (one route over its own ink, SOT-DRAW-002)
    // starts at its open end with the best way in.
    PlanOptions opt;
    opt.drawWidth = 100;
    opt.drawHeight = 100;
    opt.simplifyTenths = 0;
    std::vector<IPt> path;
    PathStats stats;
    auto plan = [&](StrokeSet set) {
        std::vector<StrokeSet> sets = {set};
        return planPath(sets, 100, 100, opt, path, stats);
    };
    StrokeSet loose;
    loose.ordered = false;
    loose.strokes = {{Pt(50, 50), Pt(55, 50)}, {Pt(95, 60), Pt(95, 70)}};   // the middle one is nearer the corner
    REQUIRE_OK(plan(loose));
    // the two strokes are one line joined by the shortest bridge, (95,60)-(55,50):
    // its open ends are (95,70) and (50,50), and (95,70) has the better way in
    std::vector<IPt> expectedStart = {{0, 0}, {100, 0}, {100, 70}, {95, 70}, {95, 60}, {55, 50}, {50, 50}};
    CHECK(path == expectedStart);                                // along the top, down the right, 5 in, then the line
    CHECK_EQ(stats.bridges, 1u);                                 // the bridge over blank paper is counted
    CHECK_NEAR(stats.blankLength, std::hypot(40.0, 10.0), 2.0);
    CHECK_EQ(stats.strokes, 2u);
    CHECK(stats.connectorLength >= 160);                         // the walk is a joining line too

    // A closed outline starts at its point with the best way in: here its
    // bottom-left corner, reached down the left edge (the shorter walk).
    StrokeSet outline;
    outline.ordered = false;
    outline.strokes = {{Pt(30, 40), Pt(70, 40), Pt(70, 90), Pt(30, 90), Pt(30, 40)}};
    REQUIRE_OK(plan(outline));
    std::vector<IPt> expectedOutline = {{0, 0}, {0, 100}, {30, 100}, {30, 90}, {70, 90}, {70, 40}, {30, 40}, {30, 90}};
    CHECK(path == expectedOutline);
    CHECK_EQ(stats.bridges, 0u);

    // An ordered set keeps its order; its first stroke is still reached along the border.
    StrokeSet ordered;
    ordered.ordered = true;
    ordered.strokes = {{Pt(90, 50), Pt(90, 60)}, {Pt(10, 10), Pt(15, 10)}};
    REQUIRE_OK(plan(ordered));
    std::vector<IPt> expectedOrdered = {{0, 0}, {100, 0}, {100, 50}, {90, 50}, {90, 60}};
    REQUIRE(path.size() >= expectedOrdered.size());
    CHECK(std::vector<IPt>(path.begin(), path.begin() + 5) == expectedOrdered);

    // A stroke on the border needs no line in: the walk ends on it.
    StrokeSet onEdge;
    onEdge.ordered = true;
    onEdge.strokes = {{Pt(40, 0), Pt(40, 30)}};
    REQUIRE_OK(plan(onEdge));
    CHECK(path == (std::vector<IPt>{{0, 0}, {40, 0}, {40, 30}}));

    // With a margin the walk runs on the margin's line, never along the screen's edge.
    opt.drawWidth = 140;
    opt.drawHeight = 140;
    opt.margin = 20;
    REQUIRE_OK(plan(loose));
    expectedStart = {{0, 0}, {20, 20}, {120, 20}, {120, 90}, {115, 90}, {115, 80}};
    REQUIRE(path.size() >= expectedStart.size());
    CHECK(std::vector<IPt>(path.begin(), path.begin() + 6) == expectedStart);
    for (size_t i = 1; i < path.size(); i++) CHECK(path[i].x >= 20 && path[i].y >= 20 && path[i].x <= 120 && path[i].y <= 120);
}

TEST(drawing_joins_go_along_ink_instead_of_across_open_paper) {
    // REQ-CHAT-20261205-010, REQ-CHAT-20261206-001 (SOT-DRAW-002): a join of
    // an ordered set whose ends ink connects (lines drawn before, or still to
    // come) goes back over that ink, never across open paper. Here: a bracket
    // drawn first, its right side last; the straight join from the end of the
    // left side to the start of the right one would cross the open middle.
    StrokeSet set;
    set.ordered = true;
    set.strokes = {{Pt(80, 20), Pt(20, 20), Pt(20, 40)}, {Pt(80, 40), Pt(80, 20)}};
    PlanOptions opt;
    opt.drawWidth = 100;
    opt.drawHeight = 100;
    opt.simplifyTenths = 0;
    std::vector<IPt> routed, straight;
    PathStats rs, ss;
    std::vector<StrokeSet> sets = {set};
    REQUIRE_OK(planPath(sets, 100, 100, opt, routed, rs));
    opt.routeJoins = false;
    sets = {set};
    REQUIRE_OK(planPath(sets, 100, 100, opt, straight, ss));
    auto onTheBracket = [](const IPt& p) {
        return p.y == 0 || std::abs(p.x - 20) <= 1 || std::abs(p.x - 80) <= 1 || std::abs(p.y - 20) <= 1;   // or the way in
    };
    bool crossesStraight = false;
    for (size_t i = 1; i < straight.size(); i++)
        crossesStraight = crossesStraight || (straight[i - 1] == IPt(20, 40) && straight[i] == IPt(80, 40));
    CHECK(crossesStraight);                                      // without routing: across the middle
    for (const IPt& p : routed) CHECK(onTheBracket(p));          // with it: back along the bracket
    for (size_t i = 1; i < routed.size(); i++) {
        const IPt mid((routed[i - 1].x + routed[i].x) / 2, (routed[i - 1].y + routed[i].y) / 2);
        CHECK(onTheBracket(mid));                                // no segment cuts across
    }
    CHECK(routed.back() == IPt(80, 20));
    CHECK(rs.connectorLength > ss.connectorLength);              // the route is longer, and counted as a join
    CHECK(rs.length < 2.0 * ss.length);
    CHECK_OK(validatePathBounds(routed, 100, 100));
    // Joins over ink, short joins and the Artistic mode stay as they were.
    opt.routeJoins = true;
    opt.connect = Connect::Artistic;
    std::vector<IPt> artistic;
    sets = {set};
    REQUIRE_OK(planPath(sets, 100, 100, opt, artistic, rs));
    bool curved = false;
    for (const IPt& p : artistic) curved = curved || (p.y > 40 && p.x > 25 && p.x < 75) || (p.y < 38 && p.y > 22 && p.x > 25 && p.x < 75);
    CHECK(curved);                                               // its own curve, not a route
}

TEST(drawing_path_generation_is_reproducible) {
    GrayImage src = photoImage(200, 150);
    for (const char* name : {"Landscape", "Halftone Portrait", "Crosshatched Sketch"}) {
        std::vector<IPt> a, b;
        PathStats sa, sb;
        REQUIRE_OK(pipeline(src, *findBuiltinProfile(name), a, sa));
        REQUIRE_OK(pipeline(src, *findBuiltinProfile(name), b, sb));
        CHECK(a == b);
        CHECK_NEAR(sa.length, sb.length, 1e-9);
    }
}

TEST(drawing_segment_merging_keeps_the_drawn_line) {
    std::vector<IPt> p = {{0, 0}, {5, 0}, {5, 0}, {10, 0}, {10, 5}, {10, 10}, {5, 10}, {7, 10}, {17, 20}, {27, 30}};
    double before = measurePath(p).length;
    mergeCollinear(p);
    // (5,0) merges, (10,5) merges, the reversal at (5,10) must stay, (17,20) merges.
    std::vector<IPt> expected = {{0, 0}, {10, 0}, {10, 10}, {5, 10}, {7, 10}, {27, 30}};
    CHECK(p == expected);
    CHECK_NEAR(measurePath(p).length, before, 1e-9);
}

TEST(drawing_simplification_respects_tolerance) {
    Stroke wavy;
    for (int i = 0; i <= 100; i++) wavy.push_back(Pt(static_cast<float>(i), (i % 2) ? 0.2f : 0.0f));
    Stroke loose, tight;
    simplifyStroke(wavy, 0.5f, loose);
    CHECK_EQ(loose.size(), static_cast<size_t>(2));            // ripple below tolerance disappears
    simplifyStroke(wavy, 0.05f, tight);
    CHECK(tight.size() > 50);                                   // ...and survives a finer tolerance
    Stroke corner = {Pt(0, 0), Pt(50, 0), Pt(50, 50)}, out;
    simplifyStroke(corner, 2.0f, out);
    CHECK_EQ(out.size(), static_cast<size_t>(3));              // a real feature is never removed
    CHECK_NEAR(qualityToleranceFactor(Quality::Maximum), 0.5, 1e-9);
    CHECK(qualitySpeedFactor(Quality::Fastest) > qualitySpeedFactor(Quality::Maximum));
}

TEST(drawing_raster_is_serpentine_and_continuous) {
    GrayImage mask = filledImage(20, 9, 255);
    for (int x = 5; x < 10; x++) mask.at(x, 4) = 0;
    StrokeSet set;
    REQUIRE_OK(rasterFromMask(mask, 0, 3, 80, set));
    CHECK(set.ordered);
    REQUIRE(static_cast<bool>(set.generator));                 // generated one scan line at a time
    Stroke s, rowStroke;
    std::vector<Stroke> rows;
    while (set.generator(rowStroke)) {
        rows.push_back(rowStroke);
        s.insert(s.end(), rowStroke.begin(), rowStroke.end());
    }
    REQUIRE(rows.size() == 3);                                 // 9 pixels high, spacing 3
    // Rows alternate direction, so each one starts where the previous ended:
    // the joined result is one unbroken line.
    CHECK_NEAR(rows[0].front().x, 0, 1e-6);
    CHECK_NEAR(rows[0].back().x, 20, 1e-6);
    CHECK_NEAR(rows[1].front().x, 20, 1e-6);
    CHECK_NEAR(rows[1].back().x, 0, 1e-6);
    CHECK_NEAR(rows[2].front().x, 0, 1e-6);
    CHECK(set.estimatedPoints >= s.size() / 2);
    CHECK_NEAR(s.front().x, 0, 1e-6);
    float maxY = 0;
    int teeth = 0;
    for (const Pt& p : s) {
        maxY = std::max(maxY, p.y);
        if (p.y > 3.6f && p.y < 6.0f && p.x > 5 && p.x < 10) teeth++;
    }
    CHECK(teeth >= 5);                                          // the marks became teeth on row 1
    CHECK(maxY < 9.0f);
    StrokeSet vertical;
    REQUIRE_OK(rasterFromMask(mask, 1, 3, 80, vertical));
    Stroke first;
    REQUIRE(vertical.generator(first));
    CHECK_NEAR(first.front().y, 0, 1e-6);                       // vertical raster runs along Y
    CHECK_NEAR(first.back().y, 9, 1e-6);
}

TEST(drawing_movement_ordering_minimizes_travel) {
    // Four separated strokes given in a zig-zag order.
    StrokeSet set;
    set.ordered = false;
    set.strokes = {{Pt(90, 10), Pt(95, 10)}, {Pt(10, 10), Pt(15, 10)}, {Pt(60, 10), Pt(65, 10)}, {Pt(30, 10), Pt(35, 10)}};
    std::vector<StrokeSet> sets = {set};
    std::vector<IPt> path;
    PathStats stats;
    PlanOptions opt;
    opt.drawWidth = 100;
    opt.drawHeight = 100;
    opt.simplifyTenths = 0;
    REQUIRE_OK(planPath(sets, 100, 100, opt, path, stats));
    for (size_t i = 1; i < path.size(); i++) CHECK(path[i].x >= path[i - 1].x);   // visited left to right
    CHECK_EQ(stats.strokes, 4u);
    CHECK(stats.connectorLength > 0);                           // connecting lines are accounted for
    CHECK(stats.length < 130);                                  // zig-zag order would be ~250
    // An ordered set keeps its order.
    set.ordered = true;
    set.strokes = {{Pt(90, 10), Pt(95, 10)}, {Pt(10, 10), Pt(15, 10)}};
    sets = {set};
    REQUIRE_OK(planPath(sets, 100, 100, opt, path, stats));
    CHECK(path[1].x == 90);
}

TEST(drawing_connected_path_visits_every_dot_once) {
    Converted c;
    c.algorithm = Algorithm::Stipple;
    c.tone = filledImage(100, 100, 128);
    for (int i = 0; i < 60; i++) {
        Dot d;
        d.x = static_cast<float>((i * 37) % 97) + 0.5f;
        d.y = static_cast<float>((i * 53) % 89) + 0.5f;
        d.r = 0.5f;
        c.dots.push_back(d);
    }
    StrokeSet greedy, improved;
    REQUIRE_OK(connectedPath(c, 2, 1, 100000, greedy));        // fastest: greedy only
    REQUIRE_OK(connectedPath(c, 0, 1, 100000, improved));      // maximum: + 2-opt
    // The tour is handed out in pieces; joined, it visits every dot once.
    auto collect = [](StrokeSet& set) {
        Stroke all, piece;
        while (set.generator(piece)) all.insert(all.end(), piece.begin(), piece.end());
        return all;
    };
    REQUIRE(static_cast<bool>(greedy.generator) && static_cast<bool>(improved.generator));
    Stroke g = collect(greedy), im = collect(improved);
    CHECK_EQ(g.size(), static_cast<size_t>(60));
    CHECK_EQ(im.size(), static_cast<size_t>(60));
    for (const Dot& d : c.dots) {
        int seen = 0;
        for (const Pt& p : g) seen += p.x == d.x && p.y == d.y;
        CHECK_EQ(seen, 1);
    }
    auto len = [](const Stroke& s) { float l = 0; for (size_t i = 1; i < s.size(); i++) l += dist(s[i - 1], s[i]); return l; };
    CHECK(len(im) <= len(g) + 1e-3f);
}

TEST(drawing_crosshatch_layers_follow_tone) {
    GrayImage tone = gradientImage(120, 80);
    StrokeSet one, three;
    REQUIRE_OK(crosshatch(tone, 1, 45, 5, false, 50, one));
    REQUIRE_OK(crosshatch(tone, 3, 45, 5, false, 50, three));
    CHECK(three.strokes.size() > one.strokes.size());
    // Hatching is denser on the dark (left) side.
    auto count = [](const StrokeSet& s, bool left) {
        int n = 0;
        for (const auto& st : s.strokes) {
            float mx = (st.front().x + st.back().x) * 0.5f;
            if ((mx < 60) == left) n++;
        }
        return n;
    };
    CHECK(count(three, true) > count(three, false));
    StrokeSet white;
    REQUIRE_OK(crosshatch(filledImage(60, 60, 255), 3, 45, 5, true, 50, white));
    CHECK(white.strokes.empty());
    StrokeSet adaptive;
    REQUIRE_OK(crosshatch(filledImage(60, 60, 0), 1, 0, 6, true, 50, adaptive));
    StrokeSet plain;
    REQUIRE_OK(crosshatch(filledImage(60, 60, 0), 1, 0, 6, false, 50, plain));
    CHECK(adaptive.strokes.size() > plain.strokes.size());      // adaptive adds in-between lines in the dark
}

TEST(drawing_outline_traces_shape_boundary) {
    GrayImage mask;
    REQUIRE_OK(thresholdImage(discImage(100, 100), 128, mask));
    StrokeSet set;
    REQUIRE_OK(traceOutlines(mask, false, 5, 4, set));
    REQUIRE(!set.strokes.empty());
    for (const auto& s : set.strokes)
        for (const Pt& p : s) CHECK(std::fabs(std::hypot(p.x - 50.0f, p.y - 50.0f) - 30.0f) < 2.5f);
    StrokeSet filtered;
    REQUIRE_OK(traceOutlines(mask, false, 5, 5000, filtered));
    CHECK(filtered.strokes.empty());                            // minimum length filter
}

// Sketch's irregularity is a line's, seeded by the line's number and the
// pass: strokes that continue one another (each begins on the point the one
// before ended on) are roughened as the one line they are, and a line keeps
// its irregularity whatever pieces the lines before it came in.
TEST(drawing_sketch_wobble_belongs_to_the_line_not_to_the_strokes_it_comes_in) {
    const Stroke first = {Pt(5, 5), Pt(30, 6), Pt(31, 40), Pt(60, 41), Pt(61, 70), Pt(90, 72)};
    const Stroke second = {Pt(10, 80), Pt(50, 85), Pt(95, 60)};
    StrokeSet whole, pieces;
    whole.strokes = {first, second};
    pieces.strokes = {Stroke(first.begin(), first.begin() + 3), Stroke(first.begin() + 2, first.begin() + 5), Stroke(first.begin() + 4, first.end()), second};
    auto segments = [](const StrokeSet& set) {
        std::vector<std::vector<float>> segs;
        for (const Stroke& s : set.strokes)
            for (size_t i = 1; i < s.size(); i++) {
                std::vector<float> g = {s[i - 1].x, s[i - 1].y, s[i].x, s[i].y};
                if (g[0] > g[2] || (g[0] == g[2] && g[1] > g[3])) g = {g[2], g[3], g[0], g[1]};
                segs.push_back(g);
            }
        std::sort(segs.begin(), segs.end());
        return segs;
    };
    for (int passes : {1, 2, 3}) {
        StrokeSet a, again, b, capped;
        REQUIRE_OK(roughenStrokes(whole, passes, 80, 3u, 100, 100, a));
        REQUIRE_OK(roughenStrokes(whole, passes, 80, 3u, 100, 100, again));
        REQUIRE_OK(roughenStrokes(pieces, passes, 80, 3u, 100, 100, b));
        REQUIRE_OK(roughenStrokes(whole, passes, 80, 3u, 100, 100, capped, 8));
        REQUIRE(a.strokes.size() == static_cast<size_t>(2 * passes));        // each line once a pass
        REQUIRE(a.strokes.size() == again.strokes.size());                    // reproducible, point for point
        for (size_t k = 0; k < a.strokes.size(); k++) {
            REQUIRE(a.strokes[k].size() == again.strokes[k].size());
            CHECK(memcmp(a.strokes[k].data(), again.strokes[k].data(), a.strokes[k].size() * sizeof(Pt)) == 0);
        }
        CHECK(a.strokes.front().size() > first.size());                       // long segments got points between
        CHECK(segments(a) != segments(whole));                                // and it is roughened
        CHECK(segments(b) == segments(a));                                    // the same line from three pieces
        CHECK(b.strokes.size() == static_cast<size_t>(4 * passes));           // in as many strokes as it came in
        CHECK(segments(capped) == segments(a));                               // and in strokes of at most 8 points
        for (const Stroke& s : capped.strokes) CHECK(s.size() <= 8);
        // The second line's part is the same in all three: taken alone it is seeded as line 1.
        StrokeSet other;
        other.strokes = {Stroke{Pt(1, 1), Pt(2, 2)}, second};
        StrokeSet c;
        REQUIRE_OK(roughenStrokes(other, passes, 80, 3u, 100, 100, c));
        for (int pass = 0; pass < passes; pass++) {
            const Stroke& mine = a.strokes[static_cast<size_t>(passes + pass)];
            const Stroke& theirs = c.strokes[static_cast<size_t>(passes + pass)];
            REQUIRE(mine.size() == theirs.size());
            for (size_t i = 0; i < mine.size(); i++) CHECK(mine[i].x == theirs[i].x && mine[i].y == theirs[i].y);
        }
    }
}

TEST(drawing_coordinate_quantization_and_boundary_check) {
    StrokeSet set;
    set.ordered = true;
    set.strokes = {{Pt(-5, -5), Pt(50, 10), Pt(500, 500)}};     // partly outside the working image
    std::vector<StrokeSet> sets = {set};
    std::vector<IPt> path;
    PathStats stats;
    PlanOptions opt;
    opt.drawWidth = 200;
    opt.drawHeight = 100;
    opt.simplifyTenths = 0;
    REQUIRE_OK(planPath(sets, 100, 50, opt, path, stats));
    CHECK_OK(validatePathBounds(path, 200, 100));               // clamped into the drawing
    CHECK(path.back() == IPt(200, 100));
    CHECK(path[1] == IPt(100, 20));                             // 2x scale, exact integers
    std::vector<IPt> outside = {{0, 0}, {201, 5}};
    CHECK_CODE(validatePathBounds(outside, 200, 100), ErrorCode::OutOfRange);
    std::vector<StrokeSet> empty;
    CHECK_CODE(planPath(empty, 100, 50, opt, path, stats), ErrorCode::InvalidArgument);   // nothing to draw
    opt.maxPoints = 2;
    sets = {set};
    CHECK_CODE(planPath(sets, 100, 50, opt, path, stats), ErrorCode::TooLarge);
}

TEST(drawing_diagonal_movement_is_one_segment) {
    StrokeSet set;
    set.ordered = true;
    set.strokes = {{Pt(0, 0), Pt(25, 25), Pt(50, 50)}};
    std::vector<StrokeSet> sets = {set};
    std::vector<IPt> path;
    PathStats stats;
    PlanOptions opt;
    opt.drawWidth = 100;
    opt.drawHeight = 100;
    REQUIRE_OK(planPath(sets, 50, 50, opt, path, stats));
    CHECK_EQ(path.size(), static_cast<size_t>(2));
    CHECK(path[1] == IPt(100, 100));
    CHECK_NEAR(stats.length, std::sqrt(2.0) * 100, 1e-6);
    CHECK_EQ(stats.directionChanges, 0u);
}

TEST(drawing_artistic_connections_add_curved_joins) {
    auto plan = [](Connect mode, PathStats& stats, std::vector<IPt>& path) {
        StrokeSet set;
        set.ordered = true;
        set.strokes = {{Pt(10, 10), Pt(20, 10)}, {Pt(80, 80), Pt(90, 80)}};
        std::vector<StrokeSet> sets = {set};
        PlanOptions opt;
        opt.drawWidth = 100;
        opt.drawHeight = 100;
        opt.connect = mode;
        opt.routeJoins = false;   // against the straight join, not a route along the border
        return planPath(sets, 100, 100, opt, path, stats);
    };
    PathStats direct, artistic;
    std::vector<IPt> a, b, b2;
    REQUIRE_OK(plan(Connect::Shortest, direct, a));
    REQUIRE_OK(plan(Connect::Artistic, artistic, b));
    REQUIRE_OK(plan(Connect::Artistic, artistic, b2));
    CHECK(b.size() > a.size());                                 // the join is a curve
    CHECK(artistic.length > direct.length);                     // and honestly longer
    CHECK(b == b2);                                             // deterministic
    CHECK_OK(validatePathBounds(b, 100, 100));
}

TEST(drawing_movement_estimation_scales_with_length_and_speed) {
    std::vector<IPt> shortPath = {{0, 0}, {100, 0}}, longPath = {{0, 0}, {300, 0}};
    Kinematics k;
    k.maxSpeed = 100;
    k.accel = k.decel = 400;
    k.minSpeed = 10;
    double tShort = estimateDrawingTime(shortPath, k), tLong = estimateDrawingTime(longPath, k);
    CHECK(tLong > tShort);
    CHECK(tShort > 1.0 && tShort < 1.5);                        // 100 units at 100 u/s plus ramps
    Kinematics fast = k;
    fast.maxSpeed = 200;
    CHECK(estimateDrawingTime(longPath, fast) < tLong);
    // Sharp corners cost time compared with a straight line of the same length.
    std::vector<IPt> zigzag = {{0, 0}};
    for (int i = 1; i <= 30; i++) zigzag.push_back(IPt(i * 10, (i % 2) * 10));
    std::vector<IPt> straight = {{0, 0}, {static_cast<int>(measurePath(zigzag).length), 0}};
    CHECK(estimateDrawingTime(zigzag, k) > estimateDrawingTime(straight, k));
    CHECK_NEAR(estimateDrawingTime(std::vector<IPt>(), k), 0, 1e-12);
}

TEST(drawing_style_algorithm_compatibility_is_enforced) {
    Converted c;
    c.algorithm = Algorithm::Stipple;
    c.tone = filledImage(40, 40, 128);
    ConversionSettings s;
    s.set(Param::Algorithm, static_cast<int>(Algorithm::Stipple));
    s.set(Param::Style, static_cast<int>(Style::Crosshatch));
    std::vector<StrokeSet> sets;
    CHECK_CODE(generateStrokes(c, s, kLimits, sets), ErrorCode::Unsupported);
    CHECK(isCompatible(Algorithm::FloydSteinberg, Style::Raster));
    CHECK(isCompatible(Algorithm::Halftone, Style::Connected));
    CHECK(isCompatible(Algorithm::Contour, Style::Sketch));
    CHECK(isCompatible(Algorithm::Threshold, Style::Outline));
    CHECK(isCompatible(Algorithm::Grayscale, Style::Crosshatch));
    CHECK(!isCompatible(Algorithm::Stipple, Style::Raster));
    for (int a = 0; a < static_cast<int>(Algorithm::Count); a++)
        CHECK(isCompatible(static_cast<Algorithm>(a), compatibleStyle(static_cast<Algorithm>(a), Style::Crosshatch)));
}

TEST(drawing_render_path_draws_connecting_lines) {
    std::vector<IPt> path = {{0, 0}, {100, 0}, {100, 100}};
    GrayImage img = filledImage(51, 51, 255);
    renderPath(path, 100, 100, img);
    CHECK_EQ(static_cast<int>(img.at(25, 0)), 0);
    CHECK_EQ(static_cast<int>(img.at(50, 25)), 0);
    CHECK_EQ(static_cast<int>(img.at(25, 25)), 255);
    GrayImage partial = filledImage(51, 51, 255);
    renderPath(path, 100, 100, partial, 1);                     // only the first movement
    CHECK_EQ(static_cast<int>(partial.at(50, 25)), 255);
}

namespace {
// Many short zig-zag strokes: far more points than the device ever held in memory.
std::vector<StrokeSet> longDrawing(int rows, int perRow) {
    StrokeSet set;
    set.ordered = true;
    for (int r = 0; r < rows; r++) {
        Stroke st;
        for (int i = 0; i < perRow; i++) {
            float x = static_cast<float>(i) * 280.0f / static_cast<float>(perRow);
            st.push_back(Pt(r % 2 ? 280.0f - x : x, static_cast<float>(r) * 0.25f + ((i & 1) ? 0.9f : 0.0f)));
        }
        set.strokes.push_back(st);
    }
    std::vector<StrokeSet> sets;
    sets.push_back(set);
    return sets;
}
}  // namespace

TEST(pathstore_long_path_spills_to_storage_and_reads_back) {
    MemFileSystem fs(2 * 1024 * 1024);
    fs.makeDir("/tmp");
    PathStore store;
    store.begin(&fs, "/tmp/path.scratch", 2048, 900 * 1024);
    std::vector<IPt> want;
    for (int i = 0; i < 150000; i++) {
        IPt p((i * 37) % 561, (i * 91 + i / 7) % 401);
        want.push_back(p);
        REQUIRE(store.add(p));
    }
    REQUIRE_OK(store.finish());
    CHECK(store.onStorage());                                   // not in memory
    CHECK_EQ(store.points(), 150000u);
    CHECK_EQ(fs.fileSize("/tmp/path.scratch"), static_cast<int64_t>(store.bytes()));
    std::vector<IPt> back;
    REQUIRE_OK(store.toVector(back));
    CHECK(back == want);
    // Moving the store moves the ownership of the file with it.
    PathStore moved(std::move(store));
    CHECK_EQ(moved.points(), 150000u);
    CHECK(store.empty());
    store.clear();
    CHECK(fs.exists("/tmp/path.scratch"));
    moved.clear();
    CHECK(!fs.exists("/tmp/path.scratch"));                     // no scratch file is left behind
    // A short path never touches storage.
    PathStore small;
    small.begin(&fs, "/tmp/path.scratch", 2048, 900 * 1024);
    for (int i = 0; i < 100; i++) REQUIRE(small.add(IPt(i, i % 3)));
    REQUIRE_OK(small.finish());
    CHECK(!small.onStorage());
    CHECK(!fs.exists("/tmp/path.scratch"));
    REQUIRE_OK(small.toVector(back));
    CHECK_EQ(back.size(), static_cast<size_t>(100));
}

TEST(pathstore_reports_storage_running_out_instead_of_a_point_limit) {
    MemFileSystem fs(2 * 1024 * 1024);
    PathStore store;
    store.begin(&fs, "/tmp/path.scratch", 2048, 20 * 1024);    // only 20 KB may be used
    bool ok = true;
    int n = 0;
    for (; n < 100000 && ok; n++) ok = store.add(IPt((n * 37) % 561, (n * 91) % 401));
    CHECK(!ok);
    CHECK_CODE(store.failure(), ErrorCode::StorageFull);
    CHECK(store.failure().message.find("storage") != std::string::npos);
    CHECK(n > 4000);                                            // well past the old fixed limit before storage ends it
    CHECK(fs.fileSize("/tmp/path.scratch") <= 20 * 1024);
    store.clear();
    CHECK(!fs.exists("/tmp/path.scratch"));
}

TEST(drawing_streamed_planning_equals_planning_in_memory) {
    PlanOptions opt;
    opt.maxPoints = ResourceLimits::embedded().maxPathPoints;
    Kinematics k;
    std::vector<StrokeSet> a = longDrawing(600, 300), b = longDrawing(600, 300);
    std::vector<IPt> inMemory;
    PathStats s1, s2;
    REQUIRE_OK(planPath(a, 280, 200, opt, inMemory, s1));
    REQUIRE(inMemory.size() > 100000);                          // far beyond the 8000 points the device used to allow

    MemFileSystem fs(4 * 1024 * 1024);
    PathStore store;
    store.begin(&fs, "/tmp/path.scratch", ResourceLimits::embedded().pathMemoryBytes, 1500 * 1024);
    double seconds = 0;
    REQUIRE_OK(planPathTo(b, 280, 200, opt, store, s2, &k, &seconds));
    REQUIRE_OK(store.finish());
    CHECK(store.onStorage());
    std::vector<IPt> streamed;
    REQUIRE_OK(store.toVector(streamed));
    CHECK(streamed == inMemory);                                // the same line, point for point
    CHECK_EQ(s2.points, s1.points);
    CHECK_EQ(s2.directionChanges, s1.directionChanges);
    CHECK_NEAR(s2.length, s1.length, 1e-6);
    CHECK_NEAR(seconds, estimateDrawingTime(inMemory, k), 1e-6);
    PathStats direct = measurePath(inMemory);
    CHECK_EQ(direct.points, s1.points);
    CHECK_EQ(direct.directionChanges, s1.directionChanges);
    // The merged result is what mergeCollinear leaves alone.
    std::vector<IPt> again = inMemory;
    mergeCollinear(again);
    CHECK(again == inMemory);
    // Both previews are the same picture.
    GrayImage p1, p2;
    REQUIRE(p1.create(168, 120, 255));
    REQUIRE(p2.create(168, 120, 255));
    renderPath(inMemory, opt.drawWidth, opt.drawHeight, p1);
    REQUIRE_OK(store.render(opt.drawWidth, opt.drawHeight, p2));
    CHECK(memcmp(p1.data(), p2.data(), p1.size()) == 0);
}

TEST(drawing_planning_stops_cleanly_when_the_sink_is_full) {
    PlanOptions opt;
    opt.maxPoints = ResourceLimits::embedded().maxPathPoints;
    std::vector<StrokeSet> sets = longDrawing(600, 300);
    MemFileSystem fs(4 * 1024 * 1024);
    PathStore store;
    store.begin(&fs, "/tmp/path.scratch", 2048, 64 * 1024);
    PathStats stats;
    Status st = planPathTo(sets, 280, 200, opt, store, stats);
    CHECK_CODE(st, ErrorCode::StorageFull);
    CHECK(st.message.find("free storage") != std::string::npos);
}

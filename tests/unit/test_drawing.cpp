#include "drawing/planner.h"
#include "drawing/styles.h"
#include "fixtures.h"
#include "test.h"

using namespace sot;
using namespace sot_test;

namespace {
const ResourceLimits kLimits = ResourceLimits::desktop();

Status pipeline(const GrayImage& src, const ConversionSettings& s, std::vector<IPt>& path, PathStats& stats, int W = 560, int H = 400) {
    GrayImage working;
    Status st = prepareWorkingImage(src, s, static_cast<double>(W) / H, kLimits, working);
    if (!st.ok()) return st;
    Converted c;
    st = convertImage(working, s, kLimits, c);
    if (!st.ok()) return st;
    std::vector<StrokeSet> sets;
    st = generateStrokes(c, s, kLimits, sets);
    if (!st.ok()) return st;
    PlanOptions opt;
    opt.drawWidth = W;
    opt.drawHeight = H;
    opt.connect = s.connect();
    opt.quality = s.quality();
    opt.simplifyTenths = s.get(Param::Simplify);
    return planPath(sets, c.tone.width(), c.tone.height(), opt, path, stats);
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
    CHECK_CODE(connectedPath(c, 1, 1, 10, greedy), ErrorCode::TooLarge);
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

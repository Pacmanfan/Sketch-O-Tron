// Machine test drawings (SOT-MOT-009): core/drawing/test_patterns.*
#include <algorithm>
#include <cmath>

#include "drawing/test_patterns.h"
#include "test.h"

using namespace sot;

namespace {
bool insideArea(const std::vector<IPt>& p, int w, int h) {
    for (const IPt& q : p)
        if (q.x < 0 || q.y < 0 || q.x > w || q.y > h) return false;
    return true;
}
TestPatternOptions speedSlot(int slot, int slots) {
    TestPatternOptions o;
    o.slot = slot;
    o.slots = slots;
    return o;
}
}  // namespace

TEST(patterns_start_and_end_at_the_origin_with_the_same_corner_mark) {
    const int areas[3][2] = {{588, 446}, {560, 400}, {220, 160}};
    for (const auto& a : areas) {
        for (TestPattern p : {TestPattern::Aspect, TestPattern::Repeat, TestPattern::Speed}) {
            std::vector<IPt> pts;
            REQUIRE_OK(makeTestPattern(p, TestPatternOptions(), a[0], a[1], pts));
            REQUIRE(pts.size() > 20);
            CHECK(pts.front() == IPt(0, 0));
            CHECK(pts.back() == IPt(0, 0));
            CHECK(insideArea(pts, a[0], a[1]));
            for (int i = 0; i < 5; i++) CHECK(pts[static_cast<size_t>(i)] == pts[pts.size() - 5 + static_cast<size_t>(i)]);
            CHECK(pts[1].x > 0 && pts[1].y == 0);                   // the mark runs along the top edge, then down the left
            for (size_t i = 1; i < pts.size(); i++) CHECK(pts[i] != pts[i - 1]);
        }
    }
    TestPattern back;
    for (TestPattern p : {TestPattern::Aspect, TestPattern::Repeat, TestPattern::Speed}) {
        REQUIRE(testPatternFromName(testPatternName(p), back));
        CHECK(back == p);
    }
    CHECK(!testPatternFromName("circle", back));
}

TEST(patterns_with_a_margin_stay_in_the_safe_zone) {
    const int areas[2][2] = {{559, 388}, {300, 220}};
    const int m = 20;
    for (const auto& a : areas) {
        for (TestPattern p : {TestPattern::Aspect, TestPattern::Repeat, TestPattern::Speed}) {
            std::vector<IPt> inner, pts;
            REQUIRE_OK(makeTestPattern(p, TestPatternOptions(), a[0] - 2 * m, a[1] - 2 * m, inner));
            REQUIRE_OK(makeTestPattern(p, TestPatternOptions(), a[0], a[1], pts, m));
            REQUIRE(pts.size() == inner.size() + 2);
            CHECK(pts.front() == IPt(0, 0));                         // from the origin at the area's corner
            CHECK(pts[1] == IPt(m, m));                              // straight to the inner corner
            CHECK(pts.back() == IPt(0, 0));
            CHECK(pts[pts.size() - 2] == IPt(m, m));
            for (size_t i = 1; i + 1 < pts.size(); i++) {
                CHECK(pts[i].x >= m && pts[i].y >= m && pts[i].x <= a[0] - m && pts[i].y <= a[1] - m);
                CHECK(pts[i] == IPt(inner[i - 1].x + m, inner[i - 1].y + m));   // the same pattern, moved
            }
        }
    }
    std::vector<IPt> pts;
    CHECK_CODE(makeTestPattern(TestPattern::Repeat, TestPatternOptions(), 220, 160, pts, 56), ErrorCode::InvalidArgument);   // 48 units left
    CHECK_CODE(makeTestPattern(TestPattern::Repeat, TestPatternOptions(), 220, 160, pts, -1), ErrorCode::InvalidArgument);
    REQUIRE_OK(makeTestPattern(TestPattern::Repeat, TestPatternOptions(), 220, 160, pts, 0));
    CHECK(pts[1].y == 0);                                            // no margin: the corner mark on the edges, as before
}

TEST(patterns_aspect_circles_step_their_height_around_the_current_ratio) {
    TestPatternOptions o;
    o.step = 0.05;
    std::vector<IPt> pts;
    REQUIRE_OK(makeTestPattern(TestPattern::Aspect, o, 588, 446, pts));
    // Layout: diameter 84 (588 / 7), gap 28, row from x 28, the circles stand on y 265.
    const int base = 265;
    for (int i = 0; i < kAspectCircles; i++) {
        const int cx = 70 + 112 * i;
        int minX = 10000, maxX = -1, minY = 10000;
        for (const IPt& q : pts) {
            if (std::abs(q.x - cx) > 43 || q.y >= base) continue;
            minX = std::min<int>(minX, q.x);
            maxX = std::max<int>(maxX, q.x);
            minY = std::min<int>(minY, q.y);
        }
        const double width = maxX - minX, height = base - minY;
        CHECK_NEAR(width, 84, 1.5);
        CHECK_NEAR(height / width, aspectRatioOf(i, o.step), 0.03);
    }
    CHECK_NEAR(aspectRatioOf(0, 0.05), 0.90, 1e-12);
    CHECK_NEAR(aspectRatioOf(2, 0.05), 1.00, 1e-12);
    CHECK_NEAR(aspectRatioOf(4, 0.05), 1.10, 1e-12);
    // The tick below the middle circle, and nothing else below the line.
    int below = 0;
    for (const IPt& q : pts) {
        if (q.y > base) {
            below++;
            CHECK_EQ(q.x, 70 + 112 * 2);
        }
    }
    CHECK_EQ(below, 1);
}

TEST(patterns_repeat_star_draws_every_spoke_out_and_back_each_round) {
    TestPatternOptions o;
    o.rounds = 3;
    std::vector<IPt> pts;
    REQUIRE_OK(makeTestPattern(TestPattern::Repeat, o, 588, 446, pts));
    const IPt centre(294, 223);
    int atCentre = 0, atTips = 0;
    for (const IPt& q : pts) {
        const double d = std::hypot(q.x - centre.x, q.y - centre.y);
        if (d < 0.5) atCentre++;
        else if (std::fabs(d - 0.35 * 446) < 1.0) atTips++;
    }
    CHECK_EQ(atTips, 3 * 8);
    CHECK_EQ(atCentre, 3 * 8 + 1);
}

TEST(patterns_speed_slots_sit_side_by_side_in_their_cells) {
    const int w = 588, h = 446, slots = 5;
    for (int s = 0; s < slots; s++) {
        std::vector<IPt> pts;
        REQUIRE_OK(makeTestPattern(TestPattern::Speed, speedSlot(s, slots), w, h, pts));
        const double cell = static_cast<double>(w) / slots;
        int minX = 10000, maxX = -1;
        for (const IPt& q : pts) {
            if (q.x <= 15 && q.y <= 15) continue;                    // the corner mark
            minX = std::min<int>(minX, q.x);
            maxX = std::max<int>(maxX, q.x);
        }
        CHECK(minX >= cell * s);
        CHECK(maxX <= cell * (s + 1));
        CHECK_NEAR(maxX - minX, 0.6 * cell, 1.5);                  // the square's side
    }
}

TEST(patterns_refuse_bad_options_and_areas_too_small) {
    std::vector<IPt> pts;
    TestPatternOptions o;
    o.step = 0;
    CHECK_CODE(makeTestPattern(TestPattern::Aspect, o, 588, 446, pts), ErrorCode::InvalidArgument);
    o.step = 0.5;
    CHECK_CODE(makeTestPattern(TestPattern::Aspect, o, 588, 446, pts), ErrorCode::InvalidArgument);
    o = TestPatternOptions();
    o.rounds = 0;
    CHECK_CODE(makeTestPattern(TestPattern::Repeat, o, 588, 446, pts), ErrorCode::InvalidArgument);
    o.rounds = 11;
    CHECK_CODE(makeTestPattern(TestPattern::Repeat, o, 588, 446, pts), ErrorCode::InvalidArgument);
    CHECK_CODE(makeTestPattern(TestPattern::Speed, speedSlot(5, 5), 588, 446, pts), ErrorCode::InvalidArgument);
    CHECK_CODE(makeTestPattern(TestPattern::Speed, speedSlot(0, 9), 588, 446, pts), ErrorCode::InvalidArgument);
    CHECK_CODE(makeTestPattern(TestPattern::Aspect, TestPatternOptions(), 40, 446, pts), ErrorCode::InvalidArgument);
    CHECK_CODE(makeTestPattern(TestPattern::Aspect, TestPatternOptions(), 100, 60, pts), ErrorCode::OutOfRange);
    o = TestPatternOptions();
    o.size = 400;                                                     // a star bigger than the area
    CHECK_CODE(makeTestPattern(TestPattern::Repeat, o, 588, 446, pts), ErrorCode::OutOfRange);
}

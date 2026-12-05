// Centre lines of a one-bit image (core/image/bitset.h, core/drawing/centerline.h;
// ADR-000215 stage B): the C++ port against the Python prototype's output for
// the same masks (tests/unit/centerline/fixtures.txt, made by make_fixtures.py
// from tools/vectorize/vectorize.py and evidence/VER-000090/proto.py).
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

#include "alloc_track.h"
#include "common/util.h"
#include "drawing/centerline.h"
#include "fixtures.h"
#include "image/bitset.h"
#include "platform/posix_fs.h"
#include "test.h"

using namespace sot;
using namespace sot_test;

namespace {
struct Case {
    std::string name;
    int w = 0, h = 0;
    CenterlineOptions opt;
    std::vector<std::string> mask, skeleton;
    std::vector<Stroke> strokes;
};

std::vector<Case> loadCases() {
    std::vector<Case> out;
    std::string text;
    if (!readHostFile(std::string(SOT_SOURCE_DIR) + "/tests/unit/centerline/fixtures.txt", text)) return out;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("case ", 0) != 0) continue;
        Case c;
        std::istringstream hdr(line.substr(5));
        hdr >> c.name >> c.w >> c.h >> c.opt.spur >> c.opt.eps >> c.opt.minLen;
        std::getline(in, line);   // mask
        for (int y = 0; y < c.h; y++) {
            std::getline(in, line);
            c.mask.push_back(line);
        }
        std::getline(in, line);   // skeleton
        for (int y = 0; y < c.h; y++) {
            std::getline(in, line);
            c.skeleton.push_back(line);
        }
        std::getline(in, line);
        const int n = std::atoi(line.c_str() + 8);
        for (int i = 0; i < n; i++) {
            std::getline(in, line);
            std::istringstream s(line);
            size_t k;
            s >> k;
            Stroke st;
            for (size_t j = 0; j < k; j++) {
                double x, y;
                s >> x >> y;
                st.emplace_back(static_cast<float>(x), static_cast<float>(y));
            }
            c.strokes.push_back(st);
        }
        out.push_back(c);
    }
    return out;
}

BitImage toBits(const std::vector<std::string>& rows, int w, int h) {
    BitImage b;
    if (!b.create(w, h)) return b;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            if (rows[static_cast<size_t>(y)][static_cast<size_t>(x)] == '#') b.set(x, y);
    return b;
}
}  // namespace

TEST(centerline_bitset_reads_clear_outside_and_counts) {
    BitImage b;
    CHECK(!b.create(0, 5));
    REQUIRE(b.create(13, 3));
    CHECK_EQ(b.stride(), 2u);
    b.set(0, 0);
    b.set(12, 2);
    b.set(7, 1);
    CHECK(b.get(12, 2) && b.get(7, 1) && !b.get(8, 1));
    CHECK(!b.get(-1, 0) && !b.get(13, 2) && !b.get(0, 3));
    CHECK_EQ(b.count(), 3u);
    b.reset(7, 1);
    CHECK_EQ(b.count(), 2u);
    CHECK_EQ(BitImage::bytesFor(519, 348), 65u * 348u);
}

TEST(centerline_thinning_matches_the_prototype) {
    const auto cases = loadCases();
    REQUIRE(cases.size() == 3u);
    for (const auto& c : cases) {
        BitImage m = toBits(c.mask, c.w, c.h);
        REQUIRE(thinZhangSuen(m));
        int diff = 0;
        for (int y = 0; y < c.h; y++)
            for (int x = 0; x < c.w; x++) diff += m.get(x, y) != (c.skeleton[static_cast<size_t>(y)][static_cast<size_t>(x)] == '#');
        if (diff) printf("    %s: %d pixels differ\n", c.name.c_str(), diff);
        CHECK_EQ(diff, 0);
    }
}

TEST(centerline_trace_gives_the_prototypes_strokes_in_its_order) {
    for (const auto& c : loadCases()) {
        const BitImage skel = toBits(c.skeleton, c.w, c.h);
        std::vector<Stroke> got;
        CenterlineStats st;
        REQUIRE_OK(traceCenterlines(skel, c.opt, [&](const Stroke& s) {
            got.push_back(s);
            return true;
        }, &st));
        CHECK_EQ(got.size(), c.strokes.size());
        CHECK_EQ(st.strokes, got.size());
        size_t bad = 0;
        for (size_t i = 0; i < std::min(got.size(), c.strokes.size()); i++) {
            bool same = got[i].size() == c.strokes[i].size();
            for (size_t k = 0; same && k < got[i].size(); k++)
                same = std::fabs(got[i][k].x - c.strokes[i][k].x) < 1e-3f && std::fabs(got[i][k].y - c.strokes[i][k].y) < 1e-3f;
            if (!same && bad++ < 3) printf("    %s: stroke %zu differs (%zu vs %zu points)\n", c.name.c_str(), i, got[i].size(), c.strokes[i].size());
        }
        CHECK_EQ(bad, 0u);
    }
}

TEST(centerline_smoothing_and_simplification_pieces) {
    // a straight staircase simplifies to its two ends
    Stroke s;
    for (int i = 0; i <= 20; i++) s.emplace_back(static_cast<float>(i), static_cast<float>(i / 2));
    Stroke q = s;
    smoothChain(q);
    CHECK_EQ(q.front().x, 0.0f);
    CHECK_EQ(q.back().x, 20.0f);
    Stroke out;
    approxPolyDP(q, 0.6, false, out);
    CHECK_EQ(out.size(), 2u);
    // a corner keeps its corner
    Stroke corner{Pt(0, 0), Pt(5, 0), Pt(10, 0), Pt(10, 5), Pt(10, 10)};
    approxPolyDP(corner, 0.3, false, out);
    REQUIRE(out.size() == 3u);
    CHECK_EQ(out[1].x, 10.0f);
    CHECK_EQ(out[1].y, 0.0f);
    // fewer than three points are kept as they are
    Stroke two{Pt(1, 1), Pt(2, 2)};
    approxPolyDP(two, 5, false, out);
    CHECK_EQ(out.size(), 2u);
}

TEST(centerline_memory_is_bounded_and_cancel_stops) {
    // A dense mask: the trace's own memory beyond the skeleton stays small
    // (no list of nodes: they are recognised from the skeleton).
    BitImage m;
    REQUIRE(m.create(200, 120));
    Rng rng(3);
    for (int i = 0; i < 4000; i++) m.set(static_cast<int>(rng.range(0, 199.99)), static_cast<int>(rng.range(0, 119.99)));
    for (int y = 10; y < 110; y += 7)
        for (int x = 5; x < 195; x++) m.set(x, y);
    REQUIRE(thinZhangSuen(m));
    size_t strokes = 0;
    {
        HeapBudget budget(32 * 1024);   // node list, chain, simplification: far below the skeleton's own 3 KB x 10
        REQUIRE_OK(traceCenterlines(m, CenterlineOptions(), [&](const Stroke&) {
            strokes++;
            return true;
        }));
        if (getenv("SOT_MEMLAB")) printf("LAB trace peak %zu bytes, %zu strokes\n", budget.used(), strokes);
        CHECK_EQ(heapFailures(), 0u);
    }
    CHECK(strokes > 100u);
    Progress p;
    p.cancel = true;
    CHECK(traceCenterlines(m, CenterlineOptions(), [&](const Stroke&) { return true; }, nullptr, &p).code ==
          ErrorCode::Cancelled);
    size_t n = 0;
    CHECK(traceCenterlines(m, CenterlineOptions(), [&](const Stroke&) { return ++n < 5; }).code == ErrorCode::Cancelled);
    BitImage again;
    REQUIRE(again.create(20, 20));
    for (int y = 2; y < 18; y++)
        for (int x = 2; x < 18; x++) again.set(x, y);
    CHECK(!thinZhangSuen(again, &p));   // cancelled
}

TEST(centerline_pathological_masks_checkerboard_and_solid) {
    // A checkerboard: every pixel touches only diagonal neighbours, which the
    // staircase rule keeps; a solid block thins to its medial line. Both trace
    // without failing, within bounded memory, and in finite time.
    for (int kind = 0; kind < 2; kind++) {
        BitImage m;
        REQUIRE(m.create(120, 90));
        for (int y = 0; y < 90; y++)
            for (int x = 0; x < 120; x++)
                if (kind == 1 || ((x + y) & 1)) m.set(x, y);
        REQUIRE(thinZhangSuen(m));
        size_t strokes = 0, points = 0;
        HeapBudget budget(16 * 1024);
        REQUIRE_OK(traceCenterlines(m, CenterlineOptions(), [&](const Stroke& s) {
            strokes++;
            points += s.size();
            return true;
        }));
        CHECK_EQ(heapFailures(), 0u);
        if (kind == 1) CHECK(strokes >= 1u && strokes < 10u);
        if (getenv("SOT_MEMLAB")) printf("LAB %s: %zu strokes, %zu points, peak %zu bytes\n", kind ? "solid" : "checkerboard", strokes, points, budget.used());
    }
}

// The on-device line drawing, stages A-C and the ink map
// (core/drawing/line_drawing.h; ADR-000215): the C++ port against the
// Python prototype's output for a piece of a gallery picture's canvas
// (tests/unit/line_drawing/fixtures.txt, made by make_fixtures.py from
// evidence/VER-000090/proto.py), memory and cancel.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <sstream>
#include <string>
#include <vector>

#include "alloc_track.h"
#include "common/util.h"
#include "drawing/line_drawing.h"
#include "drawing/stroke_store.h"
#include "fixtures.h"
#include "image/convert.h"
#include "image/decode.h"
#include "platform/posix_fs.h"
#include "test.h"

using namespace sot;
using namespace sot_test;

namespace {
struct Mask {
    int w = 0, h = 0;
    std::vector<std::string> rows;
    bool get(int x, int y) const {
        const char c = rows[static_cast<size_t>(y)][static_cast<size_t>(x / 4)];
        const int v = c >= 'a' ? c - 'a' + 10 : c - '0';
        return (v >> (x % 4)) & 1;
    }
};

struct LineCase {
    std::string pid;
    int srcW = 0, srcH = 0, w = 0, h = 0, cell = 0;
    double K = 1;
    std::vector<uint8_t> canvas;
    Mask edge, tone[2], ink;
    std::vector<Stroke> strokes;
};

std::vector<LineCase> loadCases() {
    std::vector<LineCase> out;
    std::string text;
    if (!readHostFile(std::string(SOT_SOURCE_DIR) + "/tests/unit/line_drawing/fixtures.txt", text)) return out;
    std::istringstream in(text);
    std::string line;
    auto readMask = [&](Mask& m) {
        std::getline(in, line);
        std::istringstream hdr(line);
        std::string name;
        hdr >> name >> m.w >> m.h;
        for (int y = 0; y < m.h; y++) {
            std::getline(in, line);
            m.rows.push_back(line);
        }
    };
    while (std::getline(in, line)) {
        if (line.rfind("case ", 0) != 0) continue;
        LineCase c;
        std::istringstream hdr(line.substr(5));
        hdr >> c.pid >> c.srcW >> c.srcH >> c.w >> c.h >> c.K >> c.cell;
        std::getline(in, line);   // canvas
        for (int y = 0; y < c.srcH; y++) {
            std::getline(in, line);
            for (int x = 0; x < c.srcW; x++) c.canvas.push_back(static_cast<uint8_t>(std::strtol(line.substr(static_cast<size_t>(2 * x), 2).c_str(), nullptr, 16)));
        }
        readMask(c.edge);
        readMask(c.tone[0]);
        readMask(c.tone[1]);
        readMask(c.ink);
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

int differences(const BitImage& got, const Mask& want) {
    if (got.width() != want.w || got.height() != want.h) return -1;
    int diff = 0;
    for (int y = 0; y < want.h; y++)
        for (int x = 0; x < want.w; x++) diff += got.get(x, y) != want.get(x, y);
    return diff;
}

const LineTier& tierFor(double K) {
    for (const auto& t : lineTiers())
        if (std::fabs(t.K - K) < 1e-9) return t;
    return lineTiers().front();
}
}  // namespace

TEST(line_drawing_tiers_follow_the_free_memory) {
    REQUIRE(lineTiers().size() == 5u);
    CHECK_EQ(chooseLineTier(static_cast<size_t>(-1))->number, 1);
    CHECK_EQ(chooseLineTier(44 * 1024)->number, 1);
    CHECK_EQ(chooseLineTier(44 * 1024 - 1)->number, 2);
    CHECK_EQ(chooseLineTier(20 * 1024)->number, 3);
    CHECK_EQ(chooseLineTier(7 * 1024)->number, 5);
    CHECK(chooseLineTier(6 * 1024) == nullptr);
    int w, h;
    lineWorkingSize(160, 107, 1.0, 519, 348, w, h);
    CHECK_EQ(w, 519);
    CHECK_EQ(h, 347);
}

TEST(line_drawing_masks_match_the_prototype) {
    const auto cases = loadCases();
    REQUIRE(cases.size() == 2u);
    LineDrawingParams prm;
    for (const auto& c : cases) {
        BitImage edge, tone0, tone1;
        REQUIRE_OK(lineEdgeMask(c.canvas.data(), c.srcW, c.srcH, c.srcW, c.w, c.h, c.K, prm, edge));
        REQUIRE(removeSpecks(edge, (prm.speck * c.K) * (prm.speck * c.K)));
        REQUIRE_OK(lineToneMask(c.canvas.data(), c.srcW, c.srcH, c.srcW, c.w, c.h, c.K, prm, prm.levels[0], tone0));
        REQUIRE_OK(lineToneMask(c.canvas.data(), c.srcW, c.srcH, c.srcW, c.w, c.h, c.K, prm, prm.levels[1], tone1));
        InkMap ink;
        REQUIRE_OK(lineInkMap(c.canvas.data(), c.srcW, c.srcH, c.srcW, c.w, c.h, c.K, prm, c.cell, ink));
        const int de = differences(edge, c.edge), d0 = differences(tone0, c.tone[0]), d1 = differences(tone1, c.tone[1]);
        int di = 0;
        for (int y = 0; y < c.ink.h; y++)
            for (int x = 0; x < c.ink.w; x++) di += ink.dark(x * ink.cell(), y * ink.cell()) != c.ink.get(x, y);
        printf("    K %.2f: edge %d, tone %d / %d, ink %d differing pixels (edge %zu set)\n", c.K, de, d0, d1, di, edge.count());
        CHECK_EQ(de, 0);
        CHECK_EQ(d0, 0);
        CHECK_EQ(d1, 0);
        CHECK_EQ(di, 0);
    }
}

TEST(line_drawing_strokes_match_the_prototype) {
    const auto cases = loadCases();
    REQUIRE(!cases.empty());
    const LineCase& c = cases.front();
    REQUIRE(!c.strokes.empty());
    StrokeStore store;
    store.begin(nullptr, "", 0);
    InkMap ink;
    LineDrawingStats st;
    REQUIRE_OK(lineDrawingStrokes(c.canvas.data(), c.srcW, c.srcH, c.srcW, c.w, c.h, tierFor(c.K), LineDrawingParams(), store, ink, &st));
    REQUIRE_OK(store.finish());
    // The prototype keeps strokes the route drops (single points, zero length).
    std::vector<Stroke> want;
    for (const auto& s : c.strokes) {
        double l = 0;
        for (size_t i = 1; i < s.size(); i++) l += std::hypot(s[i].x - s[i - 1].x, s[i].y - s[i - 1].y);
        if (s.size() >= 2 && l >= 1e-3) want.push_back(s);
    }
    StrokeStore::Reader r;
    REQUIRE_OK(store.open(r));
    Stroke got;
    size_t i = 0, bad = 0;
    while (r.next(got)) {
        if (i < want.size()) {
            bool same = got.size() == want[i].size();
            for (size_t k = 0; same && k < got.size(); k++)   // the stroke IR keeps 1/8 pixel
                same = std::fabs(got[k].x - want[i][k].x) <= 0.0626f && std::fabs(got[k].y - want[i][k].y) <= 0.0626f;
            if (!same && bad++ < 3) printf("    stroke %zu differs\n", i);
        }
        i++;
    }
    printf("    %zu strokes (prototype %zu): %zu centre lines, %zu hatch strokes, %zu points\n", i, want.size(), st.lineStrokes,
           st.hatchStrokes, st.points);
    CHECK_EQ(i, want.size());
    CHECK_EQ(bad, 0u);
}

namespace {
// Stages A-C of a framed picture at one tier with the tier's need as the
// heap's cap, the strokes spilling to a file as on the device: on the
// internal store, under the pipeline's name for it (kStrokeScratchPrefix of
// core/application/app.cpp and "lines.scratch" of lineDrawingSet()), past
// the device's strokeMemoryBytes. The caller is in a BoardDir (fixtures.h),
// so the store's root is as long as the board's mount point and what the
// file system layer asks the heap for with every write is the board's: with
// the scratch directory as the root it was the source tree's path and the
// process id, which were in the peaks of the pictures that spill most
// (photo_detail at Tier 5: 5,624 bytes with a directory path of up to 80
// characters, 5,928 at 240) and, from a path of 242 characters on, refused
// "geometric" at Tier 5 as out of memory (REQ-CHAT-20261206-017).
// A run ends with nothing it made still held. A block that stayed would be
// something made on first use and kept for the life of the process: the
// first run of a process would count it and every later one would not, so a
// figure would depend on what ran before. Such a thing is to be made before
// the count starts.
struct StagesRun {
    Status status;
    size_t used = 0;   // the peak beyond the canvas and the strokes' write buffer
    LineDrawingStats st;
    size_t inkBytes = 0;
    bool spilled = false;   // the strokes went to the file: its writes are inside the count
};
StagesRun stagesWithinTheTier(const GrayImage& canvas, const LineTier& tier, int w, int h) {
    StagesRun r;
    const size_t before = heapLive();
    {
        PosixFileSystem fs(kBoardInternal);
        (void)fs.makeDir("/tmp");
        StrokeStore store;
        store.begin(&fs, "/tmp/strokes-lines.scratch", 2048);
        InkMap ink;
        {
            HeapBudget budget(tier.needs);
            try {
                r.status = lineDrawingStrokes(canvas.data(), canvas.width(), canvas.height(), canvas.width(), w, h, tier, LineDrawingParams(), store, ink, &r.st);
            } catch (const std::bad_alloc&) {
                r.status = Status(ErrorCode::OutOfMemory, "");
            }
            r.used = budget.used();
        }
        r.inkBytes = ink.bytes();
        r.spilled = store.onStorage();
    }
    if (r.status.ok() && heapLive() != before)   // (a failure's message is held by `r`)
        fail(__FILE__, __LINE__, "stages A-C left the heap at " + std::to_string(heapLive()) + " bytes in use, from " + std::to_string(before) +
                                     ": something made inside the count is still held");
    return r;
}

// A regression picture framed into the 160 px canvas, as the device has it.
bool framedPicture(const char* name, GrayImage& canvas) {
    std::string file;
    GrayImage full, stored;
    ConversionSettings cs;
    return readHostFile(std::string(SOT_SOURCE_DIR) + "/tests/image_regression/images/" + name + ".png", file) &&
           decodeImage(reinterpret_cast<const uint8_t*>(file.data()), file.size(), ResourceLimits::desktop(), full).ok() &&
           fitWithin(full, 160, stored).ok() && frameImage(stored, cs, 519.0 / 348.0, ResourceLimits::embedded(), canvas).ok();
}
}  // namespace

TEST(line_drawing_memory_stays_within_the_tier_and_never_holds_a_grey_image) {
    // The nine regression pictures framed into the 160 px canvas, at every
    // tier: the stages' own memory (beyond the canvas and the strokes' write
    // buffer) stays within the tier's need; a grey image at Tier 1's working
    // size alone would be 180 KB.
    const char* names[] = {"portrait", "landscape", "photo_detail", "logo", "line_drawing", "geometric", "high_contrast", "low_contrast", "fine_texture"};
    size_t worst[5] = {0, 0, 0, 0, 0};
    BoardDir dir("line_drawing_mem");
    REQUIRE(dir.entered);
    for (const char* name : names) {
        GrayImage canvas;
        REQUIRE(framedPicture(name, canvas));
        for (const auto& tier : lineTiers()) {
            int w, h;
            lineWorkingSize(canvas.width(), canvas.height(), tier.K, 519, 348, w, h);
            const StagesRun r = stagesWithinTheTier(canvas, tier, w, h);
            if (!r.status.ok()) printf("    %s tier %d: %s %s\n", name, tier.number, errorCodeName(r.status.code), r.status.message.c_str());
            CHECK_OK(r.status);
            worst[tier.number - 1] = std::max(worst[tier.number - 1], r.used);
            if (getenv("SOT_MEMLAB"))
                printf("LAB %s tier %d (%d x %d): peak %zu of %zu; nodes %zu, chain %zu, strokes %zu + %zu, points %zu, ink %zu B\n", name, tier.number, w, h,
                       r.used, tier.needs, r.st.nodes, r.st.longestChain, r.st.lineStrokes, r.st.hatchStrokes, r.st.points, r.inkBytes);
            CHECK(r.used <= tier.needs);
        }
    }
    if (getenv("SOT_MEMLAB"))
        printf("LAB stages A-C peaks per tier: %zu %zu %zu %zu %zu\n", worst[0], worst[1], worst[2], worst[3], worst[4]);
    dir.leave();
    removeHostTree(dir.path);
}

// The count is the same wherever the source tree is and whatever the process
// ran before (REQ-CHAT-20261206-017): the picture whose peaks had the
// scratch directory's path in them at every tier, in a scratch directory
// with a short name and in one whose name is 180 characters longer. Both
// times the stages ask the heap for the same blocks in the same order, so
// no figure counted there can differ. What ran before cannot reach a figure
// either: every run ends with nothing it made still held
// (stagesWithinTheTier), whichever case of the process is the first to run
// the stages.
TEST(line_drawing_memory_is_the_same_wherever_the_tree_is_and_whatever_ran_before) {
    GrayImage canvas;
    REQUIRE(framedPicture("photo_detail", canvas));
    std::vector<size_t> used[2];
    std::vector<uint64_t> asked[2];
    for (int k = 0; k < 2; k++) {
        BoardDir dir(k ? "line_drawing_dir-" + std::string(180, 'x') : std::string("line_drawing_dir"));
        REQUIRE(dir.entered);
        for (const auto& tier : lineTiers()) {
            int w, h;
            lineWorkingSize(canvas.width(), canvas.height(), tier.K, 519, 348, w, h);
            StagesRun r;
            asked[k].push_back(heapRequestsOf([&] { r = stagesWithinTheTier(canvas, tier, w, h); }));
            CHECK_OK(r.status);
            CHECK(r.spilled);
            used[k].push_back(r.used);
        }
        dir.leave();
        removeHostTree(dir.path);
    }
    CHECK(used[0] == used[1]);
    CHECK(asked[0] == asked[1]);
    if (getenv("SOT_MEMLAB"))
        for (size_t i = 0; i < used[0].size() && i < used[1].size(); i++)
            printf("LAB photo_detail tier %zu in two directories: peak %zu and %zu, requests %016llx and %016llx\n", i + 1, used[0][i], used[1][i],
                   static_cast<unsigned long long>(asked[0][i]), static_cast<unsigned long long>(asked[1][i]));
}

TEST(line_drawing_cancel_stops_every_stage) {
    GrayImage canvas;
    REQUIRE(canvas.create(64, 48, 200));
    for (int y = 10; y < 40; y++)
        for (int x = 8; x < 56; x++) canvas.at(x, y) = static_cast<uint8_t>(x * 4);
    for (int stopAfter = 0; stopAfter < 40; stopAfter += 3) {
        struct CountingProgress {
            Progress p;
            int calls = 0, limit = 0;
        } cp;
        cp.limit = stopAfter;
        cp.p.pause = [](void* ctx) {
            auto* c = static_cast<CountingProgress*>(ctx);
            if (++c->calls > c->limit) c->p.cancel = true;
        };
        cp.p.pauseCtx = &cp;
        StrokeStore store;
        store.begin(nullptr, "", 0);
        InkMap ink;
        Status s = lineDrawingStrokes(canvas.data(), 64, 48, 64, 208, 156, lineTiers().front(), LineDrawingParams(), store, ink, nullptr, &cp.p);
        CHECK(s.code == ErrorCode::Cancelled);
    }
}

TEST(line_drawing_blank_and_black_pictures) {
    // White: nothing to draw. Black: the hatching of both levels fills it.
    for (int v : {255, 0}) {
        GrayImage canvas;
        REQUIRE(canvas.create(40, 30, static_cast<uint8_t>(v)));
        StrokeStore store;
        store.begin(nullptr, "", 0);
        InkMap ink;
        LineDrawingStats st;
        REQUIRE_OK(lineDrawingStrokes(canvas.data(), 40, 30, 40, 130, 98, lineTiers().front(), LineDrawingParams(), store, ink, &st));
        if (v == 255) {
            CHECK_EQ(st.lineStrokes, 0u);
            CHECK_EQ(st.hatchStrokes, 0u);
        } else {   // XDoG takes a flat dark area as line: it thins to its medial line
            CHECK(st.lineStrokes < 10u);
            CHECK(st.hatchStrokes > 20u);
        }
    }
}

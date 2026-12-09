// Memory behaviour of the conversion pipeline with the device's limits.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <map>
#include <memory>
#include <new>
#include <set>

#include <fcntl.h>
#include <unistd.h>

#include "alloc_track.h"
#include "application/app.h"
#include "application/pipeline.h"
#include "common/arena.h"
#include "common/util.h"
#include "configuration/settings.h"
#include "drawing/line_drawing.h"
#include "drawing/planner.h"
#include "drawing/stroke_store.h"
#include "drawing/styles.h"
#include "image/bitset.h"
#include "image/looks.h"
#include "jobs/path_store.h"
#include "network/api.h"
#include "fixtures.h"
#include "platform/posix_fs.h"
#include "test.h"

using namespace sot;
using namespace sot_test;

namespace {
// The densest value of every setting: the worst case the UI allows.
ConversionSettings denseSettings(int algorithm, int style) {
    ConversionSettings s;
    s.set(Param::Algorithm, algorithm);
    s.set(Param::Style, style);
    s.set(Param::Detail, 10);
    s.set(Param::Simplify, 0);
    s.set(Param::Quality, 0);
    s.set(Param::RasterSpacing, 1);
    s.set(Param::RasterAmplitude, 100);
    s.set(Param::HatchLayers, 4);
    s.set(Param::HatchSpacing, 2);
    s.set(Param::HatchAdaptive, 0);
    s.set(Param::SketchPasses, 4);
    s.set(Param::SketchIrregularity, 100);
    s.set(Param::OutlineDensity, 100);
    s.set(Param::ShadingDensity, 100);
    s.set(Param::ContourSimplify, 0);
    s.set(Param::ContourMinLength, 2);
    s.set(Param::EdgeThreshold, 5);
    s.set(Param::EdgeBlur, 0);
    s.set(Param::HalftoneSpacing, 3);
    s.set(Param::HalftoneDot, 150);
    s.set(Param::StippleDensity, 100);
    s.set(Param::StippleSpacing, 1);
    s.set(Param::BayerSize, 0);
    return s;
}

struct StageTrace {
    size_t base = 0;
    std::string text;
    static void hook(const char* stage, void* ctx) {
        StageTrace* t = static_cast<StageTrace*>(ctx);
        char buf[64];
        snprintf(buf, sizeof(buf), " %s=%zuk", stage, (heapPeak() - t->base) / 1024);
        t->text += buf;
        heapResetPeak();
    }
};
}  // namespace

// Exploration aid: SOT_MEMLAB=1 prints the peak heap of every algorithm x
// style at the densest settings (C++ heap only; images are malloc'ed and are
// w*h bytes each).
TEST(memory_lab_prints_peaks_when_asked) {
    if (!getenv("SOT_MEMLAB")) return;
    const size_t cap = getenv("SOT_MEMLAB_CAP") ? static_cast<size_t>(atol(getenv("SOT_MEMLAB_CAP"))) : 0;
    for (const auto& art : sampleArtworks()) {
        for (int a = 0; a < static_cast<int>(Algorithm::Count); a++)
            for (int st = 0; st < static_cast<int>(Style::Count); st++) {
                if (!isCompatible(static_cast<Algorithm>(a), static_cast<Style>(st))) continue;
                if (static_cast<Algorithm>(a) == Algorithm::Vector) continue;   // no picture to convert (measured with an SVG below)
                PosixFileSystem fs(scratchDir("memlab"));
                (void)fs.makeDir("/tmp");
                PipelineInput in;
                GrayImage big, src;
                big.create(240, 172, 255);
                art.render(big);
                (void)resizeImage(big, 160, 115, src);
                in.source = &src;
                in.settings = denseSettings(a, st);
                in.limits = ResourceLimits::embedded();
                if (getenv("SOT_MEMLAB_LOW")) in.limits.maxWorkingWidth = in.limits.lowMemoryWorkingWidth;
                if (getenv("SOT_MEMLAB_WORK")) in.limits.workMemoryBytes = static_cast<size_t>(atol(getenv("SOT_MEMLAB_WORK")));
                in.scratchFs = &fs;
                in.scratchPrefix = "/tmp/strokes-";
                PathStore path;
                path.begin(&fs, "/tmp/path.scratch", in.limits.pathMemoryBytes, 2u * 1024u * 1024u);
                in.pathSink = &path;
                StageTrace trace;
                in.trace = &StageTrace::hook;
                in.traceCtx = &trace;
                PipelineOutput out;
                heapResetPeak();
                trace.base = heapLive();
                if (cap) heapSetCap(heapLive() + cap);
                Status r;
                try {
                    r = runConversionPipeline(in, out);
                } catch (const std::bad_alloc&) {
                    r = makeError(ErrorCode::OutOfMemory, "bad_alloc");
                }
                heapSetCap(0);
                printf("LAB %-14s %-9s %-13s %-8s pts %6u |%s\n", art.name, algorithmKey(static_cast<Algorithm>(a)), styleKey(static_cast<Style>(st)),
                       r.ok() ? "ok" : r.message.substr(0, 30).c_str(), static_cast<unsigned>(path.points()), trace.text.c_str());
            }
    }
}

namespace {
GrayImage sampleImage(const SampleArtwork& art) {
    GrayImage big, src;
    big.create(240, 172, 255);
    art.render(big);
    (void)resizeImage(big, 160, 115, src);
    return src;
}

// A full conversion with the device's limits, working memory `work` bytes,
// under a hard cap on the C++ heap. Returns the status; a bad_alloc that
// escapes is reported as OutOfMemory.
// A dense SVG line drawing, for the "lines" look (Algorithm::Vector): a
// spiral of 12,000 points in pieces of 400 and 400 small circles, drawn as
// written (as tools/vectorize writes them) or ordered by the planner.
std::string denseSvg(bool asWritten) {
    std::string s = "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 1000 700'";
    if (asWritten) s += " data-sot-order='as-written'";
    s += ">";
    const int n = 12000;
    char buf[64];
    for (int i = 0; i < n - 1; i += 399) {
        s += "<path d='M";
        for (int k = i; k <= std::min(i + 399, n - 1); k++) {
            const double t = k * 0.02, r = 5 + k * 0.028;
            snprintf(buf, sizeof buf, "%s%.1f %.1f", k == i ? "" : " L", 500 + r * std::cos(t), 350 + r * 0.68 * std::sin(t));
            s += buf;
        }
        s += "'/>";
    }
    for (int c = 0; c < 400; c++) {
        snprintf(buf, sizeof buf, "<circle cx='%d' cy='%d' r='6'/>", 20 + (c % 40) * 24, 20 + (c / 40) * 66);
        s += buf;
    }
    return s + "</svg>";
}

Status deviceConversion(const GrayImage& source, const ConversionSettings& settings, size_t work, size_t capBytes, bool lowWidth,
                        IFileSystem& fs, PathStore& path, PathStats* stats = nullptr, size_t* peak = nullptr) {
    PipelineInput in;
    GrayImage src = source;
    in.source = &src;
    in.settings = settings;
    // On the device the SVG is read from the memory card: its text is not on the heap.
    std::unique_ptr<StringReadStream> svg;
    if (settings.algorithm() == Algorithm::Vector) {
        svg.reset(new StringReadStream(denseSvg(lowWidth)));
        in.vectorSource = svg.get();
    }
    in.limits = ResourceLimits::embedded();
    in.limits.workMemoryBytes = work;
    if (lowWidth) in.limits.maxWorkingWidth = in.limits.lowMemoryWorkingWidth;
    path.begin(&fs, "/tmp/path.scratch", in.limits.pathMemoryBytes, 2u * 1024u * 1024u);
    in.pathSink = &path;
    in.scratchFs = &fs;
    in.scratchPrefix = "/tmp/strokes-";
    PipelineOutput out;
    Status r;
    {
        HeapBudget budget(capBytes);
        try {
            r = runConversionPipeline(in, out);
            if (r.ok()) r = path.finish();
        } catch (const std::bad_alloc&) {
            r = makeError(ErrorCode::OutOfMemory, "bad_alloc");
        }
        if (peak) *peak = budget.used();
    }
    if (stats) *stats = out.stats;
    return r;
}
}  // namespace

// The heap a conversion may take on the device, as the test runner counts it:
// operator new and, since REQ-CHAT-20261205-018 step 2.2, malloc (the working
// canvas, the mask, the edge and tracing copies are GrayImages, allocated with
// malloc). 64-bit host figures, an upper estimate of the device's.
//   * 160 px runs only while at least lowMemoryThreshold (110 KiB) is free,
//     of which kHeapReserve (20 KiB, core/application/app.cpp) stays for
//     everything else: 90 KiB.
//   * 112 px is what runs with the access point on: about 87 KB free after
//     start (docs/CYD_CONFIGURATION.md) minus the same reserve: 64 KiB.
// Measured 2026-12-05 (work memory 12 KiB): worst 89,944 B at 160 px and
// 58,272 B at 112 px, both halftone + connected.
const size_t kConversionHeap160 = 90 * 1024;
const size_t kConversionHeap112 = 64 * 1024;
// What a line drawing takes beside its tier's work memory (set from the
// measurement below, rounded up).
const size_t kLineDrawingFixedHeap = 40 * 1024;

TEST(memory_the_heap_accounting_counts_malloc_as_well_as_operator_new) {
    if (!heapCountsMalloc()) {
        printf("NOTE: this linker has no --wrap; only operator new is counted\n");
        return;
    }
    {
        HeapBudget budget(1024 * 1024);
        GrayImage img;   // its pixels come from malloc (core/image/image.cpp)
        REQUIRE(img.create(160, 114));
        CHECK(budget.used() >= 160u * 114u);
        void* p = std::malloc(5000);
        void* q = std::realloc(p, 20000);
        REQUIRE(q != nullptr);
        CHECK(budget.used() >= 160u * 114u + 20000u);
        std::free(q);
        void* z = std::calloc(100, 50);
        REQUIRE(z != nullptr);
        CHECK(static_cast<unsigned char*>(z)[4999] == 0);
        std::free(z);
    }
    {
        HeapBudget budget(16 * 1024);   // a cap refuses malloc as the device does: NULL, no exception
        GrayImage img;
        CHECK(!img.create(160, 114));
        CHECK(heapFailures() >= 1u);
        char* p = static_cast<char*>(std::malloc(1000));
        REQUIRE(p != nullptr);
        void* grown = std::realloc(p, 64 * 1024);
        CHECK(grown == nullptr);   // refused: the old block stays valid
        if (grown == nullptr) {
            p[999] = 1;
            std::free(p);
        } else {
            std::free(grown);
        }
    }
}

// The request: no combination the UI allows may end in "not enough memory".
// Every algorithm x style at its densest settings, on every built-in
// artwork, with the working memory of a device whose access point is running
// and a hard cap on the heap (the storage is on disk, so it is not counted).
TEST(memory_every_style_at_its_densest_converts_within_the_device_heap) {
    PosixFileSystem fs(scratchDir("memcap"));
    (void)fs.makeDir("/tmp");
    size_t worst[2] = {0, 0};
    int runs = 0;
    for (const auto& art : sampleArtworks()) {
        const GrayImage src = sampleImage(art);
        for (int a = 0; a < static_cast<int>(Algorithm::Count); a++)
            for (int st = 0; st < static_cast<int>(Style::Count); st++) {
                if (!isCompatible(static_cast<Algorithm>(a), static_cast<Style>(st))) continue;
                for (int low = 0; low < 2; low++) {
                    PathStore path;
                    PathStats stats;
                    size_t peak = 0;
                    // 12 KiB of working memory; the heap is capped as on the device (above).
                    const size_t cap = low ? kConversionHeap112 : kConversionHeap160;
                    Status r = deviceConversion(src, denseSettings(a, st), 12 * 1024, cap, low != 0, fs, path, &stats, &peak);
                    if (!r.ok()) fail(__FILE__, __LINE__, std::string(art.name) + " / " + algorithmKey(static_cast<Algorithm>(a)) + " / " +
                                                              styleKey(static_cast<Style>(st)) + ": " + r.message);
                    CHECK(path.points() >= 2);
                    worst[low] = std::max(worst[low], peak);
                    runs++;
                }
            }
    }
    if (getenv("SOT_MEMLAB")) printf("LAB densest conversion heap: %zu B at 160 px, %zu B at 112 px\n", worst[0], worst[1]);
    CHECK_EQ(runs, 4 * 19 * 2);   // 19 compatible algorithm x style pairs (the last two: SVG lines and the line drawing, as outlines)
    CHECK(worst[0] <= kConversionHeap160);
    CHECK(worst[1] <= kConversionHeap112);
    // The working images are counted: two full images (tone and mask) at least.
    if (heapCountsMalloc()) CHECK(worst[1] >= 2u * 112u * 80u);
    std::vector<FileInfo> left;
    (void)fs.list("/tmp", left);
    for (const auto& f : left) CHECK(f.name.find("strokes-") == std::string::npos);   // the stroke scratch files are gone
}

// The line drawing (ADR-000215) at each tier with exactly the tier's work
// memory, on the built-in samples at the device's limits: the whole
// conversion (canvas, stages A-C, route, planning, the path's buffer) stays
// within the device's conversion heap, and above the tier's need by no more
// than its fixed part (the 160 px canvas, the stroke and path buffers, the
// planner). SOT_MEMLAB=1 prints the peaks (64-bit host figures).
TEST(memory_line_drawing_at_each_tier_converts_within_the_device_heap) {
    PosixFileSystem fs(scratchDir("memlines"));
    (void)fs.makeDir("/tmp");
    const ConversionSettings* lines = findBuiltinProfile("Lines");
    REQUIRE(lines != nullptr);
    std::string lab;
    for (const LineTier& tier : lineTiers()) {
        size_t worst = 0;
        for (const auto& art : sampleArtworks()) {
            const GrayImage src = sampleImage(art);
            PathStore path;
            PathStats stats;
            size_t peak = 0;
            Status r = deviceConversion(src, *lines, tier.needs, kConversionHeap160, false, fs, path, &stats, &peak);
            if (!r.ok()) fail(__FILE__, __LINE__, std::string(art.name) + " at tier " + std::to_string(tier.number) + ": " + r.message);
            CHECK(path.points() >= 2);
            worst = std::max(worst, peak);
        }
        CHECK(worst <= kConversionHeap160);
        CHECK(worst <= tier.needs + kLineDrawingFixedHeap);
        char buf[64];
        snprintf(buf, sizeof(buf), " tier %d %zu B", tier.number, worst);
        lab += buf;
    }
    if (getenv("SOT_MEMLAB")) printf("LAB line drawing conversion heap:%s\n", lab.c_str());
}

// REQ-CHAT-20261205-018 step 2.1: the platform is told where each conversion
// stage starts (the device records the heap's lowest point per stage), and
// the last stage is closed however the conversion ends.
TEST(memory_conversion_stages_are_marked_for_the_platform_and_closed_on_every_exit) {
    std::vector<std::string> marks;
    auto convert = [&](bool withPath, size_t capBytes) {
        marks.clear();
        GrayImage src = sampleImage(sampleArtworks()[0]);
        PipelineInput in;
        in.source = &src;
        in.settings = denseSettings(static_cast<int>(Algorithm::Halftone), static_cast<int>(Style::Connected));
        in.withPath = withPath;
        in.limits = ResourceLimits::embedded();
        in.limits.stageMark = [](void* ctx, const char* stage) { static_cast<std::vector<std::string>*>(ctx)->push_back(stage ? stage : "<end>"); };
        in.limits.stageMarkCtx = &marks;
        marks.reserve(16);   // the recording itself never allocates under the cap
        bool ok = false;
        {
            PipelineOutput out;
            std::unique_ptr<HeapBudget> budget(capBytes ? new HeapBudget(capBytes) : nullptr);
            try {
                ok = runConversionPipeline(in, out).ok();
            } catch (const std::bad_alloc&) {
                ok = false;
            }
        }
        return ok;
    };
    REQUIRE(convert(true, 0));
    const std::vector<std::string> full = {"frame", "convert", "strokes", "plan", "estimate", "done", "<end>"};
    CHECK(marks == full);
    REQUIRE(convert(false, 0));   // preview only: no path stages
    CHECK(marks == std::vector<std::string>({"frame", "convert", "<end>"}));
    CHECK(!convert(true, 20 * 1024));   // runs out of memory part-way
    REQUIRE(marks.size() >= 2u);
    CHECK_EQ(marks.front(), std::string("frame"));
    CHECK_EQ(marks.back(), std::string("<end>"));
    CHECK_EQ(std::count(marks.begin(), marks.end(), std::string("<end>")), 1);
}

TEST(memory_stroke_store_returns_exactly_what_was_stored_from_memory_or_storage) {
    std::vector<Stroke> strokes;
    for (int i = 0; i < 300; i++) {
        Stroke s;
        for (int k = 0; k <= i % 37; k++) s.push_back(Pt(static_cast<float>(i) + 0.125f * static_cast<float>(k), static_cast<float>(k) * 1.5f - 3.0f));
        strokes.push_back(s);
    }
    for (int onStorage = 0; onStorage < 2; onStorage++) {
        MemFileSystem fs(2 * 1024 * 1024);
        (void)fs.makeDir("/tmp");
        StrokeStore store;
        store.begin(onStorage ? &fs : nullptr, "/tmp/s.scratch", 512);
        for (const auto& s : strokes) REQUIRE(store.add(s));
        Stroke none;
        CHECK(store.add(none));                              // an empty stroke is ignored
        REQUIRE(store.finish().ok());
        CHECK_EQ(store.count(), 300u);
        CHECK_EQ(store.onStorage(), onStorage != 0);
        CHECK_EQ(fs.exists("/tmp/s.scratch"), onStorage != 0);
        StrokeStore::Reader r, loader;
        REQUIRE(store.open(r).ok());
        REQUIRE(store.open(loader).ok());
        std::vector<StrokeInfo> infos;
        StrokeInfo info;
        while (r.nextInfo(info)) infos.push_back(info);
        CHECK(!r.failed());
        REQUIRE(infos.size() == strokes.size());
        // random access: backwards
        for (size_t i = infos.size(); i-- > 0;) {
            Stroke got;
            REQUIRE(loader.load(infos[i], got));
            REQUIRE(got.size() == strokes[i].size());
            CHECK(memcmp(got.data(), strokes[i].data(), got.size() * sizeof(Pt)) == 0);
            CHECK(infos[i].first.x == strokes[i].front().x && infos[i].last.y == strokes[i].back().y);
        }
        store.clear();
        CHECK(!fs.exists("/tmp/s.scratch"));                 // the scratch file goes with the store
    }
}

TEST(memory_stroke_store_reports_full_storage) {
    MemFileSystem fs(6 * 1024);
    (void)fs.makeDir("/tmp");
    StrokeStore store;
    store.begin(&fs, "/tmp/s.scratch", 256);
    Stroke s(40, Pt(1, 2));
    bool ok = true;
    for (int i = 0; i < 100 && ok; i++) ok = store.add(s);
    CHECK(!ok);
    CHECK(store.failure().code == ErrorCode::StorageFull);
    CHECK(store.failure().message.find("Storage is full") != std::string::npos);
    CHECK(!store.finish().ok());
}

// Planning from a store gives the path of planning from memory. With
// Shortest joins (the default, and every look) an unordered set is routed
// (REQ-CHAT-20261206-001) and PlanOptions::orderBatch is not used: what
// follows the working memory there is the route (SOT-IMG-004). The batch
// belongs to the greedy order, which is what the Artistic connect of the full
// interface and routing off (tests and comparisons) use: over an index of
// stroke ends, the plain greedy order when everything fits in one batch, and
// every stroke still drawn exactly once when it does not.
TEST(memory_stored_strokes_are_ordered_like_in_memory_and_in_batches) {
    std::vector<Stroke> strokes;
    Rng rng(7);
    for (int i = 0; i < 180; i++) {
        // on the stroke IR's 1/8-pixel grid, where a stored point is the point itself
        float x = strokeIrRound(static_cast<float>(rng.range(2, 98))), y = strokeIrRound(static_cast<float>(rng.range(2, 98)));
        strokes.push_back({Pt(x, y), Pt(x + 1.5f, y + 0.5f), Pt(x + 3.0f, y)});
    }
    // Styles produce strokes row after row; a batch is then a local group.
    std::sort(strokes.begin(), strokes.end(), [](const Stroke& a, const Stroke& b) { return a[0].y < b[0].y; });
    PlanOptions opt;
    opt.drawWidth = 500;
    opt.drawHeight = 500;
    opt.simplifyTenths = 0;
    auto plan = [&](bool stored, bool routed, size_t batch, std::vector<IPt>& path, PathStats& stats) {
        std::vector<StrokeSet> sets(1);
        if (stored) {
            sets[0].store = std::make_shared<StrokeStore>();
            for (const auto& s : strokes) sets[0].store->add(s);
            (void)sets[0].store->finish();
        } else {
            sets[0].strokes = strokes;
        }
        PlanOptions o = opt;
        o.routeJoins = routed;
        o.orderBatch = batch;
        return planPath(sets, 100, 100, o, path, stats);
    };
    // Routed: the same line from memory and from a store, whatever the batch.
    std::vector<IPt> routedInMemory, routedStored;
    PathStats r0, r1;
    REQUIRE(plan(false, true, static_cast<size_t>(-1), routedInMemory, r0).ok());
    REQUIRE(plan(true, true, 16, routedStored, r1).ok());
    REQUIRE(routedInMemory.size() > 180);
    CHECK(routedInMemory == routedStored);
    // The greedy order: from memory, from a store in one batch, and in batches of 16.
    std::vector<IPt> inMemory, oneBatch, batched;
    PathStats s0, s1, s2;
    REQUIRE(plan(false, false, static_cast<size_t>(-1), inMemory, s0).ok());
    REQUIRE(plan(true, false, static_cast<size_t>(-1), oneBatch, s1).ok());
    REQUIRE(plan(true, false, 16, batched, s2).ok());
    REQUIRE(inMemory.size() == oneBatch.size());
    CHECK(memcmp(inMemory.data(), oneBatch.data(), inMemory.size() * sizeof(IPt)) == 0);
    CHECK(!(inMemory == routedInMemory));   // the greedy order is not the route
    CHECK(!(batched == oneBatch));          // the batch is in effect
    CHECK_EQ(s2.strokes, 180u);
    // every stroke's middle point is on the batched path
    std::set<std::pair<int, int>> seen;
    for (const IPt& p : batched) seen.insert({p.x, p.y});
    for (const auto& s : strokes)
        CHECK(seen.count({static_cast<int>(std::lround(s[1].x * 5.0)), static_cast<int>(std::lround(s[1].y * 5.0))}) == 1);
    CHECK(s2.length < s0.length * 2.0);                      // batches cost some travel, not an order of magnitude
    printf("  greedy: %.0f units in one batch, %.0f in batches of 16; routed: %.0f\n", s0.length, s2.length, r0.length);
}

TEST(memory_connected_path_in_bands_visits_every_mark_once) {
    Converted c;
    c.tone = filledImage(120, 90, 128);
    c.mask = filledImage(120, 90, 255);
    Rng rng(3);
    size_t marks = 0;
    for (int y = 0; y < 90; y++)
        for (int x = 0; x < 120; x++)
            if (rng.uniform() < 0.3) { c.mask.at(x, y) = 0; marks++; }
    for (size_t band : {static_cast<size_t>(-1), static_cast<size_t>(300)}) {
        StrokeSet set;
        REQUIRE(connectedPath(c, 1, 1, band, set).ok());
        CHECK_EQ(set.estimatedPoints, marks);
        std::map<std::pair<int, int>, int> seen;
        Stroke piece;
        size_t n = 0;
        while (set.generator(piece))
            for (const Pt& p : piece) { seen[{static_cast<int>(p.x), static_cast<int>(p.y)}]++; n++; }
        CHECK_EQ(n, marks);
        CHECK_EQ(seen.size(), marks);
    }
}

namespace {
const size_t kNoLimit = static_cast<size_t>(-1);

// The strokes of a set, from its store or its vector.
std::vector<Stroke> strokesOf(const StrokeSet& set) {
    if (!set.store) return set.strokes;
    std::vector<Stroke> v;
    StrokeStore::Reader r;
    if (!set.store->open(r).ok()) return v;
    Stroke s;
    while (r.next(s)) v.push_back(s);
    return v;
}

// The lines of a set: every stroke with the strokes that continue it, each
// beginning on the point the one before ended on, put end to end.
std::vector<Stroke> linesOf(const std::vector<Stroke>& strokes) {
    std::vector<Stroke> lines;
    for (const Stroke& s : strokes) {
        if (s.empty()) continue;
        if (!lines.empty() && lines.back().back().x == s.front().x && lines.back().back().y == s.front().y)
            lines.back().insert(lines.back().end(), s.begin() + 1, s.end());
        else
            lines.push_back(s);
    }
    return lines;
}

// The same strokes: as many, in the same order, every point bit for bit.
bool samePoints(const std::vector<Stroke>& a, const std::vector<Stroke>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); i++)
        if (a[i].size() != b[i].size() || memcmp(a[i].data(), b[i].data(), a[i].size() * sizeof(Pt)) != 0) return false;
    return true;
}

// Every line segment of a set, the direction and the order taken out, sorted:
// what is drawn, whatever strokes it is divided into.
std::vector<std::array<float, 4>> segmentsOf(const std::vector<Stroke>& strokes) {
    std::vector<std::array<float, 4>> segs;
    for (const Stroke& s : strokes)
        for (size_t i = 1; i < s.size(); i++) {
            std::array<float, 4> g = {s[i - 1].x, s[i - 1].y, s[i].x, s[i].y};
            if (g[0] == g[2] && g[1] == g[3]) continue;
            if (g[0] > g[2] || (g[0] == g[2] && g[1] > g[3])) g = {g[2], g[3], g[0], g[1]};
            segs.push_back(g);
        }
    std::sort(segs.begin(), segs.end());
    return segs;
}

size_t longestStroke(const std::vector<Stroke>& strokes) {
    size_t n = 0;
    for (const Stroke& s : strokes) n = std::max(n, s.size());
    return n;
}

// One chain over the whole image: rows joined at alternate ends.
GrayImage serpentine(int w, int h, size_t* pixels = nullptr) {
    GrayImage edges = filledImage(w, h, 255);
    size_t n = 0;
    for (int y = 2; y < h - 2; y += 4)
        for (int x = 2; x < w - 2; x++) { edges.at(x, y) = 0; n++; }
    for (int y = 2; y < h - 6; y += 8) { edges.at(w - 3, y + 1) = edges.at(w - 3, y + 2) = edges.at(w - 3, y + 3) = 0; n += 3; }
    for (int y = 6; y < h - 6; y += 8) { edges.at(2, y + 1) = edges.at(2, y + 2) = edges.at(2, y + 3) = 0; n += 3; }
    if (pixels) *pixels = n;
    return edges;
}

// The stroke the working memory allows (generateStrokes()).
size_t strokeCapOf(size_t work) { return work == kNoLimit ? kNoLimit : clampT<size_t>(work / 96, 64, 4096); }
}  // namespace

// An outline longer than one stroke may hold is stored in pieces. What is
// asserted, at every minimum length, simplification and stroke length tried:
// the pieces put end to end are the strokes traced without a limit, point
// for point (no piece dropped, no point moved, none added); no stroke is
// longer than the limit. What is not: how many strokes a line comes in.
TEST(memory_long_outlines_are_split_and_lose_nothing) {
    struct Mask {
        const char* name;
        GrayImage image;
        bool edges;
    };
    std::vector<Mask> masks;
    size_t pixels = 0;
    masks.push_back({"one long chain", serpentine(100, 100, &pixels), true});
    {
        GrayImage em;
        REQUIRE_OK(detectEdges(photoImage(160, 115), 14, 1, em));
        masks.push_back({"edges of a photograph", em, true});
        GrayImage disc;
        REQUIRE_OK(thresholdImage(discImage(160, 120), 128, disc));
        masks.push_back({"boundary of a disc", disc, false});
        GrayImage noise = filledImage(120, 90, 255);   // tangled chains, long and short
        Rng rng(5);
        for (int y = 0; y < 90; y++)
            for (int x = 0; x < 120; x++)
                if (rng.uniform() < 0.33) noise.at(x, y) = 0;
        masks.push_back({"random marks", noise, true});
    }
    // The one chain, as it was always tested: whole it is one stroke of every pixel.
    {
        StrokeSet whole, split;
        REQUIRE(traceOutlines(masks[0].image, true, 0, 2, whole).ok());
        REQUIRE(traceOutlines(masks[0].image, true, 0, 2, split, 64).ok());
        CHECK_EQ(whole.strokes.size(), static_cast<size_t>(1));
        CHECK_EQ(whole.strokes[0].size(), pixels);
        CHECK(split.strokes.size() > 20);
    }
    size_t inPieces = 0, goneOver = 0, compared = 0;
    for (const Mask& m : masks) {
        StrokeSet chains;   // every chain as traced: a chain of more points than a stroke holds is gone over in the mask
        REQUIRE(traceOutlines(m.image, m.edges, 0, 2, chains).ok());
        const size_t longestChain = longestStroke(chains.strokes);
        for (int simplify : {0, 3, 8, 20, 50})
            for (int minLength : {2, 6, 20, 60}) {
                StrokeSet whole;
                REQUIRE(traceOutlines(m.image, m.edges, simplify, minLength, whole).ok());
                CHECK(samePoints(linesOf(whole.strokes), whole.strokes));   // no two chains touch: only pieces continue one another
                // 64, 125 and 256 points are the strokes of 6,144, 12,000 and 24,576 bytes of working memory; 8 is the least there is.
                for (size_t cap : {static_cast<size_t>(8), static_cast<size_t>(64), static_cast<size_t>(125), static_cast<size_t>(256)}) {
                    StrokeSet split;
                    REQUIRE(traceOutlines(m.image, m.edges, simplify, minLength, split, cap).ok());
                    compared++;
                    if (longestChain > cap) goneOver++;
                    if (split.strokes.size() != whole.strokes.size()) inPieces++;
                    const bool same = samePoints(linesOf(split.strokes), whole.strokes);
                    CHECK(same);
                    if (!same) printf("  %s, simplify %d, minimum length %d, strokes of %zu points: %zu lines against %zu\n", m.name, simplify, minLength, cap,
                                      linesOf(split.strokes).size(), whole.strokes.size());
                    CHECK(longestStroke(split.strokes) <= cap);
                }
            }
    }
    CHECK_EQ(compared, static_cast<size_t>(320));
    printf("  %zu comparisons: in %zu a chain was longer than a stroke, in %zu a line came in pieces\n", compared, goneOver, inPieces);
    CHECK(goneOver >= 160);   // the comparison is of chains that really were too long to hold ...
    CHECK(inPieces >= 80);    // ... and of lines that really came in pieces
}

// The same through the styles, under the device's limits: Outline (of a
// Contour and of a Threshold image) and Outline + shading give the same lines
// at every working memory; only the number of strokes they come in follows
// it. The hatching of Outline + shading takes no limit at all.
TEST(memory_outlines_are_the_same_lines_at_every_working_memory_in_more_or_fewer_strokes) {
    std::vector<GrayImage> pictures;
    pictures.push_back(photoImage(160, 115));
    for (const auto& art : sampleArtworks()) pictures.push_back(sampleImage(art));
    REQUIRE(pictures.size() >= 3);
    pictures.resize(3);
    const std::pair<Algorithm, Style> kinds[] = {{Algorithm::Contour, Style::Outline}, {Algorithm::Threshold, Style::Outline}, {Algorithm::Grayscale, Style::OutlineShade}};
    size_t inPieces = 0;
    for (const GrayImage& picture : pictures)
        for (const auto& kind : kinds)
            for (int minLength : {2, 6, 30})
                for (int simplify : {0, 8, 25}) {
                    ConversionSettings s;
                    s.set(Param::Algorithm, static_cast<int>(kind.first));
                    s.set(Param::Style, static_cast<int>(kind.second));
                    s.set(Param::ContourMinLength, minLength);
                    s.set(Param::ContourSimplify, simplify);
                    s.set(Param::EdgeThreshold, 12);
                    std::vector<std::vector<Stroke>> reference;
                    for (size_t work : {kNoLimit, static_cast<size_t>(48000), static_cast<size_t>(24576), static_cast<size_t>(12000), static_cast<size_t>(6144)}) {
                        ResourceLimits limits = ResourceLimits::embedded();
                        limits.workMemoryBytes = work;
                        GrayImage working;
                        REQUIRE_OK(prepareWorkingImage(picture, s, 1.4, limits, working));
                        Converted c;
                        REQUIRE_OK(convertImage(working, s, limits, c));
                        std::vector<StrokeSet> sets;
                        REQUIRE_OK(generateStrokes(c, s, limits, sets));
                        REQUIRE(!sets.empty());
                        if (work == kNoLimit) {
                            for (const StrokeSet& set : sets) reference.push_back(strokesOf(set));
                            continue;
                        }
                        REQUIRE(sets.size() == reference.size());
                        for (size_t i = 0; i < sets.size(); i++) {
                            const std::vector<Stroke> strokes = strokesOf(sets[i]);
                            const bool hatching = kind.second == Style::OutlineShade && i == 1;
                            if (hatching) {
                                CHECK(samePoints(strokes, reference[i]));
                                continue;
                            }
                            if (strokes.size() != reference[i].size()) inPieces++;
                            CHECK(samePoints(linesOf(strokes), reference[i]));
                            CHECK(longestStroke(strokes) <= strokeCapOf(work));
                        }
                    }
                }
    printf("  %zu sets came in more strokes than without a limit\n", inPieces);
    CHECK(inPieces > 10);
}

// Sketch gives a line its irregularity, not a stroke: the line segments it
// draws are the same, coordinate for coordinate, whether or not an outline
// came in pieces and whatever the working memory is. What is not the same is
// the strokes those segments are divided into (and so the order the planner
// may draw them in).
TEST(memory_sketch_draws_the_same_segments_whether_or_not_an_outline_came_in_pieces) {
    // The styles' own functions: outlines traced whole and in pieces, roughened whole and in pieces.
    GrayImage em;
    REQUIRE_OK(detectEdges(photoImage(160, 115), 14, 1, em));
    const GrayImage masks[] = {serpentine(100, 100), em};
    for (const GrayImage& mask : masks)
        for (int passes : {1, 2, 3}) {
            StrokeSet whole, rough;
            REQUIRE_OK(traceOutlines(mask, true, 8, 6, whole));
            REQUIRE_OK(roughenStrokes(whole, passes, 60, 7u, static_cast<float>(mask.width()), static_cast<float>(mask.height()), rough));
            CHECK_EQ(rough.strokes.size(), whole.strokes.size() * static_cast<size_t>(passes));   // a line is one stroke a pass
            const auto reference = segmentsOf(rough.strokes);
            REQUIRE(!reference.empty());
            for (size_t cap : {static_cast<size_t>(8), static_cast<size_t>(64), static_cast<size_t>(256)}) {
                StrokeSet split;
                REQUIRE_OK(traceOutlines(mask, true, 8, 6, split, cap));
                for (size_t roughCap : {kNoLimit, cap}) {
                    StrokeSet r;
                    REQUIRE_OK(roughenStrokes(split, passes, 60, 7u, static_cast<float>(mask.width()), static_cast<float>(mask.height()), r, roughCap));
                    CHECK(segmentsOf(r.strokes) == reference);
                    CHECK(longestStroke(r.strokes) <= roughCap);
                }
            }
        }
    // The Sketch style under the device's limits: outlines and shading, two passes.
    size_t inPieces = 0;
    std::vector<GrayImage> pictures;
    pictures.push_back(photoImage(160, 115));
    for (const auto& art : sampleArtworks()) pictures.push_back(sampleImage(art));
    for (const GrayImage& picture : pictures) {
        ConversionSettings s;
        s.set(Param::Algorithm, static_cast<int>(Algorithm::Contour));
        s.set(Param::Style, static_cast<int>(Style::Sketch));
        s.set(Param::SketchPasses, 2);
        s.set(Param::ShadingDensity, 30);
        s.set(Param::EdgeThreshold, 12);
        std::vector<std::vector<std::array<float, 4>>> reference;
        std::vector<size_t> referenceStrokes;
        for (size_t work : {kNoLimit, static_cast<size_t>(24576), static_cast<size_t>(12000), static_cast<size_t>(6144)}) {
            ResourceLimits limits = ResourceLimits::embedded();
            limits.workMemoryBytes = work;
            GrayImage working;
            REQUIRE_OK(prepareWorkingImage(picture, s, 1.4, limits, working));
            Converted c;
            REQUIRE_OK(convertImage(working, s, limits, c));
            std::vector<StrokeSet> sets;
            REQUIRE_OK(generateStrokes(c, s, limits, sets));
            REQUIRE(sets.size() == 2);   // the roughened outlines, the roughened shading
            for (size_t i = 0; i < sets.size(); i++) {
                const std::vector<Stroke> strokes = strokesOf(sets[i]);
                if (work == kNoLimit) {
                    reference.push_back(segmentsOf(strokes));
                    referenceStrokes.push_back(strokes.size());
                    continue;
                }
                if (strokes.size() != referenceStrokes[i]) inPieces++;
                CHECK(segmentsOf(strokes) == reference[i]);
                CHECK(longestStroke(strokes) <= strokeCapOf(work));
            }
        }
    }
    printf("  %zu sets came in more strokes than without a limit\n", inPieces);
    CHECK(inPieces > 0);
}

// A chain longer than a stroke is filtered and simplified as a whole without
// ever being held as points: what the tracing takes beside the working copy
// of the mask does not grow with the chain. (Traced without a limit, the
// same chain is held whole, several times over.)
TEST(memory_an_outline_of_any_length_is_simplified_whole_without_being_held_in_memory) {
    size_t pixels = 0;
    const GrayImage edges = serpentine(160, 120, &pixels);
    REQUIRE(pixels > 4000);
    PosixFileSystem fs(scratchDir("outline-long"));
    (void)fs.makeDir("/tmp");
    auto traced = [&](size_t cap, size_t& peak, std::vector<Stroke>& strokes) {
        StrokeSet set;
        set.store = std::make_shared<StrokeStore>();
        set.store->begin(&fs, "/tmp/outline.scratch", ResourceLimits::embedded().strokeMemoryBytes);
        heapResetPeak();
        const size_t base = heapLive();
        const Status st = traceOutlines(edges, true, 8, 6, set, cap);
        peak = heapPeak() - base;
        if (!st.ok() || !set.store->finish().ok()) return false;
        strokes = strokesOf(set);
        return true;
    };
    size_t whole = 0, inPieces = 0;
    std::vector<Stroke> a, b;
    REQUIRE(traced(kNoLimit, whole, a));
    REQUIRE(traced(64, inPieces, b));
    CHECK(samePoints(linesOf(b), a));
    CHECK(longestStroke(b) <= 64);
    if (!heapCountsMalloc()) return;   // the mask's pixels are not counted on this linker
    // The mask's working copy, the store's buffer (2,048 + 256 bytes) and strokes of at most 64 points.
    CHECK(inPieces <= edges.size() + 8 * 1024);
    CHECK(whole >= inPieces + pixels * sizeof(Pt));
    printf("  tracing one chain of %zu points: %zu bytes beside nothing held whole, %zu bytes without a limit (mask %zu bytes)\n", pixels, inPieces, whole, edges.size());
}

// The simplification of a long chain takes time instead of memory, and can be cancelled meanwhile.
TEST(memory_a_long_outline_can_be_cancelled_while_it_is_simplified) {
    const GrayImage edges = serpentine(160, 120);
    Progress progress;
    progress.cancel = true;
    StrokeSet set;
    CHECK_CODE(traceOutlines(edges, true, 8, 6, set, 64, &progress), ErrorCode::Cancelled);
    progress.cancel = false;
    CHECK_OK(traceOutlines(edges, true, 8, 6, set, 64, &progress));
    CHECK(!set.strokes.empty());
}

TEST(memory_stippling_is_the_same_with_the_compact_grid_and_reports_a_reduction) {
    GrayImage tone = photoImage(120, 90);
    GrayImage m1, m2;
    std::vector<Dot> dense, compact;
    REQUIRE(stipple(tone, 60, 2, 0, 128, 5, 100000, m1, dense).ok());
    REQUIRE(stipple(tone, 60, 2, 0, 128, 5, 100000, m2, compact, nullptr, true).ok());
    REQUIRE(dense.size() == compact.size());
    REQUIRE(dense.size() > 200);
    CHECK(memcmp(dense.data(), compact.data(), dense.size() * sizeof(Dot)) == 0);
    // With little working memory the count follows it, and the note says so.
    ConversionSettings s;
    s.set(Param::Algorithm, static_cast<int>(Algorithm::Stipple));
    s.set(Param::StippleDensity, 100);
    s.set(Param::StippleSpacing, 1);
    ResourceLimits limits = ResourceLimits::embedded();
    limits.workMemoryBytes = 16 * 1024;
    Converted c;
    REQUIRE(convertImage(tone, s, limits, c).ok());
    CHECK_EQ(c.dots.size(), static_cast<size_t>(16 * 1024 * 3 / 4 / 20));
    CHECK(c.note.find("limited to 614 of") != std::string::npos);
    limits = ResourceLimits::desktop();
    Converted d;
    REQUIRE(convertImage(tone, s, limits, d).ok());
    CHECK(d.note.empty());
}

// ---- What of a result follows the working memory (SOT-IMG-004, REQ-CHAT-20261206-015) ----
namespace {
// A conversion as the device makes it (its limits, its strokes in scratch
// storage), on the owner's machine (559 x 388 units, margin 20), with the
// working memory given instead of asked of the heap.
struct Made {
    Status status;
    std::vector<IPt> path;
    PathStats stats;
    double seconds = 0;
    GrayImage tone, mask;
    std::string note;
    int tier = 0;
};

Made madeAt(const GrayImage& picture, const ConversionSettings& s, size_t work, IFileSystem& fs) {
    PipelineInput in;
    in.source = &picture;
    in.settings = s;
    in.drawWidth = 559;
    in.drawHeight = 388;
    in.margin = 20;
    in.limits = ResourceLimits::embedded();
    in.limits.workMemoryBytes = work;
    Settings machine;
    in.kinematics = machine.motion.kinematics(qualitySpeedFactor(s.quality()));
    in.scratchFs = &fs;
    in.scratchPrefix = "/tmp/strokes-";
    PipelineOutput out;
    Made m;
    m.status = runConversionPipeline(in, out);
    m.path.swap(out.path);
    m.stats = out.stats;
    m.seconds = out.estimatedSeconds;
    m.tone = out.converted.tone;
    m.mask = out.converted.mask;
    m.note = out.converted.note;
    m.tier = out.lineTier;
    return m;
}

bool sameImage(const GrayImage& a, const GrayImage& b) {
    return a.width() == b.width() && a.height() == b.height() && (a.size() == 0 || memcmp(a.data(), b.data(), a.size()) == 0);
}

bool sameStats(const PathStats& a, const PathStats& b) {
    return a.points == b.points && a.movements == b.movements && a.length == b.length && a.connectorLength == b.connectorLength &&
           a.blankLength == b.blankLength && a.bridges == b.bridges && a.directionChanges == b.directionChanges && a.strokes == b.strokes &&
           a.minX == b.minX && a.minY == b.minY && a.maxX == b.maxX && a.maxY == b.maxY;
}

// The path, point for point, and everything counted of it.
bool samePath(const Made& a, const Made& b) { return a.path == b.path && sameStats(a.stats, b.stats) && a.seconds == b.seconds; }

// Everything a conversion gives, a refusal included.
bool sameResult(const Made& a, const Made& b) {
    return a.status.code == b.status.code && a.status.message == b.status.message && samePath(a, b) && sameImage(a.tone, b.tone) &&
           sameImage(a.mask, b.mask) && a.note == b.note && a.tier == b.tier;
}

ConversionSettings lookSettings(const char* key) {
    for (const Look& look : looks()) {
        if (std::string(look.key) != key) continue;
        int start[kLookControls];
        lookStartChoices(look, start);
        return applyLook(look, ConversionSettings(), start, false);
    }
    fail(__FILE__, __LINE__, std::string("no look named ") + key);
    return ConversionSettings();
}

// The working memories the cases below compare: without a limit, more than
// the device's limits give, their own figure (24 KiB), half of it, and the
// least a conversion is given (6 KiB).
const size_t kWorkMemories[] = {kNoLimit, 48000, 24576, 12000, 6144};
}  // namespace

// The base of SOT-IMG-004 where the working memory is limited: the same
// picture, settings, limits and working memory give the same result, made
// twice: the converted image, the path point for point, its statistics, the
// estimate, the note, the line drawing's tier; a refusal is the same refusal
// (the line drawing at 6 KiB). The three looks and the ten built-in profiles,
// at the device limits' own working memory, at half of it and at the least.
TEST(memory_the_same_working_memory_gives_the_same_result_twice_on_the_device_limits) {
    PosixFileSystem fs(scratchDir("img004-twice"));
    (void)fs.makeDir("/tmp");
    const GrayImage picture = photoImage(120, 86);
    std::vector<std::pair<std::string, ConversionSettings>> kinds;
    for (const char* key : {"lines", "pattern", "crosshatch"}) kinds.push_back({std::string("the look ") + key, lookSettings(key)});
    for (const ConversionSettings& profile : builtinProfiles()) kinds.push_back({profile.name, profile});
    CHECK_EQ(kinds.size(), static_cast<size_t>(13));
    int made = 0, refused = 0;
    for (const auto& kind : kinds)
        for (size_t work : {static_cast<size_t>(24576), static_cast<size_t>(12000), static_cast<size_t>(6144)}) {
            const Made first = madeAt(picture, kind.second, work, fs);
            const Made second = madeAt(picture, kind.second, work, fs);
            if (!sameResult(first, second)) fail(__FILE__, __LINE__, kind.first + " at " + std::to_string(work) + " bytes: made twice, not the same result");
            if (first.status.ok()) {
                CHECK(first.path.size() >= 2);
                made++;
            } else {
                // Only the line drawing has a least memory above 6 KiB (Tier 5 needs 7 KB).
                CHECK(kind.second.algorithm() == Algorithm::LineDrawing && work == 6144);
                CHECK_CODE(first.status, ErrorCode::OutOfMemory);
                refused++;
            }
        }
    CHECK_EQ(made, 37);
    CHECK_EQ(refused, 2);   // the Lines look and the Lines profile at 6 KiB
}

// The converted image does not follow the working memory, for any algorithm
// but stippling (whose number of points does, with a note:
// memory_stippling_is_the_same_with_the_compact_grid_and_reports_a_reduction).
TEST(memory_the_converted_image_is_the_same_at_every_working_memory_except_for_stippling) {
    const GrayImage picture = photoImage(120, 86);
    int compared = 0;
    for (int a = 0; a < static_cast<int>(Algorithm::Count); a++) {
        const Algorithm algorithm = static_cast<Algorithm>(a);
        if (algorithm == Algorithm::Stipple || algorithm == Algorithm::Vector || algorithm == Algorithm::LineDrawing) continue;   // the last two convert no image here
        ConversionSettings s;
        s.set(Param::Algorithm, a);
        Converted reference;
        for (size_t work : kWorkMemories) {
            ResourceLimits limits = ResourceLimits::embedded();
            limits.workMemoryBytes = work;
            GrayImage working;
            REQUIRE_OK(prepareWorkingImage(picture, s, 1.4, limits, working));
            Converted c;
            REQUIRE_OK(convertImage(working, s, limits, c));
            if (work == kNoLimit) {
                reference = std::move(c);
                continue;
            }
            if (!sameImage(c.tone, reference.tone) || !sameImage(c.mask, reference.mask) || c.dots.size() != reference.dots.size() ||
                (!c.dots.empty() && memcmp(c.dots.data(), reference.dots.data(), c.dots.size() * sizeof(Dot)) != 0) || c.note != reference.note)
                fail(__FILE__, __LINE__, std::string(algorithmKey(algorithm)) + " at " + std::to_string(work) + " bytes: not the image of unlimited memory");
            compared++;
        }
    }
    CHECK_EQ(compared, 6 * 4);   // threshold, Floyd-Steinberg, Bayer, halftone, contour, grayscale
}

// Pattern, the built-in raster profiles and the raster style with each
// algorithm it can draw are the same drawing at every working memory: the
// converted image, the path point for point, its statistics and the
// estimate. (A raster set is generated and drawn as it comes: nothing of it
// is routed and no ink map is kept for it.)
TEST(memory_pattern_and_the_raster_profiles_are_the_same_drawing_at_every_working_memory) {
    PosixFileSystem fs(scratchDir("img004-raster"));
    (void)fs.makeDir("/tmp");
    std::vector<std::pair<std::string, ConversionSettings>> kinds;
    kinds.push_back({"pattern", lookSettings("pattern")});
    for (const ConversionSettings& profile : builtinProfiles())
        if (profile.style() == Style::Raster) kinds.push_back({profile.name, profile});
    CHECK_EQ(kinds.size(), static_cast<size_t>(4));   // Pattern; Photograph, High Contrast, Fine Detail
    for (int a = 0; a < static_cast<int>(Algorithm::Count); a++) {
        if (!isCompatible(static_cast<Algorithm>(a), Style::Raster)) continue;
        ConversionSettings s;
        s.set(Param::Algorithm, a);
        s.set(Param::Style, static_cast<int>(Style::Raster));
        kinds.push_back({std::string("raster of ") + algorithmKey(static_cast<Algorithm>(a)), s});
    }
    CHECK_EQ(kinds.size(), static_cast<size_t>(4 + 5));   // threshold, Floyd-Steinberg, Bayer, halftone, grayscale
    std::vector<GrayImage> pictures;
    pictures.push_back(photoImage(120, 86));
    pictures.push_back(sampleImage(sampleArtworks().front()));
    for (const GrayImage& picture : pictures)
        for (const auto& kind : kinds) {
            Made reference;
            for (size_t work : kWorkMemories) {
                Made m = madeAt(picture, kind.second, work, fs);
                REQUIRE_OK(m.status);
                REQUIRE(m.path.size() > 100);
                CHECK(m.note.empty());
                if (work == kNoLimit) {
                    reference = std::move(m);
                    continue;
                }
                if (!samePath(m, reference) || !sameImage(m.tone, reference.tone) || !sameImage(m.mask, reference.mask))
                    fail(__FILE__, __LINE__, kind.first + " at " + std::to_string(work) + " bytes: not the drawing of unlimited memory");
            }
        }
}

// Crosshatch hands the planner the same strokes at every working memory: the
// same number, in the same order, point for point (the look, and the Portrait
// profile). What the planner makes of them is NOT promised to be the same:
// the order and direction they are drawn in and the joins between them
// follow the working memory (SOT-IMG-004), which this case therefore does
// not compare.
TEST(memory_crosshatch_hands_the_planner_the_same_strokes_at_every_working_memory) {
    std::vector<std::pair<std::string, ConversionSettings>> kinds;
    kinds.push_back({"crosshatch", lookSettings("crosshatch")});
    const ConversionSettings* portrait = findBuiltinProfile("Portrait");
    REQUIRE(portrait != nullptr);
    kinds.push_back({"Portrait", *portrait});
    std::vector<GrayImage> pictures;
    pictures.push_back(photoImage(160, 115));
    pictures.push_back(sampleImage(sampleArtworks().front()));
    for (const GrayImage& picture : pictures)
        for (const auto& kind : kinds) {
            REQUIRE(kind.second.style() == Style::Crosshatch);
            std::vector<Stroke> reference;
            for (size_t work : kWorkMemories) {
                ResourceLimits limits = ResourceLimits::embedded();
                limits.workMemoryBytes = work;
                GrayImage working;
                REQUIRE_OK(prepareWorkingImage(picture, kind.second, 1.4, limits, working));
                Converted c;
                REQUIRE_OK(convertImage(working, kind.second, limits, c));
                std::vector<StrokeSet> sets;
                REQUIRE_OK(generateStrokes(c, kind.second, limits, sets));
                REQUIRE(sets.size() == 1);
                CHECK(!sets[0].ordered);   // the planner routes it
                const std::vector<Stroke> strokes = strokesOf(sets[0]);
                if (work == kNoLimit) {
                    REQUIRE(strokes.size() > 20);
                    reference = strokes;
                    continue;
                }
                if (!samePoints(strokes, reference)) fail(__FILE__, __LINE__, kind.first + " at " + std::to_string(work) + " bytes: not the strokes of unlimited memory");
            }
        }
}

// Lines: the tier follows the working memory (with a note below Tier 1), and
// inside a tier the drawing is the same at any working memory: the route has
// the tier's memory, not the moment's. Two memories inside Tier 5 and two
// inside Tier 3; the two tiers are different drawings.
TEST(memory_a_line_drawing_is_the_same_at_any_working_memory_inside_its_tier) {
    PosixFileSystem fs(scratchDir("img004-lines"));
    (void)fs.makeDir("/tmp");
    const GrayImage picture = sampleImage(sampleArtworks().front());
    const ConversionSettings lines = lookSettings("lines");
    const Made low5 = madeAt(picture, lines, 7168, fs), high5 = madeAt(picture, lines, 10239, fs);
    const Made low3 = madeAt(picture, lines, 19456, fs), high3 = madeAt(picture, lines, 31743, fs);
    for (const Made* m : {&low5, &high5, &low3, &high3}) {
        REQUIRE_OK(m->status);
        REQUIRE(m->path.size() > 50);
        CHECK(m->note.find("Less detail") != std::string::npos);
    }
    CHECK_EQ(low5.tier, 5);
    CHECK_EQ(high5.tier, 5);
    CHECK_EQ(low3.tier, 3);
    CHECK_EQ(high3.tier, 3);
    CHECK(samePath(low5, high5));
    CHECK(samePath(low3, high3));
    CHECK(!(low5.path == low3.path));   // another tier is another drawing
    // The picture shown as converted is the same at every tier; the note names the memory of the moment.
    CHECK(sameImage(low5.tone, high3.tone));
    CHECK(low5.note != high5.note);
}

namespace {
// A filesystem that remembers the most it ever held.
struct PeakFs : IFileSystem {
    MemFileSystem inner{8u * 1024u * 1024u};
    uint64_t peak = 0;
    void note() { peak = std::max(peak, inner.usedBytes()); }
    bool exists(const std::string& p) override { return inner.exists(p); }
    int64_t fileSize(const std::string& p) override { return inner.fileSize(p); }
    Status readFile(const std::string& p, std::string& o, size_t m) override { return inner.readFile(p, o, m); }
    Status writeFile(const std::string& p, const void* d, size_t n) override { Status s = inner.writeFile(p, d, n); note(); return s; }
    Status appendFile(const std::string& p, const void* d, size_t n) override { Status s = inner.appendFile(p, d, n); note(); return s; }
    Status remove(const std::string& p) override { return inner.remove(p); }
    Status rename(const std::string& a, const std::string& b) override { return inner.rename(a, b); }
    Status makeDir(const std::string& p) override { return inner.makeDir(p); }
    Status list(const std::string& d, std::vector<FileInfo>& o) override { return inner.list(d, o); }
    std::unique_ptr<IReadStream> openRead(const std::string& p) override { return inner.openRead(p); }
    uint64_t totalBytes() override { return inner.totalBytes(); }
    uint64_t usedBytes() override { return inner.usedBytes(); }
    const char* kind() const override { return "peak"; }
};
}  // namespace

// How much scratch storage the densest conversions need (strokes and path
// together). The device has about 1.8 MB of internal flash free; this is the
// measurement behind not requiring a memory card.
TEST(memory_scratch_storage_of_the_densest_conversions_fits_the_internal_flash) {
    uint64_t worst = 0;
    std::string worstName;
    for (const auto& art : sampleArtworks()) {
        const GrayImage src = sampleImage(art);
        for (int a = 0; a < static_cast<int>(Algorithm::Count); a++)
            for (int st = 0; st < static_cast<int>(Style::Count); st++) {
                if (!isCompatible(static_cast<Algorithm>(a), static_cast<Style>(st))) continue;
                PeakFs fs;
                (void)fs.makeDir("/tmp");
                PathStore path;
                REQUIRE(deviceConversion(src, denseSettings(a, st), 24 * 1024, 4u * 1024u * 1024u, false, fs, path).ok());
                if (fs.peak > worst) {
                    worst = fs.peak;
                    worstName = std::string(art.name) + " " + algorithmKey(static_cast<Algorithm>(a)) + " " + styleKey(static_cast<Style>(st));
                }
            }
    }
    if (getenv("SOT_MEMLAB")) printf("LAB worst scratch %llu bytes: %s\n", static_cast<unsigned long long>(worst), worstName.c_str());
    CHECK(worst < 400u * 1024u);
}

namespace {
// A filesystem as strict as the device's: a file that is still open for
// reading cannot be removed.
struct StrictFs : IFileSystem {
    MemFileSystem inner{8u * 1024u * 1024u};
    std::map<std::string, int> open;
    int refusedRemovals = 0;
    struct Stream : IReadStream {
        std::unique_ptr<IReadStream> in;
        StrictFs* fs;
        std::string path;
        ~Stream() override { fs->open[path]--; }
        size_t read(uint8_t* b, size_t n) override { return in->read(b, n); }
        uint64_t size() const override { return in->size(); }
        bool seek(uint64_t p) override { return in->seek(p); }
    };
    bool exists(const std::string& p) override { return inner.exists(p); }
    int64_t fileSize(const std::string& p) override { return inner.fileSize(p); }
    Status readFile(const std::string& p, std::string& o, size_t m) override { return inner.readFile(p, o, m); }
    Status writeFile(const std::string& p, const void* d, size_t n) override { return inner.writeFile(p, d, n); }
    Status appendFile(const std::string& p, const void* d, size_t n) override { return inner.appendFile(p, d, n); }
    Status remove(const std::string& p) override {
        if (open[p] > 0) {
            refusedRemovals++;
            return makeError(ErrorCode::IoError, "File is open: " + p);
        }
        return inner.remove(p);
    }
    Status rename(const std::string& a, const std::string& b) override { return inner.rename(a, b); }
    Status makeDir(const std::string& p) override { return inner.makeDir(p); }
    Status list(const std::string& d, std::vector<FileInfo>& o) override { return inner.list(d, o); }
    std::unique_ptr<IReadStream> openRead(const std::string& p) override {
        std::unique_ptr<IReadStream> in = inner.openRead(p);
        if (!in) return nullptr;
        Stream* s = new Stream();
        s->in = std::move(in);
        s->fs = this;
        s->path = p;
        open[p]++;
        return std::unique_ptr<IReadStream>(s);
    }
    uint64_t totalBytes() override { return inner.totalBytes(); }
    uint64_t usedBytes() override { return inner.usedBytes(); }
    const char* kind() const override { return "strict"; }
};
}  // namespace

// Found on the board: a scratch file was removed while the planner still had
// it open, which the device's filesystem refuses, so the file stayed behind.
TEST(memory_scratch_files_are_closed_before_they_are_removed) {
    const GrayImage src = sampleImage(sampleArtworks()[1]);
    for (int a = 0; a < static_cast<int>(Algorithm::Count); a++)
        for (int st = 0; st < static_cast<int>(Style::Count); st++) {
            if (!isCompatible(static_cast<Algorithm>(a), static_cast<Style>(st))) continue;
            StrictFs fs;
            (void)fs.makeDir("/tmp");
            {
                PathStore path;
                REQUIRE(deviceConversion(src, denseSettings(a, st), 12 * 1024, 4u * 1024u * 1024u, true, fs, path).ok());
                std::vector<FileInfo> files;
                (void)fs.list("/tmp", files);
                for (const auto& f : files) CHECK(f.name.find("strokes-") == std::string::npos);
            }
            CHECK_EQ(fs.refusedRemovals, 0);
        }
}

namespace {
int s_unused = 0;
}

// ---- the scratch arena (common/arena.h, REQ-CHAT-20261205-017) ----------------------
// What is kept is placed from the bottom, what goes again soon from the top,
// so whatever is freed joins the free space in the middle.
TEST(memory_arena_places_what_is_kept_low_and_what_goes_soon_high) {
    ScratchArena a;
    CHECK(!a.reserved());
    REQUIRE(a.reserve(4096 + 5));   // rounded down to 8
    CHECK_EQ(a.capacity(), static_cast<size_t>(4096));
    uint8_t* low = static_cast<uint8_t*>(a.allocate(1000, ScratchArena::End::Low));
    uint8_t* high = static_cast<uint8_t*>(a.allocate(1001, ScratchArena::End::High));
    REQUIRE(low != nullptr);
    REQUIRE(high != nullptr);
    CHECK(a.owns(low) && a.owns(high));
    CHECK(high > low + 1000);
    CHECK_EQ(a.blockSize(high), static_cast<size_t>(1008));
    CHECK_EQ(a.used(), static_cast<size_t>(2008));
    CHECK_EQ(a.largestGap(), static_cast<size_t>(4096 - 2008));
    CHECK(!a.release());                        // refused while blocks are in use
    CHECK(a.reserved());
    CHECK(a.free(high));
    CHECK_EQ(a.largestGap(), static_cast<size_t>(4096 - 1000));   // the top's space joined the middle
    CHECK(a.allocate(5000, ScratchArena::End::Low) == nullptr);   // does not fit
    CHECK(!a.free(&s_unused));                  // not one of its blocks
    CHECK(a.free(low));
    CHECK_EQ(a.used(), static_cast<size_t>(0));
    CHECK_EQ(a.peak(), static_cast<size_t>(2008));
    CHECK(a.release());
    CHECK(!a.reserved());
    CHECK_EQ(a.lastCapacity(), static_cast<size_t>(4096));
    CHECK_EQ(a.peak(), static_cast<size_t>(2008));   // kept for diagnostics
}

// One holder at a time: an upload's decode, a conversion and the previews
// borrow it in turn.
TEST(memory_arena_is_lent_to_one_holder_at_a_time) {
    ScratchArena a;
    CHECK(a.holder() == nullptr);
    CHECK(a.acquire("conversion"));
    CHECK(!a.acquire("decode"));
    CHECK_EQ(std::string(a.holder()), std::string("conversion"));
    a.giveBack();
    CHECK(a.acquire("decode"));
    a.giveBack();
    CHECK(a.holder() == nullptr);
}

// Inside a scope images, bit images and scratch vectors are placed in the
// arena while it has room, on the heap otherwise; a block is given back to
// the arena that holds it wherever it is freed.
TEST(memory_arena_scope_places_images_in_it_and_falls_back_to_the_heap) {
    ScratchArena a;
    REQUIRE(a.reserve(16 * 1024));
    GrayImage kept, outside;
    {
        ScratchScope scope(&a, ScratchArena::End::Low);
        REQUIRE(kept.create(100, 100, 7));
        CHECK(a.owns(kept.data()));
        GrayImage big;
        REQUIRE(big.create(200, 100, 1));       // 20 KB: does not fit, from the heap
        CHECK(!a.owns(big.data()));
        BitImage bits;
        REQUIRE(bits.create(64, 64));
        CHECK(a.used() > 10000);
        ScratchVector<int> v;
        for (int i = 0; i < 100; i++) v.push_back(i);
        CHECK(a.owns(v.data()));
        for (int i = 0; i < 2000; i++) v.push_back(i);   // 8 KB more: moves to the heap
        CHECK(!a.owns(v.data()));
        CHECK_EQ(v[1500], 1400);
        {
            ScratchScope none(nullptr, ScratchArena::End::Low);   // a nested scope without an arena
            REQUIRE(outside.create(10, 10));
            CHECK(!a.owns(outside.data()));
        }
        void* q = scratchAllocate(64);
        CHECK(a.owns(q));
        std::memset(q, 0x5A, 64);
        q = scratchReallocate(q, 128);
        REQUIRE(q != nullptr);
        CHECK_EQ(static_cast<uint8_t*>(q)[63], 0x5A);
        scratchFree(q);
    }
    CHECK(a.owns(kept.data()));                  // kept after the scope
    CHECK_EQ(kept.at(99, 99), 7);
    const size_t keptBytes = a.blockSize(kept.data());
    CHECK_EQ(a.used(), keptBytes);              // everything else went back
    CHECK(!a.release());
    GrayImage copy = kept;                       // a copy outside any scope: the heap
    CHECK(!a.owns(copy.data()));
    kept.clear();                                // freed outside the scope: back to the arena
    CHECK_EQ(a.used(), static_cast<size_t>(0));
    CHECK(a.release());
    CHECK_EQ(copy.at(50, 50), 7);
}

// Without a reserved arena (the desktop, or no room on the device) a scope
// changes nothing: everything comes from the heap.
TEST(memory_arena_without_a_reservation_uses_the_heap) {
    ScratchArena a;
    ScratchScope scope(&a, ScratchArena::End::High);
    GrayImage img;
    REQUIRE(img.create(50, 50));
    CHECK(!a.owns(img.data()));
    CHECK_EQ(a.used(), static_cast<size_t>(0));
}

// A heap split into pieces (after a Wi-Fi cycle) still lends its memory: the
// arena is made of several blocks, each allocation placed within one; Low
// fills the first block first, High the last; release gives all back.
TEST(memory_arena_made_of_several_blocks_places_each_allocation_in_one) {
    ScratchArena a;
    REQUIRE(a.reserve(4000));
    REQUIRE(a.addSegment(3000));
    REQUIRE(a.addSegment(2000));
    CHECK_EQ(a.segments(), 3);
    CHECK_EQ(a.capacity(), static_cast<size_t>(9000));
    CHECK_EQ(a.lastCapacity(), static_cast<size_t>(9000));
    CHECK_EQ(a.largestGap(), static_cast<size_t>(4000));
    void* big = a.allocate(3500, ScratchArena::End::High);    // only the first block holds it
    REQUIRE(big != nullptr);
    void* top = a.allocate(1500, ScratchArena::End::High);    // the last block's top
    void* low = a.allocate(2500, ScratchArena::End::Low);     // the first block is full: the second
    REQUIRE(top != nullptr);
    REQUIRE(low != nullptr);
    CHECK(a.allocate(3000, ScratchArena::End::Low) == nullptr);   // about 500 free in each block: no gap of 3000
    CHECK_EQ(a.freeBytes(), static_cast<size_t>(1488));   // 3504 + 1504 + 2504 in use (8-byte blocks)
    CHECK_EQ(a.blockSize(big), static_cast<size_t>(3504));
    CHECK(!a.release());   // still in use
    CHECK(a.free(big));
    CHECK(a.free(top));
    CHECK(a.free(low));
    CHECK_EQ(a.peak(), static_cast<size_t>(7512));
    CHECK(a.release());
    CHECK_EQ(a.segments(), 0);
    CHECK(!a.addSegment(1000));   // only after reserve()
    CHECK_EQ(a.lastCapacity(), static_cast<size_t>(9000));
}

// ---- the board's sequence on a model of the device heap (REQ-CHAT-20261205-017) ----
namespace {
// The memory card as the device has it: mounted at the first operation,
// unmounted at relax(). The mount takes about 25 KB, most of it ONE block of
// 22,792 bytes (the FAT file system's context with the buffers of its four
// files: the size the board failed to allocate when the card could not be
// mounted with the access point on, tmp/memtest/before-d9e9888.log), the
// rest in small pieces (the SPI driver and the card's state).
const size_t kCardBlockBytes[] = {22792, 1100, 600, 400};
const int kCardBlocks = 4;
// The mount's one large block when a run says otherwise ("card:<bytes>" in
// boardSequence; 0: the figure above). The board with three files open at
// most, firmware f39efa7: 18,656 bytes with the shipped libraries, 2,780 with
// the rebuilt ones (docs/audits/memory-pipeline-audit.md 16.10).
size_t gCardMountBlock = 0;
struct CardFs : IFileSystem {
    PosixFileSystem inner;
    void* buffers[kCardBlocks] = {};
    bool held = false;
    size_t mounts = 0, failedMounts = 0;
    explicit CardFs(const std::string& root) : inner(root) {}
    ~CardFs() override { relax(); }
    // False (and the operation fails, as on the device) when the heap has
    // no block for the mount.
    bool take() {
        if (held) return true;
        for (int i = 0; i < kCardBlocks; i++) buffers[i] = std::malloc(i == 0 && gCardMountBlock ? gCardMountBlock : kCardBlockBytes[i]);
        held = true;
        for (void* b : buffers)
            if (!b) {
                relax();
                failedMounts++;
                return false;
            }
        mounts++;
        return true;
    }
    Status unmounted() const { return makeError(ErrorCode::IoError, "The memory card could not be mounted"); }
    bool exists(const std::string& p) override { return take() && inner.exists(p); }
    int64_t fileSize(const std::string& p) override { return take() ? inner.fileSize(p) : -1; }
    Status readFile(const std::string& p, std::string& o, size_t m) override { return take() ? inner.readFile(p, o, m) : unmounted(); }
    Status writeFile(const std::string& p, const void* d, size_t n) override { return take() ? inner.writeFile(p, d, n) : unmounted(); }
    Status appendFile(const std::string& p, const void* d, size_t n) override { return take() ? inner.appendFile(p, d, n) : unmounted(); }
    Status remove(const std::string& p) override { return take() ? inner.remove(p) : unmounted(); }
    Status rename(const std::string& a, const std::string& b) override { return take() ? inner.rename(a, b) : unmounted(); }
    Status makeDir(const std::string& p) override { return take() ? inner.makeDir(p) : unmounted(); }
    Status list(const std::string& d, std::vector<FileInfo>& o) override { return take() ? inner.list(d, o) : unmounted(); }
    // A file that is open keeps the card mounted, as on the device
    // (SdCardFileSystem::relax() unmounts only with no stream open): an SVG
    // drawing's conversion reads its SVG from the card as the path is
    // planned, so the mount's block is in the heap for the whole of it
    // (REQ-CHAT-20261206-014; before, the model let the card rest under an
    // open stream and its SVG conversions had 22.8 KB more than the board's).
    struct Stream : IReadStream {
        std::unique_ptr<IReadStream> in;
        CardFs* card;
        Stream(std::unique_ptr<IReadStream> s, CardFs* c) : in(std::move(s)), card(c) { card->openStreams++; }
        ~Stream() override { card->openStreams--; }
        size_t read(uint8_t* buf, size_t n) override { return in->read(buf, n); }
        uint64_t size() const override { return in->size(); }
        bool seek(uint64_t pos) override { return in->seek(pos); }
    };
    int openStreams = 0;
    std::unique_ptr<IReadStream> openRead(const std::string& p) override {
        if (!take()) return nullptr;
        std::unique_ptr<IReadStream> in = inner.openRead(p);
        if (!in) return nullptr;
        return std::unique_ptr<IReadStream>(new Stream(std::move(in), this));
    }
    uint64_t totalBytes() override { return inner.totalBytes(); }
    uint64_t usedBytes() override { return inner.usedBytes(); }
    const char* kind() const override { return "card"; }
    void relax() override {
        if (openStreams > 0) return;
        for (void*& b : buffers) {
            std::free(b);
            b = nullptr;
        }
        held = false;
    }
};
// The device's processing task: its 12 KB stack comes from the heap when
// the conversion starts and goes back when it ends. While it runs, the
// other tasks go on (the screen, the log, the console): every so often one
// of them keeps a small block for a while (a ring of 24 blocks of 48 to 240
// bytes, the oldest given back: about 3.6 KB, what the board's free heap lost
// across its run, tmp/pagoda: 79,640 at the start, 75,988 with no result
// held at the end), which lands wherever the heap has room.
// What the task itself allocates is tagged in the model (heapModelSetTag),
// the other tasks' blocks are not: whatever of the task's is still there
// after the conversion is what it left behind (lastTag).
// With the access point on (`radio`), the radio and the network stack take
// frames' buffers as they come: a ring of five 1,600-byte blocks, renewed as
// the conversion goes on (calibrated to the board, 44e3399: a line drawing
// with the access point on went down to 3,628 bytes free where the model
// without this left 11,936, tmp/memtest/quick-44e3399.log).
// The stage marks of the model's conversion task, when a case asks for them
// (REQ-CHAT-20261206-013): the names in order, and whether the task asked
// the heap for anything outside its marked periods. Before its first mark
// the model's history (heapModelHistory) must be what it was when the task
// began; after its last one the task may give memory back (its own locals)
// but take none, so the least free from that mark to the task's return is
// what was free at the mark. Fixed arrays: recording takes nothing from the
// model's heap.
struct TaskMarks {
    static constexpr int kMax = 64;
    const char* names[kMax];
    int count = 0;
    uint64_t taskEntered = 0, atFirstMark = 0;   // the history when the task began, and at its first mark
    size_t freeAtEnd = 0, leastAfterEnd = 0;     // free at the last end mark, and the least free from there to the task's return
    static void mark(void* ctx, const char* stage) {
        TaskMarks& m = *static_cast<TaskMarks*>(ctx);
        if (m.count == 0) m.atFirstMark = heapModelHistory();
        if (!stage) {
            m.freeAtEnd = heapModelFree();
            heapModelResetLowest();
        }
        if (m.count < kMax) m.names[m.count++] = stage ? stage : "<end>";
    }
};
TaskMarks* gTaskMarks = nullptr;

struct StackRunner : ITaskRunner {
    std::vector<void*> others = std::vector<void*>(24, nullptr);
    std::vector<void*> frames = std::vector<void*>(5, nullptr);
    size_t calls = 0, next = 0, nextFrame = 0;
    uint32_t lastTag = 0;
    bool radio = false;
    ~StackRunner() override {
        for (void* p : others) std::free(p);
        for (void* p : frames) std::free(p);
    }
    void radioIdle() {   // the access point is off, or the conversion has ended
        for (void*& p : frames) {
            std::free(p);
            p = nullptr;
        }
    }
    bool run(Fn fn, void* ctx) override {
        void* stack = std::malloc(12 * 1024);
        if (!stack) return false;
        static uint32_t tags = 0;
        lastTag = ++tags;
        const uint32_t before = heapModelSetTag(lastTag);
        if (gTaskMarks) gTaskMarks->taskEntered = heapModelHistory();
        fn(ctx);
        if (gTaskMarks) gTaskMarks->leastAfterEnd = heapModelLowest();
        heapModelSetTag(before);   // the main loop's tag (the conversion's, boardSequence)
        std::free(stack);
        return true;
    }
    bool busy() const override { return false; }
    void breathe() override {
        if (radio && calls % 16 == 0) {
            const uint32_t tag = heapModelSetTag(0);
            std::free(frames[nextFrame]);
            frames[nextFrame] = std::malloc(1600);
            nextFrame = (nextFrame + 1) % frames.size();
            heapModelSetTag(tag);
        }
        if (++calls % 64) return;
        static const bool quiet = getenv("SOT_MEMLAB_NOOTHERS") != nullptr;   // lab knob: the other tasks take nothing new
        if (quiet) return;
        const uint32_t tag = heapModelSetTag(0);
        std::free(others[next]);
        others[next] = std::malloc(48 + (calls / 64 % 5) * 48);
        next = (next + 1) % others.size();
        heapModelSetTag(tag);
    }
};
// The heap as the device reports it: the model's figures.
struct ModelSystem : ISystem {
    MemoryInfo memory() override {
        MemoryInfo m;
        m.available = true;
        m.freeHeap = static_cast<uint32_t>(heapModelFree());
        m.largestBlock = static_cast<uint32_t>(heapModelLargest());
        m.minFreeHeap = m.freeHeap;
        return m;
    }
    std::string hardwareProfile() override { return "model"; }
    void restart() override {}
};

struct ModelRun {
    std::string name;
    Status status;
    int tier = 0;            // line drawing tier, 0 for other looks
    int width = 0;           // working width of the other looks
    size_t freeAfter = 0, largestAfter = 0;
    size_t arena = 0, arenaPeak = 0;   // the scratch arena's size and the most in use in it
    size_t heapBeside = 0;   // the heap the conversion took beside the arena and the task's stack
    bool cardAfter = false;  // the memory card could be mounted after it (the gallery, another picture)
    size_t lowestFree = 0;   // the least free heap while it ran
    std::string note;        // what the device said about it
    uint64_t pathBytes = 0;  // the planned path, encoded
    uint32_t points = 0;     // and its points
    size_t leftBlocks = 0, leftBytes = 0;   // what the conversion's task made and left behind (StackRunner)
    size_t keptBlocks = 0, keptBytes = 0;   // what the main loop made during the conversion and still holds
    bool networkRetry = false;   // made again without the network's share (the Wi-Fi on)
    size_t refused = 0;      // allocations the heap refused during it (the board's "failed allocations")
    size_t answerBytes = 0;  // "page:image": the size of the answer's body
};

// The board's run of 2026-12-05 (tmp/pagoda): a 160 x 160 picture, Lines,
// then every other built-in profile in turn, on a model of the device's
// 8-bit heap with Wi-Fi off. The regions are the DRAM areas the firmware's
// heap has (from its link map: the released Bluetooth area, the rest of the
// DRAM after .bss, the two areas around the ROM's, in address order, which is
// the order the allocator tries them); what the device holds besides the
// application (display buffer, the motion tasks' stacks, the touchscreen's
// preview, the card driver, the rest in small pieces) is added so that the
// idle figures are the board's (free about 80 KB).
//
// What the model's heap is asked for is the board's, never the host's
// (REQ-CHAT-20261206-012). Two things of the host used to be in it, and a
// case passed or failed by them: with a scratch directory whose path was 68
// to 74 characters long (a copy of the tree at a path of 41 to 47 characters
// and a seven-digit process id) the Picture screen's buffer of
// memory_line_drawings_go_through_an_access_point_cycle found no place when
// the case ran after another one; in the repository's own directory, or
// alone, it found one.
//
// * The host directory. PosixFileSystem makes a string of its root and the
//   path for every operation, and the model's stores had the scratch
//   directory as their root: the source tree's path and the process id. The
//   board's file system layer does make such a string (Arduino's VFS:
//   malloc(strlen(mount point) + strlen(path) + 1) for every operation), but
//   of "/littlefs" or "/sd" and the path. So the model's run works in its
//   scratch directory (ModelDir) and its stores' roots are relative names as
//   long as the board's mount points: the strings are the board's size, and
//   neither the tree's place nor the process id reaches the model.
// * The tables the application makes once, on first use, and keeps for the
//   life of the process (the line tiers, the built-in pictures, the looks,
//   the built-in profiles: six blocks, about 4 KB). The first model a
//   process ran had them in its heap, every later one did not, so a case's
//   heap depended on whether another had run before it. They are made
//   before the model starts (ModelOn), for every run alike; on the board
//   they are part of what it holds when idle, which the model fills up to
//   the board's idle figure anyway (`rest` below).
//
// ModelOn checks at its end that nothing made on the model's heap is still
// held (a table made on first use would be), and
// memory_the_model_is_the_same_wherever_the_tree_is_and_whatever_ran_before
// that two scratch directories of different lengths, and a first and a
// second run, ask the model for the same blocks at the same places.
const char* const kModelInternal = "_littlefs";   // as long as the board's "/littlefs"
const char* const kModelCard = "_sd";             // as long as the board's "/sd"
// The run's scratch directory, emptied, as the process's working directory
// until the run ends.
struct ModelDir {
    std::string path;
    int back = -1;
    bool entered = false;
    explicit ModelDir(const std::string& name) : path(scratchDir(name)) {
        back = open(".", O_RDONLY | O_DIRECTORY);
        entered = back >= 0 && chdir(path.c_str()) == 0;
    }
    ~ModelDir() {
        if (back < 0) return;
        if (entered && fchdir(back) != 0) fail(__FILE__, __LINE__, "the working directory could not be restored after the model's run");
        close(back);
    }
    ModelDir(const ModelDir&) = delete;
    ModelDir& operator=(const ModelDir&) = delete;
};
// The application's tables that are made once, on first use, for the life of
// the process.
void makeProcessTables() {
    (void)lineTiers();
    (void)sampleArtworks();
    (void)looks();
    (void)builtinProfiles();
    (void)builtinMachineProfiles();
    (void)isRetiredLookKey("");
}
struct ModelOn {
    ModelOn(const size_t* regions, int n) {
        makeProcessTables();
        heapModelBegin(regions, n);
    }
    ~ModelOn() {
        // Everything the run made on the model's heap has been given back by
        // now (the lab's own copies of notes and messages are in strings
        // made before the model started). A block still held is something
        // made for the life of the process: add it to makeProcessTables().
        // Not checked after another failure, whose message is such a block.
        size_t bytes = 0;
        const size_t held = heapModelUsed(&bytes);
        if (held && !currentFailed()) {
            heapModelListUsed("at the model's end");
            fail(__FILE__, __LINE__, std::to_string(held) + " block(s), " + std::to_string(bytes) + " bytes, made on the model's heap are still held at its end");
        }
        heapModelEnd();
    }
};
// The lab's copy of a status, in the string made before the model started
// (reserved by the caller; a longer message is cut to its room).
void keepStatus(Status& to, const Status& from) {
    to.code = from.code;
    to.message.assign(from.message, 0, std::min(from.message.size(), to.message.capacity()));
}
// `splitTo` > 0: the heap as the board left it after the access point was
// on and off again (tmp/memtest/after-4c69a81.log: 85,744 free, the largest
// block 26,612): free memory in pieces of that size, kept apart by small
// blocks that stay.
// `svg`: the picture is this SVG line drawing (a vector artwork) instead of a photograph.
// `wifi`: the access point is reported on (the heap's figures stay the given ones).
// `scratch`: the name of the run's scratch directory (under tmp/tests of the
// source tree, with the process id); nothing in the model depends on it.
void boardSequence(const std::vector<std::string>& order, size_t idleFree, size_t* idleLargest, std::vector<ModelRun>& runs, size_t splitTo = 0,
                   const std::string* svg = nullptr, bool wifi = false, const char* scratch = "memmodel") {
    runs.clear();
    runs.reserve(order.size());
    for (const auto& n : order) {
        runs.push_back(ModelRun{n, Status::Ok()});
        runs.back().note.reserve(400);   // made before the model starts: the lab's copy of a note takes nothing from the model's heap
        runs.back().status.message.reserve(400);   // nor does its copy of a message (keepStatus)
    }
    ModelDir dir(scratch);
    REQUIRE(dir.entered);
    int picW = 160, picH = 160;   // lab knob SOT_MEMLAB_PICTURE=<w>x<h>: another photograph's size (the board's F-1 Jet is 3:2)
    if (const char* pic = getenv("SOT_MEMLAB_PICTURE")) {
        picW = std::max(16, atoi(pic));
        if (const char* x = strchr(pic, 'x')) picH = std::max(16, atoi(x + 1));
    }
    const std::string png = encodePng(photoImage(picW, picH));
    // "upload": a phone's photograph, as upload.py sends it (160 x 114, JPEG
    // with grain), made before the model starts.
    std::string upload;
    if (std::find(order.begin(), order.end(), "upload") != order.end()) {
        GrayImage phone = photoImage(160, 114);
        uint32_t seed = 4711;
        for (size_t i = 0; i < phone.size(); i++) {
            seed = seed * 1103515245u + 12345u;
            phone.data()[i] = static_cast<uint8_t>(std::min(255, std::max(0, phone.data()[i] + static_cast<int>((seed >> 16) % 61) - 30)));
        }
        upload = encodeJpeg(phone, 90);
    }
    std::string uploadedId;
    uploadedId.reserve(32);
    const size_t regions[] = {6560, 56160, 57440, 15072, 113840};
    ModelOn model(regions, 5);
    {
        PosixFileSystem fs(kModelInternal);
        CardFs card(kModelCard);
        DesktopClock clock(true);
        ModelSystem sys;
        StackRunner runner;
        TestNetwork net;
        Platform p;
        p.network = &net;
        p.fs = &fs;
        p.content = &card;
        p.clock = &clock;
        p.system = &sys;
        p.tasks = &runner;
        p.limits = ResourceLimits::embedded();
        if (gTaskMarks) {
            p.limits.stageMark = &TaskMarks::mark;
            p.limits.stageMarkCtx = gTaskMarks;
        }
        std::unique_ptr<uint8_t[]> display(new uint8_t[9600]);   // the display's draw buffer
        std::unique_ptr<uint8_t[]> motionStacks(new uint8_t[2 * 4096]);
        std::unique_ptr<Application> app(new Application(p));
        REQUIRE_OK(app->start());
        Api api(*app);
        if (wifi || getenv("SOT_MEMLAB_WIFI")) net.active = true;   // lab knob as well
        runner.radio = net.active && !getenv("SOT_MEMLAB_NORADIO");
        if (getenv("SOT_MEMLAB")) printf("LAB model after start: free %zu largest %zu refused %zu\n", heapModelFree(), heapModelLargest(), heapModelFailures());
        ArtworkMeta meta;
        if (svg)
            REQUIRE_OK(app->importArtwork(reinterpret_cast<const uint8_t*>(svg->data()), svg->size(), "knot", meta));
        else
            REQUIRE_OK(app->importArtwork(reinterpret_cast<const uint8_t*>(png.data()), png.size(), "pagoda", meta));
        GrayImage preview;   // the touchscreen's preview of the Style screen
        REQUIRE(preview.create(168, 120, 0xC9));
        // What the access point keeps from its first start on (the web server's
        // task and the IP stack's, 16 KB), as after an earlier start: on the
        // board it sits apart from the large blocks (apmap-44e3399.log).
        std::vector<void*> apKept;
        for (const std::string& o : order)
            if (o == "apon" && apKept.empty())
                for (size_t n : {8192u, 4096u, 2560u, 1024u}) apKept.push_back(std::malloc(n));
        // The rest of what the device holds, in pieces of 1 KB, down to its
        // idle figure (the card resting, as when the board measured it).
        card.relax();
        std::vector<std::unique_ptr<uint8_t[]>> rest;
        while (heapModelFree() > idleFree + 1024) rest.emplace_back(new uint8_t[1000]);
        if (!splitTo && getenv("SOT_MEMLAB_SPLIT")) splitTo = static_cast<size_t>(atoi(getenv("SOT_MEMLAB_SPLIT")));   // lab knob
        if (splitTo) heapModelSplit(splitTo);
        if (idleLargest) *idleLargest = heapModelLargest();
        REQUIRE_OK(app->selectArtwork(meta.id));
        uint32_t logSeq = 0;
        // "apon" / "apoff": the access point switched on and off, with what it
        // takes on the board (44e3399, tmp/memtest/apmap-44e3399.log): from its
        // first start on, 16 KB that stay (the web server's task and the IP
        // stack's), made before the radio's buffers; then the radio's, about 37
        // KB in 60 blocks, given back when it goes off. The Picture screen gives
        // up its buffer while the access point is on and makes it again when it
        // goes off, then reads the picture from the card (ui_kiosk.cpp).
        std::vector<void*> apRadio;
        auto apOn = [&]() {
            static const size_t radio[] = {6656, 4096, 3584, 2304, 2048, 1664, 1664, 1664, 1536, 1024, 1024, 1024, 1024};
            for (size_t n : radio) apRadio.push_back(std::malloc(n));
            for (int i = 0; i < 47; i++) apRadio.push_back(std::malloc(i % 3 == 0 ? 320 : i % 3 == 1 ? 128 : 64));
            preview.clear();   // the screen's next tick, after the radio has started
            net.active = true;
            runner.radio = !getenv("SOT_MEMLAB_NORADIO");
        };
        auto apOff = [&]() {
            for (void* b : apRadio) std::free(b);
            apRadio.clear();
            net.active = false;
            runner.radio = false;
            runner.radioIdle();
            REQUIRE(preview.create(168, 120, 0xC9));
            card.take();   // the picture read into it
            if (!getenv("SOT_MEMLAB_CARDSTAYS")) card.relax();
        };
        // What a stored picture's requests outside a conversion take
        // (REQ-CHAT-20261206-014, ADR-000229), on the picture of this run:
        // "whole": the picture read into one block of its size, as every
        //   screen and the page's request did up to firmware f39efa7;
        // "show" / "hide": the touchscreen's large picture, read to fit
        //   (the Gallery's and the Picture view's: Library::loadImageFitting
        //   and Gallery::loadPictureFitting are one read), held until "hide";
        // "copy": the gallery's copy of it, file to file (Next: Style on a
        //   picture that has none), while "show" still holds the picture;
        // "page:image": GET /artworks/<id>/image as the page's converter asks;
        // "card:<bytes>": the card's mount takes one block of that size from here on.
        GrayImage shown;
        struct CardBlock {
            ~CardBlock() { gCardMountBlock = 0; }
        } cardBlock;
        for (ModelRun& r : runs) {
            if (r.name.compare(0, 5, "card:") == 0) {
                card.relax();
                gCardMountBlock = static_cast<size_t>(atoi(r.name.c_str() + 5));
                r.freeAfter = heapModelFree();
                r.largestAfter = heapModelLargest();
                r.cardAfter = true;
                continue;
            }
            if (r.name == "whole" || r.name == "show" || r.name == "hide" || r.name == "copy" || r.name == "page:image") {
                const size_t refusedBefore = heapModelFailures();
                heapModelResetLowest();
                if (r.name == "whole") {
                    GrayImage img;
                    keepStatus(r.status, app->library().loadImage(meta.id, img));
                    r.width = img.width();
                } else if (r.name == "show") {
                    keepStatus(r.status, app->library().loadImageFitting(meta.id, Application::pictureRoomOf, app.get(), shown));
                    r.width = shown.width();
                } else if (r.name == "hide") {
                    shown.clear();
                } else if (r.name == "copy") {
                    ArtworkMeta copy;
                    keepStatus(r.status, app->library().addStoredPicture(card, app->library().imageFile(meta.id), "", "copy", 1700000000, copy));
                    r.width = copy.width;
                } else {
                    ApiRequest req;
                    req.method = "GET";
                    req.path = std::string(kApiPrefix) + "/artworks/" + meta.id + "/image";
                    ApiResponse resp = api.handle(req);
                    if (resp.status != 200) keepStatus(r.status, makeError(ErrorCode::OutOfMemory, "HTTP " + std::to_string(resp.status) + " " + resp.body));
                    else if (resp.body.size() > 26) r.width = static_cast<uint8_t>(resp.body[18]) | (static_cast<uint8_t>(resp.body[19]) << 8);
                    r.answerBytes = resp.body.size();
                }
                r.lowestFree = heapModelLowest();
                r.refused = heapModelFailures() - refusedBefore;
                card.relax();
                r.freeAfter = heapModelFree();
                r.largestAfter = heapModelLargest();
                r.cardAfter = true;
                continue;
            }
            if (r.name == "map" || r.name.compare(0, 4, "map:") == 0) {   // the model's heapmap here ("map:<bytes>": blocks from that size listed)
                heapModelMap(r.name == "map" ? 2048 : static_cast<size_t>(atoi(r.name.c_str() + 4)));
                r.freeAfter = heapModelFree();
                r.largestAfter = heapModelLargest();
                r.cardAfter = true;
                continue;
            }
            if (r.name == "apon" || r.name == "apoff") {
                if (r.name == "apon") apOn();
                else apOff();
                r.freeAfter = heapModelFree();
                r.largestAfter = heapModelLargest();
                r.cardAfter = true;
                continue;
            }
            // "split:<bytes>": from here on the heap's free memory is in
            // pieces of that size (the board after a Wi-Fi cycle); "unsplit".
            // "carve:<a>/<b>/...": the free memory is exactly blocks of those sizes.
            if (r.name.compare(0, 6, "split:") == 0 || r.name.compare(0, 6, "carve:") == 0 || r.name == "unsplit") {
                if (splitTo) heapModelUnsplit();
                splitTo = r.name == "unsplit" ? 0 : static_cast<size_t>(atoi(r.name.c_str() + 6));
                if (r.name.compare(0, 6, "carve:") == 0) {
                    std::vector<size_t> pieces;
                    for (const char* c = r.name.c_str() + 6; *c;) {
                        pieces.push_back(static_cast<size_t>(atoi(c)));
                        while (*c && *c != '/') c++;
                        if (*c == '/') c++;
                    }
                    heapModelCarve(pieces.data(), static_cast<int>(pieces.size()));
                } else if (splitTo) {
                    heapModelSplit(splitTo);
                }
                r.freeAfter = heapModelFree();
                r.largestAfter = heapModelLargest();
                continue;
            }
            // "upload": the phone's picture sent to POST /artworks as the
            // board's web server hands it to the main loop (the body in the
            // server's buffer, another task's block); what the main loop
            // keeps of it is counted as a conversion's is ("kept").
            // "pick:upload" / "pick:start": the looks that follow convert
            // the uploaded picture / the first one.
            if (r.name == "upload") {
                void* body = std::malloc(upload.size());
                REQUIRE(body != nullptr);
                memcpy(body, upload.data(), upload.size());
                ApiRequest req;
                req.method = "POST";
                req.path = std::string(kApiPrefix) + "/artworks";
                req.query.emplace_back("name", "phone-160x114");
                req.setBodyView(static_cast<const uint8_t*>(body), upload.size());
                static uint32_t uploads = 0;
                const uint32_t upTag = 0x40000000u + ++uploads;
                if (getenv("SOT_MEMLAB_TRACE")) heapTrace(static_cast<size_t>(atoi(getenv("SOT_MEMLAB_TRACE"))));
                heapModelResetLowest();
                heapModelSetTag(upTag);
                {
                    ApiResponse resp = api.handle(req);
                    resp.materialize();
                    Json j;
                    if (resp.status != 201) keepStatus(r.status, makeError(ErrorCode::IoError, "upload: HTTP " + std::to_string(resp.status) + " " + resp.body));
                    else if (Json::parse(resp.body, j)) uploadedId = j.get("id").asString("");
                }
                heapModelSetTag(0);
                heapTrace(0);
                std::free(body);
                r.lowestFree = heapModelLowest();
                card.relax();
                r.keptBlocks = heapModelTagged(upTag, &r.keptBytes);
                if (getenv("SOT_MEMLAB_KEPT")) heapModelListTagged(upTag, "upload main");
                r.freeAfter = heapModelFree();
                r.largestAfter = heapModelLargest();
                r.cardAfter = true;
                continue;
            }
            if (r.name == "pick:upload" || r.name == "pick:start") {
                keepStatus(r.status, app->selectArtwork(r.name == "pick:upload" ? uploadedId : meta.id));
                r.freeAfter = heapModelFree();
                r.largestAfter = heapModelLargest();
                r.cardAfter = true;
                continue;
            }
            if (getenv("SOT_MEMLAB_TRACE")) {
                fprintf(stderr, "HEAP ---- %s\n", r.name.c_str());
                heapTrace(static_cast<size_t>(atoi(getenv("SOT_MEMLAB_TRACE"))));
            }
            if (r.name.compare(0, 5, "look:") == 0) {
                // A look of the Style screen, with its first choices.
                const int li = lookIndex(r.name.c_str() + 5);
                REQUIRE(li >= 0);
                int choice[kLookControls];
                lookStartChoices(looks()[li], choice);
                keepStatus(r.status, app->setWorkingSettings(applyLook(looks()[li], app->workspace().settings, choice, meta.isVector())));
            } else {
                keepStatus(r.status, app->applyProfile(r.name));
            }
            heapResetPeak();
            heapModelResetLowest();
            const size_t before = heapLive();
            const size_t arenasBefore = app->scratch().lastCapacity();
            static uint32_t conversions = 0;
            const uint32_t convTag = 0x80000000u + ++conversions;   // the main loop's part (the task's is the runner's)
            heapModelSetTag(convTag);
            const size_t refusedBefore = heapModelFailures();
            if (r.status.ok()) keepStatus(r.status, app->startProcessing(true));
            r.refused = heapModelFailures() - refusedBefore;
            heapModelSetTag(0);
            r.lowestFree = heapModelLowest();
            r.arena = app->scratch().lastCapacity() != arenasBefore || app->scratch().peak() ? app->scratch().lastCapacity() : 0;
            r.arenaPeak = app->scratch().peak();
            const size_t took = heapPeak() - before;
            r.heapBeside = took > r.arena + 12 * 1024 ? took - r.arena - 12 * 1024 : 0;
            if (r.status.ok()) keepStatus(r.status, app->processingStatus());
            const Workspace& ws = app->workspace();
            if (r.status.ok()) {
                const size_t at = ws.note.find("tier ");
                r.tier = at != std::string::npos ? std::atoi(ws.note.c_str() + at + 5) : (ws.settings.algorithm() == Algorithm::LineDrawing ? 1 : 0);
                r.width = ws.converted.width();
                r.note = ws.note;
                r.pathBytes = ws.path.bytes();
                r.points = ws.path.points();
            }
            card.relax();   // the card rests between the runs, as on the device after a few seconds
            runner.radioIdle();   // the frames taken during the run are sent
            heapTrace(0);
            r.leftBlocks = heapModelTagged(runner.lastTag, &r.leftBytes);
            r.keptBlocks = heapModelTagged(convTag, &r.keptBytes);
            if (getenv("SOT_MEMLAB_KEPT")) {
                heapModelListTagged(runner.lastTag, (r.name + " task").c_str());
                heapModelListTagged(convTag, (r.name + " main").c_str());
            }
            r.freeAfter = heapModelFree();
            r.largestAfter = heapModelLargest();
            for (const LogEntry& e : app->log().recent(16)) {
                if (e.seq > logSeq && e.message.find("without the network's reserve") != std::string::npos) r.networkRetry = true;
                if (e.seq > logSeq && getenv("SOT_MEMLAB_NOTES") &&
                    (e.message.find("Scratch arena") != std::string::npos || e.message.find("Picture read") != std::string::npos ||
                     e.message.find("No scratch") != std::string::npos || e.message.find("Converting again") != std::string::npos))
                    printf("LAB log   %-20s %s\n", r.name.c_str(), e.message.c_str());
            }
            { const std::vector<LogEntry> last = app->log().recent(1); logSeq = last.empty() ? logSeq : last.back().seq; }
            // Back in the gallery: the card is mounted again.
            r.cardAfter = card.take();
            card.relax();
        }
        rest.clear();
        for (void* b : apRadio) std::free(b);
        for (void* b : apKept) std::free(b);
        if (splitTo) heapModelUnsplit();
    }
}
void printRuns(const char* what, size_t idleLargest, const std::vector<ModelRun>& runs) {
    if (!getenv("SOT_MEMLAB")) return;
    // The history is the last model's: printRuns follows its run.
    printf("LAB model %s, idle: largest %zu, history %016llx\n", what, idleLargest, static_cast<unsigned long long>(heapModelHistory()));
    for (const auto& r : runs)
        printf("LAB model %-20s %-28.28s tier %d width %3d | arena %5zu peak %5zu, heap beside %5zu, lowest free %6zu | after: free %6zu largest %6zu card %s, "
               "left by the task %zu (%zu B), kept %zu (%zu B), refused %zu%s\n",
               r.name.c_str(), r.status.ok() ? "ok" : r.status.message.c_str(), r.tier, r.width, r.arena, r.arenaPeak, r.heapBeside, r.lowestFree,
               r.freeAfter, r.largestAfter, r.cardAfter ? "ok" : "FAILS", r.leftBlocks, r.leftBytes, r.keptBlocks, r.keptBytes, r.refused,
               r.networkRetry ? ", again without the network's share" : "");
    if (getenv("SOT_MEMLAB_NOTES"))
        for (const auto& r : runs)
            if (!r.note.empty()) printf("LAB note  %-20s %s\n", r.name.c_str(), r.note.c_str());
}
}  // namespace

// Exploration aid: SOT_MEMLAB_ORDER="look:lines,split:21492,look:lines" runs
// that sequence on the model (SOT_MEMLAB_IDLE: the idle free heap,
// SOT_MEMLAB_WIFI: the access point reported on) and prints it.
TEST(memory_lab_runs_a_given_sequence_on_the_model) {
    const char* spec = getenv("SOT_MEMLAB_ORDER");
    if (!spec || !heapCountsMalloc()) return;
    std::vector<std::string> order;
    std::string item;
    for (const char* c = spec;; c++) {
        if (*c == ',' || *c == 0) {
            if (!item.empty()) order.push_back(item);
            item.clear();
            if (!*c) break;
        } else {
            item += *c;
        }
    }
    size_t idleLargest = 0;
    std::vector<ModelRun> runs;
    boardSequence(order, getenv("SOT_MEMLAB_IDLE") ? static_cast<size_t>(atoi(getenv("SOT_MEMLAB_IDLE"))) : 80 * 1024, &idleLargest, runs);
    printRuns(spec, idleLargest, runs);
}

// What the model is asked for is the board's, never the host's
// (REQ-CHAT-20261206-012; ModelDir and ModelOn above). The same sequence (a
// line drawing, the access point on, a phone's upload and its line drawing,
// Crosshatch, the access point off, a line drawing) three times: the first
// model this process runs when the case is run alone or with the whole
// file, the same again, and once more from a scratch directory whose path is
// 60 characters longer. Each time the model is asked for the same blocks in
// the same order and gives them the same places (heapModelHistory: every
// allocation's size and address, every release), so every figure a case
// reads from it is the same too. Before, the three differed: the scratch
// directory's path was in the strings the stores make for every operation,
// and the first run had the application's tables in its heap.
TEST(memory_the_model_is_the_same_wherever_the_tree_is_and_whatever_ran_before) {
    if (!heapCountsMalloc()) return;
    const std::vector<std::string> order = {"look:lines", "apon", "upload", "pick:upload", "look:lines", "look:crosshatch", "apoff", "look:lines"};
    struct Round {
        const char* what;
        std::string scratch;
        std::vector<ModelRun> runs;
        size_t idleLargest = 0;
        uint64_t history = 0;
    };
    Round rounds[] = {{"first", "memsame", {}, 0, 0},
                      {"again", "memsame", {}, 0, 0},
                      {"from a longer path", "memsame-" + std::string(59, 'x'), {}, 0, 0}};
    // One line of every figure a case reads of a run.
    auto figures = [](const ModelRun& r) {
        char buf[320];
        snprintf(buf, sizeof buf, "%s: %s, tier %d, width %d, arena %zu peak %zu, heap beside %zu, lowest free %zu, after: free %zu largest %zu card %d, left %zu (%zu B), kept %zu (%zu B), path %llu B %u points%s",
                 r.name.c_str(), r.status.ok() ? "ok" : r.status.message.c_str(), r.tier, r.width, r.arena, r.arenaPeak, r.heapBeside, r.lowestFree, r.freeAfter,
                 r.largestAfter, r.cardAfter ? 1 : 0, r.leftBlocks, r.leftBytes, r.keptBlocks, r.keptBytes, static_cast<unsigned long long>(r.pathBytes), r.points,
                 r.networkRetry ? ", again without the network's share" : "");
        return std::string(buf);
    };
    for (Round& round : rounds) {
        boardSequence(order, 90 * 1024, &round.idleLargest, round.runs, 0, nullptr, false, round.scratch.c_str());
        round.history = heapModelHistory();
        printRuns((std::string("the same model, ") + round.what).c_str(), round.idleLargest, round.runs);
        REQUIRE(round.runs.size() == order.size());
        for (const ModelRun& r : round.runs) CHECK_OK(r.status);
    }
    CHECK(rounds[0].runs[4].width > 0);   // the sequence did its work: the uploaded picture was converted
    for (size_t k = 1; k < 3; k++) {
        CHECK_EQ(rounds[k].idleLargest, rounds[0].idleLargest);
        for (size_t i = 0; i < order.size(); i++) CHECK_EQ(figures(rounds[k].runs[i]), figures(rounds[0].runs[i]));
        if (rounds[k].history != rounds[0].history)
            fail(__FILE__, __LINE__, std::string("the model was asked for other blocks, or placed them elsewhere, ") + rounds[k].what + " than first");
    }
}

// On the board (firmware d9e9888, Wi-Fi off, about 80 KB free in one 61 KB
// block and scattered pieces) the line drawing of a 160 x 160 picture
// reached only Tier 3, every other look ran at 112 px, and after a few
// conversions the picture could not even be loaded although 76 KB were
// free: the largest block had fallen to 20 KB (tmp/memtest/before-d9e9888.log).
// On the model of that heap, the Style screen's looks in any order: every
// conversion succeeds, Lines is made at Tier 1 each time, the others at 160
// or (with less room) 112 px, and afterwards the heap's largest block is whole again, so
// the memory card can be mounted (22.8 KB in one block) and the next
// conversion finds the same room (REQ-CHAT-20261205-017).
TEST(memory_looks_in_any_order_on_a_model_of_the_device_heap) {
    if (!heapCountsMalloc()) return;   // the model needs malloc counted
    const std::vector<std::string> order = {"look:lines",      "look:pattern", "look:crosshatch", "look:lines", "look:crosshatch",
                                            "look:pattern",    "look:lines",   "look:lines",      "look:pattern", "look:pattern",
                                            "look:crosshatch", "look:lines"};
    size_t idleLargest = 0;
    std::vector<ModelRun> runs;
    boardSequence(order, 80 * 1024, &idleLargest, runs);
    printRuns("looks", idleLargest, runs);
    for (const ModelRun& r : runs) {
        CHECK_OK(r.status);
        CHECK(r.cardAfter);
        if (r.name == "look:lines") CHECK_EQ(r.tier, 1);
        else CHECK(r.width == 160 || r.width == ResourceLimits::embedded().lowMemoryWorkingWidth);
        CHECK(r.largestAfter >= 44 * 1024);   // the picture and the canvas of the next conversion fit in one block
        // Nothing the conversion's task made is left in the heap: whatever it
        // left would sit where the arena's block was cut, and the next
        // conversion would find that block split (the board: 57,332 bytes
        // before the first conversion, 38,900 after it).
        CHECK_EQ(r.leftBlocks, static_cast<size_t>(0));
    }
}

// After a Wi-Fi cycle the board's heap had 85 KB free but no block over
// 26.6 KB: the arena is then made of several blocks, and Lines is still made
// at Tier 1 (the phone's picture is converted once the access point is off),
// the other looks too, and nothing fails.
TEST(memory_lines_after_a_wifi_cycle_on_a_model_of_the_device_heap) {
    if (!heapCountsMalloc()) return;
    const std::vector<std::string> order = {"look:lines", "look:pattern", "look:crosshatch", "look:lines"};
    size_t idleLargest = 0;
    std::vector<ModelRun> runs;
    boardSequence(order, 86 * 1024, &idleLargest, runs, 26612);
    printRuns("after a Wi-Fi cycle", idleLargest, runs);
    CHECK(idleLargest <= 27 * 1024);
    for (const ModelRun& r : runs) {
        CHECK_OK(r.status);
        CHECK(r.cardAfter);
        if (r.name == "look:lines") CHECK_EQ(r.tier, 1);
        CHECK_EQ(r.leftBlocks, static_cast<size_t>(0));
    }
}

// While the access point is on, a conversion leaves the heap kWifiHeapKeep
// (8 KB) more, and the radio takes its frames from it as they come (the
// model's task runner, calibrated to the board: with only that share kept
// beside a line arena 44e3399 went down to 3,208-3,628 bytes free during
// Lines with the access point on, tmp/memtest/quick-44e3399.log). A line
// arena therefore keeps kRadioHeapKeep more beside it, and one large enough
// for Tier 1 kWideHeapKeep more again: in every run that keeps the share the
// heap's lowest point stays at 4 KB or more (the board's target; 5.3 KB or
// more on the model). With room to spare the line drawing is still made at
// Tier 1; with less, at Tier 3 rather than near the bottom of the heap.
// Lines, a raster look, Lines again: none fails, none is better with the
// access point on than off, and at most one run in each sequence is made
// again without the share (the conversion never fails for it).
TEST(memory_with_the_access_point_on_a_conversion_leaves_the_network_its_reserve) {
    if (!heapCountsMalloc()) return;
    const std::vector<std::string> order = {"look:lines", "look:pattern", "look:lines"};
    for (size_t idle : {96u * 1024u, 80u * 1024u, 72u * 1024u, 64u * 1024u}) {
        size_t idleLargest = 0;
        std::vector<ModelRun> off, on;
        boardSequence(order, idle, &idleLargest, off);
        boardSequence(order, idle, &idleLargest, on, 0, nullptr, true);
        printRuns(("access point off, idle " + std::to_string(idle)).c_str(), idleLargest, off);
        printRuns(("access point on, idle " + std::to_string(idle)).c_str(), idleLargest, on);
        int retries = 0;
        for (size_t i = 0; i < order.size(); i++) {
            CHECK_OK(off[i].status);
            CHECK_OK(on[i].status);
            CHECK_EQ(on[i].leftBlocks, 0u);
            retries += on[i].networkRetry;
            if (!on[i].networkRetry) CHECK(on[i].lowestFree >= 4u * 1024u);
        }
        CHECK(retries <= 1);
        CHECK(!on[0].networkRetry);   // the first conversion after the access point came on keeps the share
        if (idle == 96u * 1024u) {
            CHECK_EQ(on[0].tier, 1);   // with 96 KB free the line drawing is still made at Tier 1
            CHECK(on[0].lowestFree >= 8u * 1024u);
        }
        if (idle == 80u * 1024u) CHECK_EQ(on[0].tier, 3);   // Tier 1 would leave too little beside its arena
        for (size_t i : {size_t(0), size_t(2)})
            if (!on[i].networkRetry) CHECK(on[i].tier >= off[i].tier);
    }
}

// REQ-CHAT-20261206-013: the board's lowest free heap is measured between
// stage marks, and the conversion's task had none for what it does before
// the pipeline (the arena, the picture) and after it (the path's end, the
// images stored, the arena given back): those times could only be counted
// with the time between two conversions. The task now marks them itself.
// On the model: the marks in order, nothing asked of the heap before the
// first, and nothing taken from it after the last.
TEST(memory_the_conversion_task_marks_everything_it_does_around_the_pipeline) {
    if (!heapCountsMalloc()) return;
    TaskMarks marks;
    struct Asked {
        explicit Asked(TaskMarks* m) { gTaskMarks = m; }
        ~Asked() { gTaskMarks = nullptr; }
    } asked(&marks);
    size_t idleLargest = 0;
    std::vector<ModelRun> runs;
    boardSequence({"look:crosshatch"}, 96u * 1024u, &idleLargest, runs);
    REQUIRE(runs.size() == 1u);
    CHECK_OK(runs[0].status);
    std::string lab;
    for (int i = 0; i < marks.count; i++) lab += std::string(" ") + marks.names[i];
    if (getenv("SOT_MEMLAB")) printf("LAB conversion task marks:%s\n", lab.c_str());
    REQUIRE(marks.count >= 8);
    const std::vector<std::string> head(marks.names, marks.names + 4);
    CHECK(head == std::vector<std::string>({"start", "arena", "read", "frame"}));
    const std::vector<std::string> tail(marks.names + marks.count - 3, marks.names + marks.count);
    CHECK(tail == std::vector<std::string>({"done", "store", "<end>"}));
    for (int i = 0; i + 1 < marks.count; i++) CHECK(std::string(marks.names[i]) != "<end>");   // one end, and it is the last
    CHECK_EQ(marks.atFirstMark, marks.taskEntered);    // "start" is the first thing the task does
    CHECK_EQ(marks.leastAfterEnd, marks.freeAtEnd);    // after the end mark it takes nothing
}

// The access point switched on and off between conversions, with what it
// takes on the board ("apon"/"apoff": 16 KB kept from its first start, the
// radio's 37 KB given back when it goes off, the Picture screen's buffer
// given up meanwhile and made again when it goes off, its picture read from
// the card). Lines before, with and after it, a raster look and Crosshatch
// with it on: none fails, and while the access point is on no line drawing
// takes the heap below 4 KB (on 44e3399 the board went down to 3,208 bytes,
// tmp/memtest/quick-44e3399.log). After it the line drawing is made, at
// whatever tier the heap the access point leaves allows (a heap split by
// the other tasks' blocks made while it was on: Tier 3 or 4 below about 90
// KB idle on the model, Tier 1 above; docs/PERFORMANCE.md).
TEST(memory_line_drawings_go_through_an_access_point_cycle) {
    if (!heapCountsMalloc()) return;
    const std::vector<std::string> order = {"look:lines", "apon", "look:lines", "look:pattern", "look:lines", "look:crosshatch", "apoff", "look:lines",
                                            "look:pattern", "look:lines"};
    for (size_t idle : {86u * 1024u, 90u * 1024u, 94u * 1024u}) {
        size_t idleLargest = 0;
        std::vector<ModelRun> runs;
        boardSequence(order, idle, &idleLargest, runs);
        printRuns(("access point cycle, idle " + std::to_string(idle)).c_str(), idleLargest, runs);
        bool apOn = false;
        for (const ModelRun& r : runs) {
            if (r.name == "apon" || r.name == "apoff") {
                apOn = r.name == "apon";
                continue;
            }
            CHECK_OK(r.status);
            CHECK_EQ(r.leftBlocks, 0u);
            // Nor does the main loop keep a block of its own from a conversion
            // (the notes, the job header's coordinate system, the path's
            // scratch file name): made while the access point was on, one
            // stayed in the Picture screen's buffer's place on the board and
            // the buffer could not be made there again (apcycle-e694f8e.log).
            CHECK_EQ(r.keptBlocks, 0u);
            if (apOn && r.name == "look:lines" && !r.networkRetry) CHECK(r.lowestFree >= 4u * 1024u);
        }
        CHECK_EQ(runs[0].tier, 1);   // before the access point came on
    }
}

// The phone flow: the access point on, a phone's picture uploaded (POST
// /artworks, as the board's web server hands it to the main loop), Lines of
// it with the access point on and again after it went off. The upload and
// the conversions keep no block of their own on the main loop (on the board
// blocks were left in the Picture screen's buffer's place after the upload,
// tmp/memtest/upload-f2023eb.log; on the model none of them is the
// application's), and nothing fails.
TEST(memory_a_phone_upload_keeps_no_block_on_the_main_loop) {
    if (!heapCountsMalloc()) return;
    const std::vector<std::string> order = {"look:lines", "apon", "upload", "pick:upload", "look:lines", "apoff", "look:lines"};
    for (size_t idle : {86u * 1024u, 94u * 1024u}) {
        size_t idleLargest = 0;
        std::vector<ModelRun> runs;
        boardSequence(order, idle, &idleLargest, runs);
        printRuns(("phone upload, idle " + std::to_string(idle)).c_str(), idleLargest, runs);
        for (const ModelRun& r : runs) {
            CHECK_OK(r.status);
            CHECK_EQ(r.leftBlocks, 0u);
            CHECK_EQ(r.keptBlocks, 0u);
        }
        CHECK(runs[4].width > 0);   // the uploaded picture was converted
    }
}

// A heap split into blocks of 17 KB and less (83 KB free): the line
// drawing's arena of several blocks and the heap at its working width both
// run out (the canvas and the picture cannot be placed with the stages'
// buffers), and it is made at the reduced width instead of failing ("Not
// enough memory to process the image at this detail level" before).
TEST(memory_a_line_drawing_on_a_split_heap_is_made_at_the_reduced_width) {
    if (!heapCountsMalloc()) return;
    const std::vector<std::string> order = {"look:lines", "carve:17400/16384/12288/11264/10240/9216/8192/6144", "look:lines"};
    size_t idleLargest = 0;
    std::vector<ModelRun> runs;
    boardSequence(order, 92u * 1024u, &idleLargest, runs);
    printRuns("split heap", idleLargest, runs);
    CHECK_OK(runs[0].status);
    CHECK_EQ(runs[0].tier, 1);
    REQUIRE_OK(runs[2].status);
    CHECK(runs[2].width <= 112);
    CHECK(runs[2].note.find("reduced size") != std::string::npos);
    CHECK_EQ(runs[2].leftBlocks, 0u);
}

// A picture from the phone with the access point on (REQ-CHAT-20261205-017,
// phone flow (a)): the browser sends a 160 x 120 JPEG; the device holds the
// upload while it decodes the picture (TJpgDec: the picture and 5 KB) and
// while it stores it on the memory card, whose mount takes a 22.8 KB block.
// Through the internal store (Library::setStaging) the picture has left
// memory before the card is mounted: the import fits where the picture,
// the upload and the card's buffers together do not.
TEST(memory_a_phone_picture_is_imported_with_the_access_point_on) {
    if (!heapCountsMalloc()) return;
    GrayImage photo = photoImage(160, 120);
    uint32_t seed = 12345;   // with grain, about the size of a photograph's JPEG at this size
    for (size_t i = 0; i < photo.size(); i++) {
        seed = seed * 1103515245u + 12345u;
        photo.data()[i] = static_cast<uint8_t>(std::min(255, std::max(0, photo.data()[i] + static_cast<int>((seed >> 16) % 61) - 30)));
    }
    const std::string upload = encodeJpeg(photo, 90);
    photo.clear();
    if (getenv("SOT_MEMLAB")) printf("LAB import upload %zu B\n", upload.size());
    REQUIRE(upload.size() > 8000u);
    auto attempt = [&](size_t idleFree, bool staged, size_t& lowest, Status& st) {
        ModelDir dir("memimport");
        REQUIRE(dir.entered);
        const size_t regions[] = {6560, 56160, 57440, 15072, 113840};
        ModelOn model(regions, 5);
        PosixFileSystem fs(kModelInternal);
        CardFs card(kModelCard);
        DesktopClock clock(true);
        ModelSystem sys;
        StackRunner runner;
        TestNetwork net;
        Platform p;
        p.network = &net;
        p.fs = &fs;
        p.content = &card;
        p.clock = &clock;
        p.system = &sys;
        p.tasks = &runner;
        p.limits = ResourceLimits::embedded();
        std::unique_ptr<uint8_t[]> display(new uint8_t[9600]);
        std::unique_ptr<uint8_t[]> motionStacks(new uint8_t[2 * 4096]);
        std::unique_ptr<Application> app(new Application(p));
        REQUIRE_OK(app->start());
        net.active = true;
        if (!staged) app->library().setStaging(nullptr);
        std::string body(upload);   // the web server's copy of the upload
        card.relax();
        std::vector<std::unique_ptr<uint8_t[]>> rest;
        while (heapModelFree() > idleFree + 1024) rest.emplace_back(new uint8_t[1000]);
        heapModelResetLowest();
        ArtworkMeta meta;
        if (getenv("SOT_MEMLAB_TRACE")) heapTrace(static_cast<size_t>(atoi(getenv("SOT_MEMLAB_TRACE"))));
        keepStatus(st, app->importArtwork(reinterpret_cast<const uint8_t*>(body.data()), body.size(), "phone", meta));
        heapTrace(0);
        lowest = heapModelLowest();
        if (getenv("SOT_MEMLAB"))
            printf("LAB import %s, idle free %zu: %s, lowest free %zu, card mounts %zu (failed %zu)\n", staged ? "staged" : "direct", idleFree,
                   st.ok() ? "ok" : st.message.c_str(), lowest, card.mounts, card.failedMounts);
        rest.clear();   // the checks need room of their own
        if (st.ok()) {
            const ArtworkMeta* m = app->library().find(meta.id);
            REQUIRE(m != nullptr);
            CHECK_EQ(m->width, 160);
            CHECK_EQ(m->height, 120);
            GrayImage back;
            CHECK_OK(app->library().loadImage(meta.id, back));
            CHECK_EQ(back.width(), 160);
            std::vector<FileInfo> left;
            (void)fs.list("/tmp", left);
            for (const auto& f : left) CHECK(f.name.find("import.") == std::string::npos);   // nothing staged is left
        }
    };
    // About the board's free heap with the access point on (49,856 bytes,
    // tmp/memtest/after-ecdab20.log) and a little more: written directly the
    // card's mount or the picture finds no room (the model's heap is a 64-bit
    // host's, somewhat fuller than the board's).
    for (size_t idle : {52u * 1024u, 48u * 1024u}) {
        size_t lowStaged = 0, lowDirect = 0;
        Status staged, direct;
        staged.message.reserve(200);   // the lab's copies of the messages, made before the model starts
        direct.message.reserve(200);
        attempt(idle, true, lowStaged, staged);
        attempt(idle, false, lowDirect, direct);
        CHECK_OK(staged);
        CHECK(!direct.ok());
    }
}

// One continuous line written as many path elements, as the gallery's SVG
// drawings are (the owner's Celtic Knot: 62 paths, 318 KB): a Lissajous
// figure with many crossings and a small wave along it (detail the planner
// keeps), 30,000 points in 60 paths of 500.
std::string continuousLineSvg() {
    std::string s = "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 1600 1130\" width=\"1600\" height=\"1130\">\n";
    const int pieces = 60, per = 500;
    for (int k = 0; k < pieces; k++) {
        s += "<path fill=\"none\" stroke=\"#000\" d=\"";
        for (int i = 0; i <= per; i++) {
            const double t = (k * per + i) * 2 * 3.14159265358979 / (pieces * per);
            char buf[48];
            snprintf(buf, sizeof buf, "%s%.2f %.2f", i == 0 ? "M" : " L", 800 + 690 * std::sin(13 * t + 0.3) + 9 * std::sin(997 * t),
                     565 + 490 * std::sin(11 * t) + 9 * std::cos(997 * t));
            s += buf;
        }
        s += "\"/>\n";
    }
    return s + "</svg>\n";
}

// The owner's Celtic Knot could not be converted on the board, even after a
// fresh boot (REQ-CHAT-20261205-017, firmware 4c69a81: last failed allocation
// 15,361 bytes, the in-memory path's string doubling past 7,680 bytes). An SVG
// line drawing converts under the device's limits on a model of its heap,
// before and after another look, its path written to the scratch file from
// the first point, and without a note about a reduced width (it has none).
TEST(memory_a_vector_artwork_converts_after_a_fresh_boot_on_a_model_of_the_device_heap) {
    if (!heapCountsMalloc()) return;
    const std::string svg = continuousLineSvg();
    size_t idleLargest = 0;
    std::vector<ModelRun> runs;
    boardSequence({"look:lines", "look:pattern", "look:lines"}, 80 * 1024, &idleLargest, runs, 0, &svg);
    printRuns("an SVG line drawing", idleLargest, runs);
    for (const ModelRun& r : runs) {
        CHECK_OK(r.status);
        CHECK(r.cardAfter);
        if (r.name == "look:lines") {
            if (getenv("SOT_MEMLAB")) printf("LAB model %s: path %llu bytes, %u points, note \"%s\"\n", r.name.c_str(), static_cast<unsigned long long>(r.pathBytes), r.points, r.note.c_str());
            CHECK(r.pathBytes > 8 * 1024);   // past the 7,680 bytes at which the board's in-memory path doubled to 15,361
            CHECK(r.note.find("reduced size") == std::string::npos);
        }
    }
}

// Exploration: SOT_MEMLAB_PHONE="card:18656,carve:30788/11860,show,look:lines" runs
// that sequence with an SVG artwork (SOT_MEMLAB_WIFI: the access point on).
TEST(memory_lab_runs_a_given_sequence_with_a_picture_that_has_lines) {
    const char* spec = getenv("SOT_MEMLAB_PHONE");
    if (!spec || !heapCountsMalloc()) return;
    std::vector<std::string> order;
    std::string item;
    for (const char* c = spec;; c++) {
        if (*c == ',' || *c == 0) {
            if (!item.empty()) order.push_back(item);
            item.clear();
            if (!*c) break;
        } else {
            item += *c;
        }
    }
    const std::string svg = continuousLineSvg();
    size_t idleLargest = 0;
    std::vector<ModelRun> runs;
    boardSequence(order, getenv("SOT_MEMLAB_IDLE") ? static_cast<size_t>(atoi(getenv("SOT_MEMLAB_IDLE"))) : 92 * 1024, &idleLargest, runs, 0, &svg);
    printRuns(spec, idleLargest, runs);
    for (const ModelRun& r : runs) printf("LAB phone %-44s %s | width %d answer %zu refused %zu | %s\n", r.name.c_str(), r.status.ok() ? "ok" : "FAILED", r.width, r.answerBytes, r.refused,
                                          r.status.ok() ? r.note.c_str() : r.status.message.c_str());
}

// The owner's board of 2026-12-06 after a phone had used the page
// (REQ-CHAT-20261206-014, tmp/phonemem/board-state-2300-pinecone.txt):
// Wi-Fi off again, 83.7 KB free, the free blocks of 2 KB and more 30,788,
// 11,860, 8,284, 7,692, 6,964, 4,864 and 4,648 bytes, and the shipped
// libraries, whose card mount is one block of 18,656 bytes. Every picture
// read whole failed there ("Not enough memory to load the image", 315 failed
// allocations): the mount takes the only block that holds it, and none is
// left for the picture. On that heap:
// - the whole-picture read fails, with one refused allocation (the board's);
// - the picture is shown smaller, the room asked for with the card mounted,
//   and nothing is refused;
// - the gallery's copy is made while the picture is still shown, file to
//   file, and nothing is refused;
// - the picture's own SVG lines cannot be drawn: the card stays mounted for
//   the whole of an SVG conversion, and its 18.7 KB and the task's 12.3 KB
//   stack both need the 30.8 KB block. The person is told what to do, after
//   at most one refusal (the stack's);
// - with the rebuilt libraries' mount, one block of 2,780 bytes (ADR-000225),
//   the lines are drawn and the picture is shown whole.
TEST(memory_a_stored_picture_is_shown_and_copied_on_the_heap_a_browser_session_left) {
    if (!heapCountsMalloc()) return;
    const std::string svg = continuousLineSvg();
    const std::vector<std::string> order = {"card:18656", "carve:30788/11860/8284/7692/6964/4864/4648", "whole", "show", "copy", "hide",
                                            "look:lines", "card:2780", "look:lines", "show", "hide"};
    size_t idleLargest = 0;
    std::vector<ModelRun> runs;
    boardSequence(order, 92u * 1024u, &idleLargest, runs, 0, &svg);
    printRuns("the heap a browser session left", idleLargest, runs);
    REQUIRE(runs.size() == order.size());
    const ModelRun &whole = runs[2], &show = runs[3], &copy = runs[4], &stock = runs[6], &rebuilt = runs[8], &showRebuilt = runs[9];
    CHECK_CODE(whole.status, ErrorCode::OutOfMemory);
    CHECK_EQ(whole.refused, 1u);
    REQUIRE_OK(show.status);
    CHECK(show.width >= 48 && show.width < 160);
    CHECK_EQ(show.refused, 0u);
    REQUIRE_OK(copy.status);
    CHECK_EQ(copy.width, 160);
    CHECK_EQ(copy.refused, 0u);
    CHECK_CODE(stock.status, ErrorCode::OutOfMemory);
    CHECK(stock.status.message.find("Switch the device off and on") != std::string::npos);
    CHECK(stock.refused <= 1);
    REQUIRE_OK(rebuilt.status);
    CHECK(rebuilt.points > 0);
    CHECK_EQ(rebuilt.refused, 0u);
    REQUIRE_OK(showRebuilt.status);
    CHECK_EQ(showRebuilt.width, 160);
    for (const ModelRun& r : runs) CHECK(r.cardAfter || r.name.compare(0, 6, "carve:") == 0);
}

// With a browser joined: the access point on, and the heap as a real
// browser's session left it on the board with the shipped libraries
// (tmp/phonemem/phoneflow-stock-feb4f0f.log: 65.7 KB free, the largest block
// 28,660; the page's GET /artworks/<id>/image answered 507 three times and
// no conversion ran). The page's picture is answered, with fewer pixels when
// the picture and its encoding do not both fit, and nothing is refused,
// before and after a conversion. The picture's SVG lines: with the rebuilt
// libraries' mount they are drawn; with the shipped libraries' 18.7 KB held
// while the SVG is read the conversion may run out, and then the message
// names the Wi-Fi and what to do, after at most one refusal.
TEST(memory_the_pages_picture_is_answered_with_a_browser_joined) {
    if (!heapCountsMalloc()) return;
    const std::string svg = continuousLineSvg();
    const std::vector<std::string> order = {"card:18656", "apon", "carve:28660/23852/5440/4504/3368", "page:image", "look:lines", "page:image",
                                            "card:2780", "look:lines", "page:image"};
    size_t idleLargest = 0;
    std::vector<ModelRun> runs;
    boardSequence(order, 92u * 1024u, &idleLargest, runs, 0, &svg, true);
    printRuns("a browser joined", idleLargest, runs);
    REQUIRE(runs.size() == order.size());
    for (size_t i : {size_t(3), size_t(5), size_t(8)}) {
        REQUIRE_OK(runs[i].status);
        CHECK(runs[i].width >= 100 && runs[i].width <= 160);
        CHECK(runs[i].answerBytes > 1000);
        CHECK_EQ(runs[i].refused, 0u);
    }
    const ModelRun &stock = runs[4], &rebuilt = runs[7];
    if (!stock.status.ok()) {
        CHECK_CODE(stock.status, ErrorCode::OutOfMemory);
        CHECK(stock.status.message.find("Wi-Fi") != std::string::npos || stock.status.message.find("switch the device off and on") != std::string::npos);
    }
    CHECK(stock.refused <= 1);
    REQUIRE_OK(rebuilt.status);
    CHECK(rebuilt.points > 0);
    CHECK_EQ(rebuilt.refused, 0u);
}

// A picture's own SVG lines with a phone's page open, on the shipped
// libraries (REQ-CHAT-20261206-014). The card's mount is one block of 18,656
// bytes while the SVG is open. The first attempt held it for the whole
// conversion and asked for the view's canvas and picture first: on the board,
// with the page open, 19,720 bytes were free (the largest block 13,812) once
// the task had its stack and the card was mounted, and every conversion
// ended there (tmp/phonemem/phoneflow-fix1-stock-b.log). Now the SVG is read
// first, each stroke moved and stored where it is, the SVG closed and the
// card's buffers given back before the route is planned, and the view made
// last. On the model that works on a whole heap and on one cut after the
// board's figures (51.3 KB free before the conversion, of which the stack
// and the mount's four blocks take 33.0 KB; the largest block left is 13.8
// KB), with nothing refused. The margin there is small: the lowest free
// heap is 5.7 to 5.8 KB, and with 4 KB less the conversion ends (the next
// case). As the first conversion of a start on that heap it is 4.3 KB, and
// the picture behind the lines is left out with its note: more of the
// radio's frames are under way when the view is to be made. The drawing is
// planned either way.
TEST(memory_svg_lines_are_planned_with_a_phones_page_open_on_the_shipped_libraries) {
    if (!heapCountsMalloc()) return;
    const std::string svg = continuousLineSvg();
    const std::vector<std::string> order = {"card:18656", "apon", "look:lines", "look:lines", "look:lines",
                                            "carve:21000/13900/13000/2048/1300", "look:lines", "look:lines", "look:lines"};
    size_t idleLargest = 0;
    std::vector<ModelRun> runs;
    boardSequence(order, 92u * 1024u, &idleLargest, runs, 0, &svg, true);
    printRuns("SVG lines, a phone's page open, the shipped libraries' mount", idleLargest, runs);
    REQUIRE(runs.size() == order.size());
    for (size_t i : {size_t(2), size_t(3), size_t(4), size_t(6), size_t(7), size_t(8)}) {
        const ModelRun& r = runs[i];
        REQUIRE_OK(r.status);
        CHECK(r.points > 0);
        CHECK_EQ(r.refused, 0u);
        CHECK_EQ(r.width, 112);   // the view behind the lines was made, at the reduced width
        CHECK(r.note.find("not shown") == std::string::npos);
        CHECK(r.lowestFree >= (i < 5 ? 10u * 1024u : 3u * 1024u));
        CHECK(r.cardAfter);
    }
    // The heap the page left is the one cut above: about what the board had.
    CHECK(runs[5].freeAfter > 50u * 1024u && runs[5].freeAfter < 53u * 1024u);

    // The first conversion of a start on that heap: planned, nothing
    // refused; its view is made or left out with the note, never a reason
    // to end.
    const std::vector<std::string> first = {"card:18656", "apon", "carve:21000/13900/13000/2048/1300", "look:lines"};
    std::vector<ModelRun> firstRuns;
    boardSequence(first, 92u * 1024u, &idleLargest, firstRuns, 0, &svg, true);
    printRuns("SVG lines, the first conversion with a phone's page open, the shipped libraries' mount", idleLargest, firstRuns);
    REQUIRE(firstRuns.size() == first.size());
    const ModelRun& f = firstRuns[3];
    REQUIRE_OK(f.status);
    CHECK(f.points > 0);
    CHECK_EQ(f.refused, 0u);
    CHECK(f.lowestFree >= 3u * 1024u);
    CHECK(f.width == 112 || f.note.find("not shown") != std::string::npos);
}

// The same on a heap with less (47 KB free in pieces, the largest left
// after the stack and the mount 8 KB): the shipped libraries' conversion
// ends, and says what the person can do, which names the Wi-Fi and no
// detail level (an SVG has none); nothing is tried again. With the rebuilt
// libraries' mount (2,780 bytes) the lines are planned on that heap, and
// the picture behind them, for which nothing is left, is left out with a
// note instead of ending the conversion.
TEST(memory_svg_lines_that_end_for_want_of_memory_say_what_to_do) {
    if (!heapCountsMalloc()) return;
    const std::string svg = continuousLineSvg();
    const std::vector<std::string> order = {"card:18656", "apon", "carve:21000/13000/8192/3072/1800", "look:lines", "look:lines", "card:2780", "look:lines"};
    size_t idleLargest = 0;
    std::vector<ModelRun> runs;
    boardSequence(order, 92u * 1024u, &idleLargest, runs, 0, &svg, true);
    printRuns("SVG lines, a phone's page open, less memory", idleLargest, runs);
    REQUIRE(runs.size() == order.size());
    for (size_t i = 3; i <= 4; i++) {
        const ModelRun& stock = runs[i];
        CHECK(stock.refused <= 1);
        CHECK_CODE(stock.status, ErrorCode::OutOfMemory);
        CHECK_EQ(stock.status.message, std::string("Not enough memory to plan this drawing. The Wi-Fi takes part of it: prepare the picture at the "
                                                   "device with the Wi-Fi off, or switch the device off and on."));
        CHECK(stock.cardAfter);
    }
    const ModelRun& rebuilt = runs[6];
    REQUIRE_OK(rebuilt.status);
    CHECK(rebuilt.points > 0);
    CHECK_EQ(rebuilt.refused, 0u);
    CHECK_EQ(rebuilt.note, std::string("Memory is low: the picture behind the lines is not shown."));
}

// Every built-in profile in turn after Lines, as the owner did on the board
// (SOT_MEMLAB=1 prints the run): none fails for want of memory, and the card
// can be mounted after each.
TEST(memory_every_profile_in_turn_on_a_model_of_the_device_heap) {
    if (!heapCountsMalloc()) return;
    std::vector<std::string> order;
    for (const auto& prof : builtinProfiles()) order.push_back(prof.name);
    order.push_back("Lines");
    size_t idleLargest = 0;
    std::vector<ModelRun> runs;
    boardSequence(order, getenv("SOT_MEMLAB_IDLE") ? static_cast<size_t>(atoi(getenv("SOT_MEMLAB_IDLE"))) : 80 * 1024, &idleLargest, runs);
    printRuns("profiles", idleLargest, runs);
    for (const ModelRun& r : runs) {
        CHECK_OK(r.status);
        CHECK(r.cardAfter);
        CHECK_EQ(r.leftBlocks, static_cast<size_t>(0));
    }
    CHECK_EQ(runs.front().tier, 1);
    CHECK_EQ(runs.back().tier, 1);
}

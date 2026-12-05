// Memory behaviour of the conversion pipeline with the device's limits.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <map>
#include <memory>
#include <new>
#include <set>

#include "alloc_track.h"
#include "application/app.h"
#include "application/pipeline.h"
#include "common/util.h"
#include "drawing/line_drawing.h"
#include "drawing/planner.h"
#include "drawing/stroke_store.h"
#include "drawing/styles.h"
#include "jobs/path_store.h"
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

// Ordering from a store gives the plain greedy order when everything fits in
// one batch, and still draws every stroke exactly once when it does not.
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
    auto plan = [&](bool stored, size_t batch, std::vector<IPt>& path, PathStats& stats) {
        std::vector<StrokeSet> sets(1);
        if (stored) {
            sets[0].store = std::make_shared<StrokeStore>();
            for (const auto& s : strokes) sets[0].store->add(s);
            (void)sets[0].store->finish();
        } else {
            sets[0].strokes = strokes;
        }
        PlanOptions o = opt;
        o.orderBatch = batch;
        return planPath(sets, 100, 100, o, path, stats);
    };
    std::vector<IPt> inMemory, oneBatch, batched;
    PathStats s0, s1, s2;
    REQUIRE(plan(false, static_cast<size_t>(-1), inMemory, s0).ok());
    REQUIRE(plan(true, static_cast<size_t>(-1), oneBatch, s1).ok());
    REQUIRE(plan(true, 16, batched, s2).ok());
    REQUIRE(inMemory.size() == oneBatch.size());
    CHECK(memcmp(inMemory.data(), oneBatch.data(), inMemory.size() * sizeof(IPt)) == 0);
    CHECK_EQ(s2.strokes, 180u);
    // every stroke's middle point is on the batched path
    std::set<std::pair<int, int>> seen;
    for (const IPt& p : batched) seen.insert({p.x, p.y});
    for (const auto& s : strokes)
        CHECK(seen.count({static_cast<int>(std::lround(s[1].x * 5.0)), static_cast<int>(std::lround(s[1].y * 5.0))}) == 1);
    CHECK(s2.length < s0.length * 2.0);                      // batches cost some travel, not an order of magnitude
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

TEST(memory_long_outlines_are_split_and_lose_nothing) {
    // One spiral-like chain of several thousand pixels.
    GrayImage edges = filledImage(100, 100, 255);
    size_t pixels = 0;
    for (int y = 2; y < 98; y += 4)
        for (int x = 2; x < 98; x++) { edges.at(x, y) = 0; pixels++; }
    for (int y = 2; y < 94; y += 8) { edges.at(97, y + 1) = edges.at(97, y + 2) = edges.at(97, y + 3) = 0; pixels += 3; }
    for (int y = 6; y < 94; y += 8) { edges.at(2, y + 1) = edges.at(2, y + 2) = edges.at(2, y + 3) = 0; pixels += 3; }
    StrokeSet whole, split;
    REQUIRE(traceOutlines(edges, true, 0, 2, whole).ok());
    REQUIRE(traceOutlines(edges, true, 0, 2, split, 64).ok());
    CHECK_EQ(whole.strokes.size(), static_cast<size_t>(1));
    CHECK(split.strokes.size() > 20);
    auto length = [](const StrokeSet& s) {
        double l = 0;
        for (const auto& st : s.strokes)
            for (size_t i = 1; i < st.size(); i++) l += dist(st[i - 1], st[i]);
        return l;
    };
    CHECK(std::fabs(length(whole) - length(split)) < 1e-3);   // the same line, in pieces
    for (const auto& st : split.strokes) CHECK(st.size() <= 65);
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

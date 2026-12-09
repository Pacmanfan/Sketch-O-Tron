// Sketch-O-Tron — the heap's lowest point, period by period (SOT-DIAG-001,
// REQ-CHAT-20261206-013): HeapPeriods with made-up readings, and the rule
// its periods are there for.
//
// The board's console said `min 7156` after a conversion none of whose
// stages had gone below 16,040 bytes. What the device reads for a period is
// ESP-IDF's figure: every heap region's own lowest point in it, added up.
// The last case here does that sum by hand for two regions that are low one
// after the other: over the whole time it is 9,000 bytes although 15,000
// were always free, and with a mark between the two moments each period's
// sum is what was really free. That ESP-IDF sums this way is read from its
// source (heap_caps_get_minimum_free_size, multi_heap_reset_minimum_free_bytes)
// and is the board's to show (docs/BUILD_AND_TEST.md, `heap watch on`).
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include "diagnostics/heap_periods.h"
#include "test.h"

using namespace sot;

namespace {
std::vector<std::string> names(const HeapPeriods& p) {
    std::vector<std::string> out;
    for (size_t i = 0; i < p.stageCount(); i++) out.push_back(p.stages()[i].stage);
    return out;
}
}  // namespace

TEST(heap_periods_a_conversion_begins_with_the_time_before_it_and_ends_with_its_task) {
    HeapPeriods p;
    p.begin(72132);
    CHECK_EQ(p.stageCount(), 0u);
    CHECK(!p.converting());
    CHECK_EQ(std::string(p.running()), std::string("before"));
    // The reading handed over belongs to the period that ends, named by the mark before.
    CHECK_EQ(std::string(p.mark("start", 61000, 57332)), std::string("before"));
    CHECK(p.converting());
    CHECK_EQ(std::string(p.mark("arena", 60000, 45000)), std::string("start"));
    CHECK_EQ(std::string(p.mark("read", 18000, 9000)), std::string("arena"));
    CHECK_EQ(std::string(p.mark("frame", 24000, 9000)), std::string("read"));
    CHECK_EQ(std::string(p.mark("store", 16040, 12000)), std::string("frame"));
    CHECK_EQ(std::string(p.mark(nullptr, 24416, 30000)), std::string("store"));
    CHECK(!p.converting());
    CHECK_EQ(p.conversions(), 1u);
    CHECK(names(p) == std::vector<std::string>({"before", "start", "arena", "read", "frame", "store"}));
    CHECK_EQ(p.stages()[0].minFreeHeap, 61000u);
    CHECK_EQ(p.stages()[0].largestBlockAtEnd, 57332u);
    CHECK_EQ(p.stages()[2].minFreeHeap, 18000u);
    CHECK_EQ(p.stages()[5].minFreeHeap, 24416u);
    CHECK_EQ(p.dropped(), 0u);
    // The table stays until the next conversion begins, and then begins again.
    CHECK_EQ(p.stageCount(), 6u);
    p.mark("start", 50000, 40000);
    CHECK(names(p) == std::vector<std::string>({"before"}));
    CHECK_EQ(p.stages()[0].minFreeHeap, 50000u);
    CHECK_EQ(p.conversions(), 2u);
}

TEST(heap_periods_say_in_which_period_the_lowest_reading_was_made) {
    HeapPeriods p;
    // Nothing read yet: whatever is running is the lowest.
    CHECK_EQ(p.lowest(80000), 80000u);
    p.begin(72132);
    HeapPeriods::Where w = p.where(90000);
    CHECK(w.stage == HeapPeriods::kStartUp);
    CHECK(!w.running);
    CHECK_EQ(p.lowest(90000), 72132u);
    // The running time before the first conversion goes lower than start-up did.
    w = p.where(70000);
    CHECK(w.stage == HeapPeriods::kBefore);
    CHECK(w.running);
    CHECK_EQ(w.conversion, 1u);
    CHECK_EQ(p.lowest(70000), 70000u);
    // It ends: the time before conversion 1.
    p.mark("start", 70000, 50000);
    w = p.where(90000);
    CHECK(w.stage == HeapPeriods::kBefore);
    CHECK(!w.running);
    CHECK_EQ(w.conversion, 1u);
    p.mark("plan", 80000, 50000);    // "start" was higher: nothing changes
    CHECK(p.where(90000).stage == HeapPeriods::kBefore);
    w = p.where(16000);              // "plan" is running and lower
    CHECK_EQ(std::string(w.stage), std::string("plan"));
    CHECK(w.running);
    CHECK_EQ(w.conversion, 1u);
    p.mark(nullptr, 16040, 30000);
    w = p.where(90000);
    CHECK_EQ(std::string(w.stage), std::string("plan"));
    CHECK(!w.running);
    CHECK_EQ(w.conversion, 1u);
    CHECK_EQ(p.lowest(90000), 16040u);
    // After it, between the conversions: the time before conversion 2,
    // running, then ended.
    w = p.where(7156);
    CHECK(w.stage == HeapPeriods::kBefore);
    CHECK(w.running);
    CHECK_EQ(w.conversion, 2u);
    p.mark("start", 7156, 20000);
    w = p.where(90000);
    CHECK(w.stage == HeapPeriods::kBefore);
    CHECK(!w.running);
    CHECK_EQ(w.conversion, 2u);
    CHECK_EQ(p.lowest(90000), 7156u);
    CHECK_EQ(p.stages()[0].minFreeHeap, 7156u);   // and it is the first line of conversion 2
}

TEST(heap_periods_keep_the_first_of_a_long_conversion_and_count_the_rest) {
    HeapPeriods p;
    p.begin(70000);
    static const char* const kNames[] = {"s0", "s1", "s2", "s3", "s4", "s5", "s6", "s7", "s8", "s9", "s10", "s11", "s12", "s13", "s14", "s15", "s16", "s17", "s18", "s19"};
    for (const char* n : kNames) p.mark(n, 60000, 1000);
    p.mark(nullptr, 5000, 1000);   // the period that ends is "s19", the 21st with "before"
    CHECK_EQ(p.stageCount(), HeapPeriods::kMaxStages);
    CHECK_EQ(p.dropped(), 21u - HeapPeriods::kMaxStages);
    CHECK_EQ(std::string(p.stages()[0].stage), std::string("before"));
    CHECK_EQ(std::string(p.stages()[HeapPeriods::kMaxStages - 1].stage), std::string("s14"));
    // A reading that is not kept in the table still counts, with its name.
    CHECK_EQ(p.lowest(90000), 5000u);
    CHECK_EQ(std::string(p.where(90000).stage), std::string("s19"));
    p.mark("start", 60000, 1000);
    CHECK_EQ(p.dropped(), 0u);
}

TEST(heap_periods_a_conversion_made_again_is_one_of_its_own) {
    HeapPeriods p;
    p.begin(70000);
    p.mark("start", 60000, 1000);
    p.mark("arena", 59000, 1000);
    p.mark("store", 9000, 1000);    // the attempt runs out of memory
    p.mark(nullptr, 30000, 1000);
    CHECK(names(p) == std::vector<std::string>({"before", "start", "arena", "store"}));
    p.mark("again", 31000, 1000);   // nothing happened between the end and this
    p.mark("read", 28000, 1000);
    p.mark(nullptr, 20000, 1000);
    CHECK(names(p) == std::vector<std::string>({"before", "again", "read"}));
    CHECK_EQ(p.conversions(), 2u);
    HeapPeriods::Where w = p.where(90000);
    CHECK_EQ(std::string(w.stage), std::string("arena"));
    CHECK_EQ(w.conversion, 1u);
    // An end without a conversion (the monitor asked to end twice) keeps the
    // table and still counts the reading, as the time before the next one.
    p.mark(nullptr, 8000, 1000);
    CHECK(names(p) == std::vector<std::string>({"before", "again", "read"}));
    w = p.where(90000);
    CHECK(w.stage == HeapPeriods::kBefore);
    CHECK_EQ(w.conversion, 3u);
    CHECK_EQ(p.lowest(90000), 8000u);
}

namespace {
// Two heap regions as ESP-IDF counts them: each keeps its own lowest point,
// the heap's figure is their sum, and a restart sets each region's lowest
// to what it has free now. `least` is what no platform reads: the least
// that was free in both together at one moment.
struct TwoRegions {
    uint32_t free[2], low[2], least;
    TwoRegions(uint32_t a, uint32_t b) : free{a, b}, low{a, b}, least(a + b) {}
    void take(int region, uint32_t bytes) {
        free[region] -= bytes;
        low[region] = std::min(low[region], free[region]);
        least = std::min(least, free[0] + free[1]);
    }
    void give(int region, uint32_t bytes) { free[region] += bytes; }
    uint32_t sum() const { return low[0] + low[1]; }
    void restart() {
        low[0] = free[0];
        low[1] = free[1];
    }
};
// The conversion's task before the pipeline: the arena is taken (for a
// moment the first region's large block is in use whole), then the picture
// is read with memory of the second region.
void arenaThenPicture(TwoRegions& heap, HeapPeriods* periods) {
    if (periods) periods->mark("arena", heap.sum(), 0);
    if (periods) heap.restart();
    heap.take(0, 26000);   // the spacer and the arena above it
    heap.give(0, 6000);    // the spacer goes
    if (periods) periods->mark("read", heap.sum(), 0);
    if (periods) heap.restart();
    heap.take(1, 9000);    // the picture's rows
    heap.give(1, 9000);
    if (periods) periods->mark(nullptr, heap.sum(), 0);
    if (periods) heap.restart();
}
}  // namespace

TEST(heap_periods_one_long_period_reads_lower_than_memory_ever_was_and_short_ones_do_not) {
    // One period over both moments, as the time between the last stage of
    // one conversion and the first of the next was: 2,000 + 7,000.
    TwoRegions whole(28000, 16000);
    arenaThenPicture(whole, nullptr);
    CHECK_EQ(whole.least, 15000u);
    CHECK_EQ(whole.sum(), 9000u);
    CHECK(whole.sum() < whole.least);
    // The same with a mark between the two: each period used one region, so
    // its sum is what was free, and the lowest of the periods is the least.
    TwoRegions marked(28000, 16000);
    HeapPeriods periods;
    periods.begin(44000);
    arenaThenPicture(marked, &periods);
    CHECK_EQ(marked.least, 15000u);
    REQUIRE(periods.stageCount() == 3u);
    CHECK_EQ(std::string(periods.stages()[1].stage), std::string("arena"));
    CHECK_EQ(periods.stages()[1].minFreeHeap, 18000u);   // 2,000 in the first region while the second had its 16,000
    CHECK_EQ(std::string(periods.stages()[2].stage), std::string("read"));
    CHECK_EQ(periods.stages()[2].minFreeHeap, 15000u);   // 8,000 + 7,000
    CHECK_EQ(periods.lowest(44000), marked.least);
    CHECK_EQ(std::string(periods.where(44000).stage), std::string("read"));
}

// Sketch-O-Tron — the heap's lowest point, period by period (SOT-DIAG-001,
// REQ-CHAT-20261206-013).
//
// What a platform can read cheaply is not "the least memory that was free at
// one moment". ESP-IDF keeps a lowest point for each region of the heap by
// itself, and the figure it gives for the heap is the SUM of those: each
// region's own lowest, whenever that was. Two regions that were low at
// different moments add up to a figure free memory never had. The sum is
// never above the true lowest, and it is the true lowest only for a period
// in which a single region was used.
//
// So the figure says the more the shorter its period is. This class keeps
// the periods: the platform restarts its measurement at every mark and hands
// the reading of the period that ended to mark(). A conversion's periods are
// its stages; the time between two conversions is a period of its own
// ("before"), so that what happens there is neither added to a stage nor
// left without a name. The board's question was that one: `min` read 7,156
// bytes after a conversion none of whose stages had gone below 16,040, and
// the only period that could hold the difference had no line of its own.
//
// Nothing here allocates, and nothing here knows the platform: the firmware
// uses it under its own lock, the tests with made-up readings.
#pragma once
#include <cstddef>
#include <cstdint>

#include "hal/hal.h"

namespace sot {

class HeapPeriods {
public:
    // What one conversion can show: the task's own steps ("start", "arena",
    // "read"), the pipeline's ("frame", "convert", a look's two or three,
    // "plan", "estimate", "view", "done"), "store", and "before".
    static constexpr size_t kMaxStages = 16;
    // The period between two conversions: from the end of the last one (or
    // from the end of start-up) to the first mark of the next.
    static const char* const kBefore;
    // The period before the measurement began (the platform's start-up).
    static const char* const kStartUp;

    // Where the lowest reading since start was made.
    struct Where {
        const char* stage = kStartUp;   // the period's name; kBefore, kStartUp or a stage
        uint32_t conversion = 0;        // the conversion it belongs to, counted from 1 (kBefore: the one it came before)
        bool running = false;           // the period has not ended yet
    };

    // The reading of everything before the first period: start-up's.
    void begin(uint32_t lowest);

    // Ends the running period with its reading (`lowest`: the lowest free
    // heap in it, as the platform sums it; `largestAtEnd`: the largest free
    // block now) and begins the period `stage`. nullptr: the conversion has
    // ended, and what follows is the time before the next one. Returns the
    // name of the period that ended.
    //
    // A conversion's table begins with the first mark after an end, with the
    // time before it as its first line. A conversion with more periods than
    // the table has keeps the first ones and counts the rest (dropped()).
    const char* mark(const char* stage, uint32_t lowest, uint32_t largestAtEnd);

    // The last conversion's periods, in order (the running one's so far).
    const StageHeapInfo* stages() const { return stages_; }
    size_t stageCount() const { return count_; }
    uint32_t dropped() const { return dropped_; }
    bool converting() const { return open_ != nullptr; }
    // The name of the period that has not ended yet.
    const char* running() const { return open_ ? open_ : kBefore; }
    uint32_t conversions() const { return conversions_; }

    // The lowest reading since start, `running` being the reading of the
    // period that has not ended, and the period it was made in.
    uint32_t lowest(uint32_t running) const { return running < lowest_ ? running : lowest_; }
    Where where(uint32_t running) const;

private:
    StageHeapInfo stages_[kMaxStages];
    size_t count_ = 0;
    uint32_t dropped_ = 0;
    const char* open_ = nullptr;      // the running stage; nullptr between conversions
    uint32_t conversions_ = 0;
    uint32_t lowest_ = UINT32_MAX;
    Where where_;
};

}  // namespace sot

#include "diagnostics/heap_periods.h"

namespace sot {

const char* const HeapPeriods::kBefore = "before";
const char* const HeapPeriods::kStartUp = "start-up";

void HeapPeriods::begin(uint32_t lowest) {
    if (lowest >= lowest_) return;
    lowest_ = lowest;
    where_ = Where();
}

const char* HeapPeriods::mark(const char* stage, uint32_t lowest, uint32_t largestAtEnd) {
    const char* ended = open_ ? open_ : kBefore;
    // The time before a conversion belongs to the one that follows it; an
    // end without a conversion (two ends in a row) leaves the table alone.
    const bool begins = !open_ && stage;
    if (begins) {
        conversions_++;
        count_ = 0;
        dropped_ = 0;
    }
    if (open_ || begins) {
        if (count_ < kMaxStages) {
            StageHeapInfo& s = stages_[count_++];
            s.stage = ended;
            s.minFreeHeap = lowest;
            s.largestBlockAtEnd = largestAtEnd;
        } else {
            dropped_++;
        }
    }
    if (lowest < lowest_) {
        lowest_ = lowest;
        where_.stage = ended;
        where_.conversion = open_ || begins ? conversions_ : conversions_ + 1;
        where_.running = false;
    }
    open_ = stage;
    return ended;
}

HeapPeriods::Where HeapPeriods::where(uint32_t running) const {
    if (running >= lowest_) return where_;
    Where w;
    w.stage = open_ ? open_ : kBefore;
    w.conversion = open_ ? conversions_ : conversions_ + 1;
    w.running = true;
    return w;
}

}  // namespace sot

// Sketch-O-Tron — the scratch arena: one block of the heap, taken as a whole,
// that the large buffers of a piece of work are placed in (REQ-CHAT-20261205-017).
//
// Why: the device's heap is small and a general-purpose allocator splits it.
// On the board a line drawing left its 17 KB canvas in the middle of the
// largest free block (the 25 KB picture it was framed from had been right
// before it), and small allocations made while memory was short settled in
// the holes: after a few conversions 76 KB were free, but no 25 KB block, and
// the next picture could not even be loaded. Inside the arena nothing but
// the work's own buffers can be placed, and they are placed at its two ends:
// what is kept (the framed canvas, the mask: the previews) from the bottom,
// what goes again soon (the picture a canvas is framed from) from the top,
// so whatever is freed joins the free space in the middle, and the arena
// never splits.
//
// Who allocates in it: a thread that holds a ScratchScope. Images (GrayImage,
// BitImage) and the line route's arrays get their memory with
// scratchAllocate(), which takes it from the scope's arena when it fits and
// from the heap otherwise, so nothing fails for want of arena; scratchFree()
// gives a block back to whichever arena holds it, from any thread. Other
// code is not affected. The arena is meant to be lent in turn (a conversion,
// an upload's decode, previews): it has one holder at a time.
#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <vector>

namespace sot {

class ScratchArena {
public:
    enum class End { Low, High };
    // Up to this many heap blocks ("segments"): when no single block is
    // large enough (a heap split by what the Wi-Fi left behind), the arena is
    // made of several, and each allocation is placed within one of them.
    static const int kMaxSegments = 4;

    ScratchArena() = default;
    ~ScratchArena();
    ScratchArena(const ScratchArena&) = delete;
    ScratchArena& operator=(const ScratchArena&) = delete;

    // Takes `bytes` (rounded down to 8) from the heap as one block, the
    // arena's first segment. False when the heap has no such block, or the
    // arena is already reserved. `fromBlock`: the size of the free block it
    // is expected to come from (the largest); when that is larger, the arena
    // is placed at its top end, so that what the other tasks allocate while
    // it is held lands below it and the block is whole again once the arena
    // is given back (the heap splits a free block from its bottom).
    bool reserve(size_t bytes, size_t fromBlock = 0);
    // One more segment of `bytes` (rounded down to 8), after reserve(). False
    // when the heap has no such block or kMaxSegments are taken.
    bool addSegment(size_t bytes, size_t fromBlock = 0);
    // Gives every segment back to the heap. False (and nothing happens) while
    // anything in it is still in use.
    bool release();
    bool reserved() const { return segCount_ > 0; }
    int segments() const { return segCount_; }
    size_t capacity() const;     // all segments
    size_t used() const;
    size_t freeBytes() const { return capacity() - used(); }
    // The largest single allocation that fits now (the largest gap of any segment).
    size_t largestGap() const;
    // The largest free gaps of the two blocks that have the most room (0 when
    // there is no such block).
    void twoLargestGaps(size_t& first, size_t& second) const;
    size_t peak() const;     // most bytes in use at once since reserve() or resetPeak() (kept after release())
    void resetPeak();
    size_t lastCapacity() const { return last_; }   // the size of the last reservation, all segments (kept after release())

    // Lending: one holder at a time (a name for diagnostics). False when
    // someone else holds it.
    bool acquire(const char* who);
    void giveBack();
    const char* holder() const { return holder_.load(); }

    // A block of `n` bytes, 8-aligned, from the bottom (Low: the first
    // segment first) or the top (High: the last segment first) of the free
    // space; nullptr when no gap is large enough.
    void* allocate(size_t n, End end);
    // Gives a block back; false when `p` is not one of this arena's.
    bool free(void* p);
    // The size of a block in use (rounded up to 8), or 0.
    size_t blockSize(const void* p) const;
    bool owns(const void* p) const;

private:
    struct Block {
        uint32_t off, len;
    };
    static const int kMaxBlocks = 48;   // per segment
    struct Segment {
        uint8_t* base = nullptr;
        size_t cap = 0;
        Block blocks[kMaxBlocks] = {};   // in use, sorted by offset
        int count = 0;
        size_t used() const;
        size_t largestGap() const;
        bool owns(const void* p) const {
            const uint8_t* b = static_cast<const uint8_t*>(p);
            return base && b >= base && b < base + cap;
        }
    };
    struct Lock {
        explicit Lock(std::atomic_flag& f) : f_(f) {
            while (f_.test_and_set(std::memory_order_acquire)) {}
        }
        ~Lock() { f_.clear(std::memory_order_release); }
        std::atomic_flag& f_;
    };
    bool addLocked(size_t bytes, size_t fromBlock);
    size_t usedLocked() const;
    void* placeLocked(Segment& sg, size_t n, End end);

    Segment segs_[kMaxSegments];
    int segCount_ = 0;
    size_t last_ = 0;
    size_t peak_ = 0;
    std::atomic<const char*> holder_{nullptr};
    // A short spin: blocks are taken and given back by the processing task
    // and the main loop, which run on different cores (or at equal priority).
    mutable std::atomic_flag lock_ = ATOMIC_FLAG_INIT;
};

// While a scope lives, scratchAllocate() on this thread takes from `arena`
// (at `end`) before the heap. Scopes nest; the previous one is restored.
// A null arena: the heap only.
class ScratchScope {
public:
    ScratchScope(ScratchArena* arena, ScratchArena::End end);
    ~ScratchScope();
    ScratchScope(const ScratchScope&) = delete;
    ScratchScope& operator=(const ScratchScope&) = delete;

private:
    ScratchArena* prevArena_;
    ScratchArena::End prevEnd_;
};
// Sets the end the current scope allocates from; returns the previous one.
ScratchArena::End scratchEnd(ScratchArena::End end);

// The arena's allocation functions (malloc/free semantics; never throw).
void* scratchAllocate(size_t n);
// From the thread's arena only: nullptr when the thread holds none or it has
// no room. farEnd: from the end opposite the scope's, so that the block,
// when it is freed, leaves no hole among the others (memory that only saves
// time, such as the line route's cache of strokes, never takes the heap's
// and never splits the arena, REQ-CRASH-20261206-001).
void* scratchAllocateInArena(size_t n, bool farEnd = false);
void scratchFree(void* p);
// realloc semantics: a block in an arena moves to a new block (at the
// current scope's end, else the heap) and is copied; any other is realloc'ed.
void* scratchReallocate(void* p, size_t n);

// A std::vector whose elements come from scratchAllocate: in the arena while
// the thread holds a scope, else from the heap. Out of memory is
// std::bad_alloc, as with std::vector.
template <typename T>
struct ScratchAllocator {
    using value_type = T;
    ScratchAllocator() = default;
    template <typename U>
    ScratchAllocator(const ScratchAllocator<U>&) {}
    T* allocate(size_t n) {
        void* p = n <= static_cast<size_t>(-1) / sizeof(T) ? scratchAllocate(n * sizeof(T)) : nullptr;
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS)
        if (!p) throw std::bad_alloc();
#else
        if (!p) std::abort();
#endif
        return static_cast<T*>(p);
    }
    void deallocate(T* p, size_t) { scratchFree(p); }
    template <typename U>
    bool operator==(const ScratchAllocator<U>&) const { return true; }
    template <typename U>
    bool operator!=(const ScratchAllocator<U>&) const { return false; }
};
template <typename T>
using ScratchVector = std::vector<T, ScratchAllocator<T>>;

}  // namespace sot

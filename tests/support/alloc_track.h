// Sketch-O-Tron tests — heap accounting for the test binaries.
//
// The test runner replaces the global operator new/delete (test_main.cpp)
// and, where the linker supports --wrap (GNU ld, gold, lld: every Linux
// build; CMakeLists.txt defines SOT_TEST_WRAP_MALLOC), wraps malloc, free,
// realloc and calloc of the project's code, so GrayImage's pixels and
// stb_image's decode buffers are counted too (REQ-CHAT-20261205-018 step
// 2.2; before, only operator new was, audit F7). Every allocation is charged
// the way the device's heap would charge it (size rounded up to 8 bytes plus
// 8 bytes of bookkeeping), so a test can measure the peak of a piece of code
// and can run it under a cap: beyond the cap operator new throws
// std::bad_alloc and malloc returns NULL, exactly what an exhausted ESP32
// heap does. Pointers and std::vector headers are twice as large on a 64-bit
// host, so the figures are an upper estimate of the device's.
#pragma once
#include <cstddef>
#include <cstdint>

namespace sot_test {

// True when malloc/realloc/calloc are counted (see above); false on a linker
// without --wrap, where only operator new is.
bool heapCountsMalloc();

size_t heapLive();                 // bytes in use now
size_t heapPeak();                 // highest heapLive() since the last reset
// Largest single block requested (bytes asked for, without the charge) since
// the last heapResetPeak() (or HeapBudget).
size_t heapLargestBlock();
void heapResetPeak();              // peak := live
// Allocations fail while live bytes would exceed `bytes` (0 = no cap).
void heapSetCap(size_t bytes);
size_t heapFailures();             // allocations refused since the cap was last set

// Caps the heap at (live now + extra) for the lifetime of the object.
struct HeapBudget {
    explicit HeapBudget(size_t extra) { heapResetPeak(); base = heapLive(); heapSetCap(base + extra); }
    ~HeapBudget() { heapSetCap(0); }
    size_t used() const { return heapPeak() - base; }   // peak above the starting point
    size_t base;
};

// ---- a model of the device's heap (REQ-CHAT-20261205-017) -----------------------
// A byte count cannot show fragmentation: a heap with 76 KB free can still
// refuse 25 KB when no single block is that large, which is what the board
// did. While the model is on, every counted allocation is also given an
// address in simulated heap regions, placed the way ESP-IDF 5's allocator
// (TLSF, components/heap/tlsf) places it:
//   * regions are tried in order, the first that can hold the block wins;
//   * within a region the request is rounded up to its size class and the
//     first block of the smallest non-empty class at or above it is taken
//     (good fit; a list is last-in first-out), split from its front;
//   * a freed block merges with free neighbours at once.
// 4-byte alignment and header as on the ESP32 (32-bit); the size charged is
// the host's (above), so the figures stay an upper estimate. An allocation
// for which no block is large enough is refused exactly as on the device,
// whatever the free total. Allocations made before the model started, or
// after it ended, are not in it.
void heapModelBegin(const size_t* regionBytes, int regions);
void heapModelEnd();
bool heapModelOn();
size_t heapModelFree();          // free bytes in all regions
// The largest block an allocation can get now, as
// heap_caps_get_largest_free_block reports it (TLSF's fit size).
size_t heapModelLargest();
size_t heapModelFailures();      // allocations the model refused since it began
// The least free since heapModelResetLowest() (the device's "min free heap"
// over a piece of work).
size_t heapModelLowest();
// Splits every free block larger than `piece` into pieces of that size with
// small used blocks between them (a heap a Wi-Fi cycle left behind), and
// frees those again.
void heapModelSplit(size_t piece);
// The free memory becomes exactly these blocks (as far as the heap has
// them, the largest first), kept apart by small used ones; everything else
// free is held until heapModelUnsplit() (the board's heap after a Wi-Fi
// cycle, as its "heapmap" listed it).
void heapModelCarve(const size_t* pieces, int count);
void heapModelUnsplit();
// The board's "heapmap" on the model, to standard error (exploration aid).
void heapModelMap(size_t minFree);
void heapModelResetLowest();
// Prints every allocation of at least `minBytes` and its release to stderr
// with its address in the model (0 = off), for finding who holds what.
void heapTrace(size_t minBytes);
// Marks the model's allocations from now on with `tag` (0 = none); returns
// the tag before. heapModelTagged() counts the blocks with that tag still in
// use (and their bytes): what a piece of work made and left behind.
uint32_t heapModelSetTag(uint32_t tag);
size_t heapModelTagged(uint32_t tag, size_t* bytes = nullptr);
// Lists those blocks on stderr ("LAB kept <label> <bytes asked> (block) at <addr>").
void heapModelListTagged(uint32_t tag, const char* label);
// The blocks in use in the model now, and their bytes: at the end of a run,
// what was made on the model's heap and is still held. A model that ends
// with blocks in use has taken something that stays for the life of the
// process (a table made on first use), which the next model run will not
// find in its heap: the two runs then differ by what ran before them
// (REQ-CHAT-20261206-012).
size_t heapModelUsed(size_t* bytes = nullptr);
// Lists them on stderr ("LAB held <label> <bytes asked> (block) at <addr>, tag <tag>").
void heapModelListUsed(const char* label);
// A digest of everything the model was asked for since it began: every
// allocation with its size and the address it got, every refusal, release
// and resize, in order. Two runs with the same digest made the same requests
// and found the same heap at each of them. It can still be read after
// heapModelEnd(), until the next heapModelBegin().
uint64_t heapModelHistory();
// What a piece of work asks the heap for, as one number: the history of a
// model of one large region that is on for the work alone. Two pieces of
// work with the same number made the same requests, of the same sizes, in
// the same order: nothing that differs between them (the place of the
// source tree, what the process ran before) reached the heap, so no figure
// counted there can differ either (REQ-CHAT-20261206-017). Not while
// another model is on.
template <typename Work>
uint64_t heapRequestsOf(Work&& work) {
    const size_t region[] = {8u * 1024u * 1024u};
    heapModelBegin(region, 1);
    struct End {
        ~End() { heapModelEnd(); }
    } end;
    work();
    return heapModelHistory();
}

}  // namespace sot_test

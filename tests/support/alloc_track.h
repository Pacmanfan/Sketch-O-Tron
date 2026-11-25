// Sketch-O-Tron tests — heap accounting for the test binaries.
//
// The test runner replaces the global operator new/delete (test_main.cpp).
// Every allocation is counted the way the device's heap would charge it
// (size rounded up to 8 bytes plus 8 bytes of bookkeeping), so a test can
// measure the peak of a piece of code and can run it under a cap: beyond the
// cap operator new throws std::bad_alloc, exactly what an exhausted ESP32
// heap does. Pointers and std::vector headers are twice as large on a 64-bit
// host, so the figures are an upper estimate of the device's.
#pragma once
#include <cstddef>

namespace sot_test {

size_t heapLive();                 // bytes in use now
size_t heapPeak();                 // highest heapLive() since the last reset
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

}  // namespace sot_test

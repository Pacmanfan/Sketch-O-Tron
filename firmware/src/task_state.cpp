// rand() and srand() for the whole firmware, with no state per task.
//
// The C library's rand() keeps its state per task and makes it with malloc
// at a task's first call: 24 bytes that stay as long as the task. Whichever
// task calls it first while a browser has the page open gets that block
// wherever the heap has room at that moment, and it stays there: on the
// board, after one session, such a block lay between the heap's two large
// free areas and the largest block was 57 KB instead of 74 KB (the block
// `abcd330e e66d1234 0005deec 0000000b` at 3fff1c40 in
// tmp/phonemem/phoneflow-fix1-all.log; REQ-CHAT-20261206-014). The callers
// are the TCP library, on its own task and on the IP stack's
// (AsyncTCP.cpp: the chance of dropping a poll event), and the WebSocket's
// frame mask. Making the state early for each task, as the first attempt
// did for the main loop and for the web server's task at its first request,
// cannot reach the IP stack's task and came too late for the other.
//
// These two definitions take the place of the library's for every caller
// in the image (the linker takes a project's symbol before an archive's and
// before the ROM's). One state for all tasks, changed without a lock: two
// tasks may now and then get the same number, which none of the callers
// minds. Nothing in the firmware needs a sequence that srand() repeats;
// the conversion's own random numbers are the core's (core/, not these).
#include <stdint.h>
#include <stdlib.h>

#include <atomic>

namespace {
std::atomic<uint32_t> g_state{0x2545F491u};
}

extern "C" {

int rand(void) {
    uint32_t s = g_state.load(std::memory_order_relaxed);
    s ^= s << 13;   // xorshift32: never 0 from a state that is not 0
    s ^= s >> 17;
    s ^= s << 5;
    g_state.store(s, std::memory_order_relaxed);
    return static_cast<int>(s & static_cast<uint32_t>(RAND_MAX));
}

void srand(unsigned seed) { g_state.store(seed ? seed : 0x2545F491u, std::memory_order_relaxed); }

}  // extern "C"

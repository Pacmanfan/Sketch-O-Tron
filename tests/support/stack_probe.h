// The stack a piece of work uses, measured on the host (REQ-CRASH-20261206-001).
//
// The device runs a conversion on the "sot-process" task, whose stack is
// 12,288 bytes (firmware/src/esp_platform.h); a deeper call chain overwrites
// the canary at its end and the board reboots. The host cannot reproduce the
// device's frames (64-bit, another compiler and optimization), so the tests
// use this to measure the high-water mark of the same code and to check that
// it does not depend on the input (no recursion that grows with the picture
// or with how often the route splits a part).
//
// runOnProbedStack(fn) runs fn on a thread whose stack is a buffer filled
// with a pattern beforehand, and returns the bytes of it fn wrote below the
// thread's own start (what an empty function needs is subtracted).
#pragma once

#include <pthread.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <vector>

namespace sot_test {

namespace stack_probe_detail {
constexpr uint8_t kPattern = 0x5A;

inline void* trampoline(void* arg) {
    (*static_cast<std::function<void()>*>(arg))();
    return nullptr;
}

// The deepest byte written, counted from the top of the buffer (bytes), or 0 if the thread could not run.
inline size_t usedOnce(const std::function<void()>& fn, size_t bytes) {
    std::vector<uint8_t> stack(bytes);
    std::memset(stack.data(), kPattern, stack.size());
    pthread_attr_t attr;
    if (pthread_attr_init(&attr) != 0) return 0;
    std::function<void()> run = fn;
    pthread_t th;
    const bool ok = pthread_attr_setstack(&attr, stack.data(), stack.size()) == 0 && pthread_create(&th, &attr, trampoline, &run) == 0;
    pthread_attr_destroy(&attr);
    if (!ok) return 0;
    pthread_join(th, nullptr);
    size_t low = 0;   // the stack grows down: the first byte changed from the bottom
    while (low < stack.size() && stack[low] == kPattern) low++;
    return stack.size() - low;
}
}  // namespace stack_probe_detail

// Bytes of stack `fn` used (its own frames and everything it called), on a
// thread with a stack of `bytes` (glibc keeps its thread data at the top of
// it; that and the thread's start are measured with an empty function and
// subtracted).
inline size_t runOnProbedStack(const std::function<void()>& fn, size_t bytes = 4u << 20) {
    const size_t base = stack_probe_detail::usedOnce([] {}, bytes);
    const size_t used = stack_probe_detail::usedOnce(fn, bytes);
    return used > base ? used - base : 0;
}

}  // namespace sot_test

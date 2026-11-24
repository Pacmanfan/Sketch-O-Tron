// Sketch-O-Tron — out-of-memory safety net.
//
// The core does not use exceptions for its own error handling (everything
// returns a Status), but the standard containers report an exhausted heap by
// throwing std::bad_alloc. On a device with ~200 KB of heap that must not
// reset the machine, so the boundaries where work is started (background
// processing, API requests, UI events, imports) catch it and turn it into an
// ordinary "not enough memory" result. Builds without exception support
// compile the guards away.
#pragma once
#include <new>

#if defined(__cpp_exceptions) || defined(__EXCEPTIONS)
#define SOT_GUARD_BEGIN try {
#define SOT_GUARD_END(on_out_of_memory) \
    }                                   \
    catch (const std::bad_alloc&) {     \
        on_out_of_memory;               \
    }
#else
#define SOT_GUARD_BEGIN {
#define SOT_GUARD_END(on_out_of_memory) }
#endif

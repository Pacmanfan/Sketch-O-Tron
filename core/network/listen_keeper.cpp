// Sketch-O-Tron — the browser page's server kept listening (see listen_keeper.h).
#include "network/listen_keeper.h"

#include <cstdarg>
#include <cstdio>
#include <new>

namespace sot {

void ListenKeeper::say(LogLevel level, const char* fmt, ...) {
    if (!log_) return;
    char line[Logger::kMaxMessage + 1];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    // The log's ring takes the line without allocating; a sink that mirrors
    // it (the serial console's) makes a copy. A start that fails for lack
    // of memory must not end in an exception from its own report.
    try {
        log_->logf(level, tag_, "%s", line);
    } catch (const std::bad_alloc&) {
    }
}

void ListenKeeper::want(bool on, uint64_t nowMs) {
    if (on == wanted_) return;
    wanted_ = on;
    if (!on) {
        port_.close();
        ready_.store(false, std::memory_order_relaxed);
        c_.rowTries = 0;
        // What this session leaves on the port: a closed connection that
        // the IP stack still keeps is what refuses the next start.
        char left[kDescribeBytes];
        left[0] = 0;
        port_.describe(left, sizeof(left));
        say(LogLevel::Info, "page server closed (%s)", left);
        return;
    }
    c_.rowTries = 0;
    attempt(nowMs, false);
}

void ListenKeeper::poll(uint64_t nowMs) {
    if (!wanted_) return;
    if (port_.listening()) {
        ready_.store(true, std::memory_order_relaxed);
        return;
    }
    if (ready()) {
        // It was open and nobody closed it here.
        ready_.store(false, std::memory_order_relaxed);
        c_.lost++;
        say(LogLevel::Warn, "page server stopped listening while the access point is on; starting it again");
        attempt(nowMs, true);
        return;
    }
    if (nowMs >= nextTryMs_) attempt(nowMs, true);
}

// One start: open; if the port is still closed, remove what holds it and
// cannot answer, and open once more. `again`: not the start the link's
// coming on asked for (a retry, or a lost listener's return).
void ListenKeeper::attempt(uint64_t nowMs, bool again) {
    char held[kDescribeBytes];
    held[0] = 0;
    c_.tries++;
    port_.open();
    bool open = port_.listening();
    int dropped = 0;
    if (!open) {
        port_.describe(held, sizeof(held));   // what was in the way, before any of it is removed
        dropped = port_.dropStale();
        if (dropped > 0) {
            c_.dropped += static_cast<uint32_t>(dropped);
            port_.open();
            open = port_.listening();
        }
    }
    ready_.store(open, std::memory_order_relaxed);
    if (open) {
        c_.starts++;
        const uint32_t failed = c_.rowTries;
        if (dropped > 0) {
            c_.startsAfterDrop++;
            say(LogLevel::Warn, "page server: start refused (%s); %d closed connection(s) dropped, listening", held, dropped);
        } else if (failed > 0) {
            say(LogLevel::Info, "page server listening after %u failed tries, %u s", static_cast<unsigned>(failed),
                static_cast<unsigned>((nowMs - rowSinceMs_ + 500) / 1000));
        } else {
            say(LogLevel::Info, again ? "page server listening again" : "page server listening");
        }
        c_.rowTries = 0;
        return;
    }
    if (c_.rowTries == 0) rowSinceMs_ = nowMs;
    c_.rowTries++;
    c_.failedTries++;
    c_.lastFailMs = nowMs;
    const uint32_t wait = c_.rowTries < kFastTries ? kRetryMs : kSlowRetryMs;
    nextTryMs_ = nowMs + wait;
    if (c_.rowTries == 1 || c_.rowTries % kLogEvery == 0) {
        if (dropped > 0) port_.describe(held, sizeof(held));   // what is left after the removal
        say(LogLevel::Warn, "page server NOT listening, try %u (%s); next try in %u s", static_cast<unsigned>(c_.rowTries), held,
            static_cast<unsigned>(wait / 1000));
    }
}

}  // namespace sot

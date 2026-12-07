// Sketch-O-Tron — keeps the browser page's server listening while the
// network link is on (SOT-NET-006, REQ-CHAT-20261206-011, ADR-000228).
//
// A transport's "start listening" can fail without saying so. The device's
// did: lwIP refuses to bind port 80 while a connection the server closed
// first is still in TIME-WAIT (two minutes), the web server library then
// returns from begin() with no listener and no error, and the firmware took
// the page for served. The access point was on, the phone had joined it, and
// the address shown on the screen answered nobody until the next start.
//
// The keeper therefore never remembers that it started the server: it asks
// the port. After every start, and on every pass of the main loop while the
// link is on, the port says whether it is open. A start that leaves it
// closed is followed at once by the removal of what holds the port and can
// no longer answer, and by a second start; if the port is still closed the
// start is tried again, for as long as the link is on, and every step of
// that is written to the log, as is what a session leaves on the port when
// the link goes off. ready() is what the screens and the status document
// show.
//
// It keeps no memory of its own beyond its few counters and allocates
// nothing; everything runs on the caller's task (the main loop).
#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>

#include "diagnostics/logger.h"

namespace sot {

// The transport's listening port as the keeper sees it. The firmware's is
// ESPAsyncWebServer over lwIP (firmware/src/web_server.cpp).
class IListenPort {
public:
    virtual ~IListenPort() = default;
    // One attempt to start listening. It may fail without saying so: the
    // keeper asks listening() afterwards. A second call while the port is
    // open changes nothing.
    virtual void open() = 0;
    // Stops listening and ends the connections of this port.
    virtual void close() = 0;
    // Whether the port accepts connections now. Asked every time, never
    // remembered by the port's owner.
    virtual bool listening() = 0;
    // Removes what holds the port and can no longer answer (connections
    // that are closed and that the IP stack still keeps). Returns how many
    // were removed. Called only while the port is not listening.
    virtual int dropStale() = 0;
    // What holds the port, and the memory that is free, for the log: a
    // short text written into `text` (`size` bytes with its end mark).
    virtual void describe(char* text, size_t size) = 0;
};

class ListenKeeper {
public:
    static constexpr uint32_t kRetryMs = 1000;       // between the tries of a start that fails
    static constexpr uint32_t kSlowRetryMs = 5000;   // from the tenth failed try of a row on
    static constexpr uint32_t kFastTries = 10;
    static constexpr uint32_t kLogEvery = 10;        // of a row of failed tries, the first and every tenth are logged
    static constexpr size_t kDescribeBytes = 88;     // room for IListenPort::describe (a log entry holds 160 characters)

    struct Counters {
        uint32_t starts = 0;            // the port opened: the link came on, or a listener that went away came back
        uint32_t tries = 0;             // every attempt
        uint32_t failedTries = 0;       // attempts that left the port closed
        uint32_t startsAfterDrop = 0;   // starts that needed the removal of stale connections
        uint32_t dropped = 0;           // stale connections removed in all
        uint32_t lost = 0;              // times a listener went away while the link was on
        uint32_t rowTries = 0;          // failed tries since the port was last open (0 while it is)
        uint64_t lastFailMs = 0;        // time of the last failed try (0: none)
    };

    // `log` may be null (nothing is logged then); `tag` is the log's subsystem name.
    explicit ListenKeeper(IListenPort& port, Logger* log = nullptr, const char* tag = "web") : port_(port), log_(log), tag_(tag) {}
    void setLogger(Logger* log) { log_ = log; }

    // The link is on (`on`) or off. Going on starts the port now; going off
    // closes it. Calling it again with the same value changes nothing.
    void want(bool on, uint64_t nowMs);
    // Every pass of the main loop: tries a failed start again when its time
    // has come, and starts a listener again that went away.
    void poll(uint64_t nowMs);

    bool wanted() const { return wanted_; }
    // The link is on and the port was open when it was last asked (want()
    // and poll() ask). May be read from any task.
    bool ready() const { return ready_.load(std::memory_order_relaxed); }
    // When the next try is due (only while wanted and not ready).
    uint64_t nextTryMs() const { return nextTryMs_; }
    const Counters& counters() const { return c_; }

private:
    void attempt(uint64_t nowMs, bool again);
    void say(LogLevel level, const char* fmt, ...)
#if defined(__GNUC__)
        __attribute__((format(printf, 3, 4)))
#endif
        ;

    IListenPort& port_;
    Logger* log_;
    const char* tag_;
    bool wanted_ = false;
    std::atomic<bool> ready_{false};
    uint64_t nextTryMs_ = 0;
    uint64_t rowSinceMs_ = 0;   // the first failed try of the current row
    Counters c_;
};

}  // namespace sot

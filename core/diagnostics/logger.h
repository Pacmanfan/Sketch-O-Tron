// Sketch-O-Tron — structured in-memory log.
// A fixed-size ring buffer: logging never writes to flash, so diagnostics
// cannot wear it out. An optional sink mirrors entries to a console/serial.
// The ring's memory is taken once, when the logger is made: an entry is
// copied into it and allocates nothing. Before, each entry kept its text in
// a string of its own, made whenever a line was logged; a line logged during
// a conversion then stayed, until the ring came round, in the middle of the
// heap block the conversion had used, and the next conversion found that
// block split (the board: 57,332 bytes before the first conversion, 38,900
// after it; REQ-CHAT-20261205-017).
#pragma once
#include <cstdarg>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace sot {

enum class LogLevel : uint8_t { Debug = 0, Info, Warn, Error };

inline const char* logLevelName(LogLevel l) {
    switch (l) {
        case LogLevel::Debug: return "debug";
        case LogLevel::Info: return "info";
        case LogLevel::Warn: return "warn";
        case LogLevel::Error: return "error";
    }
    return "?";
}

struct LogEntry {
    uint32_t seq = 0;
    uint64_t timeMs = 0;
    LogLevel level = LogLevel::Info;
    std::string tag;       // subsystem, e.g. "motion"
    std::string message;
};

class Logger {
public:
    using Sink = void (*)(const LogEntry&, void* ctx);
    using TimeFn = uint64_t (*)(void* ctx);

    // `capacity` entries, with kTextPerEntry bytes of text each on average
    // (a longer entry takes the room of older ones).
    explicit Logger(size_t capacity = 64);
    static constexpr size_t kTextPerEntry = 80;
    static constexpr size_t kMaxMessage = 160;   // longer messages are cut
    static constexpr size_t kMaxTag = 15;

    void setTimeSource(TimeFn fn, void* ctx) { timeFn_ = fn; timeCtx_ = ctx; }
    void setSink(Sink sink, void* ctx) { sink_ = sink; sinkCtx_ = ctx; }
    void setMinLevel(LogLevel l) { minLevel_ = l; }

    void log(LogLevel level, const char* tag, const std::string& message);
    void logf(LogLevel level, const char* tag, const char* fmt, ...)
#if defined(__GNUC__)
        __attribute__((format(printf, 4, 5)))
#endif
        ;

    // Oldest first. maxEntries 0 = all retained entries.
    std::vector<LogEntry> recent(size_t maxEntries = 0) const;
    uint32_t errorCount() const { return errors_; }
    uint32_t warningCount() const { return warnings_; }
    void clear();

private:
    // An entry: where its text (tag, then message) starts in the text ring,
    // counted in bytes written since the start (it is still there while
    // fewer than textCap_ bytes were written after it).
    struct Slot {
        uint64_t timeMs = 0;
        uint64_t start = 0;
        uint32_t seq = 0;
        uint8_t tagLen = 0;
        uint8_t msgLen = 0;
        LogLevel level = LogLevel::Info;
    };
    void append(LogLevel level, const char* tag, const char* message, size_t len);
    void copyOut(uint64_t start, size_t n, std::string& out) const;
    LogEntry entryOf(const Slot& s) const;

    mutable std::mutex mu_;
    std::vector<Slot> slots_;
    std::vector<char> text_;
    size_t capacity_;
    size_t textCap_;
    uint64_t written_ = 0;   // text bytes written since the start
    size_t head_ = 0;        // next slot
    size_t count_ = 0;
    uint32_t seq_ = 0;
    uint32_t errors_ = 0;
    uint32_t warnings_ = 0;
    LogLevel minLevel_ = LogLevel::Debug;
    Sink sink_ = nullptr;
    void* sinkCtx_ = nullptr;
    TimeFn timeFn_ = nullptr;
    void* timeCtx_ = nullptr;
};

}  // namespace sot

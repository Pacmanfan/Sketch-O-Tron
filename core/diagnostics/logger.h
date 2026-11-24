// Sketch-O-Tron — structured in-memory log.
// A fixed-size ring buffer: logging never writes to flash, so diagnostics
// cannot wear it out. An optional sink mirrors entries to a console/serial.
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

    explicit Logger(size_t capacity = 64);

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
    mutable std::mutex mu_;
    std::vector<LogEntry> ring_;
    size_t capacity_;
    size_t head_ = 0;      // next write index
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

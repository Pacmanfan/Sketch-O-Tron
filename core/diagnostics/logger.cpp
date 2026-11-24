#include "diagnostics/logger.h"

#include <cstdio>

namespace sot {

Logger::Logger(size_t capacity) : capacity_(capacity ? capacity : 1) { ring_.resize(capacity_); }

void Logger::log(LogLevel level, const char* tag, const std::string& message) {
    if (level < minLevel_) return;
    LogEntry e;
    {
        std::lock_guard<std::mutex> lock(mu_);
        e.seq = ++seq_;
        e.timeMs = timeFn_ ? timeFn_(timeCtx_) : 0;
        e.level = level;
        e.tag = tag ? tag : "";
        e.message = message.size() > 160 ? message.substr(0, 160) : message;
        if (level == LogLevel::Error) errors_++;
        if (level == LogLevel::Warn) warnings_++;
        ring_[head_] = e;
        head_ = (head_ + 1) % capacity_;
        if (count_ < capacity_) count_++;
    }
    if (sink_) sink_(e, sinkCtx_);
}

void Logger::logf(LogLevel level, const char* tag, const char* fmt, ...) {
    if (level < minLevel_) return;
    char buf[192];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    log(level, tag, buf);
}

std::vector<LogEntry> Logger::recent(size_t maxEntries) const {
    std::lock_guard<std::mutex> lock(mu_);
    size_t n = count_;
    if (maxEntries && maxEntries < n) n = maxEntries;
    std::vector<LogEntry> out;
    out.reserve(n);
    size_t start = (head_ + capacity_ - n) % capacity_;
    for (size_t i = 0; i < n; i++) out.push_back(ring_[(start + i) % capacity_]);
    return out;
}

void Logger::clear() {
    std::lock_guard<std::mutex> lock(mu_);
    head_ = 0;
    count_ = 0;
    errors_ = 0;
    warnings_ = 0;
}

}  // namespace sot

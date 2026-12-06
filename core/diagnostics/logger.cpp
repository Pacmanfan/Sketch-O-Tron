#include "diagnostics/logger.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace sot {

Logger::Logger(size_t capacity)
    : slots_(capacity ? capacity : 1), text_((capacity ? capacity : 1) * kTextPerEntry), capacity_(capacity ? capacity : 1), textCap_(text_.size()) {}

void Logger::append(LogLevel level, const char* tag, const char* message, size_t len) {
    if (!tag) tag = "";
    if (!message) message = "";
    const size_t tagLen = std::min(strlen(tag), kMaxTag);
    const size_t msgLen = std::min({len, kMaxMessage, textCap_ - tagLen});   // an entry always fits the ring
    LogEntry e;
    Slot s;
    {
        std::lock_guard<std::mutex> lock(mu_);
        s.seq = ++seq_;
        s.timeMs = timeFn_ ? timeFn_(timeCtx_) : 0;
        s.level = level;
        s.tagLen = static_cast<uint8_t>(tagLen);
        s.msgLen = static_cast<uint8_t>(msgLen);
        s.start = written_;
        // The text, wrapping at the end of the ring.
        auto put = [&](const char* p, size_t n) {
            while (n) {
                const size_t at = static_cast<size_t>(written_ % textCap_);
                const size_t k = std::min(n, textCap_ - at);
                memcpy(&text_[at], p, k);
                written_ += k;
                p += k;
                n -= k;
            }
        };
        put(tag, tagLen);
        put(message, msgLen);
        if (level == LogLevel::Error) errors_++;
        if (level == LogLevel::Warn) warnings_++;
        slots_[head_] = s;
        head_ = (head_ + 1) % capacity_;
        if (count_ < capacity_) count_++;
        // Entries whose text has been written over are gone.
        while (count_ > 1) {
            const Slot& oldest = slots_[(head_ + capacity_ - count_) % capacity_];
            if (written_ - oldest.start <= textCap_) break;
            count_--;
        }
        if (sink_) e = entryOf(s);
    }
    if (sink_) sink_(e, sinkCtx_);
}

void Logger::copyOut(uint64_t start, size_t n, std::string& out) const {
    out.clear();
    out.reserve(n);
    while (n) {
        const size_t at = static_cast<size_t>(start % textCap_);
        const size_t k = std::min(n, textCap_ - at);
        out.append(&text_[at], k);
        start += k;
        n -= k;
    }
}

LogEntry Logger::entryOf(const Slot& s) const {
    LogEntry e;
    e.seq = s.seq;
    e.timeMs = s.timeMs;
    e.level = s.level;
    copyOut(s.start, s.tagLen, e.tag);
    copyOut(s.start + s.tagLen, s.msgLen, e.message);
    return e;
}

void Logger::log(LogLevel level, const char* tag, const std::string& message) {
    if (level < minLevel_) return;
    append(level, tag, message.data(), message.size());
}

void Logger::logf(LogLevel level, const char* tag, const char* fmt, ...) {
    if (level < minLevel_) return;
    char buf[192];
    va_list ap;
    va_start(ap, fmt);
    const int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    append(level, tag, buf, n < 0 ? 0 : std::min(static_cast<size_t>(n), sizeof(buf) - 1));
}

std::vector<LogEntry> Logger::recent(size_t maxEntries) const {
    std::lock_guard<std::mutex> lock(mu_);
    size_t n = count_;
    if (maxEntries && maxEntries < n) n = maxEntries;
    std::vector<LogEntry> out;
    out.reserve(n);
    const size_t start = (head_ + capacity_ - n) % capacity_;
    for (size_t i = 0; i < n; i++) out.push_back(entryOf(slots_[(start + i) % capacity_]));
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

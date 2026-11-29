#include "motion/step_executor.h"

#include <algorithm>
#include <climits>

namespace sot {

namespace {
constexpr uint32_t kMask = StepExecutor::kCapacity - 1;
static_assert((StepExecutor::kCapacity & kMask) == 0, "capacity must be a power of two");
}  // namespace

bool StepExecutor::push(const StepEvent& e) {
    if (faulted_.load(std::memory_order_acquire)) return false;
    const uint32_t h = head_.load(std::memory_order_relaxed);
    const uint32_t t = tail_.load(std::memory_order_acquire);
    if (h - t >= kCapacity) {
        std::lock_guard<std::mutex> lock(mu_);
        stats_.overflows++;
        return false;
    }
    ring_[h & kMask] = e;
    head_.store(h + 1, std::memory_order_release);
    return true;
}

size_t StepExecutor::pending() const {
    return head_.load(std::memory_order_acquire) - tail_.load(std::memory_order_acquire);
}

uint32_t StepExecutor::lagFor(const StepEvent& e) const {
    const uint32_t lag = lag_.load(std::memory_order_relaxed);
    if (!lag || !haveLastDue_.load(std::memory_order_relaxed)) return lag;
    const int32_t planned = static_cast<int32_t>(e.dueUs - lastDue_.load(std::memory_order_relaxed));
    if (planned <= 0) return lag;
    return lag - std::min(lag, static_cast<uint32_t>(planned) / 10);
}

bool StepExecutor::nextDeadline(uint32_t& deadlineUs) const {
    const uint32_t t = tail_.load(std::memory_order_acquire);
    if (t == head_.load(std::memory_order_acquire)) return false;
    const StepEvent& e = ring_[t & kMask];
    deadlineUs = e.dueUs + lagFor(e);
    return true;
}

void StepExecutor::failLocked(const std::string& message, uint64_t lostNow) {
    faultMessage_ = message.empty() ? "MCP23017 output failed" : message;
    stats_.lostSteps += lostNow;
}

size_t StepExecutor::service() {
    if (faulted_.load(std::memory_order_acquire)) {
        // Anything that slipped in before the fault was seen is discarded too.
        const uint32_t h = head_.load(std::memory_order_acquire);
        uint32_t t = tail_.load(std::memory_order_relaxed);
        if (t != h) {
            uint64_t lost = 0;
            for (; t != h; t++) lost += stepsOf(ring_[t & kMask]);
            tail_.store(h, std::memory_order_release);
            std::lock_guard<std::mutex> lock(mu_);
            stats_.lostSteps += lost;
        }
        return 0;
    }
    size_t done = 0;
    for (;;) {
        const uint32_t t = tail_.load(std::memory_order_relaxed);
        const uint32_t h = head_.load(std::memory_order_acquire);
        if (t == h) break;
        const StepEvent e = ring_[t & kMask];
        uint32_t lag = lagFor(e);
        const uint32_t deadline = e.dueUs + lag;
        if (static_cast<int32_t>(deadline - clock_.nowUs()) > 0) break;

        // Merge pulses planned within the window that step only the other axis.
        uint8_t bits = e.bits;
        uint32_t consumed = 1;
        if (e.kind == StepEventKind::Pulse) {
            while (t + consumed != h) {
                const StepEvent& n = ring_[(t + consumed) & kMask];
                if (n.kind != StepEventKind::Pulse || static_cast<int32_t>(n.dueUs - e.dueUs) > static_cast<int32_t>(cfg_.mergeWindowUs) || (n.bits & bits)) break;
                bits |= n.bits;
                consumed++;
            }
        }

        const uint32_t start = clock_.nowUs();
        bool ok = true;
        switch (e.kind) {
            case StepEventKind::Pulse: ok = out_.pulse(bits & 1, bits & 2); break;
            case StepEventKind::Direction: ok = out_.setDirections(bits & 1, bits & 2); break;
            case StepEventKind::Enable: ok = out_.setDriverEnabled(bits & 1, bits & 2); break;
        }
        const uint32_t end = clock_.nowUs();

        // Elastic timeline: a late start moves every later deadline by the same
        // amount; lagFor() pays it back by at most a tenth of each planned
        // interval, so the motors never run more than ~10 % faster than planned.
        const int32_t slip = static_cast<int32_t>(start - deadline);
        if (slip > 0) lag += static_cast<uint32_t>(slip);
        lag_.store(lag, std::memory_order_relaxed);
        const StepEvent& lastOfWrite = ring_[(t + consumed - 1) & kMask];
        lastDue_.store(lastOfWrite.dueUs, std::memory_order_relaxed);
        haveLastDue_.store(true, std::memory_order_relaxed);

        {
            std::lock_guard<std::mutex> lock(mu_);
            const int32_t late = static_cast<int32_t>(start - e.dueUs);
            if (late > 0) {
                stats_.lateMaxUs = std::max(stats_.lateMaxUs, static_cast<uint32_t>(late));
                stats_.lateSumUs += static_cast<uint32_t>(late);
            }
            stats_.executed += consumed;
            stats_.busUs += end - start;
            stats_.lagUs = lag;
            stats_.lagMaxUs = std::max(stats_.lagMaxUs, lag);
            if (ok) {
                switch (e.kind) {
                    case StepEventKind::Pulse:
                        stats_.pulses++;
                        stats_.merged += consumed - 1;
                        stats_.stepsX += bits & 1;
                        stats_.stepsY += (bits >> 1) & 1;
                        break;
                    case StepEventKind::Direction: stats_.directionWrites++; break;
                    case StepEventKind::Enable: stats_.enableWrites++; break;
                }
            }
            if (trace_) trace_(traceCtx_, Trace{e.dueUs, start, end, e.kind, bits});
        }

        if (!ok) {
            // The write failed: whether its edge reached the driver is unknown.
            // Stop here; this event and everything pending are lost steps.
            faulted_.store(true, std::memory_order_release);
            out_.emergencyDisable();
            const uint32_t hNow = head_.load(std::memory_order_acquire);
            uint64_t lost = 0;
            for (uint32_t i = t; i != hNow; i++) lost += stepsOf(ring_[i & kMask]);
            tail_.store(hNow, std::memory_order_release);
            std::lock_guard<std::mutex> lock(mu_);
            failLocked(out_.faultMessage(), lost);
            return done;
        }
        tail_.store(t + consumed, std::memory_order_release);
        done += consumed;
    }

    // Check the chip now and then, in the gaps between edges: a one-register
    // check (IODIRA) every alivePeriodUs during motion, a full read-back when
    // there is more time. Either catches a reset of the MCP23017 (pins back to
    // inputs); the full one also catches any register that differs from the
    // shadow. Worst-case detection latency: alivePeriodUs plus one interval.
    if (cfg_.verify && out_.isReady()) {
        const uint32_t now = clock_.nowUs();
        uint32_t dl = 0;
        const bool has = nextDeadline(dl);
        const int32_t slack = has ? static_cast<int32_t>(dl - now) : INT32_MAX;
        bool ran = false, ok = true, full = false;
        if ((!verifiedOnce_ || static_cast<int32_t>(now - lastVerifyUs_) >= static_cast<int32_t>(cfg_.verifyPeriodUs)) &&
            slack > static_cast<int32_t>(cfg_.verifySlackUs)) {
            lastVerifyUs_ = lastAliveUs_ = now;
            verifiedOnce_ = true;
            ok = out_.verify();
            ran = full = true;
        } else if (has && static_cast<int32_t>(now - lastAliveUs_) >= static_cast<int32_t>(cfg_.alivePeriodUs) &&
                   slack > static_cast<int32_t>(cfg_.aliveSlackUs)) {
            lastAliveUs_ = now;
            ok = out_.checkAlive();
            ran = true;
        }
        if (ran) {
            std::lock_guard<std::mutex> lock(mu_);
            if (full)
                stats_.verifies++;
            else
                stats_.aliveChecks++;
            if (!ok) {
                faulted_.store(true, std::memory_order_release);
                out_.emergencyDisable();
                const uint32_t hNow = head_.load(std::memory_order_acquire);
                uint32_t t = tail_.load(std::memory_order_relaxed);
                uint64_t lost = 0;
                for (; t != hNow; t++) lost += stepsOf(ring_[t & kMask]);
                tail_.store(hNow, std::memory_order_release);
                failLocked(out_.faultMessage(), lost);
            }
        }
    }
    return done;
}

std::string StepExecutor::faultMessage() const {
    std::lock_guard<std::mutex> lock(mu_);
    return faultMessage_;
}

bool StepExecutor::clearFault() {
    if (pending() != 0) return false;
    std::lock_guard<std::mutex> lock(mu_);
    faultMessage_.clear();
    lag_.store(0);
    haveLastDue_.store(false);
    verifiedOnce_ = false;
    faulted_.store(false, std::memory_order_release);
    return true;
}

StepExecutorStats StepExecutor::stats() const {
    std::lock_guard<std::mutex> lock(mu_);
    return stats_;
}

void StepExecutor::resetStats() {
    std::lock_guard<std::mutex> lock(mu_);
    stats_ = StepExecutorStats{};
}

void StepExecutor::setTrace(TraceSink sink, void* ctx) {
    std::lock_guard<std::mutex> lock(mu_);
    trace_ = sink;
    traceCtx_ = ctx;
}

}  // namespace sot

// Sketch-O-Tron — V3 step executor (ADR-000209, SOT-MOT-002..004).
//
// The MCP23017 cannot make pulses by itself: every edge is an I2C write the
// CYD issues at the right time. MotionEngine::advance() still decides every
// step. The MCP driver (motion/mcp_stepper.h) turns each step into a timed
// event in this queue, a few milliseconds ahead. The execution task (on the
// device a high-priority FreeRTOS task woken by a hardware timer; in the
// tests and the simulator a loop over a virtual clock) calls service() at
// each event's deadline.
//
//   * The queue is a fixed ring with one producer (the motion context,
//     serialized by MotionEngine's lock) and one consumer (the execution
//     task). The hot path does no allocation.
//   * Events execute strictly in order. A DIR change is its own write, placed
//     before the pulse it belongs to and never inside one. A pulse is one
//     transaction (McpMotionOutput::pulse), so no later write can shorten it.
//   * Simultaneous edges are already one event (Bresenham diagonal steps).
//     Pulse events planned within mergeWindowUs that step the other axis are
//     merged into the same write.
//   * Deadlines are absolute (planned due time plus a lag). When the executor
//     falls behind, the lag grows instead of the backlog being fired in a
//     burst. The lag then shrinks by at most 1/10 of each planned interval,
//     so the motors never run more than about 10 % faster than planned.
//   * An output failure (NACK, timeout, verify mismatch, chip reset) stops
//     the executor: pending events are discarded and counted as lost steps,
//     and the driver reports a fault. MotionEngine then stops and invalidates
//     the position.
#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>

#include "hal/mcp23017.h"

namespace sot {

enum class StepEventKind : uint8_t { Pulse = 1, Direction = 2, Enable = 3 };

// Pulse: bit 0 = X, bit 1 = Y. Direction: bit 0 = X positive, bit 1 = Y
// positive. Enable: bit 0 = X on, bit 1 = Y on.
struct StepEvent {
    uint32_t dueUs = 0;
    StepEventKind kind = StepEventKind::Pulse;
    uint8_t bits = 0;
};

struct StepExecutorStats {
    uint64_t pulses = 0;            // pulse transactions
    uint64_t stepsX = 0, stepsY = 0;   // rising edges per axis
    uint64_t merged = 0;            // events merged into another event's write
    uint64_t directionWrites = 0;
    uint64_t enableWrites = 0;
    uint64_t verifies = 0;            // full read-backs
    uint64_t aliveChecks = 0;         // IODIRA checks during motion
    uint64_t lostSteps = 0;         // steps discarded by a fault
    uint64_t overflows = 0;         // pushes refused because the queue was full
    uint32_t lateMaxUs = 0;         // worst (start - planned due)
    uint64_t lateSumUs = 0;
    uint64_t executed = 0;
    uint64_t busUs = 0;             // time spent inside transactions (clock-measured)
    uint32_t lagUs = 0;             // current lag of the timeline
    uint32_t lagMaxUs = 0;
};

class StepExecutor {
public:
    static constexpr size_t kCapacity = 256;     // a power of two: 256 ms at 1,000 steps/s (2 KB)
    struct Config {
        uint32_t mergeWindowUs = 20;
        uint32_t verifyPeriodUs = 500000;        // full read-back at most this often...
        uint32_t verifySlackUs = 1500;           // ...when the next event is this far away (idle in practice)
        uint32_t alivePeriodUs = 20000;          // one-register check (IODIRA) this often during motion...
        uint32_t aliveSlackUs = 300;             // ...when it fits before the next event
        bool verify = true;
    };
    // One executed write, for the instrumentation mode.
    struct Trace {
        uint32_t dueUs, startUs, endUs;
        StepEventKind kind;
        uint8_t bits;
    };
    using TraceSink = void (*)(void* ctx, const Trace& t);

    StepExecutor(McpMotionOutput& out, IMicroClock& clock) : out_(out), clock_(clock) {}
    void configure(const Config& c) { cfg_ = c; }
    const Config& config() const { return cfg_; }

    // ---- producer (the motion context)
    bool push(const StepEvent& e);
    size_t pending() const;

    // ---- consumer (the execution task)
    // Executes, in order, every event whose deadline has passed. Returns how many ran.
    size_t service();
    // Deadline of the next event (planned due + lag); false when the queue is empty.
    bool nextDeadline(uint32_t& deadlineUs) const;

    // ---- fault and state
    bool faulted() const { return faulted_.load(); }
    std::string faultMessage() const;
    // Back to a clean state after the output was initialized again. Only
    // valid while nothing is pending.
    bool clearFault();
    StepExecutorStats stats() const;
    void resetStats();
    void setTrace(TraceSink sink, void* ctx);

private:
    void failLocked(const std::string& message, uint64_t lostNow);
    // The lag that applies to `e`: the current lag less a tenth of the planned
    // time since the last executed event (the repayment).
    uint32_t lagFor(const StepEvent& e) const;
    static uint8_t stepsOf(const StepEvent& e) { return e.kind == StepEventKind::Pulse ? ((e.bits & 1) + ((e.bits >> 1) & 1)) : 0; }

    McpMotionOutput& out_;
    IMicroClock& clock_;
    Config cfg_;
    StepEvent ring_[kCapacity];
    std::atomic<uint32_t> head_{0};    // written by the producer
    std::atomic<uint32_t> tail_{0};    // written by the consumer
    std::atomic<bool> faulted_{false};
    std::atomic<uint32_t> lag_{0};
    std::atomic<uint32_t> lastDue_{0};    // planned due of the last executed event
    std::atomic<bool> haveLastDue_{false};
    mutable std::mutex mu_;            // stats, fault message, trace sink
    StepExecutorStats stats_;
    std::string faultMessage_;
    TraceSink trace_ = nullptr;
    void* traceCtx_ = nullptr;
    uint32_t lastVerifyUs_ = 0;
    uint32_t lastAliveUs_ = 0;
    bool verifiedOnce_ = false;
};

}  // namespace sot

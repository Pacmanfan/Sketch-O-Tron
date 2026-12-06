// Sketch-O-Tron — A4988 drivers through the MCP23017 (V3, ADR-000209, SOT-MOT-001..006).
//
// Implements the existing IStepperDriver contract, so MotionEngine, the
// planner, the job system and the user interfaces are unchanged. The engine
// still decides every step in MotionEngine::advance(). This driver turns each
// step into a timed event for the StepExecutor:
//   * deadline = the moment the engine says the step was due + leadUs, so
//     the 1 ms motion tick's quantization never reaches the motors;
//   * a direction change becomes a separate event before the pulse it
//     belongs to, only when the direction actually changes;
//   * enable() and disable() are queued in order with the pulses, so a
//     disable never cuts the last steps of a move short.
// stop() lets the queued steps (at most leadUs of motion, or kBacklogLimit
// events when the executor has fallen behind) finish, so the position the
// engine has counted stays true. stepRoom() reports the room under
// kBacklogLimit: MotionEngine waits for room, so when the execution task is
// starved (Wi-Fi and web traffic, flash writes) the motion slows down instead
// of the queue overflowing (REQ-CHAT-20261205-005). A fault anywhere (output,
// queue overflow, read-back) makes state() Fault; MotionEngine then stops and
// invalidates the position.
//
// maxStepRate() caps the event rate the engine may plan (MotionEngine
// clamps its speed). The default is a provisional limit from the bus model
// (docs/PERFORMANCE.md, "V3 motion output"), to be replaced by a measured
// one.
#pragma once
#include <atomic>
#include <mutex>
#include <string>

#include "hal/hal.h"
#include "hal/mcp23017.h"
#include "motion/step_executor.h"

namespace sot {

class McpStepperDriver : public IStepperDriver {
public:
    static constexpr uint32_t kDirectionLeadUs = 200;   // a DIR write is scheduled this far ahead of its pulse
    // Most events queued at once: about 130 ms of motion at 480 steps/s, so a
    // stop or pause takes effect promptly even after the executor fell behind;
    // well below the queue's capacity, which therefore never overflows.
    static constexpr size_t kBacklogLimit = 64;
    static_assert(kBacklogLimit + 8 <= StepExecutor::kCapacity, "the backlog limit leaves room for enable/disable events");
    struct Config {
        uint32_t leadUs = 4000;                 // scheduling lead over the motion tick
        double maxStepRate = 1000;              // events per second the engine may plan (provisional); half steps, wired at the drivers
    };

    McpStepperDriver(McpMotionOutput& out, StepExecutor& exec, IMicroClock& clock) : out_(out), exec_(exec), clock_(clock) {}
    void configure(const Config& c) { cfg_ = c; }
    const Config& config() const { return cfg_; }

    Status initialize() override;
    Status enable() override;
    void disable() override;
    void setDirection(Axis axis, bool positive) override;
    void step(bool stepX, bool stepY) override { stepTimed(stepX, stepY, 0); }
    void stepTimed(bool stepX, bool stepY, uint32_t dueAgoUs) override;
    void stop() override {}
    DriverState state() const override;
    const char* name() const override { return "A4988 via MCP23017"; }
    bool isSimulated() const override { return false; }
    double maxStepRate() const override { return cfg_.maxStepRate; }
    size_t stepRoom() const override {
        const size_t p = exec_.pending();
        return p >= kBacklogLimit ? 0 : kBacklogLimit - p;
    }
    size_t outputPending() const override { return exec_.pending(); }

    std::string problem() const;            // why the driver is unavailable or faulted
    std::string faultReason() const override { return problem(); }
    uint64_t stepsQueued() const { return queued_.load(); }
    // While set, enable() refuses: the instrumentation mode owns the output.
    void setExclusive(bool on) { exclusive_.store(on); }
    bool exclusive() const { return exclusive_.load(); }

private:
    uint32_t deadline(uint32_t dueAgoUs);
    bool pushOrFail(const StepEvent& e);
    void setProblem(DriverState s, const std::string& message);

    McpMotionOutput& out_;
    StepExecutor& exec_;
    IMicroClock& clock_;
    Config cfg_;
    std::atomic<DriverState> state_{DriverState::Uninitialized};
    mutable std::mutex mu_;                 // problem_ only
    std::string problem_;
    bool wantX_ = false, wantY_ = false;    // directions the engine asked for
    bool queuedX_ = false, queuedY_ = false;   // directions last queued (the chip starts with DIR low)
    uint32_t lastDue_ = 0;
    bool haveLast_ = false;
    std::atomic<uint64_t> queued_{0};
    std::atomic<bool> exclusive_{false};
};

}  // namespace sot

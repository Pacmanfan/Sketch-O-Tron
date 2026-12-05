// Sketch-O-Tron — motion engine (section 11).
//
// A queued, deterministic executor of coordinated X/Y moves:
//   * enqueue() accepts validated absolute step targets (any context);
//   * advance(elapsedMicros) generates the step events that are due. It is
//     the ONLY place steps are produced, and is called from a dedicated
//     motion context (task/timer on the device, the main loop in the
//     simulator, the test itself in unit tests) — never from UI, HTTP,
//     WebSocket or image-processing code.
// Speeds follow trapezoidal profiles with look-ahead over the queue; pause,
// resume and stop decelerate along the path so no step is lost. The same
// engine drives real and simulated motors through IStepperDriver.
#pragma once
#include <cstdint>
#include <deque>
#include <mutex>

#include "common/status.h"
#include "diagnostics/logger.h"
#include "hal/hal.h"
#include "motion/profile.h"
#include "position/position_manager.h"

namespace sot {

enum class MotionState : uint8_t { Uninitialized, Idle, Running, Pausing, Paused, Stopping, Fault };

inline const char* motionStateName(MotionState s) {
    switch (s) {
        case MotionState::Uninitialized: return "uninitialized";
        case MotionState::Idle: return "idle";
        case MotionState::Running: return "running";
        case MotionState::Pausing: return "pausing";
        case MotionState::Paused: return "paused";
        case MotionState::Stopping: return "stopping";
        case MotionState::Fault: return "fault";
    }
    return "unknown";
}

struct MotionCommand {
    int32_t x = 0;              // absolute physical target, steps
    int32_t y = 0;
    double cruise = 0;          // steps/s; 0 = the configured maximum
    uint32_t tag = 0;           // caller's sequence number (job progress)
    bool unreferenced = false;  // manual jog without an origin (no limits to check against)
};

class MotionEngine {
public:
    static constexpr size_t kQueueCapacity = 32;

    MotionEngine(PositionManager& position, Logger& log);

    // Selects the driver. The engine becomes Uninitialized; outputs stay off.
    void setDriver(IStepperDriver* driver);
    // Initializes the driver with outputs disabled. Until this succeeds no
    // movement is accepted.
    Status initialize();
    void setKinematics(const Kinematics& stepsKinematics);
    void setHoldWhenIdle(bool hold) { holdWhenIdle_ = hold; }

    // Queues one move. Refused when the engine is not initialized, faulted,
    // stopping, the queue is full (Busy) or the target violates the travel
    // limits (OutOfRange) / needs a valid position (InvalidState).
    Status enqueue(const MotionCommand& cmd);
    size_t queueFree() const;
    size_t queueDepth() const;
    // How well the queue was kept filled (REQ-CHAT-20261205-018 step 2.1).
    // A run lasts from Idle to Idle. Each time a move starts, the moves queued
    // behind it are counted; the lowest count of the run is its low-water
    // mark, taken only over starts after which more moves still arrived, so
    // the final draining of the queue does not count. A start with nothing
    // behind it that more moves then followed was a near underrun (the motion
    // was already planned to slow to its minimum speed).
    struct QueueStats {
        uint32_t runs = 0;              // Idle -> Running since start
        int lastRunLowWater = -1;       // the current or last run; -1 = not measured
        uint32_t nearUnderruns = 0;     // since start
    };
    QueueStats queueStats() const;

    // Produces the steps due within the elapsed time.
    void advance(uint32_t elapsedMicros);

    Status pause();                 // decelerate, then hold position
    Status resume();
    void stop();                    // decelerate, then discard the queue
    // Immediate halt. Above the safe speed, steps may be lost on real motors,
    // so the position is invalidated.
    void emergencyStop(const char* reason);
    void raiseFault(const std::string& message);
    Status clearFault();            // back to Uninitialized; initialize() again

    MotionState state() const;
    bool moving() const;            // Running, Pausing or Stopping
    double speed() const;           // current speed, steps/s
    uint32_t completedTag() const;  // tag of the last fully executed command
    uint64_t stepsExecuted() const;
    const std::string& faultMessage() const { return faultMessage_; }
    IStepperDriver* driver() const { return driver_; }

private:
    struct Block {
        int32_t tx, ty;         // target
        int32_t adx, ady;       // absolute step counts
        bool posX, posY;
        int32_t n;              // major-axis steps
        double len;             // Euclidean length in steps
        double ux, uy;
        double cruise;
        double vEntry, vExit;
        uint32_t tag;
        bool started;
    };
    void replan();
    void finishStop();
    void goIdle();

    PositionManager& pos_;
    Logger& log_;
    IStepperDriver* driver_ = nullptr;
    mutable std::mutex mu_;
    std::deque<Block> queue_;
    Kinematics k_;
    MotionState state_ = MotionState::Uninitialized;
    int32_t planX_ = 0, planY_ = 0;     // end of the queued plan
    int32_t stepIndex_ = 0;
    int32_t accX_ = 0, accY_ = 0;
    double budgetUs_ = 0;
    double speed_ = 0;
    bool holdActive_ = false;           // pause/stop/resume speed ceiling in effect
    double holdSpeed_ = 0;
    bool holdWhenIdle_ = false;
    uint32_t completedTag_ = 0;
    uint64_t steps_ = 0;
    static constexpr size_t kNoStart = static_cast<size_t>(-1);
    size_t pendingLow_ = kNoStart;      // lowest depth at a start since the last enqueue
    size_t runLow_ = kNoStart;          // lowest confirmed depth of the current run
    QueueStats stats_;
    std::string faultMessage_;
};

}  // namespace sot

#include "motion/motion_engine.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace sot {

MotionEngine::MotionEngine(PositionManager& position, Logger& log) : pos_(position), log_(log) {}

void MotionEngine::setDriver(IStepperDriver* driver) {
    std::lock_guard<std::mutex> lock(mu_);
    if (driver_ && driver_ != driver) driver_->disable();
    driver_ = driver;
    queue_.clear();
    state_ = MotionState::Uninitialized;
    speed_ = 0;
    holdActive_ = false;
    faultMessage_.clear();
}

Status MotionEngine::initialize() {
    std::lock_guard<std::mutex> lock(mu_);
    if (!driver_) return makeError(ErrorCode::InvalidState, "No motor driver selected");
    if (state_ == MotionState::Fault) return makeError(ErrorCode::InvalidState, "Motion fault: " + faultMessage_);
    Status st = driver_->initialize();
    if (!st.ok()) {
        state_ = MotionState::Uninitialized;
        return st;
    }
    driver_->disable();   // outputs stay off until the first accepted move
    queue_.clear();
    planX_ = pos_.physicalX();
    planY_ = pos_.physicalY();
    state_ = MotionState::Idle;
    speed_ = 0;
    budgetUs_ = 0;
    holdActive_ = false;
    log_.logf(LogLevel::Info, "motion", "Motion initialized (driver: %s)", driver_->name());
    return Status::Ok();
}

void MotionEngine::setKinematics(const Kinematics& k) {
    std::lock_guard<std::mutex> lock(mu_);
    k_ = k;
}

size_t MotionEngine::queueFree() const {
    std::lock_guard<std::mutex> lock(mu_);
    return kQueueCapacity - std::min(kQueueCapacity, queue_.size());
}

size_t MotionEngine::queueDepth() const {
    std::lock_guard<std::mutex> lock(mu_);
    return queue_.size();
}

MotionEngine::QueueStats MotionEngine::queueStats() const {
    std::lock_guard<std::mutex> lock(mu_);
    return stats_;
}

Status MotionEngine::enqueue(const MotionCommand& cmd) {
    std::lock_guard<std::mutex> lock(mu_);
    switch (state_) {
        case MotionState::Uninitialized: return makeError(ErrorCode::InvalidState, "Motion is not initialized");
        case MotionState::Fault: return makeError(ErrorCode::InvalidState, "Motion fault: " + faultMessage_);
        case MotionState::Stopping: return makeError(ErrorCode::InvalidState, "Motion is stopping");
        default: break;
    }
    if (queue_.size() >= kQueueCapacity) return makeError(ErrorCode::Busy, "Motion queue is full");
    Status st = pos_.checkPhysicalTarget(cmd.x, cmd.y, cmd.unreferenced);
    if (!st.ok()) return st;
    if (queue_.empty() && state_ == MotionState::Idle) {
        planX_ = pos_.physicalX();
        planY_ = pos_.physicalY();
    }
    int32_t dx = cmd.x - planX_, dy = cmd.y - planY_;
    if (dx == 0 && dy == 0) {
        if (queue_.empty()) completedTag_ = cmd.tag;
        else queue_.back().tag = cmd.tag;   // nothing to move: completes with the previous move
        return Status::Ok();
    }
    if (driver_->state() != DriverState::Enabled) {
        st = driver_->enable();
        if (!st.ok()) return st;
    }
    Block b;
    b.tx = cmd.x;
    b.ty = cmd.y;
    b.adx = std::abs(dx);
    b.ady = std::abs(dy);
    b.posX = dx > 0;
    b.posY = dy > 0;
    b.n = std::max(b.adx, b.ady);
    b.len = std::hypot(static_cast<double>(dx), static_cast<double>(dy));
    b.ux = dx / b.len;
    b.uy = dy / b.len;
    b.cruise = cmd.cruise > 0 ? std::min(cmd.cruise, k_.maxSpeed) : k_.maxSpeed;
    b.cruise = std::max(b.cruise, k_.minSpeed);
    b.vEntry = k_.minSpeed;
    b.vExit = k_.minSpeed;
    b.tag = cmd.tag;
    b.started = false;
    queue_.push_back(b);
    planX_ = cmd.x;
    planY_ = cmd.y;
    replan();
    if (state_ == MotionState::Idle) {
        state_ = MotionState::Running;
        budgetUs_ = 0;
        stats_.runs++;
        pendingLow_ = runLow_ = kNoStart;
        stats_.lastRunLowWater = -1;
    } else if (pendingLow_ != kNoStart) {   // more moves after those starts: they were not the final drain
        if (pendingLow_ == 0) stats_.nearUnderruns++;
        if (pendingLow_ < runLow_) {
            runLow_ = pendingLow_;
            stats_.lastRunLowWater = static_cast<int>(runLow_);
        }
        pendingLow_ = kNoStart;
    }
    return Status::Ok();
}

// Look-ahead over the queue: junction speeds, then a backward pass (can we
// brake in time?) and a forward pass (can we get that fast?). The entry
// speed of the block being executed is fixed.
void MotionEngine::replan() {
    const size_t n = queue_.size();
    if (n == 0) return;
    for (size_t i = 1; i < n; i++) {
        Block& a = queue_[i - 1];
        Block& b = queue_[i];
        double vj = junctionSpeed(a.ux, a.uy, b.ux, b.uy, k_);
        b.vEntry = std::min(vj, std::min(a.cruise, b.cruise));
    }
    queue_[n - 1].vExit = k_.minSpeed;
    for (size_t i = n - 1; i > 0; i--) {
        Block& b = queue_[i];
        b.vEntry = std::min(b.vEntry, std::sqrt(b.vExit * b.vExit + 2.0 * k_.decel * b.len));
        queue_[i - 1].vExit = b.vEntry;
    }
    if (!queue_[0].started) queue_[0].vEntry = k_.minSpeed;
    for (size_t i = 0; i < n; i++) {
        Block& b = queue_[i];
        b.vExit = std::min(b.vExit, std::sqrt(b.vEntry * b.vEntry + 2.0 * k_.accel * b.len));
        if (i + 1 < n) queue_[i + 1].vEntry = b.vExit;
    }
}

void MotionEngine::goIdle() {
    state_ = MotionState::Idle;
    speed_ = 0;
    budgetUs_ = 0;
    holdActive_ = false;
    if (driver_ && !holdWhenIdle_) driver_->disable();
}

void MotionEngine::finishStop() {
    queue_.clear();
    planX_ = pos_.physicalX();
    planY_ = pos_.physicalY();
    goIdle();
}

void MotionEngine::advance(uint32_t elapsedMicros) {
    std::lock_guard<std::mutex> lock(mu_);
    // A driver fault is noticed even when idle: a buffered driver (V3) may
    // fail while it is still sending the last steps of a move.
    if (driver_ && state_ != MotionState::Uninitialized && state_ != MotionState::Fault && driver_->state() == DriverState::Fault) {
        queue_.clear();
        state_ = MotionState::Fault;
        const std::string reason = driver_->faultReason();
        faultMessage_ = reason.empty() ? "The motor driver reported a fault" : "The motor driver reported a fault: " + reason;
        speed_ = 0;
        pos_.invalidate("Motor driver fault: the position is unknown");
        log_.log(LogLevel::Error, "motion", faultMessage_);
        return;
    }
    if (state_ != MotionState::Running && state_ != MotionState::Pausing && state_ != MotionState::Stopping) return;
    budgetUs_ = std::min(budgetUs_ + elapsedMicros, 100000.0);   // never burst after a stall
    for (int guard = 0; guard < 20000; guard++) {
        if (queue_.empty()) {
            if (state_ == MotionState::Pausing) {
                state_ = MotionState::Paused;
                speed_ = 0;
                budgetUs_ = 0;
            } else if (state_ == MotionState::Stopping) {
                finishStop();
            } else {
                goIdle();
            }
            return;
        }
        Block& b = queue_.front();
        if (!b.started) {
            b.started = true;
            if (queue_.size() - 1 < pendingLow_) pendingLow_ = queue_.size() - 1;   // moves queued behind this one
            stepIndex_ = 0;
            accX_ = accY_ = b.n / 2;
            driver_->setDirection(Axis::X, b.posX);
            driver_->setDirection(Axis::Y, b.posY);
        }
        Kinematics kb = k_;
        kb.maxSpeed = b.cruise;
        double v = speedAt((stepIndex_ + 0.5) / b.n * b.len, b.len, b.vEntry, b.vExit, kb);
        if (holdActive_) v = std::min(v, std::max(holdSpeed_, k_.minSpeed));
        // Never faster than the output can deliver (V3: the MCP23017 bus).
        // The limit counts step events, one per major-axis step.
        const double maxRate = driver_->maxStepRate();
        if (maxRate > 0) v = std::min(v, maxRate * b.len / b.n);
        const double intervalUs = (b.len / b.n) / v * 1e6;
        if (budgetUs_ < intervalUs) return;
        // A buffered output that has fallen behind: wait for room, keeping the
        // budget (capped above), rather than overflow its queue.
        if (driver_->stepRoom() < IStepperDriver::kMinStepRoom) return;
        budgetUs_ -= intervalUs;

        if (state_ == MotionState::Pausing || state_ == MotionState::Stopping) {
            holdSpeed_ -= k_.decel * intervalUs * 1e-6;
            if (holdSpeed_ <= k_.minSpeed) {
                // Slow enough to halt without losing steps.
                if (state_ == MotionState::Stopping) {
                    finishStop();
                } else {
                    state_ = MotionState::Paused;
                    speed_ = 0;
                    budgetUs_ = 0;
                }
                return;
            }
        } else if (holdActive_) {
            holdSpeed_ += k_.accel * intervalUs * 1e-6;
            if (holdSpeed_ >= k_.maxSpeed) holdActive_ = false;
        }

        bool sx = false, sy = false;
        accX_ += b.adx;
        if (accX_ >= b.n) { accX_ -= b.n; sx = true; }
        accY_ += b.ady;
        if (accY_ >= b.n) { accY_ -= b.n; sy = true; }
        driver_->stepTimed(sx, sy, static_cast<uint32_t>(budgetUs_));   // due budgetUs_ ago
        pos_.applySteps(sx ? (b.posX ? 1 : -1) : 0, sy ? (b.posY ? 1 : -1) : 0);
        steps_++;
        speed_ = v;
        if (++stepIndex_ >= b.n) {
            completedTag_ = b.tag;
            queue_.pop_front();
        }
    }
}

Status MotionEngine::pause() {
    std::lock_guard<std::mutex> lock(mu_);
    if (state_ == MotionState::Paused || state_ == MotionState::Pausing) return Status::Ok();
    if (state_ != MotionState::Running) return makeError(ErrorCode::InvalidState, "Nothing is moving");
    holdSpeed_ = holdActive_ ? std::min(holdSpeed_, std::max(speed_, k_.minSpeed)) : std::max(speed_, k_.minSpeed);
    holdActive_ = true;
    state_ = MotionState::Pausing;
    return Status::Ok();
}

Status MotionEngine::resume() {
    std::lock_guard<std::mutex> lock(mu_);
    if (state_ != MotionState::Paused && state_ != MotionState::Pausing) return makeError(ErrorCode::InvalidState, "Motion is not paused");
    if (state_ == MotionState::Paused) holdSpeed_ = k_.minSpeed;
    holdActive_ = true;      // ramp back up from the hold speed
    state_ = MotionState::Running;
    budgetUs_ = 0;
    return Status::Ok();
}

void MotionEngine::stop() {
    std::lock_guard<std::mutex> lock(mu_);
    if (state_ == MotionState::Paused) {
        finishStop();
    } else if (state_ == MotionState::Running || state_ == MotionState::Pausing) {
        if (!holdActive_ || state_ == MotionState::Running) holdSpeed_ = std::max(speed_, k_.minSpeed);
        holdActive_ = true;
        state_ = MotionState::Stopping;
    }
}

void MotionEngine::emergencyStop(const char* reason) {
    std::lock_guard<std::mutex> lock(mu_);
    if (state_ == MotionState::Uninitialized || state_ == MotionState::Fault) return;
    const bool fast = speed_ > k_.minSpeed * 1.5 && (state_ == MotionState::Running || state_ == MotionState::Pausing || state_ == MotionState::Stopping);
    if (driver_) driver_->stop();
    queue_.clear();
    planX_ = pos_.physicalX();
    planY_ = pos_.physicalY();
    goIdle();
    if (fast) pos_.invalidate("Emergency stop while moving: steps may have been lost");
    log_.logf(LogLevel::Warn, "motion", "Emergency stop: %s%s", reason ? reason : "", fast ? " (position invalidated)" : "");
}

void MotionEngine::raiseFault(const std::string& message) {
    std::lock_guard<std::mutex> lock(mu_);
    if (driver_) {
        driver_->stop();
        driver_->disable();
    }
    queue_.clear();
    state_ = MotionState::Fault;
    speed_ = 0;
    faultMessage_ = message;
    pos_.invalidate("Motion fault: the position is unknown");
    log_.log(LogLevel::Error, "motion", "Fault: " + message);
}

Status MotionEngine::clearFault() {
    std::lock_guard<std::mutex> lock(mu_);
    if (state_ != MotionState::Fault) return makeError(ErrorCode::InvalidState, "There is no motion fault");
    state_ = MotionState::Uninitialized;
    faultMessage_.clear();
    return Status::Ok();
}

MotionState MotionEngine::state() const {
    std::lock_guard<std::mutex> lock(mu_);
    return state_;
}

bool MotionEngine::moving() const {
    std::lock_guard<std::mutex> lock(mu_);
    return state_ == MotionState::Running || state_ == MotionState::Pausing || state_ == MotionState::Stopping;
}

double MotionEngine::speed() const {
    std::lock_guard<std::mutex> lock(mu_);
    return speed_;
}

uint32_t MotionEngine::completedTag() const {
    std::lock_guard<std::mutex> lock(mu_);
    return completedTag_;
}

uint64_t MotionEngine::stepsExecuted() const {
    std::lock_guard<std::mutex> lock(mu_);
    return steps_;
}

}  // namespace sot

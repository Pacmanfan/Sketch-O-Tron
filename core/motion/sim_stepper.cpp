#include "motion/sim_stepper.h"

namespace sot {

Status SimStepperDriver::initialize() {
    std::lock_guard<std::mutex> lock(mu_);
    state_ = DriverState::Disabled;
    if (history_.empty() && capacity_) history_.push_back({x_, y_});
    return Status::Ok();
}

Status SimStepperDriver::enable() {
    std::lock_guard<std::mutex> lock(mu_);
    if (state_ == DriverState::Uninitialized) return makeError(ErrorCode::InvalidState, "Simulated driver is not initialized");
    if (state_ == DriverState::Fault) return makeError(ErrorCode::InvalidState, "Simulated driver fault");
    state_ = DriverState::Enabled;
    return Status::Ok();
}

void SimStepperDriver::disable() {
    std::lock_guard<std::mutex> lock(mu_);
    if (state_ == DriverState::Enabled) state_ = DriverState::Disabled;
}

void SimStepperDriver::setDirection(Axis axis, bool positive) {
    std::lock_guard<std::mutex> lock(mu_);
    if (axis == Axis::X) dirX_ = positive;
    else dirY_ = positive;
}

void SimStepperDriver::step(bool stepX, bool stepY) {
    std::lock_guard<std::mutex> lock(mu_);
    if (state_ != DriverState::Enabled) {   // a disabled motor does not turn
        ignored_++;
        return;
    }
    int sx = stepX ? (dirX_ ? 1 : -1) : 0, sy = stepY ? (dirY_ ? 1 : -1) : 0;
    if (capacity_ && (sx != lastSx_ || sy != lastSy_)) {
        // The step pattern changes here: the current position is a turning point.
        if (history_.empty() || history_.back().x != x_ || history_.back().y != y_) {
            if (history_.size() >= capacity_) history_.erase(history_.begin(), history_.begin() + static_cast<long>(capacity_ / 4));
            history_.push_back({x_, y_});
        }
        lastSx_ = sx;
        lastSy_ = sy;
    }
    x_ += sx;
    y_ += sy;
    steps_++;
}

std::vector<SimStepperDriver::Vertex> SimStepperDriver::history() const {
    std::lock_guard<std::mutex> lock(mu_);
    std::vector<Vertex> h = history_;
    if (h.empty() || h.back().x != x_ || h.back().y != y_) h.push_back({x_, y_});
    return h;
}

size_t SimStepperDriver::historySince(size_t fromIndex, std::vector<Vertex>& out) const {
    std::lock_guard<std::mutex> lock(mu_);
    for (size_t i = fromIndex; i < history_.size(); i++) out.push_back(history_[i]);
    return history_.size();
}

void SimStepperDriver::clearHistory() {
    std::lock_guard<std::mutex> lock(mu_);
    history_.clear();
    if (capacity_) history_.push_back({x_, y_});
    lastSx_ = lastSy_ = 0;
}

}  // namespace sot

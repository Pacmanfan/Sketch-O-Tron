#include "motion/mcp_stepper.h"

namespace sot {

void McpStepperDriver::setProblem(DriverState s, const std::string& message) {
    {
        std::lock_guard<std::mutex> lock(mu_);
        problem_ = message;
    }
    state_.store(s);
}

std::string McpStepperDriver::problem() const {
    if (exec_.faulted()) return exec_.faultMessage();
    std::lock_guard<std::mutex> lock(mu_);
    return problem_;
}

Status McpStepperDriver::initialize() {
    if (exec_.pending() != 0) return makeError(ErrorCode::Busy, "Steps are still being sent to the motors");
    Status st = out_.initialize(cfg_.microstepX, cfg_.microstepY);
    if (!st.ok()) {
        setProblem(out_.fault() == McpFault::NotDetected ? DriverState::NotPresent : DriverState::Fault, st.message);
        return st;
    }
    exec_.clearFault();
    queuedX_ = queuedY_ = false;   // initialize() leaves DIR low
    wantX_ = wantY_ = false;
    haveLast_ = false;
    setProblem(DriverState::Disabled, "");
    return Status::Ok();
}

DriverState McpStepperDriver::state() const {
    const DriverState s = state_.load();
    if (s == DriverState::Uninitialized || s == DriverState::NotPresent) return s;
    if (exec_.faulted() || out_.fault() != McpFault::None) return DriverState::Fault;
    return s;
}

uint32_t McpStepperDriver::deadline(uint32_t dueAgoUs) {
    uint32_t t = clock_.nowUs() - dueAgoUs + cfg_.leadUs;
    if (haveLast_ && static_cast<int32_t>(t - lastDue_) < 0) t = lastDue_;   // never before an earlier event
    lastDue_ = t;
    haveLast_ = true;
    return t;
}

bool McpStepperDriver::pushOrFail(const StepEvent& e) {
    if (exec_.push(e)) return true;
    if (!exec_.faulted()) setProblem(DriverState::Fault, "The step queue to the MCP23017 overflowed: steps could not be scheduled");
    return false;
}

Status McpStepperDriver::enable() {
    const DriverState s = state();
    if (s == DriverState::NotPresent || s == DriverState::Uninitialized) return makeError(ErrorCode::Unsupported, problem().empty() ? "The MCP23017 motor output is not initialized" : problem());
    if (s == DriverState::Fault) return makeError(ErrorCode::IoError, problem());
    if (exclusive_.load()) return makeError(ErrorCode::Busy, "The motor output is being measured (mcptest)");
    // Queued behind anything pending, ahead of the first pulse of the move.
    StepEvent e;
    e.kind = StepEventKind::Enable;
    e.bits = 0x3;
    e.dueUs = haveLast_ && static_cast<int32_t>(lastDue_ - clock_.nowUs()) > 0 ? lastDue_ : clock_.nowUs();
    if (!pushOrFail(e)) return makeError(ErrorCode::IoError, problem());
    state_.store(DriverState::Enabled);
    return Status::Ok();
}

void McpStepperDriver::disable() {
    const DriverState s = state();
    if (s != DriverState::Enabled) return;
    // After the last queued pulse, so a move is never cut short.
    StepEvent e;
    e.kind = StepEventKind::Enable;
    e.bits = 0;
    e.dueUs = haveLast_ && static_cast<int32_t>(lastDue_ - clock_.nowUs()) > 0 ? lastDue_ : clock_.nowUs();
    if (pushOrFail(e)) state_.store(DriverState::Disabled);
}

void McpStepperDriver::setDirection(Axis axis, bool positive) {
    if (axis == Axis::X)
        wantX_ = positive;
    else
        wantY_ = positive;
}

void McpStepperDriver::stepTimed(bool stepX, bool stepY, uint32_t dueAgoUs) {
    if (!stepX && !stepY) return;
    if (state() != DriverState::Enabled) return;   // the engine enables before it steps
    const uint32_t previous = lastDue_;
    const bool hadPrevious = haveLast_;
    const uint32_t due = deadline(dueAgoUs);
    if (wantX_ != queuedX_ || wantY_ != queuedY_) {
        // The direction write goes a little ahead of its pulse, so the pulse is
        // not delayed by it; FIFO order keeps it after the previous pulse.
        StepEvent d;
        d.kind = StepEventKind::Direction;
        d.dueUs = due - kDirectionLeadUs;
        if (hadPrevious && static_cast<int32_t>(d.dueUs - previous) < 0) d.dueUs = previous;
        d.bits = static_cast<uint8_t>((wantX_ ? 1 : 0) | (wantY_ ? 2 : 0));
        if (!pushOrFail(d)) return;
        queuedX_ = wantX_;
        queuedY_ = wantY_;
    }
    StepEvent p;
    p.kind = StepEventKind::Pulse;
    p.dueUs = due;
    p.bits = static_cast<uint8_t>((stepX ? 1 : 0) | (stepY ? 2 : 0));
    if (pushOrFail(p)) queued_ += (stepX ? 1 : 0) + (stepY ? 1 : 0);
}

}  // namespace sot

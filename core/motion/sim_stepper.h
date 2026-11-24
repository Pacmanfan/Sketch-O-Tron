// Sketch-O-Tron — virtual two-axis stepper driver.
// Follows the IStepperDriver contract exactly, counts the steps it is given
// and records the travelled polyline (a vertex whenever the step pattern
// changes), which is what the virtual Etch A Sketch draws. It is reported as
// simulated everywhere it is shown.
#pragma once
#include <mutex>
#include <vector>

#include "hal/hal.h"

namespace sot {

class SimStepperDriver : public IStepperDriver {
public:
    struct Vertex {
        int32_t x;
        int32_t y;
    };

    // historyCapacity: most vertices retained (oldest are merged away); 0 disables history.
    explicit SimStepperDriver(size_t historyCapacity = 200000) : capacity_(historyCapacity) {}

    Status initialize() override;
    Status enable() override;
    void disable() override;
    void setDirection(Axis axis, bool positive) override;
    void step(bool stepX, bool stepY) override;
    void stop() override {}
    DriverState state() const override { return state_; }
    const char* name() const override { return "simulated"; }
    bool isSimulated() const override { return true; }

    // Simulated motor position in steps (independent of the PositionManager,
    // so tests can cross-check the two).
    int32_t x() const { return x_; }
    int32_t y() const { return y_; }
    uint64_t stepCount() const { return steps_; }
    uint64_t stepsWhileDisabled() const { return ignored_; }

    // Copies the travelled polyline (including the current position).
    std::vector<Vertex> history() const;
    // Appends vertices added since `fromIndex` (a previous size) and returns the new size.
    size_t historySince(size_t fromIndex, std::vector<Vertex>& out) const;
    void clearHistory();

    void injectFault() { state_ = DriverState::Fault; }

private:
    mutable std::mutex mu_;
    size_t capacity_;
    DriverState state_ = DriverState::Uninitialized;
    bool dirX_ = true, dirY_ = true;
    int32_t x_ = 0, y_ = 0;
    uint64_t steps_ = 0, ignored_ = 0;
    int lastSx_ = 0, lastSy_ = 0;       // last step pattern, 0 = none yet
    std::vector<Vertex> history_;       // turning points; current position is implicit
};

}  // namespace sot

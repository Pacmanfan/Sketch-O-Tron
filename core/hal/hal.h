// Sketch-O-Tron — hardware abstraction interfaces (docs/HARDWARE_ABSTRACTION.md).
//
// The portable core talks to hardware only through these interfaces. Nothing
// here names a GPIO, a driver chip or a board: the firmware and the desktop
// simulator each provide implementations. Hardware that has not been selected
// yet (motors, battery, sensors) is represented by an interface plus a
// "not present" implementation that reports itself as unavailable instead of
// inventing readings.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "common/status.h"

namespace sot {

// ---- Time -----------------------------------------------------------------
class IClock {
public:
    virtual ~IClock() = default;
    virtual uint64_t nowMs() = 0;            // monotonic milliseconds since start
    virtual int64_t unixTime() = 0;          // seconds since epoch, 0 when unknown
};

// ---- Display / touch (the LVGL UI owns drawing; these cover the panel) ------
// Microsecond clock (wraps every 71 minutes; compare with signed differences).
class IMicroClock {
public:
    virtual ~IMicroClock() = default;
    virtual uint32_t nowUs() = 0;
};

class IDisplay {
public:
    virtual ~IDisplay() = default;
    virtual int width() const = 0;
    virtual int height() const = 0;
    virtual bool supportsBacklight() const = 0;
    virtual void setBacklight(int percent) = 0;   // 0 = off
};

struct TouchPoint {
    bool pressed = false;
    int x = 0;
    int y = 0;
};

class ITouchInput {
public:
    virtual ~ITouchInput() = default;
    virtual TouchPoint read() = 0;
    virtual bool supportsCalibration() const = 0;
};

// How the two raw channels (u, v) of a resistive touch controller map to the
// screen: channel -> axis, raw value at the screen edges, direction.
// Arithmetic in core/configuration/touch_calibration.h.
struct TouchCalibration {
    bool valid = false;      // false: the platform's built-in values are used
    int xMin = 0, xMax = 4095;
    int yMin = 0, yMax = 4095;
    bool swapXY = false;     // true: v is the horizontal channel
    bool invertX = false;
    bool invertY = false;
    Status validate() const;
    bool operator==(const TouchCalibration& o) const {
        return valid == o.valid && xMin == o.xMin && xMax == o.xMax && yMin == o.yMin && yMax == o.yMax && swapXY == o.swapXY &&
               invertX == o.invertX && invertY == o.invertY;
    }
};

struct RawTouch {
    int u = 0;
    int v = 0;
};

// A touch panel that needs calibration (resistive). Platforms whose pointer
// is exact (capacitive panel, desktop mouse) do not provide one.
class ITouchCalibrator {
public:
    virtual ~ITouchCalibrator() = default;
    // Raw reading while the panel is pressed; false when it is not.
    virtual bool readRaw(RawTouch& raw) = 0;
    // Uses this calibration from now on; an invalid one restores the built-in values.
    virtual void applyCalibration(const TouchCalibration& cal) = 0;
};

// ---- Stepper motors -----------------------------------------------------------
enum class Axis : uint8_t { X = 0, Y = 1 };

enum class DriverState : uint8_t {
    NotPresent,      // no motor hardware configured for this build/profile
    Uninitialized,
    Disabled,        // initialized, outputs off
    Enabled,         // outputs energized, ready to step
    Fault,
};

inline const char* driverStateName(DriverState s) {
    switch (s) {
        case DriverState::NotPresent: return "not_present";
        case DriverState::Uninitialized: return "uninitialized";
        case DriverState::Disabled: return "disabled";
        case DriverState::Enabled: return "enabled";
        case DriverState::Fault: return "fault";
    }
    return "unknown";
}

// Two-axis stepper driver contract. The motion engine is the only caller; it
// calls step() from its own execution context (a dedicated task or timer),
// never from UI, HTTP or image-processing code.
class IStepperDriver {
public:
    virtual ~IStepperDriver() = default;
    virtual Status initialize() = 0;                 // outputs must stay off
    virtual Status enable() = 0;
    virtual void disable() = 0;
    virtual void setDirection(Axis axis, bool positive) = 0;
    // One coordinated step event: each axis moves 0 or 1 step in its current
    // direction. Both true gives a diagonal step.
    virtual void step(bool stepX, bool stepY) = 0;
    // The same step, with the time it fell due: dueAgoUs microseconds before
    // this call (MotionEngine produces the steps of each motion tick
    // together). A driver that schedules its own output (V3: the MCP23017
    // executor, ADR-000209) uses it to keep the planned spacing; the default
    // is an immediate step.
    virtual void stepTimed(bool stepX, bool stepY, uint32_t dueAgoUs) {
        (void)dueAgoUs;
        step(stepX, stepY);
    }
    // Highest step-event rate (per second) the output can deliver reliably;
    // 0 = no limit. MotionEngine never plans faster.
    virtual double maxStepRate() const { return 0; }
    // Step events a buffered driver can still take now (V3: room left in the
    // executor's queue under its backlog limit); unbuffered drivers take any
    // number. MotionEngine waits, keeping its time budget, while this is
    // below kMinStepRoom: a stalled output slows the motion down instead of
    // overflowing the queue.
    static constexpr size_t kMinStepRoom = 4;   // a direction event, a pulse, an enable, one spare
    virtual size_t stepRoom() const { return static_cast<size_t>(-1); }
    // Events accepted but not yet sent to the motors (pulses, direction,
    // enable and disable changes). A buffered driver (V3) still sends the
    // last few after the engine has finished; unbuffered drivers send each at
    // once (0). The machine is at rest only when this is 0 (SOT-POS-003: the
    // position is saved only then).
    virtual size_t outputPending() const { return 0; }
    // Why state() is Fault or NotPresent, when the driver knows; empty otherwise.
    virtual std::string faultReason() const { return ""; }
    virtual void stop() = 0;                         // cease any in-flight pulse (a buffered driver lets its short queue finish)
    virtual DriverState state() const = 0;
    virtual const char* name() const = 0;
    virtual bool isSimulated() const = 0;
};

// Used when no motor hardware is configured: every operation reports that.
class NullStepperDriver : public IStepperDriver {
public:
    Status initialize() override { return makeError(ErrorCode::Unsupported, "No motor hardware is configured"); }
    Status enable() override { return makeError(ErrorCode::Unsupported, "No motor hardware is configured"); }
    void disable() override {}
    void setDirection(Axis, bool) override {}
    void step(bool, bool) override {}
    void stop() override {}
    DriverState state() const override { return DriverState::NotPresent; }
    const char* name() const override { return "none"; }
    bool isSimulated() const override { return false; }
};

// ---- Power --------------------------------------------------------------------
struct PowerStatus {
    bool available = false;        // false: no power-monitoring hardware
    bool batteryPresent = false;
    int batteryPercent = -1;       // -1 = unknown
    bool charging = false;
    bool externalPower = false;
    bool lowBattery = false;
};

class IPowerMonitor {
public:
    virtual ~IPowerMonitor() = default;
    virtual PowerStatus read() = 0;
    virtual bool supportsSleep() const = 0;
    virtual void requestSleep() = 0;       // must be refused by the caller while drawing
    virtual void requestShutdown() = 0;
};

class NullPowerMonitor : public IPowerMonitor {
public:
    PowerStatus read() override { return PowerStatus(); }
    bool supportsSleep() const override { return false; }
    void requestSleep() override {}
    void requestShutdown() override {}
};

// ---- Optional sensors (accelerometer, limit switches: deferred) -------------
class ISensor {
public:
    virtual ~ISensor() = default;
    virtual bool present() const = 0;
    virtual const char* kind() const = 0;
};

// ---- System -------------------------------------------------------------------
struct MemoryInfo {
    bool available = false;
    uint32_t freeHeap = 0;
    uint32_t minFreeHeap = 0;
    uint32_t largestBlock = 0;
};

// Run-time figures for diagnostics (REQ-CHAT-20261205-018 step 2.1). A
// platform reports only what it measures; the rest stays empty.
struct TaskStackInfo {
    std::string name;
    uint32_t stackFreeMin = 0;   // bytes of its stack never used so far (high-water mark)
    int priority = 0;
    int core = -1;               // -1: not pinned or not known
};
struct StageHeapInfo {
    const char* stage = "";        // conversion stage (a string literal of the pipeline)
    uint32_t minFreeHeap = 0;      // lowest free heap during the stage
    uint32_t largestBlockAtEnd = 0;  // largest free block when the stage ended
};
// One allocation the heap refused (ADR-000229): what was asked, by whom, and
// what the heap had at that moment.
struct FailedAllocation {
    uint32_t seq = 0;            // 1 for the first since start
    uint32_t timeMs = 0;         // since start
    uint32_t size = 0;           // bytes asked for
    uint32_t freeHeap = 0;       // what malloc could use then
    uint32_t largestBlock = 0;   // its largest free block then; 0: not measured for this one
    std::string task;
    static constexpr int kCallers = 5;
    uint32_t callers[kCallers] = {};   // return addresses, the allocation function first, then who called it; 0: none
};
struct RuntimeDiagnostics {
    bool available = false;
    MemoryInfo internal;               // internal RAM only (the heap figures above are what malloc can use)
    uint32_t allocFailures = 0;        // failed allocations since start
    uint32_t lastFailedSize = 0;
    // Since start, by the size asked for: under 256 B, under 1 KB, under
    // 4 KB, under 16 KB, 16 KB and more.
    static constexpr int kFailedSizes = 5;
    uint32_t failedBySize[kFailedSizes] = {};
    std::vector<FailedAllocation> failed;   // the last ones, oldest first
    std::vector<TaskStackInfo> tasks;
    uint32_t processRuns = 0;          // conversions run in the background task so far
    uint32_t processStackFreeMin = 0;  // its stack never used, lowest over those runs
    std::vector<StageHeapInfo> stages;  // the last conversion's stages, in order
};

class ISystem {
public:
    virtual ~ISystem() = default;
    virtual MemoryInfo memory() = 0;
    virtual std::string hardwareProfile() = 0;    // e.g. "ESP32-2432S028R (ILI9341)", "Desktop simulator"
    virtual void restart() = 0;
    virtual RuntimeDiagnostics runtime() { return RuntimeDiagnostics(); }
};

// ---- Network link (Wi-Fi access point) --------------------------------------
struct NetworkLinkStatus {
    bool supported = false;       // false on builds without a radio
    bool active = false;
    std::string ssid;
    std::string address;          // e.g. "192.168.4.1"
    // Stations joined to the access point right now (the simulator: browsers
    // holding the status socket). 0 while it is off. The simple mode's phone
    // screen shows its Wi-Fi join code while this is 0 (SOT-UI-011).
    int clients = 0;
    // While the access point is on: whether the browser page answers at
    // `address` (the web server is listening). False while its start is
    // being tried again (SOT-NET-006): no screen shows the address then.
    // A link that is its own server leaves it true.
    bool pageReady = true;
};

class INetworkLink {
public:
    virtual ~INetworkLink() = default;
    virtual Status start(const std::string& ssid) = 0;   // open access point
    virtual void stop() = 0;
    virtual NetworkLinkStatus status() = 0;
};

// ---- Background work -----------------------------------------------------------
// Long image-processing work runs through this so it never blocks the UI or
// the motion context. The inline implementation (tests) runs synchronously.
class ITaskRunner {
public:
    virtual ~ITaskRunner() = default;
    using Fn = void (*)(void* ctx);
    virtual bool run(Fn fn, void* ctx) = 0;   // false: could not start
    virtual bool busy() const = 0;
    // Called often from inside a running job: the place to yield to other
    // tasks now and then. Nothing to do where the job has a thread of its own.
    virtual void breathe() {}
};

class InlineTaskRunner : public ITaskRunner {
public:
    bool run(Fn fn, void* ctx) override { fn(ctx); return true; }
    bool busy() const override { return false; }
};

}  // namespace sot

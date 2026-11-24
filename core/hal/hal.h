// Sketch-O-Tron — hardware abstraction interfaces (docs/HARDWARE_ABSTRACTION.md).
//
// The portable core talks to hardware only through these interfaces. Nothing
// here names a GPIO, a driver chip or a board: the firmware and the desktop
// simulator each provide implementations. Hardware that has not been selected
// yet (motors, battery, sensors) is represented by an interface plus a
// "not present" implementation that reports itself as unavailable instead of
// inventing readings.
#pragma once
#include <cstdint>
#include <string>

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
    virtual void stop() = 0;                         // cease any in-flight pulse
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

class ISystem {
public:
    virtual ~ISystem() = default;
    virtual MemoryInfo memory() = 0;
    virtual std::string hardwareProfile() = 0;    // e.g. "ESP32-2432S028R (ILI9341)", "Desktop simulator"
    virtual void restart() = 0;
};

// ---- Network link (Wi-Fi access point) --------------------------------------
struct NetworkLinkStatus {
    bool supported = false;       // false on builds without a radio
    bool active = false;
    std::string ssid;
    std::string address;          // e.g. "192.168.4.1"
    int clients = 0;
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
};

class InlineTaskRunner : public ITaskRunner {
public:
    bool run(Fn fn, void* ctx) override { fn(ctx); return true; }
    bool busy() const override { return false; }
};

}  // namespace sot

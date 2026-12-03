// Sketch-O-Tron — MCP23017 register model (V3, ADR-000209).
//
// A behavioural model of the expander and of the V3 board's resistors, for
// the tests, the simulator's bus report and the device's "model" timing
// mode. It is not the chip.
//   * Registers, BANK = 0 addressing, the power-on values, and the address
//     pointer: it increments after each data byte and wraps at 0x16, unless
//     IOCON.SEQOP is set (byte mode). Byte mode with BANK = 0 toggles it
//     between the A and B register of a pair (DS20001952C, section 3.2.1), so
//     [OLATA, a, b, c] writes OLATA, OLATB, OLATA. A write to GPIO goes to OLAT.
//   * Pins: an output drives its OLAT bit. An input (IODIR = 1) sits at the
//     level the board's resistors give it: ENABLE_X/Y pulled up (drivers
//     off), STEP and DIR pulled down, the spare pins (GPA6, GPA7, GPB0-GPB3,
//     not connected) low (hardware/electrical/v3/).
//   * Time: each transaction lasts the I2cTimingModel's duration. Each port-A
//     pin change is stamped at the end of the data byte that made it. A
//     VirtualMicroClock is advanced by the duration, or a hook is called
//     with it (the device busy-waits it in model mode).
//   * Faults: absent chip (address NACK), stuck bus (timeout), a failure
//     after N transactions, and a power-on reset at any moment.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "hal/hal.h"
#include "hal/mcp23017.h"

namespace sot {

class VirtualMicroClock : public IMicroClock {
public:
    uint32_t nowUs() override { return static_cast<uint32_t>(t_); }
    uint64_t now64() const { return t_; }
    void advance(uint64_t us) { t_ += us; }
    void set(uint64_t us) { t_ = us; }

private:
    uint64_t t_ = 0;
};

class McpRegisterModel : public II2cBus {
public:
    struct PinChange {
        uint64_t timeUs;
        uint8_t pinsA;
        uint8_t pinsB;
    };
    using TimeHook = void (*)(void* ctx, uint32_t us);

    explicit McpRegisterModel(uint8_t address = mcp::kAddress, I2cTimingModel timing = I2cTimingModel{});

    bool write(uint8_t address, const uint8_t* bytes, size_t count) override;
    bool readRegister(uint8_t address, uint8_t reg, uint8_t* out, size_t count) override;
    std::string lastError() const override { return lastError_; }

    // ---- time
    void setClock(VirtualMicroClock* clock) { clock_ = clock; }
    void setTimeHook(TimeHook hook, void* ctx) { hook_ = hook; hookCtx_ = ctx; }
    const I2cTimingModel& timing() const { return timing_; }

    // ---- faults
    void setPresent(bool present) { present_ = present; }
    void setStuck(bool stuck) { stuck_ = stuck; }
    // The (n+1)-th transaction from now and every later one fail (data NACK); -1 = never.
    void failAfter(int64_t n) { failAfter_ = n; }
    // Behave as if IOCON.SEQOP had no effect (auto-increment always): proves initialize()'s byte-mode check.
    void setIgnoreSeqop(bool on) { ignoreSeqop_ = on; }
    // Behave as the V3 design first assumed, wrongly: in byte mode the pointer stays on one register
    // (REQ-CHAT-20261202-004). Proves the same check refuses that chip too.
    void setFixedPointer(bool on) { fixedPointer_ = on; }
    void powerOnReset();

    // ---- inspection
    uint8_t reg(uint8_t r) const { return regs_[r % mcp::kRegisterCount]; }
    uint8_t pinsA() const;
    uint8_t pinsB() const;
    uint64_t transactions() const { return transactions_; }
    uint64_t busUs() const { return busUs_; }
    void record(bool on, size_t maxChanges = 200000) { recording_ = on; maxChanges_ = maxChanges; }
    const std::vector<PinChange>& changes() const { return changes_; }
    void clearChanges() { changes_.clear(); }

private:
    bool begin(uint8_t address, uint32_t durationUs);
    void spend(uint32_t us);
    void stampPins(uint64_t at);
    uint8_t nextPointer(uint8_t p) const;

    uint8_t address_;
    I2cTimingModel timing_;
    uint8_t regs_[mcp::kRegisterCount] = {};
    uint8_t pointer_ = 0;
    bool present_ = true, stuck_ = false, ignoreSeqop_ = false, fixedPointer_ = false;
    int64_t failAfter_ = -1;
    std::string lastError_;
    VirtualMicroClock* clock_ = nullptr;
    TimeHook hook_ = nullptr;
    void* hookCtx_ = nullptr;
    uint64_t localTime_ = 0;           // used when no clock is attached
    uint64_t transactions_ = 0;
    uint64_t busUs_ = 0;
    bool recording_ = false;
    size_t maxChanges_ = 0;
    std::vector<PinChange> changes_;
    uint8_t lastA_ = 0xFF, lastB_ = 0xFF;
};

}  // namespace sot

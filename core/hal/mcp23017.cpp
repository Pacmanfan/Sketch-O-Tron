#include "hal/mcp23017.h"

#include <cstdio>

namespace sot {

using namespace v3pins;

const char* mcpFaultName(McpFault f) {
    switch (f) {
        case McpFault::None: return "none";
        case McpFault::NotDetected: return "not_detected";
        case McpFault::InitFailed: return "init_failed";
        case McpFault::ByteModeFailed: return "byte_mode_failed";
        case McpFault::WriteFailed: return "write_failed";
        case McpFault::VerifyFailed: return "verify_failed";
        case McpFault::ResetDetected: return "reset_detected";
    }
    return "unknown";
}

bool McpMotionOutput::writeBytesLocked(const uint8_t* bytes, size_t n) {
    transactions_++;
    return bus_.write(address_, bytes, n);
}

bool McpMotionOutput::writeRegLocked(uint8_t reg, uint8_t value) {
    const uint8_t buf[2] = {reg, value};
    return writeBytesLocked(buf, 2);
}

bool McpMotionOutput::readRegLocked(uint8_t reg, uint8_t& value) {
    transactions_++;
    return bus_.readRegister(address_, reg, &value, 1);
}

bool McpMotionOutput::readRegsLocked(uint8_t reg, uint8_t* values, size_t n) {
    transactions_++;
    return bus_.readRegister(address_, reg, values, n);
}

void McpMotionOutput::failLocked(McpFault f, const std::string& message) {
    ready_ = false;
    fault_ = f;
    faultMessage_ = message;
}

Status McpMotionOutput::initialize() {
    std::lock_guard<std::mutex> lock(mu_);
    ready_ = false;
    fault_ = McpFault::None;
    faultMessage_.clear();
    char addr[8];
    snprintf(addr, sizeof addr, "0x%02X", address_);
    auto bail = [&](McpFault f, const std::string& what) {
        failLocked(f, what);
        return makeError(f == McpFault::NotDetected ? ErrorCode::NotFound : ErrorCode::IoError, what);
    };

    // 1. Probe: the chip must answer a register read.
    uint8_t v = 0;
    if (!readRegLocked(mcp::IOCON, v)) return bail(McpFault::NotDetected, std::string("MCP23017 not found at ") + addr + " (" + bus_.lastError() + ")");
    // 2. Byte mode, deliberately (no address auto-increment).
    if (!writeRegLocked(mcp::IOCON, mcp::kIoconValue)) return bail(McpFault::InitFailed, "MCP23017: writing IOCON failed (" + bus_.lastError() + ")");
    // 3. Safe output latches while the pins are still inputs: both drivers
    //    off (ENABLE high), STEP and DIR low, the spare outputs and AUX_OUTPUT low.
    //    The step size is wired at the drivers (half step), not written here.
    olatA_ = ENABLE_X | ENABLE_Y;
    olatB_ = 0;
    if (!writeRegLocked(mcp::OLATA, olatA_) || !writeRegLocked(mcp::OLATB, olatB_))
        return bail(McpFault::InitFailed, "MCP23017: writing the output latches failed (" + bus_.lastError() + ")");
    // 4. Check the address pointer on the chip. A step write relies on it: in
    //    byte mode with BANK = 0 it toggles between OLATA and OLATB
    //    (DS20001952C, 3.2.1), so a step is [OLATA, rise, OLATB, fall].
    //    a) Read only, nothing changes: three bytes from OLATA must be OLATA,
    //       OLATB, OLATA. An incrementing pointer gives IODIRA third (0xFF, or
    //       0x00 after a CYD restart; never the latch's ENABLE bits); a pointer
    //       that stays put gives OLATA twice (OLATB holds 0x00 here).
    uint8_t seq[3] = {};
    if (!readRegsLocked(mcp::OLATA, seq, 3)) return bail(McpFault::InitFailed, "MCP23017: reading the latches failed (" + bus_.lastError() + ")");
    if (seq[0] != olatA_ || seq[1] != olatB_ || seq[2] != olatA_) {
        char msg[200];
        snprintf(msg, sizeof msg,
                 "MCP23017: the address pointer does not toggle between OLATA and OLATB (read 0x%02X 0x%02X 0x%02X, expected 0x%02X 0x%02X 0x%02X); "
                 "step pulses would be unsafe",
                 seq[0], seq[1], seq[2], olatA_, olatB_, olatA_);
        return bail(McpFault::ByteModeFailed, msg);
    }
    //    b) The step write's own shape (see pulse()), with DIR_X instead of a STEP
    //       bit (nothing steps or enables): both latches must read back unchanged.
    const uint8_t probe[4] = {mcp::GPIOA, static_cast<uint8_t>(olatA_ | DIR_X), olatB_, olatA_};
    if (!writeBytesLocked(probe, 4)) return bail(McpFault::InitFailed, "MCP23017: byte-mode check failed (" + bus_.lastError() + ")");
    uint8_t ra = 0, rb = 0;
    if (!readRegLocked(mcp::OLATA, ra) || !readRegLocked(mcp::OLATB, rb))
        return bail(McpFault::InitFailed, "MCP23017: reading the latches back failed (" + bus_.lastError() + ")");
    if (ra != olatA_ || rb != olatB_)
        return bail(McpFault::ByteModeFailed, "MCP23017: byte mode did not hold (OLATA/OLATB read back wrong); step pulses would be unsafe");
    // 5. No polarity inversion, no interrupts, no internal pull-ups (no input is fitted in V3).
    const uint8_t zeroRegs[] = {mcp::IPOLA, mcp::IPOLB, mcp::GPINTENA, mcp::GPINTENB, mcp::GPPUA, mcp::GPPUB};
    for (uint8_t r : zeroRegs)
        if (!writeRegLocked(r, 0)) return bail(McpFault::InitFailed, "MCP23017: configuration write failed (" + bus_.lastError() + ")");
    // 6. Only now the pins become outputs; they drive the latched (safe) values.
    if (!writeRegLocked(mcp::IODIRA, kIodirA) || !writeRegLocked(mcp::IODIRB, kIodirB))
        return bail(McpFault::InitFailed, "MCP23017: writing IODIR failed (" + bus_.lastError() + ")");
    // 7. Read everything back.
    const struct {
        uint8_t reg, want;
    } expect[] = {{mcp::IOCON, mcp::kIoconValue}, {mcp::IODIRA, kIodirA}, {mcp::IODIRB, kIodirB}, {mcp::OLATA, olatA_}, {mcp::OLATB, olatB_}};
    for (const auto& e : expect) {
        uint8_t got = 0;
        if (!readRegLocked(e.reg, got)) return bail(McpFault::InitFailed, "MCP23017: read-back failed (" + bus_.lastError() + ")");
        if (got != e.want) {
            char msg[96];
            snprintf(msg, sizeof msg, "MCP23017: register 0x%02X reads 0x%02X, expected 0x%02X", e.reg, got, e.want);
            return bail(McpFault::VerifyFailed, msg);
        }
    }
    ready_ = true;
    return Status::Ok();
}

bool McpMotionOutput::isReady() const {
    std::lock_guard<std::mutex> lock(mu_);
    return ready_;
}

bool McpMotionOutput::setDirections(bool xPositive, bool yPositive) {
    std::lock_guard<std::mutex> lock(mu_);
    if (!ready_) return false;
    const uint8_t next = static_cast<uint8_t>((olatA_ & ~(DIR_X | DIR_Y | STEP_X | STEP_Y)) | (xPositive ? DIR_X : 0) | (yPositive ? DIR_Y : 0));
    if (next == olatA_) return true;   // unchanged: no bus traffic
    if (!writeRegLocked(mcp::OLATA, next)) {
        failLocked(McpFault::WriteFailed, "MCP23017: direction write failed (" + bus_.lastError() + ")");
        return false;
    }
    olatA_ = next;
    return true;
}

bool McpMotionOutput::pulse(bool x, bool y) {
    std::lock_guard<std::mutex> lock(mu_);
    if (!ready_) return false;
    const uint8_t steps = static_cast<uint8_t>((x ? STEP_X : 0) | (y ? STEP_Y : 0));
    if (!steps) return true;
    const uint8_t base = static_cast<uint8_t>(olatA_ & ~(STEP_X | STEP_Y));
    // Rise, OLATB unchanged, fall, starting at GPIOA (a GPIO write goes to the output latch). Byte mode
    // with BANK = 0 toggles the pointer GPIOA -> GPIOB -> GPIOA: OLATA, OLATB, OLATA. A chip that lost
    // its configuration (a reset puts it back in sequential mode) runs GPIOA -> GPIOB -> OLATA: the same
    // latches, and never IODIR, so its pins stay inputs and the resistors keep the drivers off until the
    // executor's check finds the reset. Starting at OLATA would roll over into IODIRA there.
    const uint8_t buf[4] = {mcp::GPIOA, static_cast<uint8_t>(base | steps), olatB_, base};
    if (!writeBytesLocked(buf, 4)) {
        failLocked(McpFault::WriteFailed, "MCP23017: step write failed (" + bus_.lastError() + ")");
        return false;
    }
    olatA_ = base;
    return true;
}

bool McpMotionOutput::setStepOutputs(bool xHigh, bool yHigh) {
    std::lock_guard<std::mutex> lock(mu_);
    if (!ready_) return false;
    const uint8_t next = static_cast<uint8_t>((olatA_ & ~(STEP_X | STEP_Y)) | (xHigh ? STEP_X : 0) | (yHigh ? STEP_Y : 0));
    if (!writeRegLocked(mcp::OLATA, next)) {
        failLocked(McpFault::WriteFailed, "MCP23017: step write failed (" + bus_.lastError() + ")");
        return false;
    }
    olatA_ = next;
    return true;
}

bool McpMotionOutput::setDriverEnabled(bool xEnabled, bool yEnabled) {
    std::lock_guard<std::mutex> lock(mu_);
    if (!ready_) return false;
    // ENABLE is active low: a set bit switches the driver's outputs off.
    const uint8_t next = static_cast<uint8_t>((olatA_ & ~(ENABLE_X | ENABLE_Y | STEP_X | STEP_Y)) | (xEnabled ? 0 : ENABLE_X) | (yEnabled ? 0 : ENABLE_Y));
    if (next == olatA_) return true;
    if (!writeRegLocked(mcp::OLATA, next)) {
        failLocked(McpFault::WriteFailed, "MCP23017: enable write failed (" + bus_.lastError() + ")");
        return false;
    }
    olatA_ = next;
    return true;
}

void McpMotionOutput::emergencyDisable() {
    std::lock_guard<std::mutex> lock(mu_);
    olatA_ = static_cast<uint8_t>((olatA_ | ENABLE_X | ENABLE_Y) & ~(STEP_X | STEP_Y));
    writeRegLocked(mcp::OLATA, olatA_);   // best effort: the bus may be the problem
}

bool McpMotionOutput::verify() {
    std::lock_guard<std::mutex> lock(mu_);
    if (!ready_) return false;
    uint8_t iodirA = 0, iodirB = 0, iocon = 0, a = 0, b = 0;
    if (!readRegLocked(mcp::IODIRA, iodirA) || !readRegLocked(mcp::IODIRB, iodirB) || !readRegLocked(mcp::IOCON, iocon) ||
        !readRegLocked(mcp::OLATA, a) || !readRegLocked(mcp::OLATB, b)) {
        failLocked(McpFault::VerifyFailed, "MCP23017: read-back failed (" + bus_.lastError() + ")");
        return false;
    }
    if (iodirA == mcp::kPorIodir && iodirB == mcp::kPorIodir) {
        failLocked(McpFault::ResetDetected, "MCP23017 was reset (pins back to inputs): the drivers are off and the position is unknown");
        return false;
    }
    if (iodirA != kIodirA || iodirB != kIodirB || iocon != mcp::kIoconValue || a != olatA_ || b != olatB_) {
        failLocked(McpFault::VerifyFailed, "MCP23017: registers differ from what was written");
        return false;
    }
    return true;
}

bool McpMotionOutput::checkAlive() {
    std::lock_guard<std::mutex> lock(mu_);
    if (!ready_) return false;
    uint8_t iodirA = 0;
    if (!readRegLocked(mcp::IODIRA, iodirA)) {
        failLocked(McpFault::VerifyFailed, "MCP23017: read-back failed (" + bus_.lastError() + ")");
        return false;
    }
    if (iodirA != kIodirA) {
        failLocked(iodirA == mcp::kPorIodir ? McpFault::ResetDetected : McpFault::VerifyFailed,
                   iodirA == mcp::kPorIodir ? "MCP23017 was reset (pins back to inputs): the drivers are off and the position is unknown"
                                            : "MCP23017: IODIRA differs from what was written");
        return false;
    }
    return true;
}

bool McpMotionOutput::setAuxOutput(bool on) {
    std::lock_guard<std::mutex> lock(mu_);
    if (!ready_) return false;
    const uint8_t next = static_cast<uint8_t>((olatB_ & ~kPeripheralB) | (on ? AUX_OUTPUT : 0));
    if (next == olatB_) return true;
    if (!writeRegLocked(mcp::OLATB, next)) {
        failLocked(McpFault::WriteFailed, "MCP23017: aux write failed (" + bus_.lastError() + ")");
        return false;
    }
    olatB_ = next;
    return true;
}

bool McpMotionOutput::readInputs(uint8_t& portB) {
    std::lock_guard<std::mutex> lock(mu_);
    if (!ready_) return false;
    uint8_t v = 0;
    if (!readRegLocked(mcp::GPIOB, v)) return false;   // a failed input read is reported, not a motion fault
    portB = v;
    return true;
}

uint8_t McpMotionOutput::shadowA() const {
    std::lock_guard<std::mutex> lock(mu_);
    return olatA_;
}
uint8_t McpMotionOutput::shadowB() const {
    std::lock_guard<std::mutex> lock(mu_);
    return olatB_;
}
bool McpMotionOutput::directionX() const {
    std::lock_guard<std::mutex> lock(mu_);
    return olatA_ & DIR_X;
}
bool McpMotionOutput::directionY() const {
    std::lock_guard<std::mutex> lock(mu_);
    return olatA_ & DIR_Y;
}
McpFault McpMotionOutput::fault() const {
    std::lock_guard<std::mutex> lock(mu_);
    return fault_;
}
std::string McpMotionOutput::faultMessage() const {
    std::lock_guard<std::mutex> lock(mu_);
    return faultMessage_;
}
uint64_t McpMotionOutput::transactions() const {
    std::lock_guard<std::mutex> lock(mu_);
    return transactions_;
}

}  // namespace sot

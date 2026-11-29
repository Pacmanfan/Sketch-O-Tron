#include "hal/mcp23017.h"

#include <cstdio>

namespace sot {

using namespace v3pins;

bool microstepFromInt(int value, Microstep& out) {
    switch (value) {
        case 1: out = Microstep::Full; return true;
        case 2: out = Microstep::Half; return true;
        case 4: out = Microstep::Quarter; return true;
        case 8: out = Microstep::Eighth; return true;
        case 16: out = Microstep::Sixteenth; return true;
        default: return false;
    }
}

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

void McpMotionOutput::msBits(Axis axis, Microstep m, uint8_t& a, uint8_t& b, uint8_t& maskA, uint8_t& maskB) {
    // A4988 table 1: MS1 MS2 MS3 = LLL full, HLL half, LHL quarter, HHL eighth, HHH sixteenth.
    bool m1 = false, m2 = false, m3 = false;
    switch (m) {
        case Microstep::Full: break;
        case Microstep::Half: m1 = true; break;
        case Microstep::Quarter: m2 = true; break;
        case Microstep::Eighth: m1 = m2 = true; break;
        case Microstep::Sixteenth: m1 = m2 = m3 = true; break;
    }
    a = b = maskA = maskB = 0;
    if (axis == Axis::X) {
        maskA = MS1_X | MS2_X;
        maskB = MS3_X;
        a = (m1 ? MS1_X : 0) | (m2 ? MS2_X : 0);
        b = m3 ? MS3_X : 0;
    } else {
        maskB = MS1_Y | MS2_Y | MS3_Y;
        b = (m1 ? MS1_Y : 0) | (m2 ? MS2_Y : 0) | (m3 ? MS3_Y : 0);
    }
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

void McpMotionOutput::failLocked(McpFault f, const std::string& message) {
    ready_ = false;
    fault_ = f;
    faultMessage_ = message;
}

Status McpMotionOutput::initialize(Microstep x, Microstep y) {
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
    //    off (ENABLE high), STEP and DIR low, the step sizes, AUX_OUTPUT low.
    uint8_t ax, bx, max, mbx, ay, by, may, mby;
    msBits(Axis::X, x, ax, bx, max, mbx);
    msBits(Axis::Y, y, ay, by, may, mby);
    olatA_ = ENABLE_X | ENABLE_Y | ax | ay;
    olatB_ = bx | by;
    if (!writeRegLocked(mcp::OLATA, olatA_) || !writeRegLocked(mcp::OLATB, olatB_))
        return bail(McpFault::InitFailed, "MCP23017: writing the output latches failed (" + bus_.lastError() + ")");
    // 4. Check byte mode on the chip: two data bytes to OLATA in one
    //    transaction (DIR_X toggled, so nothing that steps or enables). With
    //    auto-increment the second byte would land in OLATB.
    const uint8_t probe[3] = {mcp::OLATA, static_cast<uint8_t>(olatA_ | DIR_X), olatA_};
    if (!writeBytesLocked(probe, 3)) return bail(McpFault::InitFailed, "MCP23017: byte-mode check failed (" + bus_.lastError() + ")");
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
    const uint8_t buf[3] = {mcp::OLATA, static_cast<uint8_t>(base | steps), base};   // rise, then fall: byte mode
    if (!writeBytesLocked(buf, 3)) {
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

bool McpMotionOutput::setMicrostepping(Axis axis, Microstep m) {
    std::lock_guard<std::mutex> lock(mu_);
    if (!ready_) return false;
    uint8_t a, b, ma, mb;
    msBits(axis, m, a, b, ma, mb);
    const uint8_t nextA = static_cast<uint8_t>((olatA_ & ~ma) | a);
    const uint8_t nextB = static_cast<uint8_t>((olatB_ & ~mb) | b);
    if (nextA != olatA_) {
        if (!writeRegLocked(mcp::OLATA, nextA)) {
            failLocked(McpFault::WriteFailed, "MCP23017: step-size write failed (" + bus_.lastError() + ")");
            return false;
        }
        olatA_ = nextA;
    }
    if (nextB != olatB_) {
        if (!writeRegLocked(mcp::OLATB, nextB)) {
            failLocked(McpFault::WriteFailed, "MCP23017: step-size write failed (" + bus_.lastError() + ")");
            return false;
        }
        olatB_ = nextB;
    }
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

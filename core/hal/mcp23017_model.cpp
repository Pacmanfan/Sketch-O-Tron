#include "hal/mcp23017_model.h"

namespace sot {

using namespace v3pins;

namespace {
// Levels the V3 board's resistors give a pin that the expander does not drive.
constexpr uint8_t kRestingA = ENABLE_X | ENABLE_Y;   // pull-ups; STEP, DIR pulled down; MS low (A4988 pull-downs)
constexpr uint8_t kRestingB = 0;                       // MS low; inputs not fitted; AUX_OUTPUT unloaded
}  // namespace

McpRegisterModel::McpRegisterModel(uint8_t address, I2cTimingModel timing) : address_(address), timing_(timing) {
    powerOnReset();
    lastA_ = pinsA();
    lastB_ = pinsB();
}

void McpRegisterModel::powerOnReset() {
    for (auto& r : regs_) r = 0;
    regs_[mcp::IODIRA] = mcp::kPorIodir;
    regs_[mcp::IODIRB] = mcp::kPorIodir;
    pointer_ = 0;
    const uint64_t now = clock_ ? clock_->now64() : localTime_;
    stampPins(now);
}

uint8_t McpRegisterModel::pinsA() const {
    const uint8_t dir = regs_[mcp::IODIRA];
    return static_cast<uint8_t>((regs_[mcp::OLATA] & ~dir) | (kRestingA & dir));
}

uint8_t McpRegisterModel::pinsB() const {
    const uint8_t dir = regs_[mcp::IODIRB];
    return static_cast<uint8_t>((regs_[mcp::OLATB] & ~dir) | (kRestingB & dir));
}

void McpRegisterModel::stampPins(uint64_t at) {
    const uint8_t a = pinsA(), b = pinsB();
    if (a == lastA_ && b == lastB_) return;
    lastA_ = a;
    lastB_ = b;
    if (recording_ && changes_.size() < maxChanges_) changes_.push_back(PinChange{at, a, b});
}

// The address pointer after one data byte: sequential mode increments and wraps; byte mode with BANK = 0
// toggles between the A/B pair, the A register being the even address (DS20001952C, 3.2.1 and table 3-5).
uint8_t McpRegisterModel::nextPointer(uint8_t p) const {
    if (ignoreSeqop_ || !(regs_[mcp::IOCON] & mcp::IOCON_SEQOP)) return static_cast<uint8_t>((p + 1) % mcp::kRegisterCount);
    if (fixedPointer_) return p;
    return static_cast<uint8_t>(p ^ 1);
}

void McpRegisterModel::spend(uint32_t us) {
    busUs_ += us;
    if (clock_)
        clock_->advance(us);
    else
        localTime_ += us;
    if (hook_) hook_(hookCtx_, us);
}

bool McpRegisterModel::begin(uint8_t address, uint32_t durationUs) {
    transactions_++;
    if (stuck_) {
        spend(durationUs);
        lastError_ = "bus timeout (SDA held low)";
        return false;
    }
    if (!present_ || address != address_) {
        spend(timing_.writeUs(1));
        lastError_ = "no acknowledge from the address";
        return false;
    }
    if (failAfter_ == 0) {
        spend(durationUs);
        lastError_ = "no acknowledge from the data";
        return false;
    }
    if (failAfter_ > 0) failAfter_--;
    return true;
}

bool McpRegisterModel::write(uint8_t address, const uint8_t* bytes, size_t count) {
    const uint32_t duration = timing_.writeUs(count + 1);
    const uint64_t t0 = (clock_ ? clock_->now64() : localTime_) + timing_.overheadUs;
    if (!begin(address, duration)) return false;
    if (count == 0) {
        spend(duration);
        return true;
    }
    pointer_ = static_cast<uint8_t>(bytes[0] % mcp::kRegisterCount);
    for (size_t i = 1; i < count; i++) {
        uint8_t r = pointer_;
        if (r == mcp::GPIOA) r = mcp::OLATA;      // a GPIO write modifies the output latch
        if (r == mcp::GPIOB) r = mcp::OLATB;
        if (r == mcp::INTFA || r == mcp::INTFB || r == mcp::INTCAPA || r == mcp::INTCAPB) {
            // read-only: ignored
        } else if (r == mcp::IOCON || r == 0x0B) {
            regs_[mcp::IOCON] = bytes[i];
        } else {
            regs_[r] = bytes[i];
        }
        // End of wire byte k = i + 2 (the address is byte 1, the register byte 2), after START.
        const uint64_t at = t0 + I2cTimingModel::ceilDiv((1 + 9 * (i + 2)) * 1000000ull, timing_.sclHz);
        stampPins(at);
        pointer_ = nextPointer(pointer_);
    }
    spend(duration);
    return true;
}

bool McpRegisterModel::readRegister(uint8_t address, uint8_t reg, uint8_t* out, size_t count) {
    if (!begin(address, timing_.readUs(count))) return false;
    pointer_ = static_cast<uint8_t>(reg % mcp::kRegisterCount);
    for (size_t i = 0; i < count; i++) {
        uint8_t v = regs_[pointer_];
        if (pointer_ == mcp::GPIOA) v = pinsA();
        if (pointer_ == mcp::GPIOB) v = pinsB();
        out[i] = v;
        pointer_ = nextPointer(pointer_);
    }
    spend(timing_.readUs(count));
    return true;
}

}  // namespace sot

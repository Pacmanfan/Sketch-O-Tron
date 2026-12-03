// Sketch-O-Tron — MCP23017 motion output (V3, ADR-000209, SOT-MOT-001..006).
//
// In V3 both A4988 drivers take STEP, DIR and ENABLE from an MCP23017 on the
// CYD's I2C bus (hardware/electrical/v3/). Their MS1-MS3 are wired at the
// drivers for half step (MS1 to +3.3 V, MS2 and MS3 to GND; REQ-CHAT-20261129-005,
// ADR-000210): the firmware does not set the step size. This file holds:
//   * the register map (IOCON.BANK = 0) and the IOCON value the firmware
//     uses, checked against the Microchip datasheet DS20001952;
//   * the V3 pin allocation, the one definition the firmware uses; the V3
//     wiring check (hardware/electrical/v3/wiring.py) reads the
//     `v3pins` lines below and fails when the schematic disagrees;
//   * II2cBus, the transport the platform supplies (Wire on the device, a
//     register model in the tests and the simulator);
//   * McpMotionOutput, the register-level output with shadow latches.
//
// Register strategy (hardware/electrical/v3/README.md section 5):
//   * IOCON = SEQOP (0x20): byte mode with BANK = 0. The address pointer does
//     not increment; it toggles between the A and B register of a pair
//     (DS20001952C, section 3.2.1): after OLATA comes OLATB, then OLATA again.
//     Nothing relies on auto-increment. (The V3 design first assumed the
//     pointer stays put; the real chip refused that at initialize(),
//     REQ-CHAT-20261202-004.)
//   * OLATA/OLATB are the authoritative outputs, written from shadow copies;
//     there is no read-modify-write of GPIO.
//   * All four motion signals are on port A, so one OLATA byte changes both
//     STEP outputs. A step pulse is ONE transaction:
//     [address, GPIOA, rise, OLATB value, fall]. A GPIO write goes to the
//     output latch, so the pointer's GPIOA -> GPIOB -> GPIOA writes OLATA,
//     OLATB (rewritten with its shadow, unchanged), OLATA. A chip reset back
//     to sequential mode runs GPIOA -> GPIOB -> OLATA instead: the same
//     latches, never IODIR. The high time is two bytes on the bus (18 SCL
//     periods: 45 us at 400 kHz, 180 us at 100 kHz), so no later write can
//     cut a pulse short.
//   * initialize() writes the safe latches (drivers off, STEP and DIR low)
//     BEFORE the pins become outputs. It checks the pointer on the chip itself
//     (a read, then a step-shaped write with the drivers off) and reads every
//     configured register back.
#pragma once
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>

#include "common/status.h"
#include "hal/hal.h"

namespace sot {

namespace mcp {
// Register addresses with IOCON.BANK = 0 (datasheet, table 3-1). The
// firmware never sets BANK, so these hold after any reset.
constexpr uint8_t IODIRA = 0x00, IODIRB = 0x01, IPOLA = 0x02, IPOLB = 0x03;
constexpr uint8_t GPINTENA = 0x04, GPINTENB = 0x05, DEFVALA = 0x06, DEFVALB = 0x07;
constexpr uint8_t INTCONA = 0x08, INTCONB = 0x09, IOCON = 0x0A;   // IOCON is also at 0x0B
constexpr uint8_t GPPUA = 0x0C, GPPUB = 0x0D, INTFA = 0x0E, INTFB = 0x0F;
constexpr uint8_t INTCAPA = 0x10, INTCAPB = 0x11, GPIOA = 0x12, GPIOB = 0x13, OLATA = 0x14, OLATB = 0x15;
constexpr uint8_t kRegisterCount = 0x16;
// IOCON bits.
constexpr uint8_t IOCON_BANK = 0x80, IOCON_MIRROR = 0x40, IOCON_SEQOP = 0x20, IOCON_DISSLW = 0x10;
constexpr uint8_t IOCON_HAEN = 0x08, IOCON_ODR = 0x04, IOCON_INTPOL = 0x02;
// What the firmware writes: BANK 0, MIRROR 0, SEQOP 1 (byte mode: the pointer toggles A/B), DISSLW 0
// (SDA slew control on), HAEN 0 (only on the MCP23S17), ODR 0, INTPOL 0.
constexpr uint8_t kIoconValue = IOCON_SEQOP;
// Power-on values (datasheet): IODIR = 0xFF (inputs), every other register 0.
constexpr uint8_t kPorIodir = 0xFF;
constexpr uint8_t kAddress = 0x20;   // 0100 A2 A1 A0 with A0 = A1 = A2 = GND
}  // namespace mcp

// V3 pin allocation (hardware/electrical/v3/, owner's allocation kept).
// Format is read by hardware/electrical/v3/wiring.py: name = 1u << bit; // GPxN
namespace v3pins {
// Port A: every bit is motion-owned; one OLATA write changes both STEPs.
constexpr uint8_t STEP_X = 1u << 0;    // GPA0
constexpr uint8_t STEP_Y = 1u << 1;    // GPA1
constexpr uint8_t DIR_X = 1u << 2;     // GPA2
constexpr uint8_t DIR_Y = 1u << 3;     // GPA3
constexpr uint8_t ENABLE_X = 1u << 4;  // GPA4
constexpr uint8_t ENABLE_Y = 1u << 5;  // GPA5
constexpr uint8_t SPARE_A6 = 1u << 6;  // GPA6
constexpr uint8_t SPARE_A7 = 1u << 7;  // GPA7
// Port B.
constexpr uint8_t SPARE_B0 = 1u << 0;  // GPB0
constexpr uint8_t SPARE_B1 = 1u << 1;  // GPB1
constexpr uint8_t SPARE_B2 = 1u << 2;  // GPB2
constexpr uint8_t SPARE_B3 = 1u << 3;  // GPB3
constexpr uint8_t X_LIMIT = 1u << 4;   // GPB4
constexpr uint8_t Y_LIMIT = 1u << 5;   // GPB5
constexpr uint8_t AUX_INPUT = 1u << 6; // GPB6
constexpr uint8_t AUX_OUTPUT = 1u << 7;// GPB7
// End of the pin table read by the wiring check.
// GPA6, GPA7 and GPB0-GPB3 drove MS1-MS3 until REQ-CHAT-20261129-005; they are spare outputs now, held low and not
// connected (GPA7 is an output-only pin). The motion writes on port A keep GPA6/GPA7 low.
constexpr uint8_t kSpareA = SPARE_A6 | SPARE_A7;
constexpr uint8_t kSpareB = SPARE_B0 | SPARE_B1 | SPARE_B2 | SPARE_B3;
constexpr uint8_t kInputsB = X_LIMIT | Y_LIMIT | AUX_INPUT;      // GPB4-GPB6 inputs (not fitted in V3)
constexpr uint8_t kIodirA = 0x00;                                // all port A pins outputs
constexpr uint8_t kIodirB = kInputsB;                            // GPB0-GPB3 and GPB7 outputs (GPB7 is output-only)
constexpr uint8_t kMotionA = 0xFF;                               // motion-owned bits of port A
constexpr uint8_t kMotionB = 0x00;                               // port B has no motion-owned bit (the step size is wired)
constexpr uint8_t kPeripheralB = AUX_OUTPUT;                     // the only output a non-motion caller may set
}  // namespace v3pins

// I2C transaction time modeled from the bus clock: 9 SCL periods per byte
// (8 data bits + ACK) plus START and STOP, and a per-transaction software
// overhead. A MODEL for planning and for the simulator, not a measurement.
struct I2cTimingModel {
    uint32_t sclHz = 400000;
    uint32_t overheadUs = 30;
    static uint32_t ceilDiv(uint64_t a, uint64_t b) { return static_cast<uint32_t>((a + b - 1) / b); }
    // A write of `bytes` bytes including the address byte.
    uint32_t writeUs(size_t bytes) const { return ceilDiv((bytes * 9 + 2) * 1000000ull, sclHz) + overheadUs; }
    // A register read of `data` bytes: address+W, register, repeated START, address+R, data.
    uint32_t readUs(size_t data) const { return ceilDiv(((3 + data) * 9 + 3) * 1000000ull, sclHz) + overheadUs; }
    uint32_t pulseUs() const { return writeUs(5); }              // address, GPIOA, rise, OLATB value, fall
    uint32_t pulseHighUs() const { return ceilDiv(18 * 1000000ull, sclHz); }  // two data bytes (OLATB, fall)
    uint32_t directionUs() const { return writeUs(3); }          // address, OLATA, value
    double maxPulsesPerSecond() const { return 1e6 / pulseUs(); }
};

// A4988 step size, wired at both drivers: MS1 high, MS2 and MS3 low = half step (datasheet table 1). The machine
// profile's steps per unit count these half steps (REQ-CHAT-20261129-005).
constexpr int kStepDivision = 2;

// One I2C master, as the platform provides it. Each call is one complete
// transaction. False on a NACK, a timeout or a bus error; lastError() says which.
class II2cBus {
public:
    virtual ~II2cBus() = default;
    // START, address+W, bytes..., STOP.
    virtual bool write(uint8_t address, const uint8_t* bytes, size_t count) = 0;
    // START, address+W, reg, repeated START, address+R, count bytes, STOP.
    virtual bool readRegister(uint8_t address, uint8_t reg, uint8_t* out, size_t count) = 0;
    virtual std::string lastError() const { return ""; }
};

enum class McpFault : uint8_t { None, NotDetected, InitFailed, ByteModeFailed, WriteFailed, VerifyFailed, ResetDetected };
const char* mcpFaultName(McpFault f);

class McpMotionOutput {
public:
    explicit McpMotionOutput(II2cBus& bus, uint8_t address = mcp::kAddress) : bus_(bus), address_(address) {}

    // ---- initialization and configuration
    // Probes the chip and writes IOCON. Then writes OLATA/OLATB with both
    // drivers off (ENABLE high), STEP, DIR and the spare outputs low, then
    // checks the A/B pointer toggle with a read and a step-shaped DIR-only
    // write. Only then does it make the pins
    // outputs (IODIR), and it reads every configured register back. Any
    // failure leaves the chip's pins as inputs, where the board's resistors
    // hold the drivers off.
    Status initialize();
    bool isReady() const;

    // ---- motion-critical (the motion executor; serialized by the output's lock)
    // Writes OLATA only when a DIR bit changes; STEP bits are low in that write.
    bool setDirections(bool xPositive, bool yPositive);
    // One transaction, both edges, from GPIOA: OLATA <- shadow | steps, OLATB <- its shadow, OLATA <- shadow.
    bool pulse(bool x, bool y);
    // A single OLATA write with the STEP bits as given (instrumentation).
    bool setStepOutputs(bool xHigh, bool yHigh);
    bool setDriverEnabled(bool xEnabled, bool yEnabled);
    // Best effort: ENABLE high and STEP low on port A, whatever the state.
    void emergencyDisable();
    // Reads IOCON, IODIRA/B and OLATA/B and compares them with what was
    // written. A chip that was reset (power dip, RESET pin) reads IODIR =
    // 0xFF: that is ResetDetected. Any other difference is VerifyFailed.
    bool verify();
    // One register read (IODIRA): the cheap check the executor fits between
    // edges during motion. 0xFF there means the chip was reset.
    bool checkAlive();

    // ---- low-speed peripheral (never touches a motion-owned bit)
    bool setAuxOutput(bool on);
    bool readInputs(uint8_t& portB);

    // ---- state
    uint8_t shadowA() const;
    uint8_t shadowB() const;
    bool directionX() const;
    bool directionY() const;
    McpFault fault() const;
    std::string faultMessage() const;
    uint64_t transactions() const;
    uint8_t address() const { return address_; }
    // The bus is shared with low-speed callers through this lock; the
    // executor holds it only for the duration of one transaction.
    std::mutex& lock() { return mu_; }

private:
    bool writeRegLocked(uint8_t reg, uint8_t value);
    bool writeBytesLocked(const uint8_t* bytes, size_t n);
    bool readRegLocked(uint8_t reg, uint8_t& value);
    bool readRegsLocked(uint8_t reg, uint8_t* values, size_t n);
    void failLocked(McpFault f, const std::string& message);

    II2cBus& bus_;
    uint8_t address_;
    mutable std::mutex mu_;
    uint8_t olatA_ = v3pins::ENABLE_X | v3pins::ENABLE_Y;   // drivers off
    uint8_t olatB_ = 0;
    bool ready_ = false;
    McpFault fault_ = McpFault::None;
    std::string faultMessage_;
    uint64_t transactions_ = 0;
};

}  // namespace sot

// V3 motion output (ADR-000209, SOT-MOT-001..006): the MCP23017 output
// (core/hal/mcp23017.*) and the step executor (core/motion/step_executor.*)
// against the register model (core/hal/mcp23017_model.*), with modeled bus
// time. These are firmware-simulation results, not hardware measurements.
#include "hal/mcp23017.h"
#include "hal/mcp23017_model.h"
#include "motion/step_executor.h"
#include "test.h"

using namespace sot;
using namespace sot::v3pins;

namespace {
struct Bench {
    VirtualMicroClock clock;
    McpRegisterModel model;
    McpMotionOutput out{model};
    StepExecutor exec{out, clock};
    Bench() {
        model.setClock(&clock);
        model.record(true);
    }
    Status init() { return out.initialize(); }
    // Runs the executor until `untilUs`, jumping the clock to each deadline.
    void runUntil(uint64_t untilUs) {
        for (int guard = 0; guard < 1000000; guard++) {
            exec.service();
            uint32_t dl = 0;
            if (!exec.nextDeadline(dl)) break;
            const uint64_t d = dl;   // tests stay well below the 32-bit wrap
            if (d > untilUs) break;
            if (d > clock.now64()) clock.set(d);
        }
        if (clock.now64() < untilUs) clock.set(untilUs);
        exec.service();
    }
    // Starts a fresh pin timeline from the pins' present state.
    uint8_t base = 0;
    void mark() {
        model.clearChanges();
        base = model.pinsA();
    }
    std::vector<uint64_t> risingTimes(uint8_t bit) const {
        std::vector<uint64_t> t;
        uint8_t prev = base;
        for (const auto& c : model.changes()) {
            if (!(prev & bit) && (c.pinsA & bit)) t.push_back(c.timeUs);
            prev = c.pinsA;
        }
        return t;
    }
    int rising(uint8_t bit) const { return static_cast<int>(risingTimes(bit).size()); }
    // A deadline `us` after now (the initialization itself takes ~2 ms of modeled bus time).
    uint32_t in(uint32_t us) const { return static_cast<uint32_t>(clock.now64()) + us; }
};

StepEvent pulseAt(uint32_t due, bool x, bool y) {
    StepEvent e;
    e.dueUs = due;
    e.kind = StepEventKind::Pulse;
    e.bits = static_cast<uint8_t>((x ? 1 : 0) | (y ? 2 : 0));
    return e;
}
StepEvent dirAt(uint32_t due, bool x, bool y) {
    StepEvent e = pulseAt(due, x, y);
    e.kind = StepEventKind::Direction;
    return e;
}
}  // namespace

// ---- the allocation and the register map -------------------------------------

TEST(mcp_v3_allocation_keeps_all_motion_signals_on_port_a) {
    // Owner's allocation (docs/ELECTRICAL_V3_SPEC.md section 3), kept.
    CHECK_EQ(STEP_X, 0x01);
    CHECK_EQ(STEP_Y, 0x02);
    CHECK_EQ(DIR_X, 0x04);
    CHECK_EQ(DIR_Y, 0x08);
    CHECK_EQ(ENABLE_X, 0x10);
    CHECK_EQ(ENABLE_Y, 0x20);
    CHECK_EQ(kMotionA, 0xFF);
    CHECK_EQ(kInputsB, 0x70);                 // GPB4-GPB6 inputs
    CHECK(!(kIodirB & AUX_OUTPUT));           // GPB7 is an output (output-only pin)
    CHECK(!(kIodirB & 0x80) && !(kIodirA & 0x80));   // GPA7/GPB7 never inputs (datasheet rev D)
    CHECK(!(kPeripheralB & kMotionB));
    CHECK_EQ(kMotionB, 0);                    // the step size is wired at the drivers (REQ-CHAT-20261129-005)
    CHECK_EQ(kSpareA, 0xC0);                  // GPA6, GPA7: former MS1_X, MS2_X
    CHECK_EQ(kSpareB, 0x0F);                  // GPB0-GPB3: former MS3_X, MS1-MS3_Y
    CHECK_EQ(kStepDivision, 2);               // half step
    CHECK_EQ(mcp::OLATA, 0x14);               // BANK = 0 addresses (datasheet table 3-1)
    CHECK_EQ(mcp::IOCON, 0x0A);
    CHECK_EQ(mcp::kIoconValue, 0x20);         // SEQOP: byte mode; with BANK 0 the pointer toggles A/B
}

// DS20001952C 3.2.1: byte mode with BANK = 0 toggles the pointer between the
// A/B pair; sequential mode increments and rolls over to 0x00.
TEST(mcp_model_pointer_toggles_in_byte_mode_and_increments_otherwise) {
    McpRegisterModel m;
    const uint8_t seq[4] = {mcp::OLATA, 0x11, 0x22, 0x33};   // sequential (power-on): OLATA, OLATB, IODIRA
    REQUIRE(m.write(mcp::kAddress, seq, 4));
    CHECK_EQ(m.reg(mcp::OLATA), 0x11);
    CHECK_EQ(m.reg(mcp::OLATB), 0x22);
    CHECK_EQ(m.reg(mcp::IODIRA), 0x33);
    const uint8_t iocon[2] = {mcp::IOCON, mcp::kIoconValue};
    REQUIRE(m.write(mcp::kAddress, iocon, 2));
    const uint8_t toggle[4] = {mcp::OLATA, 0x44, 0x55, 0x66};  // byte mode: OLATA, OLATB, OLATA
    REQUIRE(m.write(mcp::kAddress, toggle, 4));
    CHECK_EQ(m.reg(mcp::OLATA), 0x66);
    CHECK_EQ(m.reg(mcp::OLATB), 0x55);
    CHECK_EQ(m.reg(mcp::IODIRA), 0x33);
    uint8_t r[3] = {};
    REQUIRE(m.readRegister(mcp::kAddress, mcp::OLATB, r, 3));  // starting at the B register works too
    CHECK_EQ(r[0], 0x55);
    CHECK_EQ(r[1], 0x66);
    CHECK_EQ(r[2], 0x55);
}

TEST(mcp_timing_model_matches_the_bus_arithmetic) {
    I2cTimingModel m;
    m.overheadUs = 0;
    CHECK_EQ(m.writeUs(3), 73u);              // 3 bytes: 27 clocks + START/STOP = 29 x 2.5 us
    CHECK_EQ(m.pulseUs(), 118u);              // address, OLATA, rise, OLATB, fall: 47 clocks (117.5 us)
    CHECK_EQ(m.pulseHighUs(), 45u);           // two data bytes (OLATB, fall)
    m.sclHz = 100000;                         // the owner's board while V3 is brought up (cyd-i2c100)
    CHECK_EQ(m.pulseUs(), 470u);
    CHECK_EQ(m.pulseHighUs(), 180u);
}

// ---- initialization and safe states ---------------------------------------

TEST(mcp_init_configures_registers_and_reads_them_back) {
    Bench b;
    REQUIRE_OK(b.init());
    CHECK(b.out.isReady());
    CHECK_EQ(b.model.reg(mcp::IOCON), mcp::kIoconValue);
    CHECK_EQ(b.model.reg(mcp::IODIRA), 0x00);
    CHECK_EQ(b.model.reg(mcp::IODIRB), 0x70);
    CHECK_EQ(b.model.reg(mcp::GPPUB), 0x00);
    // Drivers off; STEP, DIR, the spare outputs and AUX_OUTPUT low. No step size is written: it is wired.
    CHECK_EQ(b.model.reg(mcp::OLATA), ENABLE_X | ENABLE_Y);
    CHECK_EQ(b.model.reg(mcp::OLATB), 0x00);
    CHECK_EQ(b.out.shadowA(), b.model.reg(mcp::OLATA));
    CHECK_EQ(b.out.shadowB(), b.model.reg(mcp::OLATB));
}

TEST(mcp_init_writes_safe_latches_before_any_pin_becomes_an_output) {
    Bench b;
    REQUIRE_OK(b.init());
    // Through the whole start-up, the driver inputs never saw ENABLE low,
    // STEP high or DIR high (resistors while inputs, safe latches after).
    for (const auto& c : b.model.changes()) {
        CHECK((c.pinsA & ENABLE_X) && (c.pinsA & ENABLE_Y));
        CHECK(!(c.pinsA & (STEP_X | STEP_Y | DIR_X | DIR_Y)));
    }
    CHECK_EQ(b.rising(STEP_X), 0);
}

TEST(mcp_init_reports_a_missing_chip_and_a_stuck_bus) {
    Bench b;
    b.model.setPresent(false);
    Status st = b.init();
    CHECK_CODE(st, ErrorCode::NotFound);
    CHECK(b.out.fault() == McpFault::NotDetected);
    CHECK(!b.out.isReady());
    Bench s;
    s.model.setStuck(true);
    CHECK(!s.init().ok());
    CHECK(s.out.faultMessage().find("timeout") != std::string::npos);
    CHECK(!s.out.pulse(true, true));          // nothing moves once not ready
}

TEST(mcp_init_refuses_a_chip_without_byte_mode) {
    Bench b;
    b.model.setIgnoreSeqop(true);             // the pointer increments: a step's fall byte would land in IODIRA
    CHECK(!b.init().ok());
    CHECK(b.out.fault() == McpFault::ByteModeFailed);
    CHECK_EQ(b.model.reg(mcp::IODIRA), mcp::kPorIodir);   // pins never became outputs
    CHECK_EQ(b.model.reg(mcp::OLATB), 0x00);              // refused by the read, before any multi-byte write
}

TEST(mcp_init_refuses_a_chip_whose_pointer_stays_put) {
    Bench b;
    b.model.setFixedPointer(true);            // the V3 design's first assumption; the real chip toggles
    CHECK(!b.init().ok());
    CHECK(b.out.fault() == McpFault::ByteModeFailed);
    CHECK(b.out.faultMessage().find("toggle") != std::string::npos);
    CHECK_EQ(b.model.reg(mcp::IODIRA), mcp::kPorIodir);
}

TEST(mcp_init_works_again_after_a_cyd_restart) {
    Bench b;
    REQUIRE_OK(b.init());
    REQUIRE(b.out.setDirections(true, true));
    McpMotionOutput again{b.model};           // the CYD restarts; the expander keeps its registers
    REQUIRE_OK(again.initialize());
    CHECK_EQ(b.model.reg(mcp::OLATA), ENABLE_X | ENABLE_Y);
    CHECK_EQ(b.model.reg(mcp::OLATB), 0x00);
}

// ---- motion-critical writes ---------------------------------------------------

TEST(mcp_pulse_is_one_transaction_and_moves_both_steps_together) {
    Bench b;
    REQUIRE_OK(b.init());
    REQUIRE(b.out.setDriverEnabled(true, true));
    const uint64_t before = b.model.transactions();
    b.mark();
    REQUIRE(b.out.pulse(true, true));
    CHECK_EQ(b.model.transactions() - before, 1ull);
    const auto& ch = b.model.changes();
    REQUIRE(ch.size() == 2u);                 // rise and fall, both axes at once
    CHECK_EQ(ch[0].pinsA & (STEP_X | STEP_Y), STEP_X | STEP_Y);
    CHECK_EQ(ch[1].pinsA & (STEP_X | STEP_Y), 0);
    CHECK(ch[1].timeUs - ch[0].timeUs >= 1);  // A4988: STEP high >= 1 us; modeled 45 us (two bytes)
    CHECK_EQ(ch[1].timeUs - ch[0].timeUs, 45ull);
    CHECK_EQ(b.out.shadowA(), b.model.reg(mcp::OLATA));
}

// A power dip resets the chip to sequential mode with its pins as inputs. The
// steps already queued must not make any pin an output again (the resistors
// hold the drivers off until the executor's check finds the reset).
TEST(mcp_pulse_after_a_chip_reset_never_makes_a_pin_an_output) {
    Bench b;
    REQUIRE_OK(b.init());
    REQUIRE(b.out.setDriverEnabled(true, true));
    REQUIRE(b.out.setDirections(true, false));
    b.model.powerOnReset();
    REQUIRE(b.out.pulse(true, true));
    REQUIRE(b.out.pulse(true, false));
    CHECK_EQ(b.model.reg(mcp::IODIRA), mcp::kPorIodir);
    CHECK_EQ(b.model.reg(mcp::IODIRB), mcp::kPorIodir);
    CHECK_EQ(b.model.reg(mcp::IPOLA), 0x00);
    CHECK(b.model.pinsA() & ENABLE_X);        // drivers off through the pull-ups
    CHECK(b.model.pinsA() & ENABLE_Y);
    CHECK(!b.out.checkAlive());
    CHECK(b.out.fault() == McpFault::ResetDetected);
}

TEST(mcp_pulse_rewrites_olatb_unchanged) {
    Bench b;
    REQUIRE_OK(b.init());
    REQUIRE(b.out.setAuxOutput(true));
    REQUIRE(b.out.setDriverEnabled(true, true));
    b.mark();
    REQUIRE(b.out.pulse(true, false));
    CHECK_EQ(b.model.reg(mcp::OLATB), AUX_OUTPUT);
    CHECK_EQ(b.out.shadowB(), AUX_OUTPUT);
    for (const auto& c : b.model.changes()) CHECK_EQ(c.pinsB, AUX_OUTPUT);   // port B never moved
    CHECK_EQ(b.model.reg(mcp::OLATA) & STEP_X, 0);
}

TEST(mcp_single_axis_pulse_leaves_the_other_outputs_alone) {
    Bench b;
    REQUIRE_OK(b.init());
    REQUIRE(b.out.setDriverEnabled(true, true));
    REQUIRE(b.out.setDirections(true, false));
    const uint8_t before = b.model.reg(mcp::OLATA);
    b.mark();
    REQUIRE(b.out.pulse(false, true));
    REQUIRE(b.model.changes().size() == 2u);
    CHECK_EQ(b.model.changes()[0].pinsA, before | STEP_Y);
    CHECK_EQ(b.model.reg(mcp::OLATA), before);
}

TEST(mcp_direction_is_written_only_when_it_changes) {
    Bench b;
    REQUIRE_OK(b.init());
    const uint64_t t0 = b.model.transactions();
    REQUIRE(b.out.setDirections(true, true));
    REQUIRE(b.out.setDirections(true, true));
    REQUIRE(b.out.setDirections(true, true));
    CHECK_EQ(b.model.transactions() - t0, 1ull);
    CHECK(b.out.directionX() && b.out.directionY());
    CHECK_EQ(b.model.reg(mcp::OLATA) & (DIR_X | DIR_Y), DIR_X | DIR_Y);
}

TEST(mcp_enable_is_active_low_and_emergency_disable_works_unready) {
    Bench b;
    REQUIRE_OK(b.init());
    REQUIRE(b.out.setDriverEnabled(true, false));
    CHECK(!(b.model.pinsA() & ENABLE_X));
    CHECK(b.model.pinsA() & ENABLE_Y);
    b.out.emergencyDisable();
    CHECK((b.model.pinsA() & (ENABLE_X | ENABLE_Y)) == (ENABLE_X | ENABLE_Y));
}

TEST(mcp_spare_pins_stay_low_outputs_through_motion) {
    // GPA6, GPA7 and GPB0-GPB3 drove MS1-MS3 until the step size was wired at the drivers (REQ-CHAT-20261129-005):
    // they are outputs held low, never driven, whatever the motion writes do.
    Bench b;
    REQUIRE_OK(b.init());
    CHECK_EQ(b.model.reg(mcp::IODIRA) & kSpareA, 0);
    CHECK_EQ(b.model.reg(mcp::IODIRB) & kSpareB, 0);
    REQUIRE(b.out.setDriverEnabled(true, true));
    for (int i = 0; i < 8; i++) {
        REQUIRE(b.out.setDirections(i % 2 == 0, i % 3 == 0));
        REQUIRE(b.out.pulse(true, i % 2 == 1));
        CHECK_EQ(b.model.reg(mcp::OLATA) & kSpareA, 0);
        CHECK_EQ(b.model.reg(mcp::OLATB) & kSpareB, 0);
        CHECK_EQ(b.model.pinsA() & kSpareA, 0);
    }
    REQUIRE(b.out.setAuxOutput(true));
    CHECK_EQ(b.model.reg(mcp::OLATB) & kSpareB, 0);
}

// ---- ownership: peripheral calls never touch motion bits ----------------------

TEST(mcp_peripheral_operations_never_change_motion_owned_bits) {
    Bench b;
    REQUIRE_OK(b.init());
    REQUIRE(b.out.setDriverEnabled(true, true));
    REQUIRE(b.out.setDirections(true, false));
    const uint8_t a = b.model.reg(mcp::OLATA);
    const uint8_t motionB = b.model.reg(mcp::OLATB) & kMotionB;
    for (int i = 0; i < 20; i++) {
        REQUIRE(b.out.setAuxOutput(i % 2 == 0));
        uint8_t in = 0;
        REQUIRE(b.out.readInputs(in));
        CHECK_EQ(b.model.reg(mcp::OLATA), a);
        CHECK_EQ(b.model.reg(mcp::OLATB) & kMotionB, motionB);
    }
    CHECK_EQ(b.model.reg(mcp::OLATB) & AUX_OUTPUT, 0);   // last call: off
}

// ---- faults ----------------------------------------------------------------------

TEST(mcp_failed_write_is_a_fault_and_stops_output) {
    Bench b;
    REQUIRE_OK(b.init());
    b.model.failAfter(0);
    CHECK(!b.out.pulse(true, false));
    CHECK(b.out.fault() == McpFault::WriteFailed);
    CHECK(!b.out.isReady());
    b.model.failAfter(-1);
    CHECK(!b.out.pulse(true, false));         // stays stopped until initialized again
    REQUIRE_OK(b.init());
    CHECK(b.out.pulse(true, false));
}

TEST(mcp_verify_detects_a_chip_reset_and_the_drivers_fall_off) {
    Bench b;
    REQUIRE_OK(b.init());
    REQUIRE(b.out.setDriverEnabled(true, true));
    CHECK(b.out.verify());
    b.model.powerOnReset();                   // power dip or RESET pin
    CHECK((b.model.pinsA() & (ENABLE_X | ENABLE_Y)) == (ENABLE_X | ENABLE_Y));   // resistors: drivers off
    CHECK(!b.out.verify());
    CHECK(b.out.fault() == McpFault::ResetDetected);
}

// ---- the executor ------------------------------------------------------------------

TEST(executor_keeps_the_planned_spacing_on_an_absolute_timeline) {
    Bench b;
    REQUIRE_OK(b.init());
    REQUIRE(b.out.setDriverEnabled(true, true));
    b.mark();
    const uint32_t t0 = b.in(10000);
    for (int i = 0; i < 50; i++) REQUIRE(b.exec.push(pulseAt(t0 + 2000u * i, true, false)));
    b.runUntil(t0 + 200000);
    const auto t = b.risingTimes(STEP_X);
    REQUIRE(t.size() == 50u);
    // Every edge sits at the same offset after its deadline: no drift.
    const uint64_t offset = t[0] - t0;
    for (size_t i = 0; i < t.size(); i++) CHECK_EQ(t[i] - (t0 + 2000ull * i), offset);
    CHECK_EQ(b.exec.stats().stepsX, 50ull);
    CHECK_EQ(b.exec.stats().lateMaxUs, 0u);
}

TEST(executor_late_start_shifts_the_timeline_instead_of_bursting) {
    Bench b;
    REQUIRE_OK(b.init());
    REQUIRE(b.out.setDriverEnabled(true, true));
    b.mark();
    const uint32_t t0 = b.in(1000);
    for (int i = 0; i < 40; i++) REQUIRE(b.exec.push(pulseAt(t0 + 1000u * i, true, false)));
    b.clock.set(t0 + 8000);                   // the task was held off for 8 ms
    b.runUntil(t0 + 200000);
    const auto t = b.risingTimes(STEP_X);
    REQUIRE(t.size() == 40u);
    for (size_t i = 1; i < t.size(); i++) CHECK(t[i] - t[i - 1] >= 900);   // never more than ~10 % fast
    CHECK(b.exec.stats().lagMaxUs >= 7000u);
    CHECK_EQ(b.exec.stats().lostSteps, 0ull);
}

TEST(executor_merges_simultaneous_edges_into_one_write) {
    Bench b;
    REQUIRE_OK(b.init());
    REQUIRE(b.out.setDriverEnabled(true, true));
    const uint64_t tx0 = b.model.transactions();
    b.mark();
    const uint32_t t0 = b.in(5000);
    REQUIRE(b.exec.push(pulseAt(t0, true, false)));
    REQUIRE(b.exec.push(pulseAt(t0 + 5, false, true)));     // within the merge window
    REQUIRE(b.exec.push(pulseAt(t0 + 4000, true, true)));   // a diagonal step is already one event
    b.runUntil(t0 + 20000);
    const auto s = b.exec.stats();
    CHECK_EQ(s.pulses, 2ull);
    CHECK_EQ(s.merged, 1ull);
    CHECK_EQ(s.stepsX, 2ull);
    CHECK_EQ(s.stepsY, 2ull);
    CHECK_EQ(b.model.transactions() - tx0, 2ull + s.verifies * 5 + s.aliveChecks);
    CHECK_EQ(b.rising(STEP_X), 2);
    CHECK_EQ(b.rising(STEP_Y), 2);
}

TEST(executor_direction_changes_between_pulses_with_setup_and_hold) {
    Bench b;
    REQUIRE_OK(b.init());
    REQUIRE(b.out.setDriverEnabled(true, true));
    b.mark();
    const uint32_t t0 = b.in(1000);
    REQUIRE(b.exec.push(dirAt(t0, true, true)));
    REQUIRE(b.exec.push(pulseAt(t0, true, true)));
    REQUIRE(b.exec.push(pulseAt(t0 + 1000, true, true)));
    REQUIRE(b.exec.push(dirAt(t0 + 2000, false, true)));    // X reverses
    REQUIRE(b.exec.push(pulseAt(t0 + 2000, true, true)));
    b.runUntil(t0 + 10000);
    // Walk the timeline: a DIR change never happens while a STEP is high, and
    // comes >= 200 ns after the last rising edge and before the next one.
    uint8_t prev = b.base;
    uint64_t lastRise = 0, lastDir = 0;
    int dirChanges = 0;
    for (const auto& c : b.model.changes()) {
        const uint8_t changed = prev ^ c.pinsA;
        if (changed & (DIR_X | DIR_Y)) {
            CHECK(!(c.pinsA & (STEP_X | STEP_Y)));
            CHECK(lastRise == 0 || c.timeUs >= lastRise + 1);   // DIR hold >= 200 ns
            lastDir = c.timeUs;
            dirChanges++;
        }
        if ((c.pinsA & STEP_X) && !(prev & STEP_X)) {
            CHECK(lastDir == 0 || c.timeUs >= lastDir + 1);     // DIR setup >= 200 ns
            lastRise = c.timeUs;
        }
        prev = c.pinsA;
    }
    CHECK_EQ(dirChanges, 2);                  // set once, reversed once; no redundant writes
    CHECK_EQ(b.exec.stats().directionWrites, 2ull);
}

TEST(executor_output_failure_discards_and_counts_lost_steps) {
    Bench b;
    REQUIRE_OK(b.init());
    REQUIRE(b.out.setDriverEnabled(true, true));
    const uint32_t t0 = b.in(1000);
    for (int i = 0; i < 10; i++) REQUIRE(b.exec.push(pulseAt(t0 + 1000u * i, true, i % 2 == 0)));
    b.runUntil(t0 + 2500);                    // 3 pulses done
    CHECK_EQ(b.exec.stats().pulses, 3ull);
    b.model.failAfter(0);
    b.runUntil(t0 + 20000);
    CHECK(b.exec.faulted());
    // The failed write and the 6 pending: 7 events, X on each, Y on every other.
    CHECK_EQ(b.exec.stats().lostSteps, 7ull + 3ull);
    CHECK(!b.exec.push(pulseAt(30000, true, false)));    // nothing more is accepted
    CHECK(!b.exec.faultMessage().empty());
}

TEST(executor_detects_a_chip_reset_while_idle) {
    Bench b;
    REQUIRE_OK(b.init());
    REQUIRE(b.out.setDriverEnabled(true, true));
    b.runUntil(b.clock.now64() + 1000);       // first verify passes
    CHECK(!b.exec.faulted());
    b.model.powerOnReset();
    b.runUntil(b.clock.now64() + 2000000);    // next periodic read-back
    CHECK(b.exec.faulted());
    CHECK(b.out.fault() == McpFault::ResetDetected);
}

TEST(executor_reports_a_full_queue) {
    Bench b;
    REQUIRE_OK(b.init());
    size_t accepted = 0;
    for (size_t i = 0; i < StepExecutor::kCapacity + 5; i++)
        if (b.exec.push(pulseAt(1000000 + static_cast<uint32_t>(i), true, false))) accepted++;
    CHECK_EQ(accepted, StepExecutor::kCapacity);
    CHECK_EQ(b.exec.stats().overflows, 5ull);
}

TEST(executor_repays_lag_even_when_events_arrive_one_at_a_time) {
    // Slow motion: each event is queued only shortly before it is due, so the
    // next one is never waiting in the queue when the current one runs.
    Bench b;
    REQUIRE_OK(b.init());
    REQUIRE(b.out.setDriverEnabled(true, true));
    b.mark();
    uint32_t due = b.in(1000);
    b.clock.set(due + 3000);                  // the first event runs 3 ms late
    REQUIRE(b.exec.push(pulseAt(due, true, false)));
    b.runUntil(b.clock.now64() + 1);
    for (int i = 1; i <= 20; i++) {
        due += 10000;
        REQUIRE(b.exec.push(pulseAt(due, true, false)));
        b.runUntil(due + 4000);
    }
    const auto t = b.risingTimes(STEP_X);
    REQUIRE(t.size() == 21u);
    for (size_t i = 1; i < t.size(); i++) CHECK(t[i] - t[i - 1] >= 9000);   // repaid at most 10 % per interval
    CHECK(t.back() - due < 150);              // back on the planned timeline (plus the write's own bytes)
    CHECK_EQ(b.exec.stats().lagUs, 0u);
}

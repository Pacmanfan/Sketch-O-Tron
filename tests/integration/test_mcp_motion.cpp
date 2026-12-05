// V3 (ADR-000209, SOT-MOT-001..006): the unchanged MotionEngine and
// Application driving the A4988s through the MCP23017 backend
// (core/motion/mcp_stepper.*). The register model (core/hal/mcp23017_model.*)
// stands in for the chip, with modeled bus time on a virtual clock. The pin
// timeline it records is what the drivers' inputs would see. These are
// simulation results, not hardware measurements.
#include "fixtures.h"
#include "hal/mcp23017_model.h"
#include "motion/mcp_stepper.h"
#include "motion/motion_engine.h"
#include "test.h"

using namespace sot;
using namespace sot::v3pins;
using namespace sot_test;

namespace {

// The device's two contexts on one virtual clock: the 1 ms motion tick
// (MotionEngine::advance) and the execution task (StepExecutor::service at
// each deadline until the next tick).
struct Backend {
    VirtualMicroClock clock;
    McpRegisterModel model;
    McpMotionOutput out{model};
    StepExecutor exec{out, clock};
    McpStepperDriver drv{out, exec, clock};
    uint64_t tickUs = 0;
    uint8_t base = 0;
    explicit Backend(double maxRate = 1000) {
        model.setClock(&clock);
        model.record(true, 2000000);
        McpStepperDriver::Config c;
        c.maxStepRate = maxRate;
        drv.configure(c);
    }
    void mark() {
        model.clearChanges();
        base = model.pinsA();
    }
    // Runs the execution task from the current tick to the next one.
    void executeUntilNextTick() {
        const uint64_t next = tickUs + 1000;
        for (int guard = 0; guard < 100000; guard++) {
            exec.service();
            uint32_t dl = 0;
            if (!exec.nextDeadline(dl) || dl > next) break;
            if (dl > clock.now64()) clock.set(dl);
        }
        tickUs = next;
        if (clock.now64() < tickUs) clock.set(tickUs);
    }
    // Net steps and edge counts from the pin timeline (DIR high = positive).
    struct Walk {
        long x = 0, y = 0;
        long edgesX = 0, edgesY = 0;
        uint64_t firstRise = 0, lastFall = 0, enableLow = 0, enableHighAfter = 0;
    };
    Walk walk() const {
        Walk w;
        uint8_t prev = base;
        for (const auto& c : model.changes()) {
            const uint8_t a = c.pinsA;
            if (!(prev & STEP_X) && (a & STEP_X)) {
                w.x += (a & DIR_X) ? 1 : -1;
                w.edgesX++;
            }
            if (!(prev & STEP_Y) && (a & STEP_Y)) {
                w.y += (a & DIR_Y) ? 1 : -1;
                w.edgesY++;
            }
            if (!w.firstRise && !(prev & (STEP_X | STEP_Y)) && (a & (STEP_X | STEP_Y))) w.firstRise = c.timeUs;
            if ((prev & (STEP_X | STEP_Y)) && !(a & (STEP_X | STEP_Y))) w.lastFall = c.timeUs;
            if (!w.enableLow && (prev & ENABLE_X) && !(a & ENABLE_X)) w.enableLow = c.timeUs;
            if (w.enableLow && !(prev & ENABLE_X) && (a & ENABLE_X)) w.enableHighAfter = c.timeUs;
            prev = a;
        }
        return w;
    }
    std::vector<uint64_t> risingX() const {
        std::vector<uint64_t> t;
        uint8_t prev = base;
        for (const auto& c : model.changes()) {
            if (!(prev & STEP_X) && (c.pinsA & STEP_X)) t.push_back(c.timeUs);
            prev = c.pinsA;
        }
        return t;
    }
};

struct Rig {
    Backend b;
    Logger log{64};
    PositionManager pos;
    MotionEngine engine{pos, log};
    explicit Rig(double maxRate = 1000, double maxSpeed = 800) : b(maxRate) {
        MachineProfile m;
        m.stepsPerUnitX = m.stepsPerUnitY = 1;
        m.travelMaxX = m.travelMaxY = 4000;
        pos.configure(m);
        Kinematics k;
        k.maxSpeed = maxSpeed;
        k.accel = k.decel = 4000;
        k.minSpeed = 50;
        k.junctionDeviation = 0.5;
        engine.setDriver(&b.drv);
        engine.setKinematics(k);
        REQUIRE_OK(engine.initialize());
        pos.setOrigin();
        b.mark();
        lastTick = b.clock.now64();
        b.tickUs = lastTick;
    }
    uint64_t lastTick = 0;
    // The motion task passes the real elapsed time, as on the device
    // (bus time can push a tick a little late).
    void ms(int n = 1) {
        for (int i = 0; i < n; i++) {
            const uint64_t now = b.clock.now64();
            engine.advance(static_cast<uint32_t>(now - lastTick));
            lastTick = now;
            b.executeUntilNextTick();
        }
    }
    // Neither context runs for n ms (both are starved, as when a higher
    // priority task holds their core); the clock goes on.
    void stall(int n) {
        b.clock.set(b.clock.now64() + static_cast<uint64_t>(n) * 1000);
        b.tickUs = b.clock.now64();
    }
    bool rest(int limitMs = 600000) {
        for (int i = 0; i < limitMs; i++) {
            const MotionState s = engine.state();
            const bool still = s == MotionState::Idle || s == MotionState::Paused || s == MotionState::Fault || s == MotionState::Uninitialized;
            if (still && b.exec.pending() == 0) return true;
            ms();
        }
        return false;
    }
    Status move(int x, int y) {
        MotionCommand c;
        c.x = x;
        c.y = y;
        return engine.enqueue(c);
    }
};
}  // namespace

TEST(mcp_motion_steps_and_directions_reach_the_drivers_exactly) {
    Rig r;
    // X only, Y only, an X reversal, a diagonal, a shallow line (different X/Y rates), home.
    const int path[][2] = {{300, 0}, {300, 200}, {100, 200}, {600, 600}, {1400, 700}, {0, 0}};
    long expectX = 0, expectY = 0;
    int px = 0, py = 0;
    for (const auto& p : path) {
        REQUIRE_OK(r.move(p[0], p[1]));
        expectX += std::abs(p[0] - px);
        expectY += std::abs(p[1] - py);
        px = p[0];
        py = p[1];
    }
    REQUIRE(r.rest());
    const auto w = r.b.walk();
    CHECK_EQ(w.edgesX, expectX);                  // no lost and no duplicated edge
    CHECK_EQ(w.edgesY, expectY);
    CHECK_EQ(w.x, static_cast<long>(r.pos.physicalX()));   // the drivers end where the engine counted
    CHECK_EQ(w.y, static_cast<long>(r.pos.physicalY()));
    CHECK_EQ(w.x, 0L);
    CHECK_EQ(r.b.exec.stats().lostSteps, 0ull);
    CHECK(r.b.exec.stats().merged == 0);          // diagonal steps were already single events
}

TEST(mcp_motion_enables_before_the_first_step_and_disables_after_the_last) {
    Rig r;
    REQUIRE_OK(r.move(400, 150));
    REQUIRE(r.rest());
    const auto w = r.b.walk();
    REQUIRE(w.enableLow > 0);
    CHECK(w.enableLow < w.firstRise);
    CHECK(w.enableHighAfter > w.lastFall);        // the queued disable waited for the last pulse
    CHECK(r.b.model.pinsA() & ENABLE_X);           // off at rest (hold-when-idle is off)
}

TEST(mcp_motion_never_plans_faster_than_the_output_limit) {
    Rig r(500, 2000);                             // the engine wants 2,000 steps/s, the output allows 500
    REQUIRE_OK(r.move(1500, 0));
    REQUIRE(r.rest());
    const auto t = r.b.risingX();
    REQUIRE(t.size() == 1500u);
    uint64_t minGap = UINT64_MAX;
    for (size_t i = 1; i < t.size(); i++) minGap = std::min(minGap, t[i] - t[i - 1]);
    CHECK(minGap >= 1990);                        // 500 steps/s = 2,000 us, rounding only
}

TEST(mcp_motion_repeated_stalls_slow_the_move_but_never_overflow_the_queue) {
    // A long move while both contexts lose 20 ms in every 100 ms. Each stall
    // leaves a backlog that the executor repays only slowly (at most 10 %
    // faster than planned), so the backlog would grow until the 256-event
    // queue overflowed and the move faulted (seen on the device with a phone
    // on the web interface, REQ-CHAT-20261205-005). The engine must wait for
    // room instead: the move takes longer, every step arrives, nothing faults.
    Rig r(1000, 480);
    REQUIRE_OK(r.move(4000, 0));
    for (int i = 0; i < 4000 && r.engine.state() != MotionState::Idle && r.engine.state() != MotionState::Fault; i++) {
        r.ms(80);
        r.stall(20);
    }
    REQUIRE(r.rest());
    CHECK(r.engine.state() == MotionState::Idle);
    CHECK(r.b.exec.stats().lostSteps == 0ull);
    CHECK(!r.b.exec.faulted());
    const auto w = r.b.walk();
    CHECK_EQ(w.edgesX, 4000L);
    CHECK_EQ(w.x, static_cast<long>(r.pos.physicalX()));
    CHECK(r.pos.valid());
}

TEST(mcp_motion_pause_holds_and_resume_finishes_with_true_counts) {
    Rig r;
    REQUIRE_OK(r.move(2000, 900));
    r.ms(300);
    REQUIRE_OK(r.engine.pause());
    REQUIRE(r.rest());
    REQUIRE(r.engine.state() == MotionState::Paused);
    const auto held = r.b.walk();
    r.ms(500);
    CHECK_EQ(r.b.walk().edgesX, held.edgesX);    // nothing moves while paused
    CHECK_EQ(held.x, static_cast<long>(r.pos.physicalX()));
    REQUIRE_OK(r.engine.resume());
    REQUIRE(r.rest());
    const auto w = r.b.walk();
    CHECK_EQ(w.x, 2000L);
    CHECK_EQ(w.y, 900L);
}

TEST(mcp_motion_stop_and_slow_emergency_stop_keep_the_count_true) {
    Rig r;
    REQUIRE_OK(r.move(3000, 0));
    r.ms(400);
    r.engine.stop();                              // decelerate, discard the queue
    REQUIRE(r.rest());
    CHECK_EQ(r.b.walk().x, static_cast<long>(r.pos.physicalX()));
    CHECK(r.pos.valid());
    Rig s(1000, 60);                              // slow enough for an emergency stop without loss
    REQUIRE_OK(s.move(500, 0));
    s.ms(300);
    s.engine.emergencyStop("test");
    REQUIRE(s.rest());
    CHECK(s.pos.valid());
    CHECK_EQ(s.b.walk().x, static_cast<long>(s.pos.physicalX()));   // the queued steps drained
}

TEST(mcp_motion_output_failure_faults_and_invalidates_the_position) {
    Rig r;
    REQUIRE_OK(r.move(2000, 500));
    r.ms(200);
    r.b.model.failAfter(0);                       // the bus fails mid-move
    r.ms(20);
    CHECK(r.engine.state() == MotionState::Fault);
    CHECK(!r.pos.valid());
    CHECK(r.engine.faultMessage().find("MCP23017") != std::string::npos);
    CHECK(r.b.exec.stats().lostSteps > 0);
    CHECK_CODE(r.move(0, 0), ErrorCode::InvalidState);   // no new motion after a critical failure
}

TEST(mcp_motion_failure_while_the_last_steps_drain_still_faults) {
    Rig r;
    REQUIRE_OK(r.move(200, 0));
    while (r.engine.state() != MotionState::Idle) r.ms();
    REQUIRE(r.b.exec.pending() > 0);              // the engine is done, the queue is not
    r.b.model.failAfter(0);
    r.ms(10);
    CHECK(r.engine.state() == MotionState::Fault);
    CHECK(!r.pos.valid());
}

TEST(mcp_motion_chip_reset_during_motion_is_detected) {
    Rig r;
    REQUIRE_OK(r.move(3000, 0));
    r.ms(300);
    r.b.model.powerOnReset();                     // power dip: pins back to inputs, drivers off
    r.ms(60);                                     // within the 20 ms alive-check period plus margin
    CHECK(r.engine.state() == MotionState::Fault);
    CHECK(!r.pos.valid());
    CHECK(r.b.out.fault() == McpFault::ResetDetected);
}

TEST(mcp_motion_peripheral_calls_during_a_move_never_touch_motion_bits) {
    Rig r;
    REQUIRE_OK(r.move(800, 300));
    for (int i = 0; i < 2000 && !(r.engine.state() == MotionState::Idle && r.b.exec.pending() == 0); i++) {
        r.ms();
        REQUIRE(r.b.out.setAuxOutput(i % 2 == 0));   // another service toggling its output
        uint8_t in = 0;
        r.b.out.readInputs(in);
    }
    const auto w = r.b.walk();
    CHECK_EQ(w.x, 800L);
    CHECK_EQ(w.y, 300L);
    CHECK_EQ(r.b.model.reg(mcp::OLATB) & (kSpareB | kMotionB), 0);   // port B: no motion bit, spare outputs low
}

TEST(mcp_motion_uninitialized_or_missing_chip_refuses_motion) {
    Backend b;
    b.model.setPresent(false);
    Logger log{16};
    PositionManager pos;
    MotionEngine engine{pos, log};
    engine.setDriver(&b.drv);
    CHECK_CODE(engine.initialize(), ErrorCode::NotFound);
    CHECK(b.drv.state() == DriverState::NotPresent);
    CHECK(b.drv.faultReason().find("not found") != std::string::npos);
    CHECK(engine.state() == MotionState::Uninitialized);
}

// ---- the whole application on the V3 backend --------------------------------

TEST(app_draws_a_job_through_the_mcp23017_backend) {
    Backend b;
    AppRig r(nullptr, true, &b.drv);
    r.afterMotionTick = [&] { b.executeUntilNextTick(); };
    Settings s = r.app->settings();
    s.machine.name = builtinMachineProfiles()[2].name;
    s.machine.driver = builtinMachineProfiles()[2].driver;
    REQUIRE_OK(r.app->updateSettings(s));
    REQUIRE(r.app->motion().state() == MotionState::Idle);
    b.mark();
    std::string art = r.addArtwork();
    REQUIRE_OK(r.prepareJob(art, "Logo"));
    REQUIRE_OK(r.originHere());
    REQUIRE_OK(r.app->makeReady());
    REQUIRE_OK(r.app->startDrawing("touch"));
    REQUIRE(r.runUntil([&] { return r.app->jobState() != JobState::Running; }, 3600000));
    CHECK(r.app->jobState() == JobState::Completed);
    r.run(20);                                     // let the last queued steps out
    const auto w = b.walk();
    CHECK(w.edgesX + w.edgesY > 100);
    CHECK_EQ(w.x, static_cast<long>(r.app->position().physicalX()));
    CHECK_EQ(w.y, static_cast<long>(r.app->position().physicalY()));
    CHECK_EQ(b.exec.stats().lostSteps, 0ull);
    CHECK_EQ(r.app->simDriver().stepCount(), 0ull);   // the simulated motors were not used
}

TEST(app_mcp_profile_without_the_hardware_reports_it_unavailable) {
    AppRig r;                                      // a platform without the V3 backend (the simulator)
    Settings s = r.app->settings();
    s.machine = builtinMachineProfiles()[2];
    REQUIRE_OK(r.app->updateSettings(s));
    CHECK(r.app->motion().state() == MotionState::Uninitialized);
    CHECK_CODE(r.app->jog(5, 0, 100, "touch"), ErrorCode::InvalidState);   // motion unavailable
    CHECK_EQ(r.app->simDriver().stepCount(), 0ull);                          // and never simulated instead
}

#include "motion/motion_engine.h"
#include "motion/sim_stepper.h"
#include <vector>

#include "alloc_track.h"
#include "test.h"

using namespace sot;

namespace {
struct Rig {
    Logger log{32};
    PositionManager pos;
    SimStepperDriver sim;
    MotionEngine engine{pos, log};
    Rig(bool init = true, bool origin = true) {
        MachineProfile m;
        m.stepsPerUnitX = m.stepsPerUnitY = 1;
        m.travelMaxX = 1000;
        m.travelMaxY = 1000;
        pos.configure(m);
        Kinematics k;
        k.maxSpeed = 1000;
        k.accel = k.decel = 4000;
        k.minSpeed = 50;
        k.junctionDeviation = 0.5;
        engine.setDriver(&sim);
        engine.setKinematics(k);
        if (init) engine.initialize();
        if (origin) pos.setOrigin();
    }
    // Runs in 100 us slices until idle/paused; returns simulated microseconds.
    uint64_t runToRest(uint64_t limitUs = 60000000) {
        uint64_t t = 0;
        while (t < limitUs) {
            MotionState s = engine.state();
            if (s == MotionState::Idle || s == MotionState::Paused || s == MotionState::Fault || s == MotionState::Uninitialized) break;
            engine.advance(100);
            t += 100;
        }
        return t;
    }
    Status move(int x, int y, uint32_t tag = 0, bool unref = false) {
        MotionCommand c;
        c.x = x;
        c.y = y;
        c.tag = tag;
        c.unreferenced = unref;
        return engine.enqueue(c);
    }
};
}  // namespace

TEST(motion_no_movement_before_initialization) {
    Rig r(false);
    CHECK(r.engine.state() == MotionState::Uninitialized);
    CHECK_CODE(r.move(10, 10), ErrorCode::InvalidState);
    r.engine.advance(1000000);
    CHECK_EQ(r.sim.stepCount(), 0ull);
    CHECK(r.sim.state() == DriverState::Uninitialized);
}

TEST(motion_initialization_leaves_outputs_disabled) {
    Rig r;
    CHECK(r.engine.state() == MotionState::Idle);
    CHECK(r.sim.state() == DriverState::Disabled);     // enabled only by the first accepted move
    REQUIRE_OK(r.move(5, 0));
    CHECK(r.sim.state() == DriverState::Enabled);
    r.runToRest();
    CHECK(r.sim.state() == DriverState::Disabled);     // and released again when idle
}

TEST(motion_coordinated_diagonal_reaches_target_exactly) {
    Rig r;
    REQUIRE_OK(r.move(300, 120, 1));
    r.runToRest();
    CHECK_EQ(r.sim.x(), 300);
    CHECK_EQ(r.sim.y(), 120);
    CHECK_EQ(r.pos.physicalX(), 300);                  // the position manager saw every step
    CHECK_EQ(r.pos.physicalY(), 120);
    CHECK_EQ(r.sim.stepCount(), 300ull);               // both axes move together: major-axis steps only
    CHECK_EQ(r.engine.completedTag(), 1u);
    // The simulated stylus stayed close to the ideal straight line.
    auto h = r.sim.history();
    for (const auto& v : h) CHECK(std::abs(v.y * 300 - v.x * 120) <= 300);
}

TEST(motion_follows_a_multi_segment_path_in_order) {
    Rig r;
    const int pts[][2] = {{100, 0}, {100, 100}, {0, 100}, {0, 0}, {50, 50}};
    uint32_t tag = 1;
    for (const auto& p : pts) REQUIRE_OK(r.move(p[0], p[1], tag++));
    r.runToRest();
    CHECK_EQ(r.sim.x(), 50);
    CHECK_EQ(r.sim.y(), 50);
    CHECK_EQ(r.engine.completedTag(), 5u);
    CHECK_EQ(r.sim.stepCount(), 450ull);
    CHECK_EQ(r.sim.stepsWhileDisabled(), 0ull);
}

TEST(motion_timing_is_deterministic_and_respects_speed_and_acceleration) {
    uint64_t t1, t2;
    {
        Rig r;
        REQUIRE_OK(r.move(1000, 0));
        t1 = r.runToRest();
    }
    {
        Rig r;
        REQUIRE_OK(r.move(1000, 0));
        t2 = r.runToRest();
    }
    CHECK_EQ(t1, t2);
    // 1000 steps at 1000 steps/s with 4000 steps/s2 ramps: about 1.24 s.
    CHECK(t1 > 1150000 && t1 < 1350000);
    Rig slow;
    Kinematics k;
    k.maxSpeed = 250;
    k.accel = k.decel = 4000;
    k.minSpeed = 50;
    slow.engine.setKinematics(k);
    REQUIRE_OK(slow.move(1000, 0));
    uint64_t ts = slow.runToRest();
    CHECK(ts > 3900000 && ts < 4300000);               // speed control
    // Peak speed never exceeds the limit.
    Rig peak;
    REQUIRE_OK(peak.move(600, 0));
    double vmax = 0;
    while (peak.engine.state() == MotionState::Running) {
        peak.engine.advance(100);
        vmax = std::max(vmax, peak.engine.speed());
    }
    CHECK(vmax <= 1000.0 + 1e-6);
    CHECK(vmax > 900.0);
}

TEST(motion_slows_down_for_corners_but_not_for_straight_joins) {
    Rig straight, corner;
    REQUIRE_OK(straight.move(400, 0));
    REQUIRE_OK(straight.move(800, 0));
    REQUIRE_OK(corner.move(400, 0));
    REQUIRE_OK(corner.move(400, 400));
    uint64_t ts = straight.runToRest(), tc = corner.runToRest();
    CHECK(tc > ts);                                    // the right angle needs deceleration
    CHECK_EQ(corner.sim.x(), 400);
    CHECK_EQ(corner.sim.y(), 400);
}

TEST(motion_pause_holds_position_and_resume_finishes) {
    Rig r;
    REQUIRE_OK(r.move(800, 0, 7));
    for (int i = 0; i < 3000; i++) r.engine.advance(100);      // 0.3 s in
    REQUIRE_OK(r.engine.pause());
    r.runToRest();
    CHECK(r.engine.state() == MotionState::Paused);
    int32_t heldAt = r.sim.x();
    CHECK(heldAt > 0 && heldAt < 800);
    for (int i = 0; i < 5000; i++) r.engine.advance(100);      // time passes, nothing moves
    CHECK_EQ(r.sim.x(), heldAt);
    CHECK_EQ(r.engine.speed(), 0.0);
    REQUIRE_OK(r.engine.resume());
    r.runToRest();
    CHECK(r.engine.state() == MotionState::Idle);
    CHECK_EQ(r.sim.x(), 800);                                  // no step lost or added
    CHECK_EQ(r.sim.stepCount(), 800ull);
    CHECK_EQ(r.engine.completedTag(), 7u);
    CHECK_CODE(r.engine.resume(), ErrorCode::InvalidState);
}

TEST(motion_stop_prevents_further_motion) {
    Rig r;
    REQUIRE_OK(r.move(800, 0));
    REQUIRE_OK(r.move(800, 800));
    for (int i = 0; i < 3000; i++) r.engine.advance(100);
    r.engine.stop();
    CHECK_CODE(r.move(0, 0), ErrorCode::InvalidState);         // nothing is accepted while stopping
    r.runToRest();
    CHECK(r.engine.state() == MotionState::Idle);
    int32_t x = r.sim.x(), y = r.sim.y();
    CHECK(x < 800 && y == 0);                                  // stopped on the first segment
    for (int i = 0; i < 20000; i++) r.engine.advance(100);
    CHECK_EQ(r.sim.x(), x);                                    // the queue was discarded
    CHECK_EQ(r.sim.y(), y);
    CHECK_EQ(r.engine.queueDepth(), static_cast<size_t>(0));
    CHECK(r.pos.valid());                                      // a controlled stop keeps the position
    CHECK_EQ(r.pos.physicalX(), x);
    REQUIRE_OK(r.move(0, 0));                                  // a new command is a new decision
    r.runToRest();
    CHECK_EQ(r.sim.x(), 0);
}

TEST(motion_no_movement_outside_travel_limits) {
    Rig r;
    CHECK_CODE(r.move(1001, 0), ErrorCode::OutOfRange);
    CHECK_CODE(r.move(0, -1), ErrorCode::OutOfRange);
    CHECK_CODE(r.move(500, 5000), ErrorCode::OutOfRange);
    r.engine.advance(1000000);
    CHECK_EQ(r.sim.stepCount(), 0ull);
    CHECK_OK(r.move(1000, 1000));
    r.runToRest();
    CHECK_EQ(r.sim.x(), 1000);
}

TEST(motion_no_job_motion_with_invalid_position) {
    Rig r(true, false);                                        // initialized, no origin
    CHECK_CODE(r.move(10, 10), ErrorCode::InvalidState);
    CHECK_EQ(r.sim.stepCount(), 0ull);
    CHECK_OK(r.move(10, 10, 0, true));                         // an explicit unreferenced jog is allowed
    r.runToRest();
    CHECK_EQ(r.sim.x(), 10);
}

TEST(motion_emergency_stop_at_speed_invalidates_position) {
    Rig r;
    REQUIRE_OK(r.move(900, 0));
    for (int i = 0; i < 4000; i++) r.engine.advance(100);
    CHECK(r.engine.speed() > 500);
    r.engine.emergencyStop("test");
    CHECK(r.engine.state() == MotionState::Idle);
    CHECK(!r.pos.valid());                                     // steps may have been lost: never pretend
    int32_t x = r.sim.x();
    for (int i = 0; i < 10000; i++) r.engine.advance(100);
    CHECK_EQ(r.sim.x(), x);
    // At rest an emergency stop loses nothing.
    Rig still;
    still.engine.emergencyStop("idle");
    CHECK(still.pos.valid());
}

TEST(motion_driver_fault_stops_everything_until_cleared) {
    Rig r;
    REQUIRE_OK(r.move(500, 0));
    for (int i = 0; i < 1000; i++) r.engine.advance(100);
    r.sim.injectFault();
    r.engine.advance(100);
    CHECK(r.engine.state() == MotionState::Fault);
    CHECK(!r.pos.valid());
    CHECK_CODE(r.move(0, 0), ErrorCode::InvalidState);         // a fault must be resolved first
    CHECK_CODE(r.engine.initialize(), ErrorCode::InvalidState);
    REQUIRE_OK(r.engine.clearFault());
    CHECK(r.engine.state() == MotionState::Uninitialized);
    CHECK_CODE(r.move(0, 0), ErrorCode::InvalidState);         // still nothing until re-initialized
}

TEST(motion_queue_is_bounded) {
    Rig r;
    Status st;
    int accepted = 0;
    for (int i = 1; i <= 40; i++) {
        st = r.move(i * 10, (i % 2) * 10);
        if (st.ok()) accepted++;
        else break;
    }
    CHECK_EQ(accepted, static_cast<int>(MotionEngine::kQueueCapacity));
    CHECK_CODE(st, ErrorCode::Busy);
    CHECK_EQ(r.engine.queueFree(), static_cast<size_t>(0));
    r.runToRest();
    CHECK_EQ(r.sim.x(), static_cast<int>(MotionEngine::kQueueCapacity) * 10);
}

TEST(motion_null_driver_reports_no_hardware) {
    Logger log(8);
    PositionManager pos;
    MotionEngine engine(pos, log);
    NullStepperDriver none;
    engine.setDriver(&none);
    CHECK_CODE(engine.initialize(), ErrorCode::Unsupported);
    CHECK(engine.state() == MotionState::Uninitialized);
    CHECK(none.state() == DriverState::NotPresent);
}

TEST(motion_profile_kinematics) {
    Kinematics k;
    k.maxSpeed = 100;
    k.accel = k.decel = 200;
    k.minSpeed = 5;
    k.junctionDeviation = 0.5;
    CHECK_NEAR(junctionSpeed(1, 0, 1, 0, k), 100, 1e-9);       // straight on: full speed
    CHECK_NEAR(junctionSpeed(1, 0, -1, 0, k), 5, 1e-9);        // reversal: minimum
    double right = junctionSpeed(1, 0, 0, 1, k);
    CHECK(right > 5 && right < 100);
    CHECK(junctionSpeed(1, 0, 0.9, 0.436, k) > right);         // gentler corner, faster
    // A long move: accelerate, cruise, decelerate.
    double t = segmentTime(1000, 5, 5, k);
    CHECK_NEAR(t, 1000.0 / 100 + (100.0 - 5) / 200, 0.15);
    CHECK_NEAR(speedAt(500, 1000, 5, 5, k), 100, 1e-9);
    CHECK(speedAt(1, 1000, 5, 5, k) < 30);
    CHECK(speedAt(999, 1000, 5, 5, k) < 30);
}

// REQ-CHAT-20261205-018 step 2.1: the queue's low-water mark during a run,
// without the final drain, and near underruns.
TEST(motion_queue_low_water_mark_ignores_the_final_drain_and_counts_near_underruns) {
    Rig r;
    CHECK_EQ(r.engine.queueStats().runs, 0u);
    CHECK_EQ(r.engine.queueStats().lastRunLowWater, -1);
    // A feeder that keeps at least 5 moves queued, then stops feeding.
    int next = 0;
    auto feedTo = [&](size_t depth) {
        while (r.engine.queueDepth() < depth && next < 60) {
            REQUIRE_OK(r.move((next % 2) ? 300 : 20, 10 + next * 5, static_cast<uint32_t>(next + 1)));
            next++;
        }
    };
    feedTo(8);
    while (next < 60) {
        r.engine.advance(100);
        if (r.engine.queueDepth() <= 6) feedTo(8);
    }
    r.runToRest();
    MotionEngine::QueueStats q = r.engine.queueStats();
    CHECK_EQ(q.runs, 1u);
    CHECK(q.lastRunLowWater >= 4);          // the drain at the end (down to 0) is not counted
    CHECK(q.lastRunLowWater <= 7);
    CHECK_EQ(q.nearUnderruns, 0u);
    CHECK_EQ(r.engine.completedTag(), 60u);
    // A feeder that is late: one move at a time, the next only after it started.
    REQUIRE_OK(r.move(100, 100, 61));
    for (int i = 0; i < 4; i++) {
        while (r.engine.stepsExecuted() == 0 || r.engine.queueDepth() > 1) r.engine.advance(100);
        r.engine.advance(100);   // the single queued move has started, nothing behind it
        REQUIRE_OK(r.move(100 + 40 * (i + 1), 100 + 30 * (i % 2), static_cast<uint32_t>(62 + i)));
    }
    r.runToRest();
    q = r.engine.queueStats();
    CHECK_EQ(q.runs, 2u);
    CHECK_EQ(q.lastRunLowWater, 0);
    CHECK(q.nearUnderruns >= 3u);
}

// The queue is a fixed ring inside the engine: feeding and running a drawing
// takes nothing from the heap (a std::deque allocated a chunk every few moves
// on the loop task and freed it on the motion task, REQ-CHAT-20261205-018).
TEST(motion_queue_feeds_and_runs_a_drawing_without_the_heap) {
    Rig r;
    SimStepperDriver quiet(0);   // as on the device: no path history (it grows a vector)
    r.engine.setDriver(&quiet);
    REQUIRE_OK(r.engine.initialize());
    std::vector<MotionCommand> moves(200);   // made before the cap
    for (int i = 0; i < 200; i++) {
        moves[static_cast<size_t>(i)].x = (i % 2) ? 400 : 20;
        moves[static_cast<size_t>(i)].y = 10 + i * 4;
        moves[static_cast<size_t>(i)].tag = static_cast<uint32_t>(i + 1);
    }
    size_t next = 0;
    {
        sot_test::HeapBudget none(0);   // any allocation now fails (malloc NULL, new throws)
        for (int guard = 0; guard < 10000000 && (next < moves.size() || r.engine.state() == MotionState::Running); guard++) {
            while (next < moves.size() && r.engine.queueFree() > 0) {
                if (!r.engine.enqueue(moves[next]).ok()) break;
                next++;
            }
            r.engine.advance(100);
        }
        CHECK_EQ(sot_test::heapFailures(), static_cast<size_t>(0));
        CHECK_EQ(none.used(), static_cast<size_t>(0));
    }
    r.runToRest();
    CHECK_EQ(r.engine.completedTag(), 200u);
    CHECK_EQ(quiet.x(), 400);
    CHECK_EQ(quiet.y(), 10 + 199 * 4);
    CHECK_EQ(r.engine.queueDepth(), static_cast<size_t>(0));
}

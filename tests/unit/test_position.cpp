#include <vector>

#include "position/position_manager.h"
#include "position/position_record.h"
#include "test.h"

using namespace sot;

namespace {
MachineProfile machine() {
    MachineProfile m;
    m.stepsPerUnitX = 4;
    m.stepsPerUnitY = 2;
    m.travelMaxX = 500;
    m.travelMaxY = 300;
    return m;
}
}  // namespace

TEST(position_physical_counters_follow_steps) {
    PositionManager p;
    p.configure(machine());
    CHECK_EQ(p.physicalX(), 0);
    for (int i = 0; i < 10; i++) p.applySteps(1, -1);
    p.applySteps(0, 1);
    CHECK_EQ(p.physicalX(), 10);
    CHECK_EQ(p.physicalY(), -9);
}

TEST(position_is_invalid_until_an_origin_is_set) {
    PositionManager p;
    p.configure(machine());
    CHECK(!p.valid());
    CHECK(!p.invalidReason().empty());
    CHECK_CODE(p.checkLogical(1, 1), ErrorCode::InvalidState);
    p.setOrigin();
    CHECK(p.valid());
    CHECK(p.invalidReason().empty());
}

TEST(position_origin_change_never_resets_physical_counters) {
    PositionManager p;
    p.configure(machine());
    for (int i = 0; i < 40; i++) p.applySteps(1, 1);
    p.setOrigin();
    CHECK_EQ(p.physicalX(), 40);                 // untouched
    CHECK_EQ(p.physicalY(), 40);
    CHECK_NEAR(p.logicalX(), 0, 1e-9);
    CHECK_NEAR(p.logicalY(), 0, 1e-9);
    for (int i = 0; i < 8; i++) p.applySteps(1, 1);
    CHECK_NEAR(p.logicalX(), 2.0, 1e-9);         // 8 steps / 4 per unit
    CHECK_NEAR(p.logicalY(), 4.0, 1e-9);         // 8 steps / 2 per unit
    p.setOrigin();                               // a new origin somewhere else
    CHECK_EQ(p.physicalX(), 48);
    CHECK_NEAR(p.logicalX(), 0, 1e-9);
    p.clearOrigin();
    CHECK_EQ(p.physicalX(), 48);
    p.invalidate("test");
    CHECK_EQ(p.physicalX(), 48);
    CHECK_EQ(p.physicalY(), 48);
}

TEST(position_coordinate_conversion_and_axis_direction) {
    PositionManager p;
    MachineProfile m = machine();
    p.configure(m);
    for (int i = 0; i < 100; i++) p.applySteps(1, 0);
    p.setOrigin();
    int32_t px, py;
    p.logicalToPhysical(10, 20, px, py);
    CHECK_EQ(px, 100 + 40);
    CHECK_EQ(py, 40);
    double lx, ly;
    p.physicalToLogical(px, py, lx, ly);
    CHECK_NEAR(lx, 10, 1e-9);
    CHECK_NEAR(ly, 20, 1e-9);
    // An inverted axis moves the motor the other way for the same logical move.
    PositionManager q;
    m.invertX = true;
    q.configure(m);
    q.setOrigin();
    q.logicalToPhysical(10, 0, px, py);
    CHECK_EQ(px, -40);
    q.physicalToLogical(-40, 0, lx, ly);
    CHECK_NEAR(lx, 10, 1e-9);
}

TEST(position_swapped_axes_drive_each_drawing_axis_with_the_other_motor) {
    // The owner's V3 assembly: motor X turns the vertical knob, motor Y the horizontal one (reversed).
    // Scale and direction stay per drawing axis.
    MachineProfile m = machine();
    m.swapXY = true;
    m.invertX = true;
    m.stepsPerUnitX = 3.0;
    m.stepsPerUnitY = 5.0;
    PositionManager p;
    p.configure(m);
    for (int i = 0; i < 7; i++) p.applySteps(1, -1);
    p.setOrigin();
    int32_t px, py;
    p.logicalToPhysical(10, 0, px, py);            // drawing X: motor Y, 3 steps/unit, inverted
    CHECK_EQ(px, 7);
    CHECK_EQ(py, -7 - 30);
    p.logicalToPhysical(0, 20, px, py);            // drawing Y: motor X, 5 steps/unit
    CHECK_EQ(px, 7 + 100);
    CHECK_EQ(py, -7);
    double lx, ly;
    p.physicalToLogical(7 + 100, -7 - 30, lx, ly);
    CHECK_NEAR(lx, 10, 1e-9);
    CHECK_NEAR(ly, 20, 1e-9);
    for (int i = 0; i < 100; i++) p.applySteps(1, 0);   // motor X moves: the stylus goes down the drawing
    CHECK_NEAR(p.logicalX(), 0, 1e-9);
    CHECK_NEAR(p.logicalY(), 20, 1e-9);
    // The travel limits apply to the drawing axes: 500 x 300 units.
    CHECK_OK(p.checkPhysicalTarget(7 + 5 * 300, -7 - 3 * 500, false));
    CHECK_CODE(p.checkPhysicalTarget(7 + 5 * 301, -7, false), ErrorCode::OutOfRange);
    CHECK_CODE(p.checkPhysicalTarget(7, -7 + 3, false), ErrorCode::OutOfRange);   // motor Y forward = drawing X negative
    // Changing the swap is a change of frame: the origin is no longer valid.
    m.swapXY = false;
    p.configure(m);
    CHECK(!p.valid());
}

TEST(position_travel_limits_are_enforced) {
    PositionManager p;
    p.configure(machine());
    p.setOrigin();
    CHECK_OK(p.checkLogical(0, 0));
    CHECK_OK(p.checkLogical(500, 300));
    CHECK_CODE(p.checkLogical(500.5, 10), ErrorCode::OutOfRange);
    CHECK_CODE(p.checkLogical(-1, 10), ErrorCode::OutOfRange);
    CHECK_CODE(p.checkLogical(10, 301), ErrorCode::OutOfRange);
    int32_t px, py;
    p.logicalToPhysical(600, 0, px, py);
    CHECK_CODE(p.checkPhysicalTarget(px, py, false), ErrorCode::OutOfRange);
    CHECK_CODE(p.checkPhysicalTarget(px, py, true), ErrorCode::OutOfRange);   // limits apply whenever there is an origin
    CHECK_OK(p.checkDrawingFits(500, 300));
    CHECK_CODE(p.checkDrawingFits(501, 300), ErrorCode::OutOfRange);
    CHECK_CODE(p.checkDrawingFits(0, 10), ErrorCode::InvalidArgument);
}

TEST(position_unreferenced_moves_need_explicit_permission) {
    PositionManager p;
    p.configure(machine());
    CHECK_CODE(p.checkPhysicalTarget(100, 100, false), ErrorCode::InvalidState);
    CHECK_OK(p.checkPhysicalTarget(100, 100, true));      // manual jog towards the start position
}

TEST(position_invalidation_drops_origin_and_keeps_reason) {
    PositionManager p;
    p.configure(machine());
    p.setOrigin();
    p.invalidate("power was lost");
    CHECK(!p.valid());
    CHECK(!p.originSet());
    CHECK_EQ(p.invalidReason(), std::string("power was lost"));
    CHECK_CODE(p.checkLogical(0, 0), ErrorCode::InvalidState);
}

TEST(position_changing_the_scale_invalidates_the_origin) {
    PositionManager p;
    MachineProfile m = machine();
    p.configure(m);
    p.setOrigin();
    m.travelMaxX = 400;            // limits only: the frame is unchanged
    p.configure(m);
    CHECK(p.valid());
    m.stepsPerUnitX = 8;           // the meaning of a step changed
    p.configure(m);
    CHECK(!p.valid());
}

// ---- the saved position (SOT-POS-003, ADR-000217) -------------------------------------------

namespace {
PositionRecord idleRecord(const MachineProfile& m, int32_t ox, int32_t oy) {
    PositionRecord r;
    r.state = SavedMotion::Idle;
    r.offsetX = ox;
    r.offsetY = oy;
    r.machine = machineFingerprint(m);
    return r;
}
}  // namespace

TEST(position_record_round_trips_with_its_version) {
    const MachineProfile m = machine();
    PositionRecord r = idleRecord(m, -1200, 340), back;
    const std::string text = serializePositionRecord(r);
    CHECK(text.compare(0, 11, "position 1\n") == 0);         // the format version comes first
    CHECK(text.size() < 80);                                  // a short write
    REQUIRE_OK(parsePositionRecord(text, back));
    CHECK(back == r);
    r.state = SavedMotion::Moving;
    REQUIRE_OK(parsePositionRecord(serializePositionRecord(r), back));
    CHECK(back.state == SavedMotion::Moving);
    CHECK_EQ(std::string(savedMotionName(SavedMotion::Idle)), std::string("idle"));
}

TEST(position_record_damaged_or_of_another_version_is_refused) {
    PositionRecord out;
    CHECK_CODE(parsePositionRecord("", out), ErrorCode::Corrupt);
    CHECK_CODE(parsePositionRecord("garbage", out), ErrorCode::Corrupt);
    CHECK_CODE(parsePositionRecord("position 1\nstate idle\noffset 4\n", out), ErrorCode::Corrupt);         // cut short
    CHECK_CODE(parsePositionRecord("position 1\nstate resting\noffset 1 2\nmachine 0000abcd\n", out), ErrorCode::Corrupt);
    CHECK_CODE(parsePositionRecord("position 2\nstate idle\noffset 1 2\nmachine 0000abcd\n", out), ErrorCode::Unsupported);
    // A damaged or unknown record never restores, and says why.
    const MachineProfile m = machine();
    RestoreDecision d = decideRestore(makeError(ErrorCode::Corrupt, "Checksum mismatch"), idleRecord(m, 0, 0), m, 0, 0);
    CHECK(!d.restore);
    CHECK(d.reason.find("could not be read") != std::string::npos);
    d = decideRestore(makeError(ErrorCode::Unsupported, "The saved position has an unknown format (version 2)"), idleRecord(m, 0, 0), m, 0, 0);
    CHECK(!d.restore);
    CHECK(d.reason.find("version 2") != std::string::npos);
    d = decideRestore(makeError(ErrorCode::NotFound, "missing"), PositionRecord(), m, 0, 0);
    CHECK(!d.restore);
    CHECK_EQ(d.reason, std::string("No drawing origin has been set since start-up"));
}

TEST(position_restore_needs_a_clean_idle_record_of_the_same_machine) {
    const MachineProfile m = machine();
    // Clean idle record, same machine, inside the limits: restored through the origin.
    RestoreDecision d = decideRestore(Status::Ok(), idleRecord(m, 400, 120), m, 0, 0);
    REQUIRE(d.restore);
    CHECK_EQ(d.originX, -400);                                // counters 0 at start-up: origin = counters - offset
    CHECK_EQ(d.originY, -120);
    d = decideRestore(Status::Ok(), idleRecord(m, 400, 120), m, 30, -5);
    CHECK_EQ(d.originX, -370);
    CHECK_EQ(d.originY, -125);
    // Power lost while moving.
    PositionRecord moving = idleRecord(m, 400, 120);
    moving.state = SavedMotion::Moving;
    d = decideRestore(Status::Ok(), moving, m, 0, 0);
    CHECK(!d.restore);
    CHECK(d.reason.find("while it was moving") != std::string::npos);
    // No origin at the last stop.
    d = decideRestore(Status::Ok(), PositionRecord(), m, 0, 0);
    CHECK(!d.restore);
    // The profile changed: every field that decides where a step puts the stylus.
    std::vector<MachineProfile> changed(10, m);
    changed[0].stepsPerUnitX = 4.5;
    changed[1].stepsPerUnitY = 3;
    changed[2].invertX = true;
    changed[3].invertY = true;
    changed[4].swapXY = true;
    changed[5].driver = "mcp23017";
    changed[6].drawWidth = 520;
    changed[7].margin = 20;
    changed[8].travelMaxX = 480;
    changed[9].travelMinY = -10;
    for (const MachineProfile& c : changed) {
        CHECK(machineFingerprint(c) != machineFingerprint(m));
        d = decideRestore(Status::Ok(), idleRecord(m, 400, 120), c, 0, 0);
        CHECK(!d.restore);
        CHECK(d.reason.find("machine settings changed") != std::string::npos);
    }
    // The name and the "calibrated" flag do not move the stylus.
    MachineProfile renamed = m;
    renamed.name = "Owner's machine";
    renamed.calibrated = true;
    CHECK_EQ(machineFingerprint(renamed), machineFingerprint(m));
    // A value as the settings file keeps it (six digits) has the same fingerprint.
    MachineProfile reloaded = m;
    reloaded.stepsPerUnitX = 4.0000001;
    CHECK_EQ(machineFingerprint(reloaded), machineFingerprint(m));
    // Outside the travel limits (500 x 300 units; 4 and 2 steps per unit).
    d = decideRestore(Status::Ok(), idleRecord(m, 500 * 4 + 8, 0), m, 0, 0);
    CHECK(!d.restore);
    CHECK(d.reason.find("outside the travel limits") != std::string::npos);
    d = decideRestore(Status::Ok(), idleRecord(m, 0, -10), m, 0, 0);
    CHECK(!d.restore);
    d = decideRestore(Status::Ok(), idleRecord(m, 500 * 4, 300 * 2), m, 0, 0);   // exactly at the far corner
    CHECK(d.restore);
    // A machine without motors or with invalid settings restores nothing.
    MachineProfile none = m;
    none.driver = "none";
    CHECK(!decideRestore(Status::Ok(), idleRecord(none, 0, 0), none, 0, 0).restore);
}

TEST(position_restored_origin_changes_only_the_logical_frame) {
    PositionManager p;
    p.configure(machine());
    CHECK(p.originSource() == OriginSource::None);
    p.applySteps(3, -2);
    p.restoreOrigin(3 - 400, -2 - 120);                       // the stylus 400 / 120 steps from the origin
    CHECK(p.valid());
    CHECK(p.originSource() == OriginSource::Restored);
    CHECK(p.invalidReason().empty());
    CHECK_EQ(p.physicalX(), 3);                               // the counters are never rewritten
    CHECK_EQ(p.physicalY(), -2);
    CHECK_NEAR(p.logicalX(), 100, 1e-9);                      // 400 steps / 4 per unit
    CHECK_NEAR(p.logicalY(), 60, 1e-9);                       // 120 steps / 2 per unit
    p.setOrigin();
    CHECK(p.originSource() == OriginSource::Set);
    CHECK_EQ(std::string(originSourceName(p.originSource())), std::string("set"));
    p.invalidate("test");
    CHECK(p.originSource() == OriginSource::None);
    p.restoreOrigin(0, 0);
    p.clearOrigin();
    CHECK(p.originSource() == OriginSource::None);
    CHECK_EQ(std::string(originSourceName(OriginSource::Restored)), std::string("restored"));
}

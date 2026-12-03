#include "position/position_manager.h"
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

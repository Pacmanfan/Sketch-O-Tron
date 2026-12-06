// Sketch-O-Tron — the saved position (SOT-POS-003, ADR-000217).
//
// The machine has no end stops. So that the owner can switch it on, press
// Home and draw, the place of the stylus relative to the logical origin is
// kept on the internal store (/cfg/position) after a clean stop, and a start
// restores it as the logical frame, never by writing the physical counters
// (SOT-POS-001). Only what is known is restored:
//   * the record is written when the machine has come to rest (motion idle,
//     queue empty, every step sent to the motors, then still for a moment),
//     and is marked "moving" before any movement starts, so power lost while
//     moving is recognised;
//   * it carries a fingerprint of the machine profile it was taken with
//     (scale, directions, swap, driver, drawing area, margin, travel limits);
//   * a start restores it only when it is a clean idle record of the same
//     profile and the stylus lies inside the travel limits. Anything else
//     (moving, another profile, a damaged record, an unknown version, an
//     interrupted drawing) leaves the position invalid with the reason.
// Without an origin there is no record (the file is removed).
//
// The record is a sealed text file (storage/filesystem.h writeSealed):
//   position 1                 format version
//   state idle|moving
//   offset <dx> <dy>           stylus minus origin, motor steps (X motor, Y motor)
//   machine <8 hex digits>     machineFingerprint() of the profile
#pragma once
#include <cstdint>
#include <string>

#include "common/status.h"
#include "configuration/settings.h"

namespace sot {

// Where the record lives (on the internal store, beside the settings).
constexpr const char* kPositionRecordPath = "/cfg/position";

enum class SavedMotion : uint8_t {
    None = 0,   // no record: no origin was set (or nothing was saved yet)
    Idle,       // taken at rest: may be restored
    Moving,     // a movement had started: never restored
};
const char* savedMotionName(SavedMotion s);

struct PositionRecord {
    static constexpr int kVersion = 1;
    SavedMotion state = SavedMotion::None;
    int32_t offsetX = 0, offsetY = 0;   // physical stylus - physical origin, steps
    uint32_t machine = 0;               // machineFingerprint()
    bool operator==(const PositionRecord& o) const {
        return state == o.state && offsetX == o.offsetX && offsetY == o.offsetY && machine == o.machine;
    }
    bool operator!=(const PositionRecord& o) const { return !(*this == o); }
};

// CRC-32 of everything in the profile that decides where a step count puts
// the stylus and where it may go: driver, steps per unit, directions, axis
// swap, drawing area, margin and travel limits (not the name or the
// "calibrated" flag).
uint32_t machineFingerprint(const MachineProfile& m);

// The record's text (without the seal).
std::string serializePositionRecord(const PositionRecord& r);
// Corrupt for anything that is not a complete record, Unsupported for
// another format version.
Status parsePositionRecord(const std::string& text, PositionRecord& out);

// What a start-up does with what it read.
struct RestoreDecision {
    bool restore = false;
    int32_t originX = 0, originY = 0;   // the origin in the current physical counters (restore)
    std::string reason;                 // why the position stays invalid (!restore)
};
// The restore rules. `read` is the outcome of reading the record
// (NotFound: there is none); physX/physY are the current counters.
RestoreDecision decideRestore(const Status& read, const PositionRecord& r, const MachineProfile& m, int32_t physX, int32_t physY);

}  // namespace sot

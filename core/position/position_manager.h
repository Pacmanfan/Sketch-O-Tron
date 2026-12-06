// Sketch-O-Tron — position management (section 10).
//
// Keeps two things strictly apart:
//   * physical counters: motor steps taken since start-up, per axis. They are
//     only ever changed by executed steps and are never reset.
//   * the logical coordinate system: drawing units relative to a logical
//     origin the user establishes ("Set Drawing Origin").
// The position is *valid* only while an origin is set and nothing has made
// the physical position uncertain. There is no homing hardware in V1, so
// after an interruption or an emergency stop the position is invalid until
// the user sets a new origin. After a clean stop the stylus's place relative
// to the origin is saved, and the next start may restore it as the logical
// frame (position/position_record.h, SOT-POS-003); otherwise the position is
// invalid after start-up too.
#pragma once
#include <atomic>
#include <cstdint>
#include <string>

#include "common/status.h"
#include "configuration/settings.h"

namespace sot {

// Where the current origin comes from.
enum class OriginSource : uint8_t {
    None = 0,   // no origin: the position is invalid
    Set,        // set by the user here ("Set Drawing Origin")
    Restored,   // restored at start-up from the position saved at the last stop
};
const char* originSourceName(OriginSource s);

class PositionManager {
public:
    PositionManager() = default;

    // Applies a machine profile (scale, axis direction and swap, travel limits).
    // Changing the scale, a direction or the swap invalidates the origin.
    void configure(const MachineProfile& m);

    // ---- physical counters (steps) -------------------------------------------
    int32_t physicalX() const { return physX_.load(); }
    int32_t physicalY() const { return physY_.load(); }
    // Called by the motion engine for every executed step (dx, dy in -1..1).
    void applySteps(int dx, int dy) {
        if (dx) physX_.fetch_add(dx);
        if (dy) physY_.fetch_add(dy);
    }

    // ---- logical origin --------------------------------------------------------
    // Makes the current physical position the logical (0,0). Never touches
    // the physical counters. Clears any previous uncertainty.
    void setOrigin();
    // Re-establishes an origin saved at a clean stop: the logical origin is
    // placed at the physical counters (originX, originY), so the stylus keeps
    // its saved distance from it. Logical frame only: the physical counters
    // are untouched (SOT-POS-001, SOT-POS-003).
    void restoreOrigin(int32_t originX, int32_t originY);
    void clearOrigin();
    bool originSet() const { return originSet_; }
    OriginSource originSource() const { return source_; }
    int32_t originPhysicalX() const { return originX_; }
    int32_t originPhysicalY() const { return originY_; }

    // The physical position can no longer be trusted (untracked interruption,
    // emergency stop at speed, restart). Drops the origin; reason is kept for
    // the UI and diagnostics.
    void invalidate(const std::string& reason);
    bool valid() const { return originSet_; }
    const std::string& invalidReason() const { return invalidReason_; }

    // ---- coordinates -------------------------------------------------------------
    // Logical coordinates of the current position (meaningful when valid()).
    double logicalX() const;
    double logicalY() const;
    // Physical step target for a logical point (requires an origin). With the
    // machine's axis swap, logical X depends on physical Y and the other way
    // round, so both conversions take both coordinates.
    void logicalToPhysical(double lx, double ly, int32_t& px, int32_t& py) const;
    void physicalToLogical(int32_t px, int32_t py, double& lx, double& ly) const;

    // ---- travel limits -----------------------------------------------------------
    // Is the logical point inside the configured travel limits? Fails with
    // InvalidState without an origin, OutOfRange outside the limits.
    Status checkLogical(double lx, double ly) const;
    // Same for an absolute physical target. Without an origin there is no
    // frame to check against: `allowUnreferenced` permits it (manual jogging
    // towards the start position), otherwise it is refused.
    Status checkPhysicalTarget(int32_t px, int32_t py, bool allowUnreferenced) const;
    // Is the rectangle [0,w] x [0,h] (a drawing) inside the travel limits?
    Status checkDrawingFits(int width, int height) const;

    const MachineProfile& machine() const { return m_; }

private:
    MachineProfile m_;
    std::atomic<int32_t> physX_{0};
    std::atomic<int32_t> physY_{0};
    bool originSet_ = false;
    OriginSource source_ = OriginSource::None;
    int32_t originX_ = 0;
    int32_t originY_ = 0;
    std::string invalidReason_ = "No drawing origin has been set since start-up";
};

}  // namespace sot

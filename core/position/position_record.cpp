#include "position/position_record.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "common/util.h"

namespace sot {

const char* savedMotionName(SavedMotion s) {
    switch (s) {
        case SavedMotion::None: return "none";
        case SavedMotion::Idle: return "idle";
        case SavedMotion::Moving: return "moving";
    }
    return "none";
}

uint32_t machineFingerprint(const MachineProfile& m) {
    // Numbers as the settings file keeps them (six significant digits), so a
    // profile read back after a restart has the fingerprint it was saved with.
    char buf[200];
    const int n = snprintf(buf, sizeof(buf), "%s|%.6g|%.6g|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d", m.driver.c_str(), m.stepsPerUnitX, m.stepsPerUnitY,
                           m.invertX ? 1 : 0, m.invertY ? 1 : 0, m.swapXY ? 1 : 0, m.drawWidth, m.drawHeight, m.margin, m.travelMinX,
                           m.travelMaxX, m.travelMinY, m.travelMaxY);
    return crc32(buf, static_cast<size_t>(std::max(0, std::min(n, static_cast<int>(sizeof(buf)) - 1))));
}

std::string serializePositionRecord(const PositionRecord& r) {
    char buf[120];
    snprintf(buf, sizeof(buf), "position %d\nstate %s\noffset %ld %ld\nmachine %08x\n", PositionRecord::kVersion, savedMotionName(r.state),
             static_cast<long>(r.offsetX), static_cast<long>(r.offsetY), static_cast<unsigned>(r.machine));
    return buf;
}

Status parsePositionRecord(const std::string& text, PositionRecord& out) {
    int version = 0;
    if (sscanf(text.c_str(), "position %d\n", &version) != 1) return makeError(ErrorCode::Corrupt, "The saved position is damaged");
    if (version != PositionRecord::kVersion)
        return makeError(ErrorCode::Unsupported, "The saved position has an unknown format (version " + std::to_string(version) + ")");
    char state[16] = {0};
    long ox = 0, oy = 0;
    unsigned machine = 0;
    int used = 0;
    if (sscanf(text.c_str(), "position %*d state %15s offset %ld %ld machine %8x%n", state, &ox, &oy, &machine, &used) != 4 ||
        used <= 0)
        return makeError(ErrorCode::Corrupt, "The saved position is damaged");
    PositionRecord r;
    if (!strcmp(state, "idle")) r.state = SavedMotion::Idle;
    else if (!strcmp(state, "moving")) r.state = SavedMotion::Moving;
    else return makeError(ErrorCode::Corrupt, "The saved position is damaged");
    if (ox < -2000000000L || ox > 2000000000L || oy < -2000000000L || oy > 2000000000L)
        return makeError(ErrorCode::Corrupt, "The saved position is damaged");
    r.offsetX = static_cast<int32_t>(ox);
    r.offsetY = static_cast<int32_t>(oy);
    r.machine = machine;
    out = r;
    return Status::Ok();
}

RestoreDecision decideRestore(const Status& read, const PositionRecord& r, const MachineProfile& m, int32_t physX, int32_t physY) {
    RestoreDecision d;
    if (!read.ok()) {
        if (read.code == ErrorCode::NotFound) d.reason = "No drawing origin has been set since start-up";
        else if (read.code == ErrorCode::Unsupported) d.reason = read.message + "; set a drawing origin";
        else d.reason = "The saved position could not be read; set a drawing origin";
        return d;
    }
    if (r.state == SavedMotion::None) {
        d.reason = "No drawing origin has been set since start-up";
        return d;
    }
    if (r.state != SavedMotion::Idle) {
        d.reason = "The machine was switched off or restarted while it was moving; set a new drawing origin";
        return d;
    }
    if (!m.validate().ok() || !m.hasMotors()) {
        d.reason = "No drawing origin has been set since start-up";
        return d;
    }
    if (r.machine != machineFingerprint(m)) {
        d.reason = "The machine settings changed since the position was saved; set a new drawing origin";
        return d;
    }
    // The stylus in drawing units from the origin: it must lie inside the travel limits.
    double lx = 0, ly = 0;
    m.stepsToUnits(r.offsetX, r.offsetY, lx, ly);
    const double eps = 0.5 / std::min(m.stepsPerUnitX, m.stepsPerUnitY) + 1e-6;   // half a step of rounding
    if (lx < m.travelMinX - eps || lx > m.travelMaxX + eps || ly < m.travelMinY - eps || ly > m.travelMaxY + eps) {
        d.reason = "The saved position lies outside the travel limits; set a new drawing origin";
        return d;
    }
    d.restore = true;
    d.originX = physX - r.offsetX;
    d.originY = physY - r.offsetY;
    return d;
}

}  // namespace sot

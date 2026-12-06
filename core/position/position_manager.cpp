#include "position/position_manager.h"

#include <cmath>

namespace sot {

const char* originSourceName(OriginSource s) {
    switch (s) {
        case OriginSource::None: return "none";
        case OriginSource::Set: return "set";
        case OriginSource::Restored: return "restored";
    }
    return "none";
}

void PositionManager::configure(const MachineProfile& m) {
    bool frameChanged = !m.sameFrame(m_);
    m_ = m;
    if (frameChanged && originSet_) invalidate("The machine profile changed; set a new drawing origin");
}

void PositionManager::setOrigin() {
    originX_ = physX_.load();
    originY_ = physY_.load();
    originSet_ = true;
    source_ = OriginSource::Set;
    invalidReason_.clear();
}

void PositionManager::restoreOrigin(int32_t originX, int32_t originY) {
    originX_ = originX;
    originY_ = originY;
    originSet_ = true;
    source_ = OriginSource::Restored;
    invalidReason_.clear();
}

void PositionManager::clearOrigin() {
    originSet_ = false;
    source_ = OriginSource::None;
    invalidReason_ = "The drawing origin was cleared";
}

void PositionManager::invalidate(const std::string& reason) {
    originSet_ = false;
    source_ = OriginSource::None;
    invalidReason_ = reason;
}

void PositionManager::physicalToLogical(int32_t px, int32_t py, double& lx, double& ly) const {
    m_.stepsToUnits(px - originX_, py - originY_, lx, ly);
}

double PositionManager::logicalX() const {
    double lx, ly;
    physicalToLogical(physX_.load(), physY_.load(), lx, ly);
    return lx;
}

double PositionManager::logicalY() const {
    double lx, ly;
    physicalToLogical(physX_.load(), physY_.load(), lx, ly);
    return ly;
}

void PositionManager::logicalToPhysical(double lx, double ly, int32_t& px, int32_t& py) const {
    int32_t sx, sy;
    m_.unitsToSteps(lx, ly, sx, sy);
    px = originX_ + sx;
    py = originY_ + sy;
}

Status PositionManager::checkLogical(double lx, double ly) const {
    if (!originSet_) return makeError(ErrorCode::InvalidState, "The position is not valid: set a drawing origin first");
    const double eps = 0.5 / std::min(m_.stepsPerUnitX, m_.stepsPerUnitY) + 1e-6;   // half a step of rounding
    if (lx < m_.travelMinX - eps || lx > m_.travelMaxX + eps || ly < m_.travelMinY - eps || ly > m_.travelMaxY + eps)
        return makeError(ErrorCode::OutOfRange, "The movement would leave the travel limits");
    return Status::Ok();
}

Status PositionManager::checkPhysicalTarget(int32_t px, int32_t py, bool allowUnreferenced) const {
    if (!originSet_) {
        if (allowUnreferenced) return Status::Ok();
        return makeError(ErrorCode::InvalidState, "The position is not valid: set a drawing origin first");
    }
    double lx, ly;
    physicalToLogical(px, py, lx, ly);
    return checkLogical(lx, ly);
}

Status PositionManager::checkDrawingFits(int width, int height) const {
    if (width <= 0 || height <= 0) return makeError(ErrorCode::InvalidArgument, "Invalid drawing size");
    if (m_.travelMinX > 0 || m_.travelMinY > 0 || width > m_.travelMaxX || height > m_.travelMaxY)
        return makeError(ErrorCode::OutOfRange, "The drawing (" + std::to_string(width) + " x " + std::to_string(height) +
                                                    " units) exceeds the travel limits (" + std::to_string(m_.travelMaxX) + " x " +
                                                    std::to_string(m_.travelMaxY) + ")");
    return Status::Ok();
}

}  // namespace sot

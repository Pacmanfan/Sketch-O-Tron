#include "position/position_manager.h"

#include <cmath>

namespace sot {

void PositionManager::configure(const MachineProfile& m) {
    bool frameChanged = m.stepsPerUnitX != m_.stepsPerUnitX || m.stepsPerUnitY != m_.stepsPerUnitY ||
                        m.invertX != m_.invertX || m.invertY != m_.invertY || m.driver != m_.driver;
    m_ = m;
    if (frameChanged && originSet_) invalidate("The machine profile changed; set a new drawing origin");
}

void PositionManager::setOrigin() {
    originX_ = physX_.load();
    originY_ = physY_.load();
    originSet_ = true;
    invalidReason_.clear();
}

void PositionManager::clearOrigin() {
    originSet_ = false;
    invalidReason_ = "The drawing origin was cleared";
}

void PositionManager::invalidate(const std::string& reason) {
    originSet_ = false;
    invalidReason_ = reason;
}

double PositionManager::physicalToLogicalX(int32_t px) const {
    double d = static_cast<double>(px - originX_) / m_.stepsPerUnitX;
    return m_.invertX ? -d : d;
}

double PositionManager::physicalToLogicalY(int32_t py) const {
    double d = static_cast<double>(py - originY_) / m_.stepsPerUnitY;
    return m_.invertY ? -d : d;
}

double PositionManager::logicalX() const { return physicalToLogicalX(physX_.load()); }
double PositionManager::logicalY() const { return physicalToLogicalY(physY_.load()); }

void PositionManager::logicalToPhysical(double lx, double ly, int32_t& px, int32_t& py) const {
    double sx = lx * m_.stepsPerUnitX, sy = ly * m_.stepsPerUnitY;
    px = originX_ + static_cast<int32_t>(std::lround(m_.invertX ? -sx : sx));
    py = originY_ + static_cast<int32_t>(std::lround(m_.invertY ? -sy : sy));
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
    return checkLogical(physicalToLogicalX(px), physicalToLogicalY(py));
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

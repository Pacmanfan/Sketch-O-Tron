#include "motion/profile.h"

#include <algorithm>
#include <cmath>

namespace sot {

double junctionSpeed(double ux0, double uy0, double ux1, double uy1, const Kinematics& k) {
    // cos of the angle between the incoming and outgoing directions.
    double c = ux0 * ux1 + uy0 * uy1;
    if (c > 0.999999) return k.maxSpeed;
    if (c < -0.999999) return k.minSpeed;
    // Junction-deviation model: the corner is rounded by a circle that
    // deviates at most junctionDeviation from the vertex.
    double sinHalf = std::sqrt(0.5 * (1.0 + c));          // sin(theta/2), theta = interior angle
    double r = k.junctionDeviation * sinHalf / (1.0 - sinHalf);
    double v = std::sqrt(std::max(0.0, k.accel * r));
    return std::min(k.maxSpeed, std::max(k.minSpeed, v));
}

double speedAt(double s, double length, double v0, double v1, const Kinematics& k) {
    if (s < 0) s = 0;
    if (s > length) s = length;
    double up = std::sqrt(v0 * v0 + 2.0 * k.accel * s);
    double down = std::sqrt(v1 * v1 + 2.0 * k.decel * (length - s));
    return std::max(k.minSpeed, std::min(k.maxSpeed, std::min(up, down)));
}

double segmentTime(double length, double v0, double v1, const Kinematics& k) {
    if (length <= 0) return 0;
    v0 = std::max(v0, k.minSpeed);
    v1 = std::max(v1, k.minSpeed);
    // Peak speed reachable when accelerating from v0 and still braking to v1.
    double peak2 = (2.0 * k.accel * k.decel * length + k.decel * v0 * v0 + k.accel * v1 * v1) / (k.accel + k.decel);
    double peak = std::min(k.maxSpeed, std::sqrt(std::max(peak2, 0.0)));
    peak = std::max(peak, std::max(v0, v1));
    double dAcc = (peak * peak - v0 * v0) / (2.0 * k.accel);
    double dDec = (peak * peak - v1 * v1) / (2.0 * k.decel);
    double dCruise = std::max(0.0, length - dAcc - dDec);
    double t = (peak - v0) / k.accel + (peak - v1) / k.decel + dCruise / peak;
    if (dAcc + dDec > length + 1e-9) {
        // The segment is too short for the planned speed change: constant mean speed.
        t = length / std::max(k.minSpeed, 0.5 * (v0 + v1));
    }
    return t;
}

void planVertexSpeeds(const std::vector<double>& x, const std::vector<double>& y, const Kinematics& k,
                      std::vector<double>& speeds) {
    const size_t n = x.size();
    speeds.assign(n, k.minSpeed);
    if (n < 3) return;
    std::vector<double> len(n - 1);
    for (size_t i = 0; i + 1 < n; i++) len[i] = std::hypot(x[i + 1] - x[i], y[i + 1] - y[i]);
    for (size_t i = 1; i + 1 < n; i++) {
        if (len[i - 1] <= 0 || len[i] <= 0) continue;
        speeds[i] = junctionSpeed((x[i] - x[i - 1]) / len[i - 1], (y[i] - y[i - 1]) / len[i - 1],
                                  (x[i + 1] - x[i]) / len[i], (y[i + 1] - y[i]) / len[i], k);
    }
    for (size_t i = n - 1; i-- > 0;)   // backward: can we still brake in time?
        speeds[i] = std::min(speeds[i], std::sqrt(speeds[i + 1] * speeds[i + 1] + 2.0 * k.decel * len[i]));
    for (size_t i = 1; i < n; i++)     // forward: can we get that fast?
        speeds[i] = std::min(speeds[i], std::sqrt(speeds[i - 1] * speeds[i - 1] + 2.0 * k.accel * len[i - 1]));
}

double estimatePathTime(const std::vector<double>& x, const std::vector<double>& y, const Kinematics& k) {
    if (x.size() < 2) return 0;
    std::vector<double> v;
    planVertexSpeeds(x, y, k, v);
    double t = 0;
    for (size_t i = 0; i + 1 < x.size(); i++) t += segmentTime(std::hypot(x[i + 1] - x[i], y[i + 1] - y[i]), v[i], v[i + 1], k);
    return t;
}

}  // namespace sot

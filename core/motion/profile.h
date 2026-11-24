// Sketch-O-Tron — motion kinematics shared by the motion engine and the
// drawing-time estimator: trapezoidal speed profiles with junction speeds.
// Pure functions, no state, units are whatever the caller uses consistently
// (the engine uses steps, the estimator drawing units).
#pragma once
#include <cstddef>
#include <vector>

namespace sot {

struct Kinematics {
    double maxSpeed = 400;       // units/s
    double accel = 800;          // units/s^2
    double decel = 800;          // units/s^2
    double minSpeed = 20;        // start/stop speed, units/s
    double junctionDeviation = 0.5;   // cornering tolerance (movement smoothing), units
};

// Highest speed at which the corner between two unit direction vectors can
// be taken. Straight continuation returns maxSpeed, a reversal minSpeed.
double junctionSpeed(double ux0, double uy0, double ux1, double uy1, const Kinematics& k);

// Time to cover `length` entering at v0 and leaving at v1 under the limits.
double segmentTime(double length, double v0, double v1, const Kinematics& k);

// Speed at distance s into a segment of the given length (entry v0, exit v1).
double speedAt(double s, double length, double v0, double v1, const Kinematics& k);

// Plans entry speeds for a polyline (x[i], y[i]) starting and ending at
// minSpeed, with full look-ahead. speeds[i] is the speed at vertex i.
void planVertexSpeeds(const std::vector<double>& x, const std::vector<double>& y, const Kinematics& k,
                      std::vector<double>& speeds);

// Total time to draw the polyline.
double estimatePathTime(const std::vector<double>& x, const std::vector<double>& y, const Kinematics& k);

}  // namespace sot

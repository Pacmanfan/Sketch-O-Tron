// Sketch-O-Tron — touch calibration arithmetic (portable).
//
// A resistive touch controller reports two raw channel values (u, v). A
// TouchCalibration (core/hal/hal.h) says how they map to screen pixels. The
// calibration is computed from four presses on targets near the corners.
#pragma once
#include "common/status.h"
#include "hal/hal.h"

namespace sot {

// Distance of the calibration targets from the screen edges, in pixels.
constexpr int kTouchCalInset = 20;

// Screen position of calibration target i: 0 top-left, 1 top-right,
// 2 bottom-right, 3 bottom-left.
void touchCalTarget(int index, int screenW, int screenH, int& x, int& y);

// Computes the calibration from the raw readings taken at the four targets
// (same order as touchCalTarget). Fails, leaving `out` unchanged, when the
// readings do not describe a rectangle: too little travel on an axis or
// opposite sides that disagree.
Status computeTouchCalibration(const RawTouch corners[4], int screenW, int screenH, TouchCalibration& out);

// Raw reading -> screen pixel, clamped to the screen.
void mapTouch(const TouchCalibration& cal, int u, int v, int screenW, int screenH, int& x, int& y);

}  // namespace sot

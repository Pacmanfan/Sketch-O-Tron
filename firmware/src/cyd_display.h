// Sketch-O-Tron firmware — CYD display and touch bring-up.
#pragma once
#include <cstdint>

#include "lvgl.h"

namespace sot {

// Initializes LVGL, the panel and the touch controller. Returns the LVGL
// display (320x240 landscape) or nullptr when memory for the draw buffer is
// not available.
lv_display_t* cydDisplayBegin();

// True once the touch controller has returned a plausible conversion (it is
// polled only while the pen-interrupt line reports a touch).
bool cydTouchResponding();
// Raw 12-bit touch reading, for calibration diagnostics. False when not pressed.
bool cydTouchRaw(uint16_t& x, uint16_t& y);
// Presses the screen at (x, y) for the given time, as if touched (bring-up
// and automated checks over the serial console).
void cydInjectTouch(int x, int y, uint32_t durationMs);

}  // namespace sot

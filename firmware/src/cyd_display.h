// Sketch-O-Tron firmware — CYD display and touch bring-up.
#pragma once
#include <Arduino.h>
#include <cstdint>

#include "hal/hal.h"
#include "lvgl.h"

namespace sot {

// Which board variant the firmware is running on (firmware/include/board.h).
struct CydBoard {
    bool capacitive;       // GT911 on I2C instead of the XPT2046
    uint8_t touchAddress;  // GT911 I2C address (capacitive only)
    int backlightPin;
    int backlightPin2;     // second backlight pin driven as well, or -1
    int panel;             // 1 = ILI9341, 2 = ST7789 (configured, not detected)
    bool bgr, invert;
    const char* profile;   // text for logs and diagnostics
    bool motorBus;         // V3: IO21/IO22 free for the MCP23017 motor bus (board.h SOT_MOTOR_BUS)
};
// Detects the variant on first use (probes for the GT911) and returns it.
const CydBoard& cydBoard();

// Initializes LVGL, the panel and the touch controller. Returns the LVGL
// display (320x240 landscape) or nullptr when memory for the draw buffer is
// not available.
lv_display_t* cydDisplayBegin();

// True once the touch controller has returned a plausible conversion (it is
// polled only while the pen-interrupt line reports a touch).
bool cydTouchResponding();
// Raw touch reading for calibration diagnostics: 12-bit ADC values on the
// resistive board, panel coordinates on the capacitive one. False when not pressed.
bool cydTouchRaw(uint16_t& x, uint16_t& y);
// Presses the screen at (x, y) for the given time, as if touched (bring-up
// and automated checks over the serial console).
void cydInjectTouch(int x, int y, uint32_t durationMs);

// Reads `count` raw bytes of a panel register (bring-up diagnostics: which
// controller is fitted and whether it accepted the initialization).
void cydPanelReadRaw(uint8_t command, uint8_t* out, size_t count);

// Calibration access to the resistive panel for the touchscreen interface.
// Raw readings: u = the controller's 0x90 channel, v = its 0xD0 channel.
class CydTouchCalibrator : public ITouchCalibrator {
public:
    bool readRaw(RawTouch& raw) override;
    void applyCalibration(const TouchCalibration& cal) override;
};

// Scans the capacitive-touch I2C pins and prints what answers (bring-up).
void cydTouchBusScan(Print& out);
// Reads an XPT2046 on its own pins and on the display bus (bring-up).
void cydTouchSpiProbe(Print& out);
// Switches colour inversion of the panel (bring-up; not stored).
void cydPanelSetInvert(bool on);

}  // namespace sot

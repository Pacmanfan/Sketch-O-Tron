// Sketch-O-Tron firmware — LVGL display and touch drivers for the CYD.
// Display: ILI9341 or ST7789 on HSPI through LVGL's generic MIPI driver.
// Touch: XPT2046 resistive controller on its own pins (software SPI), or a GT911
// capacitive controller on I2C; the variant is detected at start-up.
#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>

#include "board.h"
#include "configuration/touch_calibration.h"
#include "cyd_display.h"
#include "lvgl.h"
#include "src/drivers/display/ili9341/lv_ili9341.h"
#include "src/drivers/display/st7789/lv_st7789.h"

namespace sot {

namespace {
SPIClass tftSpi(HSPI);
const SPISettings kTftSettings(SOT_TFT_SPI_HZ, MSBFIRST, SPI_MODE0);
const SPISettings kTouchSettings(2000000, MSBFIRST, SPI_MODE0);
// Partial rendering: 1/16 of the screen per buffer keeps RAM use at 9.6 KB.
const size_t kDrawBufPixels = SOT_SCREEN_WIDTH * (SOT_SCREEN_HEIGHT / 16);
uint8_t* drawBuf = nullptr;
bool touchResponding = false;
// Built-in calibration of the resistive panel (board.h); replaced at run time
// by the one made on the device (Settings, Display).
const TouchCalibration kBuiltinCal = [] {
    TouchCalibration c;
    c.valid = true;
    c.xMin = SOT_TOUCH_X_MIN;
    c.xMax = SOT_TOUCH_X_MAX;
    c.yMin = SOT_TOUCH_Y_MIN;
    c.yMax = SOT_TOUCH_Y_MAX;
    c.swapXY = SOT_TOUCH_SWAP_XY;
    // The defaults are given for rotation 90; with the picture turned by 180
    // degrees (270) both directions of the resistive panel are the other way round.
    c.invertX = (SOT_TOUCH_INVERT_X != 0) != (SOT_DISPLAY_ROTATION == 270);
    c.invertY = (SOT_TOUCH_INVERT_Y != 0) != (SOT_DISPLAY_ROTATION == 270);
    return c;
}();
TouchCalibration touchCal = kBuiltinCal;
CydBoard board = {};
bool boardKnown = false;
lv_display_t* lvDisplay = nullptr;
int injectX = 0, injectY = 0;
uint32_t injectUntil = 0;

void sendCmd(lv_display_t*, const uint8_t* cmd, size_t cmdSize, const uint8_t* param, size_t paramSize) {
    tftSpi.beginTransaction(kTftSettings);
    digitalWrite(SOT_TFT_CS, LOW);
    digitalWrite(SOT_TFT_DC, LOW);
    tftSpi.writeBytes(cmd, cmdSize);
    digitalWrite(SOT_TFT_DC, HIGH);
    if (paramSize) tftSpi.writeBytes(param, paramSize);
    digitalWrite(SOT_TFT_CS, HIGH);
    tftSpi.endTransaction();
}

void sendColor(lv_display_t* disp, const uint8_t* cmd, size_t cmdSize, uint8_t* param, size_t paramSize) {
    lv_draw_sw_rgb565_swap(param, paramSize / 2);   // the panel expects big-endian RGB565
    tftSpi.beginTransaction(kTftSettings);
    digitalWrite(SOT_TFT_CS, LOW);
    digitalWrite(SOT_TFT_DC, LOW);
    tftSpi.writeBytes(cmd, cmdSize);
    digitalWrite(SOT_TFT_DC, HIGH);
    tftSpi.writeBytes(param, paramSize);
    digitalWrite(SOT_TFT_CS, HIGH);
    tftSpi.endTransaction();
    lv_display_flush_ready(disp);
}

// Software SPI to the XPT2046 (mode 0, most significant bit first). The
// controller's pins are not on a hardware bus any more: the second hardware
// bus belongs to the memory card. The half period of 2 us keeps the clock
// well inside the controller's limit (2 MHz) whatever the CPU is doing.
inline void touchClockPulse() {
    digitalWrite(SOT_TOUCH_SCK, HIGH);
    delayMicroseconds(2);
    digitalWrite(SOT_TOUCH_SCK, LOW);
    delayMicroseconds(2);
}
void touchWrite8(uint8_t v) {
    for (int i = 7; i >= 0; i--) {
        digitalWrite(SOT_TOUCH_MOSI, (v >> i) & 1);
        touchClockPulse();           // the controller samples on the rising edge
    }
    digitalWrite(SOT_TOUCH_MOSI, LOW);
}
uint16_t touchRead16() {
    uint16_t v = 0;
    for (int i = 0; i < 16; i++) {
        digitalWrite(SOT_TOUCH_SCK, HIGH);
        delayMicroseconds(2);
        v = static_cast<uint16_t>((v << 1) | (digitalRead(SOT_TOUCH_MISO) ? 1 : 0));   // data is valid while the clock is high
        digitalWrite(SOT_TOUCH_SCK, LOW);
        delayMicroseconds(2);
    }
    return v;
}
void touchPinsBegin() {
    pinMode(SOT_TOUCH_CS, OUTPUT);
    digitalWrite(SOT_TOUCH_CS, HIGH);
    pinMode(SOT_TOUCH_SCK, OUTPUT);
    digitalWrite(SOT_TOUCH_SCK, LOW);
    pinMode(SOT_TOUCH_MOSI, OUTPUT);
    digitalWrite(SOT_TOUCH_MOSI, LOW);
    pinMode(SOT_TOUCH_MISO, INPUT);
    pinMode(SOT_TOUCH_IRQ, INPUT);
}

// One 12-bit conversion of the XPT2046 (differential mode, power-down between conversions).
uint16_t touchRead(uint8_t command) {
    touchWrite8(command);
    uint16_t v = touchRead16();
    return static_cast<uint16_t>(v >> 3) & 0x0FFF;
}

bool readTouchRaw(uint16_t& rx, uint16_t& ry) {
    // Pressure decides whether the panel is touched. The pen-interrupt line
    // is not used: it is not reliable on every board of this family.
    digitalWrite(SOT_TOUCH_CS, LOW);
    uint16_t z1 = touchRead(0xB0), z2 = touchRead(0xC0);
    int pressure = static_cast<int>(z1) + 4095 - static_cast<int>(z2);
    uint32_t sx = 0, sy = 0;
    touchRead(0xD0);   // settle
    for (int i = 0; i < 4; i++) {
        sx += touchRead(0xD0);
        sy += touchRead(0x90);
    }
    digitalWrite(SOT_TOUCH_CS, HIGH);
    if (z1 > 0 || z2 < 4095) touchResponding = true;
    if (pressure < 400) return false;
    rx = static_cast<uint16_t>(sx / 4);
    ry = static_cast<uint16_t>(sy / 4);
    return true;
}

// GT911 register access (16-bit register address, big-endian).
bool gtRead(uint8_t addr, uint16_t reg, uint8_t* out, size_t count) {
    Wire.beginTransmission(addr);
    Wire.write(static_cast<uint8_t>(reg >> 8));
    Wire.write(static_cast<uint8_t>(reg & 0xFF));
    if (Wire.endTransmission() != 0) return false;
    if (Wire.requestFrom(addr, count) != count) return false;
    for (size_t i = 0; i < count; i++) out[i] = static_cast<uint8_t>(Wire.read());
    return true;
}

// One GT911 poll. Returns true when the controller had a new report; then
// `pressed` and the position (panel-native portrait frame) are updated.
bool readTouchGt911(bool& pressed, int& nx, int& ny) {
    uint8_t status = 0;
    if (!gtRead(board.touchAddress, 0x814E, &status, 1) || !(status & 0x80)) return false;
    pressed = (status & 0x0F) > 0;
    uint8_t p[4];
    if (pressed && gtRead(board.touchAddress, 0x8150, p, 4)) {
        nx = p[0] | (p[1] << 8);
        ny = p[2] | (p[3] << 8);
        if (SOT_CAP_TOUCH_INVERT_X) nx = SOT_SCREEN_HEIGHT - 1 - nx;
        if (SOT_CAP_TOUCH_INVERT_Y) ny = SOT_SCREEN_WIDTH - 1 - ny;
        nx = constrain(nx, 0, SOT_SCREEN_HEIGHT - 1);
        ny = constrain(ny, 0, SOT_SCREEN_WIDTH - 1);
    } else {
        pressed = false;
    }
    Wire.beginTransmission(board.touchAddress);   // acknowledge the report
    Wire.write(0x81);
    Wire.write(0x4E);
    Wire.write(0x00);
    Wire.endTransmission();
    return true;
}

void touchReadCapCb(lv_indev_t*, lv_indev_data_t* data) {
    // LVGL expects pointer positions in the panel's native portrait frame
    // and rotates them itself; the GT911 reports in that frame.
    static int nx = 0, ny = 0;
    static bool pressed = false;
    if (injectUntil && millis() < injectUntil) {
        // Injected taps are given in landscape screen coordinates.
#if SOT_DISPLAY_ROTATION == 270
        nx = SOT_SCREEN_HEIGHT - 1 - injectY;
        ny = injectX;
#else
        nx = injectY;
        ny = SOT_SCREEN_WIDTH - 1 - injectX;
#endif
        data->state = LV_INDEV_STATE_PRESSED;
    } else {
        readTouchGt911(pressed, nx, ny);   // no new report: keep the last state
        data->state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    }
    data->point.x = nx;
    data->point.y = ny;
}

void touchReadCb(lv_indev_t*, lv_indev_data_t* data) {
    // Position in landscape screen coordinates (320 x 240).
    static int lastX = 0, lastY = 0;
    uint16_t rx, ry;
    if (injectUntil && millis() < injectUntil) {
        lastX = injectX;
        lastY = injectY;
        data->state = LV_INDEV_STATE_PRESSED;
    } else if (readTouchRaw(rx, ry)) {
        // u = the 0x90 channel, v = the 0xD0 channel (see CydTouchCalibrator).
        mapTouch(touchCal, ry, rx, SOT_SCREEN_WIDTH, SOT_SCREEN_HEIGHT, lastX, lastY);
        data->state = LV_INDEV_STATE_PRESSED;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
    // LVGL rotates pointer coordinates itself for a rotated display and
    // expects them in the panel's native (240 x 320 portrait) frame: undo
    // that rotation here so a landscape position stays where it is.
#if SOT_DISPLAY_ROTATION == 270
    data->point.x = SOT_SCREEN_HEIGHT - 1 - lastY;
    data->point.y = lastX;
#else
    data->point.x = lastY;
    data->point.y = SOT_SCREEN_WIDTH - 1 - lastX;
#endif
}

uint32_t tickCb() { return millis(); }
}  // namespace

const CydBoard& cydBoard() {
    if (boardKnown) return board;
    boardKnown = true;
    // Capacitive boards hold a GT911 on I2C whose reset line is IO25. On the
    // resistive board the same three pins are the XPT2046's clock, data-in
    // and chip select, which ignore this probe.
    pinMode(SOT_CAP_TOUCH_INT, INPUT);
    pinMode(SOT_CAP_TOUCH_RST, OUTPUT);
    digitalWrite(SOT_CAP_TOUCH_RST, LOW);
    delay(10);
    digitalWrite(SOT_CAP_TOUCH_RST, HIGH);
    delay(80);
    Wire.begin(SOT_CAP_TOUCH_SDA, SOT_CAP_TOUCH_SCL, 400000);
    Wire.setTimeOut(20);
    uint8_t id[3];
    for (uint8_t addr : {uint8_t(0x5D), uint8_t(0x14)}) {
        if (gtRead(addr, 0x8140, id, 3) && id[0] == '9' && id[1] == '1' && id[2] == '1') {
            board.capacitive = true;
            board.touchAddress = addr;
            break;
        }
    }
    if (board.capacitive) {
        board.backlightPin = SOT_CAP_TFT_BACKLIGHT;
        board.backlightPin2 = -1;
        board.motorBus = false;   // IO21 is the GT911 interrupt here
        board.panel = SOT_CAP_PANEL;
        board.bgr = SOT_CAP_PANEL_BGR;
        board.invert = SOT_CAP_PANEL_INVERT;
        board.profile = SOT_CAP_PANEL == 2 ? "CYD 240x320, GT911 capacitive touch (ST7789)" : "CYD 240x320, GT911 capacitive touch (ILI9341)";
        touchResponding = true;
    } else {
        Wire.end();
        pinMode(SOT_CAP_TOUCH_RST, INPUT);
#if SOT_MOTOR_BUS && (SOT_TFT_BACKLIGHT2 >= 0)
        // V3 (ADR-000209): IO21 is the MCP23017's SDA, so only IO27 is driven
        // as the backlight (verified on the owner's board). A board whose
        // backlight is on IO21 builds with -D SOT_MOTOR_BUS=0.
        board.backlightPin = SOT_TFT_BACKLIGHT2;
        board.backlightPin2 = -1;
        board.motorBus = true;
#else
        board.backlightPin = SOT_TFT_BACKLIGHT;
        board.backlightPin2 = SOT_TFT_BACKLIGHT2;
        board.motorBus = false;
#endif
        board.panel = SOT_PANEL;
        board.bgr = SOT_PANEL_BGR;
        board.invert = SOT_PANEL_INVERT;
        board.profile = SOT_PANEL == 2 ? "ESP32-2432S028R (ST7789)" : "ESP32-2432S028R (ILI9341)";
    }
    return board;
}

lv_display_t* cydDisplayBegin() {
    cydBoard();
    pinMode(SOT_TFT_CS, OUTPUT);
    pinMode(SOT_TFT_DC, OUTPUT);
    digitalWrite(SOT_TFT_CS, HIGH);
    tftSpi.begin(SOT_TFT_SCK, SOT_TFT_MISO, SOT_TFT_MOSI, -1);
    if (!board.capacitive) {
        touchPinsBegin();
    }

    lv_init();
    lv_tick_set_cb(tickCb);
    uint32_t flags = 0;
    if (board.bgr) flags |= LV_LCD_FLAG_BGR;
    if (SOT_PANEL_MIRROR_X) flags |= LV_LCD_FLAG_MIRROR_X;
    if (SOT_PANEL_MIRROR_Y) flags |= LV_LCD_FLAG_MIRROR_Y;
    lv_display_t* disp = board.panel == 2 ? lv_st7789_create(240, 320, static_cast<lv_lcd_flag_t>(flags), sendCmd, sendColor)
                                          : lv_ili9341_create(240, 320, static_cast<lv_lcd_flag_t>(flags), sendCmd, sendColor);
    if (!disp) return nullptr;
    lvDisplay = disp;
    if (board.invert) cydPanelSetInvert(true);
    lv_display_set_rotation(disp, SOT_DISPLAY_ROTATION == 270 ? LV_DISPLAY_ROTATION_270 : LV_DISPLAY_ROTATION_90);
    drawBuf = static_cast<uint8_t*>(heap_caps_malloc(kDrawBufPixels * 2, MALLOC_CAP_DMA));
    if (!drawBuf) return nullptr;
    lv_display_set_buffers(disp, drawBuf, nullptr, kDrawBufPixels * 2, LV_DISPLAY_RENDER_MODE_PARTIAL);

    lv_indev_t* indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, board.capacitive ? touchReadCapCb : touchReadCb);
    lv_indev_set_display(indev, disp);
    return disp;
}

// Reads raw bytes back from the panel controller (slow clock). The first
// data bit of multi-byte reads is a dummy clock on these controllers, so
// the bytes are printed raw and interpreted by the reader.
void cydPanelReadRaw(uint8_t command, uint8_t* out, size_t count) {
    const SPISettings slow(1000000, MSBFIRST, SPI_MODE0);
    tftSpi.beginTransaction(slow);
    digitalWrite(SOT_TFT_CS, LOW);
    digitalWrite(SOT_TFT_DC, LOW);
    tftSpi.transfer(command);
    digitalWrite(SOT_TFT_DC, HIGH);
    for (size_t i = 0; i < count; i++) out[i] = tftSpi.transfer(0);
    digitalWrite(SOT_TFT_CS, HIGH);
    tftSpi.endTransaction();
}

void cydTouchBusScan(Print& out) {
    // Bring-up: look for any I2C touch controller on the capacitive pins.
    // On a resistive board this takes the pins away from the XPT2046 until restart.
    pinMode(SOT_CAP_TOUCH_RST, OUTPUT);
    digitalWrite(SOT_CAP_TOUCH_RST, LOW);
    delay(10);
    digitalWrite(SOT_CAP_TOUCH_RST, HIGH);
    delay(120);
    Wire.end();
    Wire.begin(SOT_CAP_TOUCH_SDA, SOT_CAP_TOUCH_SCL, 100000);
    Wire.setTimeOut(20);
    int found = 0;
    for (int a = 8; a < 120; a++) {
        Wire.beginTransmission(a);
        if (Wire.endTransmission() != 0) continue;
        found++;
        out.printf("i2c device at 0x%02X:", a);
        // First registers with an 8-bit register address (CST8xx, FT6x36 style).
        Wire.beginTransmission(a);
        Wire.write(0xA0);
        Wire.endTransmission(false);
        Wire.requestFrom(a, 16);
        while (Wire.available()) out.printf(" %02X", Wire.read());
        out.println();
    }
    out.printf("i2c scan done, %d device(s)\n", found);
}

void cydTouchSpiProbe(Print& out) {
    // Bring-up: ask an XPT2046 for pressure and temperature on its own pins
    // (software SPI) and on the display bus. A fitted controller returns
    // non-zero values; no controller reads 0.
    touchPinsBegin();
    {
        digitalWrite(SOT_TOUCH_CS, LOW);
        auto rd = [&](uint8_t c) { return static_cast<unsigned>(touchRead(c)); };
        unsigned z1 = rd(0xB1), z2 = rd(0xC1), t = rd(0x87), x = rd(0xD1), y = rd(0x91);
        rd(0x90);   // power down, PENIRQ enabled again
        digitalWrite(SOT_TOUCH_CS, HIGH);
        out.printf("xpt2046 on own pins 25/32/39 (software SPI): z1 %u z2 %u temp %u x %u y %u\n", z1, z2, t, x, y);
    }
    {
        tftSpi.beginTransaction(kTouchSettings);
        digitalWrite(SOT_TOUCH_CS, LOW);
        auto rd = [&](uint8_t c) { tftSpi.transfer(c); return static_cast<unsigned>((tftSpi.transfer16(0) >> 3) & 0x0FFF); };
        unsigned z1 = rd(0xB1), z2 = rd(0xC1), t = rd(0x87), x = rd(0xD1), y = rd(0x91);
        rd(0x90);
        digitalWrite(SOT_TOUCH_CS, HIGH);
        tftSpi.endTransaction();
        out.printf("xpt2046 on display bus 14/13/12: z1 %u z2 %u temp %u x %u y %u\n", z1, z2, t, x, y);
    }
    out.printf("penirq (IO%d) %d\n", SOT_TOUCH_IRQ, digitalRead(SOT_TOUCH_IRQ));
}

bool cydTouchResponding() { return touchResponding; }

bool cydTouchRaw(uint16_t& x, uint16_t& y) {
    if (!board.capacitive) return readTouchRaw(x, y);
    bool pressed = false;
    int nx = 0, ny = 0;
    if (!readTouchGt911(pressed, nx, ny) || !pressed) return false;
    x = static_cast<uint16_t>(nx);
    y = static_cast<uint16_t>(ny);
    return true;
}

bool CydTouchCalibrator::readRaw(RawTouch& raw) {
    uint16_t rx, ry;
    if (board.capacitive || !readTouchRaw(rx, ry)) return false;
    raw.u = ry;
    raw.v = rx;
    return true;
}

void CydTouchCalibrator::applyCalibration(const TouchCalibration& cal) { touchCal = cal.valid ? cal : kBuiltinCal; }

void cydPanelSetInvert(bool on) {
    if (!lvDisplay) return;
    if (board.panel == 2) lv_st7789_set_invert(lvDisplay, on);
    else lv_ili9341_set_invert(lvDisplay, on);
}

void cydInjectTouch(int x, int y, uint32_t durationMs) {
    injectX = x;
    injectY = y;
    injectUntil = millis() + durationMs;
}

}  // namespace sot

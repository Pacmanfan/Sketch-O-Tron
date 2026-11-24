// Sketch-O-Tron firmware — LVGL display and touch drivers for the CYD.
// Display: ILI9341 (or ST7789) on HSPI through LVGL's generic MIPI driver.
// Touch: XPT2046 resistive controller on its own SPI pins.
#include <Arduino.h>
#include <SPI.h>

#include "board.h"
#include "cyd_display.h"
#include "lvgl.h"
#include "src/drivers/display/ili9341/lv_ili9341.h"
#include "src/drivers/display/st7789/lv_st7789.h"

namespace sot {

namespace {
SPIClass tftSpi(HSPI);
SPIClass touchSpi(VSPI);
const SPISettings kTftSettings(SOT_TFT_SPI_HZ, MSBFIRST, SPI_MODE0);
const SPISettings kTouchSettings(2000000, MSBFIRST, SPI_MODE0);
// Partial rendering: 1/16 of the screen per buffer keeps RAM use at 9.6 KB.
const size_t kDrawBufPixels = SOT_SCREEN_WIDTH * (SOT_SCREEN_HEIGHT / 16);
uint8_t* drawBuf = nullptr;
bool touchResponding = false;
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

// One 12-bit conversion of the XPT2046 (differential mode, power-down between conversions).
uint16_t touchRead(uint8_t command) {
    touchSpi.transfer(command);
    uint16_t v = touchSpi.transfer16(0);
    return static_cast<uint16_t>(v >> 3) & 0x0FFF;
}

bool readTouchRaw(uint16_t& rx, uint16_t& ry) {
    if (digitalRead(SOT_TOUCH_IRQ) == HIGH) return false;   // PENIRQ is low while pressed
    touchSpi.beginTransaction(kTouchSettings);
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
    touchSpi.endTransaction();
    if (z1 > 0 || z2 < 4095) touchResponding = true;
    if (pressure < 400) return false;
    rx = static_cast<uint16_t>(sx / 4);
    ry = static_cast<uint16_t>(sy / 4);
    return true;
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
        // The 0x90 channel runs along the long (320 px) side in landscape.
        long a = SOT_TOUCH_SWAP_XY ? rx : ry, b = SOT_TOUCH_SWAP_XY ? ry : rx;
        long x = map(a, SOT_TOUCH_X_MIN, SOT_TOUCH_X_MAX, 0, SOT_SCREEN_WIDTH - 1);
        long y = map(b, SOT_TOUCH_Y_MIN, SOT_TOUCH_Y_MAX, 0, SOT_SCREEN_HEIGHT - 1);
        if (SOT_TOUCH_INVERT_X) x = SOT_SCREEN_WIDTH - 1 - x;
        if (SOT_TOUCH_INVERT_Y) y = SOT_SCREEN_HEIGHT - 1 - y;
        lastX = constrain(x, 0, SOT_SCREEN_WIDTH - 1);
        lastY = constrain(y, 0, SOT_SCREEN_HEIGHT - 1);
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

lv_display_t* cydDisplayBegin() {
    pinMode(SOT_TFT_CS, OUTPUT);
    pinMode(SOT_TFT_DC, OUTPUT);
    digitalWrite(SOT_TFT_CS, HIGH);
    tftSpi.begin(SOT_TFT_SCK, SOT_TFT_MISO, SOT_TFT_MOSI, -1);
    pinMode(SOT_TOUCH_CS, OUTPUT);
    digitalWrite(SOT_TOUCH_CS, HIGH);
    pinMode(SOT_TOUCH_IRQ, INPUT);
    touchSpi.begin(SOT_TOUCH_SCK, SOT_TOUCH_MISO, SOT_TOUCH_MOSI, -1);

    lv_init();
    lv_tick_set_cb(tickCb);
    uint32_t flags = 0;
    if (SOT_PANEL_BGR) flags |= LV_LCD_FLAG_BGR;
    if (SOT_PANEL_MIRROR_X) flags |= LV_LCD_FLAG_MIRROR_X;
    if (SOT_PANEL_MIRROR_Y) flags |= LV_LCD_FLAG_MIRROR_Y;
#if SOT_PANEL == 2
    lv_display_t* disp = lv_st7789_create(240, 320, static_cast<lv_lcd_flag_t>(flags), sendCmd, sendColor);
#else
    lv_display_t* disp = lv_ili9341_create(240, 320, static_cast<lv_lcd_flag_t>(flags), sendCmd, sendColor);
#endif
    if (!disp) return nullptr;
    if (SOT_PANEL_INVERT) {
#if SOT_PANEL == 2
        lv_st7789_set_invert(disp, true);
#else
        lv_ili9341_set_invert(disp, true);
#endif
    }
    lv_display_set_rotation(disp, SOT_DISPLAY_ROTATION == 270 ? LV_DISPLAY_ROTATION_270 : LV_DISPLAY_ROTATION_90);
    drawBuf = static_cast<uint8_t*>(heap_caps_malloc(kDrawBufPixels * 2, MALLOC_CAP_DMA));
    if (!drawBuf) return nullptr;
    lv_display_set_buffers(disp, drawBuf, nullptr, kDrawBufPixels * 2, LV_DISPLAY_RENDER_MODE_PARTIAL);

    lv_indev_t* indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, touchReadCb);
    lv_indev_set_display(indev, disp);
    return disp;
}

bool cydTouchResponding() { return touchResponding; }

bool cydTouchRaw(uint16_t& x, uint16_t& y) { return readTouchRaw(x, y); }

void cydInjectTouch(int x, int y, uint32_t durationMs) {
    injectX = x;
    injectY = y;
    injectUntil = millis() + durationMs;
}

}  // namespace sot

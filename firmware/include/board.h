// Sketch-O-Tron firmware — board profile of the ESP32-2432S028R ("CYD",
// 2.8-inch resistive touch, single micro-USB variant).
//
// These are the board's own, fixed connections (display, touch, backlight).
// Sources: the manufacturer's specification/schematic package and the
// community pin table (docs/CYD_CONFIGURATION.md lists them and what was
// verified on the actual board). They are NOT motor pins: the firmware
// defines no stepper GPIO at all. The only pins left free on this board are
// IO22, IO27 and input-only IO35 (plus pins borrowed from the SD slot, RGB
// LED or serial port), which is a constraint for the motor hardware decision.
//
// Panel variants differ between production batches. Each PlatformIO
// environment selects one with -D flags; override individual values with
// build flags when a board behaves differently.
#pragma once

// ---- Display (HSPI) -----------------------------------------------------------
#define SOT_TFT_SCK 14
#define SOT_TFT_MOSI 13
#define SOT_TFT_MISO 12
#define SOT_TFT_CS 15
#define SOT_TFT_DC 2
#define SOT_TFT_BACKLIGHT 21
#ifndef SOT_TFT_SPI_HZ
#define SOT_TFT_SPI_HZ 40000000
#endif

// Panel controller: 1 = ILI9341 (default for the single-USB board), 2 = ST7789 (seen on two-USB boards).
#ifndef SOT_PANEL
#define SOT_PANEL 1
#endif
// Landscape orientation: LVGL rotation of the natively portrait 240x320 panel (90 or 270).
#ifndef SOT_DISPLAY_ROTATION
#define SOT_DISPLAY_ROTATION 90
#endif
// Colour order and mirroring corrections (0/1).
#ifndef SOT_PANEL_BGR
#define SOT_PANEL_BGR 1
#endif
#ifndef SOT_PANEL_MIRROR_X
#define SOT_PANEL_MIRROR_X 0
#endif
#ifndef SOT_PANEL_MIRROR_Y
#define SOT_PANEL_MIRROR_Y 0
#endif
#ifndef SOT_PANEL_INVERT
#define SOT_PANEL_INVERT 0
#endif

// ---- Resistive touch controller XPT2046 (its own SPI pins) ------------------
#define SOT_TOUCH_SCK 25
#define SOT_TOUCH_MOSI 32
#define SOT_TOUCH_MISO 39
#define SOT_TOUCH_CS 33
#define SOT_TOUCH_IRQ 36
// Raw ADC range and axis mapping for the landscape orientation above.
// Typical values for this board; fixed in V1 (no on-device calibration).
#ifndef SOT_TOUCH_X_MIN
#define SOT_TOUCH_X_MIN 200
#define SOT_TOUCH_X_MAX 3700
#define SOT_TOUCH_Y_MIN 240
#define SOT_TOUCH_Y_MAX 3800
#endif
#ifndef SOT_TOUCH_SWAP_XY
#define SOT_TOUCH_SWAP_XY 0
#endif
#ifndef SOT_TOUCH_INVERT_X
#define SOT_TOUCH_INVERT_X 0
#endif
#ifndef SOT_TOUCH_INVERT_Y
#define SOT_TOUCH_INVERT_Y 0
#endif

#define SOT_SCREEN_WIDTH 320
#define SOT_SCREEN_HEIGHT 240

#if SOT_PANEL == 2
#define SOT_HARDWARE_PROFILE "ESP32-2432S028R (ST7789)"
#else
#define SOT_HARDWARE_PROFILE "ESP32-2432S028R (ILI9341)"
#endif

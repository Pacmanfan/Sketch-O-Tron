// Sketch-O-Tron firmware — board profiles of the 240 x 320 "CYD" boards.
//
// Two variants are supported by one firmware image and told apart at
// start-up (cydBoard() in cyd_display.cpp):
//   * resistive: ESP32-2432S028R — XPT2046 touch on its own SPI pins,
//     backlight on IO21;
//   * capacitive: boards with a GT911 touch controller on I2C (IO33/IO32,
//     reset IO25, interrupt IO21) and the backlight on IO27, e.g. the
//     ESP32-2432S032C. Detected by the GT911 answering on I2C.
//
// These are the board's own, fixed connections (display, touch, backlight).
// Sources: the manufacturer's specification/schematic package and the
// community pin table (docs/CYD_CONFIGURATION.md lists them and what was
// verified on the actual board). They are NOT motor pins: the firmware
// defines no stepper GPIO at all. V3 puts the motor drivers behind an
// MCP23017 on IO21/IO22 (SOT_MOTOR_BUS below); input-only IO35 stays free.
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
#define SOT_TFT_BACKLIGHT 21       // resistive variant
// Some resistive boards have the backlight on IO27 instead and cannot be told
// apart, so both pins are driven. Build with -D SOT_TFT_BACKLIGHT2=-1 to keep
// IO27 free on a board whose backlight is on IO21.
#ifndef SOT_TFT_BACKLIGHT2
#define SOT_TFT_BACKLIGHT2 27
#endif
#define SOT_CAP_TFT_BACKLIGHT 27   // capacitive variant (IO21 is the touch interrupt there)

// ---- V3 motor bus: the MCP23017 on connector P3 (hardware/electrical/v3/, ADR-000209)
// 1: I2C on IO21 (SDA) and IO22 (SCL) for the MCP23017 that drives STEP, DIR
// and ENABLE of both A4988 drivers (their MS1-MS3 are wired for half step,
// ADR-000210). The resistive board's backlight
// is then driven on IO27 only (the owner's board, verified); a board whose
// backlight is on IO21 builds with -D SOT_MOTOR_BUS=0 and has no motor
// output. The capacitive variant (IO21 = touch interrupt) never gets the bus.
// The CYD itself drives no STEP or DIR pin: those are MCP23017 outputs
// (core/hal/mcp23017.h, v3pins).
#ifndef SOT_MOTOR_BUS
#define SOT_MOTOR_BUS 1
#endif
#define SOT_MOTOR_SDA 21
#define SOT_MOTOR_SCL 22
#ifndef SOT_MOTOR_I2C_HZ
#define SOT_MOTOR_I2C_HZ 400000    // fast mode; the MCP23017 is not run at 1.7 MHz at 3.3 V
#endif
#ifndef SOT_TFT_SPI_HZ
#define SOT_TFT_SPI_HZ 40000000
#endif

// Panel controller: 1 = ILI9341 (default for the single-USB board), 2 = ST7789 (seen on two-USB boards).
#ifndef SOT_PANEL
#define SOT_PANEL 1
#endif
// Landscape orientation: LVGL rotation of the natively portrait 240x320 panel (90 or 270).
// 270 is the orientation for the Sketch-O-Tron case (hardware/cad): the board lies with its
// USB end to the right and its microSD edge toward the user. 90 turns the picture by 180 degrees.
// The touch defaults below are given for 90 and are turned automatically for 270.
#ifndef SOT_DISPLAY_ROTATION
#define SOT_DISPLAY_ROTATION 270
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

// ---- Capacitive variant: panel and GT911 touch (I2C) -------------------------
// The panel controller cannot be identified by read-back on these boards,
// so it is configuration: 1 = ILI9341, 2 = ST7789.
#ifndef SOT_CAP_PANEL
#define SOT_CAP_PANEL 2
#endif
#ifndef SOT_CAP_PANEL_BGR
#define SOT_CAP_PANEL_BGR 0
#endif
#ifndef SOT_CAP_PANEL_INVERT
#define SOT_CAP_PANEL_INVERT 0
#endif
#define SOT_CAP_TOUCH_SDA 33
#define SOT_CAP_TOUCH_SCL 32
#define SOT_CAP_TOUCH_RST 25
#define SOT_CAP_TOUCH_INT 21
// The GT911 reports positions in the panel's native portrait frame (240 x 320).
#ifndef SOT_CAP_TOUCH_INVERT_X
#define SOT_CAP_TOUCH_INVERT_X 0
#endif
#ifndef SOT_CAP_TOUCH_INVERT_Y
#define SOT_CAP_TOUCH_INVERT_Y 0
#endif

// ---- Resistive touch controller XPT2046 (its own SPI pins) ------------------
#define SOT_TOUCH_SCK 25
#define SOT_TOUCH_MOSI 32
#define SOT_TOUCH_MISO 39
#define SOT_TOUCH_CS 33
#define SOT_TOUCH_IRQ 36

// --- microSD card slot ----------------------------------------------------------
// The card has the second hardware SPI bus (VSPI) to itself. The display uses
// HSPI, and the XPT2046 touch controller is therefore read by software SPI on
// its own pins above (a few readings per poll at about 250 kHz are plenty).
#define SOT_SD_CS 5
#define SOT_SD_SCK 18
#define SOT_SD_MISO 19
#define SOT_SD_MOSI 23
// Files that can be open on the card at once. Each costs about 4.5 KB of the
// one block the FAT driver takes while the card is mounted (22,792 B with 4,
// measured on the board; a sector buffer of 4 KB per file). Every operation
// but a read stream opens and closes its file under the card's lock, so at
// most one such file is open; the rest are read streams (a drawing, a
// browser download, a copy). Scratch files are on the internal store. 3
// leaves two read streams beside an operation; the `sd` command shows the
// most read streams that were open at once (REQ-CHAT-20261205-018).
#ifndef SOT_SD_MAX_FILES
#define SOT_SD_MAX_FILES 3
#endif
#ifndef SOT_SD_SPI_HZ
#define SOT_SD_SPI_HZ 20000000
#endif
// Raw ADC range and axis mapping for the landscape orientation above,
// measured on the development board by pressing the four corners
// (docs/CYD_CONFIGURATION.md). X uses the 0x90 channel, Y the 0xD0 channel.
// These are the built-in values; a calibration made on the device
// (Settings, Display) replaces them at run time.
#ifndef SOT_TOUCH_X_MIN
#define SOT_TOUCH_X_MIN 150
#define SOT_TOUCH_X_MAX 3680
#define SOT_TOUCH_Y_MIN 220
#define SOT_TOUCH_Y_MAX 3800
#endif
#ifndef SOT_TOUCH_SWAP_XY
#define SOT_TOUCH_SWAP_XY 0
#endif
#ifndef SOT_TOUCH_INVERT_X
#define SOT_TOUCH_INVERT_X 1
#endif
#ifndef SOT_TOUCH_INVERT_Y
#define SOT_TOUCH_INVERT_Y 1
#endif

#define SOT_SCREEN_WIDTH 320
#define SOT_SCREEN_HEIGHT 240

/* Sketch-O-Tron — LVGL configuration (LVGL 9.2), shared by the ESP32
 * firmware and the desktop simulator so both render the same interface.
 * Options not listed keep the defaults of lv_conf_internal.h. */
#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_DEPTH 16

/* Memory: LVGL's own pool. 28 KB on the device (figures per screen in
 * docs/PERFORMANCE.md; the interface keeps kUiPoolFloor of it free, SOT-UI-017),
 * roomier on the desktop: a 64-bit program's widgets are about 1.7 times as
 * large, and the simulator's workbench shares the pool. SOT_LVGL_DEVICE_POOL
 * (cmake -DSOT_DEVICE_POOL=ON, a 32-bit host build) gives the host the
 * device's pool and layer buffer, so that the pool tests meet the device's
 * limit and print the device's figures (docs/BUILD_AND_TEST.md). */
#define LV_USE_STDLIB_MALLOC LV_STDLIB_BUILTIN
#define LV_USE_STDLIB_STRING LV_STDLIB_BUILTIN
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_BUILTIN
#if defined(SOT_DESKTOP) && !defined(SOT_LVGL_DEVICE_POOL)
#define LV_MEM_SIZE (512 * 1024U)
#else
#define LV_MEM_SIZE (28 * 1024U) /* the device: figures per screen in docs/PERFORMANCE.md */
#endif

#define LV_DEF_REFR_PERIOD 30
#define LV_DPI_DEF 140
#define LV_USE_OS LV_OS_NONE

/* Software renderer only; small layer buffers for the device. */
#define LV_USE_DRAW_SW 1
#define LV_DRAW_SW_SUPPORT_RGB565 1
#define LV_DRAW_SW_SUPPORT_RGB565A8 0
#define LV_DRAW_SW_SUPPORT_RGB888 1
#define LV_DRAW_SW_SUPPORT_XRGB8888 1
#define LV_DRAW_SW_SUPPORT_ARGB8888 1
#define LV_DRAW_SW_SUPPORT_L8 1
#define LV_DRAW_SW_SUPPORT_AL88 1 /* needed by the L8 image transform (scaled thumbnails) */
#define LV_DRAW_SW_SUPPORT_A8 1
#define LV_DRAW_SW_SUPPORT_I1 1
#define LV_DRAW_SW_COMPLEX 1
#define LV_USE_DRAW_SW_COMPLEX_GRADIENTS 0
#if defined(SOT_DESKTOP) && !defined(SOT_LVGL_DEVICE_POOL)
#define LV_DRAW_LAYER_SIMPLE_BUF_SIZE (64 * 1024)
#else
#define LV_DRAW_LAYER_SIMPLE_BUF_SIZE (8 * 1024)
#endif

#define LV_USE_LOG 0
/* A failed LVGL allocation or assertion must never hang silently. */
#ifndef __ASSEMBLY__ /* this header is also included from assembly sources */
#ifdef __cplusplus
extern "C" {
#endif
void sot_lvgl_assert_failed(void);
#ifdef __cplusplus
}
#endif
#endif
#define LV_ASSERT_HANDLER sot_lvgl_assert_failed();
#define LV_USE_ASSERT_NULL 1
#define LV_USE_ASSERT_MALLOC 1
#define LV_USE_FLOAT 0

/* Fonts */
#define LV_FONT_MONTSERRAT_12 1
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_16 1
#define LV_FONT_MONTSERRAT_20 1
#define LV_FONT_MONTSERRAT_28 1
#define LV_FONT_DEFAULT &lv_font_montserrat_14

/* Widgets: only what the interface uses. */
#define LV_WIDGETS_HAS_DEFAULT_VALUE 1
#define LV_USE_ANIMIMG 0
#define LV_USE_ARC 0
#define LV_USE_BAR 1
#define LV_USE_BUTTON 1
#define LV_USE_BUTTONMATRIX 1
#define LV_USE_CALENDAR 0
#define LV_USE_CANVAS 1 /* the base of the QR code widget, below */
#define LV_USE_CHART 0
#define LV_USE_CHECKBOX 0
#define LV_USE_DROPDOWN 1
#define LV_USE_IMAGE 1
#define LV_USE_IMAGEBUTTON 0
#define LV_USE_KEYBOARD 1
#define LV_USE_LABEL 1
#define LV_USE_LED 0
#define LV_USE_LINE 0
#define LV_USE_LIST 0
#define LV_USE_MENU 0
#define LV_USE_MSGBOX 0
#define LV_USE_ROLLER 0
#define LV_USE_SCALE 0
#define LV_USE_SLIDER 1
#define LV_USE_SPAN 0
#define LV_USE_SPINBOX 0
#define LV_USE_SPINNER 0
#define LV_USE_SWITCH 1
#define LV_USE_TEXTAREA 1
#define LV_USE_TABLE 0
#define LV_USE_TABVIEW 0
#define LV_USE_TILEVIEW 0
#define LV_USE_WIN 0

#define LV_USE_THEME_DEFAULT 1
#define LV_THEME_DEFAULT_DARK 1
#define LV_THEME_DEFAULT_GROW 0
#define LV_THEME_DEFAULT_TRANSITION_TIME 0
#define LV_USE_THEME_SIMPLE 0
#define LV_USE_THEME_MONO 0

#define LV_USE_FLEX 1
#define LV_USE_GRID 0

/* The QR code of the browser address on the simple mode's phone screen
 * (REQ-CHAT-20261205-004): its pixels are 1 bit each (I1), in the pool above.
 * LV_BIN_DECODER_RAM_LOAD stays 0 (the default), so an indexed image is
 * converted to ARGB8888 one line at a time while it is drawn (300 bytes for
 * the 75 px code), never whole (22 KB). */
#define LV_USE_QRCODE 1

#define LV_USE_SNAPSHOT 0
#define LV_USE_SYSMON 0
#define LV_USE_OBSERVER 0
#define LV_USE_IME_PINYIN 0
#define LV_USE_FILE_EXPLORER 0
#define LV_BUILD_EXAMPLES 0

/* Display drivers */
#if defined(SOT_DESKTOP)
#if defined(SOT_HAVE_X11)
#define LV_USE_X11 1
#define LV_X11_DIRECT_EXIT 0
#define LV_X11_DOUBLE_BUFFER 1
#define LV_X11_RENDER_MODE_PARTIAL 1
#endif
#else
/* The firmware selects the panel controller per board revision (firmware/include/board.h). */
#define LV_USE_ILI9341 1
#define LV_USE_ST7789 1
#endif

#endif /* LV_CONF_H */

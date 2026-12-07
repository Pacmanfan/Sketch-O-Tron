// Sketch-O-Tron touchscreen UI — touch calibration (Settings, Display).
//
// Four targets near the corners are pressed in turn; the raw readings give a
// new calibration (core/configuration/touch_calibration.h). It is tried out
// first: only when a button is then pressed with it within a few seconds is
// it stored, otherwise the previous calibration comes back. A calibration
// can therefore never leave the screen unusable.
#include <cstdio>

#include "configuration/touch_calibration.h"
#include "ui.h"

namespace sot {

using namespace theme;

namespace {
const int kW = 320, kH = 240;
const int kSettleSamples = 3;      // readings ignored after the press begins
const int kUsedSamples = 8;        // readings averaged per target
const uint64_t kTargetTimeoutMs = 20000;
const uint64_t kConfirmTimeoutMs = 10000;

lv_obj_t* bar(lv_obj_t* parent, int x, int y, int w, int h) {
    lv_obj_t* o = uiNew(lv_obj_create, parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_style_bg_color(o, lv_color_hex(kAccent), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    return o;
}
}  // namespace

void Ui::setTouchCalibrator(ITouchCalibrator* calibrator) {
    calibrator_ = calibrator;
    if (calibrator_) {
        appliedCal_ = app_.settings().display.touch;
        calibrator_->applyCalibration(appliedCal_);
    }
}

void Ui::startTouchCalibration() {
    if (!calibrator_ || calStep_ >= 0 || modal_) return;
    if (app_.drawingActive()) {
        toast("Not while a drawing is running", kWarn);
        return;
    }
    calStep_ = 0;
    calibrationShow();
}

// Draws the overlay for the current step. With LVGL's pool too short for it
// (SOT-UI-017) the calibration ends and the calibration in use stays.
void Ui::calibrationShow() {
    deleteModal();
    try {
        calibrationOverlay();
    } catch (const UiPoolShort&) {
        if (calStep_ >= 4) calibrator_->applyCalibration(appliedCal_);   // the one being tried out is given up
        app_.log().logf(LogLevel::Warn, "ui", "display memory short: %u bytes free in one piece, the touch calibration was ended",
                        static_cast<unsigned>(uiPoolFree()));
        calibrationEnd("Not enough display memory - the calibration was not changed", kWarn);
    }
}

void Ui::calibrationOverlay() {
    modalHandlers_ = handlers_.size();   // its button's handler goes with it (deleteModal)
    modal_ = uiNew(lv_obj_create, lv_display_get_layer_top(display_));
    lv_obj_remove_style_all(modal_);
    lv_obj_set_style_bg_color(modal_, lv_color_hex(kBg), 0);
    lv_obj_set_style_bg_opa(modal_, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(modal_, lv_color_hex(kText), 0);
    lv_obj_set_pos(modal_, 0, 0);
    lv_obj_set_size(modal_, kW, kH);
    lv_obj_add_flag(modal_, LV_OBJ_FLAG_CLICKABLE);   // swallow the presses
    lv_obj_remove_flag(modal_, LV_OBJ_FLAG_SCROLLABLE);
    calSamples_ = 0;
    calSumU_ = calSumV_ = 0;
    calReleased_ = false;   // the finger of the previous step must lift first
    if (calStep_ < 4) {
        int x, y;
        touchCalTarget(calStep_, kW, kH, x, y);
        bar(modal_, x - 14, y - 1, 29, 3);
        bar(modal_, x - 1, y - 14, 3, 29);
        char text[96];
        snprintf(text, sizeof(text), "Touch calibration %d of 4\n\nPress and hold the centre\nof the cross.", calStep_ + 1);
        lv_obj_t* l = label(modal_, text, 50, 80, 220, &lv_font_montserrat_14);
        lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
        lv_obj_set_height(l, LV_SIZE_CONTENT);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        calDeadline_ = app_.nowMs() + kTargetTimeoutMs;
    } else {
        lv_obj_t* l = label(modal_, "Press the button to keep the new calibration.\nWithout a press the previous one returns.", 20, 30, 280, &lv_font_montserrat_14);
        lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
        lv_obj_set_height(l, LV_SIZE_CONTENT);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        button(modal_, "Keep calibration", 70, 110, 180, 56, [this] { calKeep_ = true; }, 1);
        calDeadline_ = app_.nowMs() + kConfirmTimeoutMs;
    }
}

void Ui::calibrationEnd(const std::string& message, uint32_t color) {
    calStep_ = -1;
    calKeep_ = false;
    deleteModal();
    toast(message, color);
    rebuild();
}

// Called from tick(): follows the stored setting, and runs the procedure.
void Ui::calibrationTick() {
    if (!calibrator_) return;
    if (calStep_ < 0) {
        // The stored calibration changed (factory reset, settings import).
        const TouchCalibration& stored = app_.settings().display.touch;
        if (!(stored == appliedCal_)) {
            appliedCal_ = stored;
            calibrator_->applyCalibration(appliedCal_);
        }
        return;
    }
    const uint64_t now = app_.nowMs();
    if (calStep_ < 4) {
        RawTouch raw;
        if (!calibrator_->readRaw(raw)) {
            calReleased_ = true;
            calSamples_ = 0;
            calSumU_ = calSumV_ = 0;
        } else if (calReleased_) {
            calSamples_++;
            if (calSamples_ > kSettleSamples) {
                calSumU_ += raw.u;
                calSumV_ += raw.v;
            }
            if (calSamples_ == kSettleSamples + kUsedSamples) {
                calRaw_[calStep_].u = static_cast<int>(calSumU_ / kUsedSamples);
                calRaw_[calStep_].v = static_cast<int>(calSumV_ / kUsedSamples);
                calStep_++;
                if (calStep_ == 4) {
                    Status st = computeTouchCalibration(calRaw_, kW, kH, calNew_);
                    if (!st.ok()) {
                        calibrationEnd(st.message + " - nothing was changed", kError);
                        return;
                    }
                    calibrator_->applyCalibration(calNew_);   // tried out, not stored yet
                }
                calibrationShow();
                return;
            }
        }
        if (now > calDeadline_) calibrationEnd("Calibration cancelled - nothing was changed", kWarn);
        return;
    }
    if (calKeep_) {
        Settings s = app_.settings();
        s.display.touch = calNew_;
        Status st = app_.updateSettings(s);
        if (st.ok()) {
            appliedCal_ = calNew_;
            calibrationEnd("Touch calibration saved", kOk);
        } else {
            calibrator_->applyCalibration(appliedCal_);
            calibrationEnd(st.message, kError);
        }
    } else if (now > calDeadline_) {
        calibrator_->applyCalibration(appliedCal_);
        calibrationEnd("Not confirmed - the previous calibration is kept", kWarn);
    }
}

}  // namespace sot

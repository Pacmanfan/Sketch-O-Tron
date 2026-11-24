// Sketch-O-Tron simulator — workbench view: the virtual Etch A Sketch with
// stylus, origin and travel-limit overlays, simulation controls and the
// command inspection/debug view.
#pragma once
#include "lvgl.h"
#include "sim/simulator.h"

namespace sot {

constexpr int kBenchWidth = 800;
constexpr int kBenchHeight = 480;
constexpr int kSurfaceWidth = 480;
constexpr int kSurfaceHeight = 343;

class Workbench {
public:
    Workbench(Simulator& sim, lv_display_t* display);
    void update();

private:
    static void onButton(lv_event_t* e);
    lv_obj_t* addButton(lv_obj_t* parent, const char* text, int x, int y, int w, int id);
    Simulator& sim_;
    lv_obj_t* root_ = nullptr;
    lv_obj_t* surfaceImg_ = nullptr;
    lv_image_dsc_t surfaceDsc_;
    lv_obj_t* stylus_ = nullptr;
    lv_obj_t* originH_ = nullptr;
    lv_obj_t* originV_ = nullptr;
    lv_obj_t* limits_ = nullptr;
    lv_obj_t* status_ = nullptr;
    lv_obj_t* commands_ = nullptr;
    lv_obj_t* pauseLabel_ = nullptr;
    lv_obj_t* knobX_ = nullptr;
    lv_obj_t* knobY_ = nullptr;
    uint32_t lastChecksum_ = 0;
    size_t lastVertices_ = static_cast<size_t>(-1);
};

}  // namespace sot

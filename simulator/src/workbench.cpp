#include "workbench.h"

#include <cstdio>
#include <cstring>

#include "common/util.h"

namespace sot {

namespace {
enum { kSlower = 1, kFaster, kPause, kStep, kErase, kStopJob };
const int kSurfX = 30, kSurfY = 28;

lv_obj_t* box(lv_obj_t* parent, int x, int y, int w, int h, uint32_t bg, int radius) {
    lv_obj_t* o = lv_obj_create(parent);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, lv_color_hex(bg), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_set_style_shadow_width(o, 0, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
}
}  // namespace

Workbench::Workbench(Simulator& sim, lv_display_t* display) : sim_(sim) {
    lv_display_t* prev = lv_display_get_default();
    lv_display_set_default(display);
    root_ = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(root_, lv_color_hex(0x17191C), 0);
    lv_obj_set_style_text_color(root_, lv_color_hex(0xF2F2F2), 0);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
    lv_screen_load(root_);
    if (prev) lv_display_set_default(prev);

    // The toy: red body, grey screen, two white knobs.
    lv_obj_t* body = box(root_, 10, 10, 520, 460, 0xC8102E, 18);
    lv_obj_t* title = lv_label_create(body);
    lv_label_set_text(title, "Sketch-O-Tron  virtual screen");
    lv_obj_set_style_text_color(title, lv_color_hex(0xF7D774), 0);
    lv_obj_set_pos(title, 30, 6);
    const GrayImage& s = sim_.surface();
    memset(&surfaceDsc_, 0, sizeof(surfaceDsc_));
    surfaceDsc_.header.magic = LV_IMAGE_HEADER_MAGIC;
    surfaceDsc_.header.cf = LV_COLOR_FORMAT_L8;
    surfaceDsc_.header.w = static_cast<uint32_t>(s.width());
    surfaceDsc_.header.h = static_cast<uint32_t>(s.height());
    surfaceDsc_.header.stride = static_cast<uint32_t>(s.width());
    surfaceDsc_.data = s.data();
    surfaceDsc_.data_size = static_cast<uint32_t>(s.size());
    lv_obj_t* frame = box(body, kSurfX - 20, kSurfY - 0, kSurfaceWidth, kSurfaceHeight, 0xC9CCC6, 6);
    lv_obj_set_pos(frame, 20, 28);
    surfaceImg_ = lv_image_create(frame);
    lv_image_set_src(surfaceImg_, &surfaceDsc_);
    lv_obj_set_pos(surfaceImg_, 0, 0);
    limits_ = box(frame, 0, 0, 10, 10, 0, 0);
    lv_obj_set_style_bg_opa(limits_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(limits_, 1, 0);
    lv_obj_set_style_border_color(limits_, lv_color_hex(0xFF9A1F), 0);
    originH_ = box(frame, 0, 0, 13, 1, 0x1463C4, 0);
    originV_ = box(frame, 0, 0, 1, 13, 0x1463C4, 0);
    stylus_ = box(frame, 0, 0, 7, 7, 0xE5484D, 4);
    for (lv_obj_t* o : {limits_, originH_, originV_, stylus_}) lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t* kx = box(body, 34, 384, 60, 60, 0xF4F4F0, 30);
    lv_obj_t* ky = box(body, 426, 384, 60, 60, 0xF4F4F0, 30);
    knobX_ = lv_label_create(kx);
    knobY_ = lv_label_create(ky);
    for (lv_obj_t* l : {knobX_, knobY_}) {
        lv_obj_set_style_text_color(l, lv_color_hex(0x30343B), 0);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_12, 0);
        lv_obj_center(l);
    }
    lv_obj_t* legend = lv_label_create(body);
    lv_obj_set_style_text_font(legend, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(legend, lv_color_hex(0xFFE9E9), 0);
    lv_label_set_text(legend, "red dot: stylus    blue cross: origin    amber: travel limits");
    lv_obj_set_pos(legend, 108, 406);

    // Controls.
    lv_obj_t* side = box(root_, 540, 10, 250, 460, 0x24272C, 8);
    lv_obj_t* h = lv_label_create(side);
    lv_label_set_text(h, "Simulation");
    lv_obj_set_style_text_font(h, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(h, lv_color_hex(0xFF9A1F), 0);
    lv_obj_set_pos(h, 10, 8);
    status_ = lv_label_create(side);
    lv_obj_set_pos(status_, 10, 32);
    lv_obj_set_width(status_, 232);
    lv_obj_set_style_text_font(status_, &lv_font_montserrat_12, 0);
    addButton(side, "Slower", 10, 150, 72, kSlower);
    addButton(side, "Faster", 88, 150, 72, kFaster);
    lv_obj_t* pb = addButton(side, "Pause sim", 166, 150, 76, kPause);
    pauseLabel_ = lv_obj_get_child(pb, 0);
    addButton(side, "Step", 10, 186, 72, kStep);
    addButton(side, "Erase", 88, 186, 72, kErase);
    addButton(side, "Stop job", 166, 186, 76, kStopJob);
    lv_obj_t* ch = lv_label_create(side);
    lv_label_set_text(ch, "Command inspection");
    lv_obj_set_style_text_font(ch, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(ch, lv_color_hex(0xFF9A1F), 0);
    lv_obj_set_pos(ch, 10, 226);
    commands_ = lv_label_create(side);
    lv_obj_set_pos(commands_, 10, 248);
    lv_obj_set_width(commands_, 232);
    lv_obj_set_style_text_font(commands_, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(commands_, lv_color_hex(0xC9CCD2), 0);
    update();
}

lv_obj_t* Workbench::addButton(lv_obj_t* parent, const char* text, int x, int y, int w, int id) {
    lv_obj_t* b = lv_button_create(parent);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, 30);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x30343B), 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_radius(b, 6, 0);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_t* l = lv_label_create(b);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_12, 0);
    lv_obj_center(l);
    lv_obj_set_user_data(b, reinterpret_cast<void*>(static_cast<intptr_t>(id)));
    lv_obj_add_event_cb(b, onButton, LV_EVENT_CLICKED, this);
    return b;
}

void Workbench::onButton(lv_event_t* e) {
    Workbench* self = static_cast<Workbench*>(lv_event_get_user_data(e));
    int id = static_cast<int>(reinterpret_cast<intptr_t>(lv_obj_get_user_data(static_cast<lv_obj_t*>(lv_event_get_target(e)))));
    Simulator& s = self->sim_;
    switch (id) {
        case kSlower: s.setSpeed(s.speed() / 2); break;
        case kFaster: s.setSpeed(s.speed() * 2); break;
        case kPause: s.setPaused(!s.paused()); break;
        case kStep: s.stepForward(); break;
        case kErase: s.resetSurface(); break;
        case kStopJob: s.app().stopDrawing(); break;
        default: break;
    }
}

void Workbench::update() {
    Application& app = sim_.app();
    PositionManager& pos = app.position();
    const MachineProfile& m = app.settings().machine;

    // The surface pixels are shared with the simulator; repaint when they changed.
    uint32_t sum = static_cast<uint32_t>(sim_.historyVertices()) * 31u + static_cast<uint32_t>(pos.physicalX()) * 7u + static_cast<uint32_t>(pos.physicalY());
    if (sum != lastChecksum_) {
        lastChecksum_ = sum;
        lv_obj_invalidate(surfaceImg_);
    }
    int sx, sy;
    sim_.physicalToSurface(pos.physicalX(), pos.physicalY(), sx, sy);
    lv_obj_set_pos(stylus_, sx - 3, sy - 3);
    if (pos.originSet()) {
        int ox, oy, lx, ly;
        sim_.physicalToSurface(pos.originPhysicalX(), pos.originPhysicalY(), ox, oy);
        lv_obj_remove_flag(originH_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(originV_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(limits_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_pos(originH_, ox - 6, oy);
        lv_obj_set_pos(originV_, ox, oy - 6);
        int32_t ax, ay, bx, by;
        pos.logicalToPhysical(m.travelMinX, m.travelMinY, ax, ay);
        pos.logicalToPhysical(m.travelMaxX, m.travelMaxY, bx, by);
        sim_.physicalToSurface(std::min(ax, bx), std::min(ay, by), ox, oy);
        sim_.physicalToSurface(std::max(ax, bx), std::max(ay, by), lx, ly);
        lv_obj_set_pos(limits_, ox, oy);
        lv_obj_set_size(limits_, std::max(2, lx - ox + 1), std::max(2, ly - oy + 1));
    } else {
        lv_obj_add_flag(originH_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(originV_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(limits_, LV_OBJ_FLAG_HIDDEN);
    }

    char buf[512];
    JobProgress pr = app.progress();
    char logical[48];
    if (pos.valid()) snprintf(logical, sizeof(logical), "%.1f, %.1f", pos.logicalX(), pos.logicalY());
    else snprintf(logical, sizeof(logical), "invalid (no origin)");
    snprintf(buf, sizeof(buf),
             "Speed x%g%s\nSimulated time %s\nJob %s  %d%%\nMotion %s, %.0f steps/s\nLogical %s\nPhysical %ld, %ld steps\nHistory %lu vertices%s",
             sim_.speed(), sim_.paused() ? "  (PAUSED)" : "", formatDuration(sim_.simulatedSeconds()).c_str(), jobStateName(app.jobState()), pr.percent,
             motionStateName(app.motion().state()), app.motion().speed(), logical, static_cast<long>(pos.physicalX()), static_cast<long>(pos.physicalY()),
             static_cast<unsigned long>(sim_.historyVertices()), sim_.stylusOffScreen() ? "\nSTYLUS OFF SCREEN" : "");
    if (strcmp(lv_label_get_text(status_), buf) != 0) lv_label_set_text(status_, buf);
    lv_label_set_text(pauseLabel_, sim_.paused() ? "Resume sim" : "Pause sim");
    char k[24];
    snprintf(k, sizeof(k), "X\n%ld", static_cast<long>(pos.physicalX()));
    if (strcmp(lv_label_get_text(knobX_), k) != 0) lv_label_set_text(knobX_, k);
    snprintf(k, sizeof(k), "Y\n%ld", static_cast<long>(pos.physicalY()));
    if (strcmp(lv_label_get_text(knobY_), k) != 0) lv_label_set_text(knobY_, k);

    // Command inspection: the movements around the one being executed.
    const std::vector<IPt>& path = sim_.inspectedPath();
    std::string text;
    if (path.size() < 2) {
        text = "No job loaded.\nPrepare or load a drawing to inspect its movement commands.";
    } else {
        size_t cur = app.drawingActive() || app.jobState() == JobState::Completed ? std::min<size_t>(pr.done, path.size() - 2) : 0;
        size_t first = cur >= 4 ? cur - 4 : 0, last = std::min(path.size() - 2, first + 10);
        snprintf(buf, sizeof(buf), "%lu movements, queue %lu\n", static_cast<unsigned long>(path.size() - 1), static_cast<unsigned long>(app.motion().queueDepth()));
        text = buf;
        for (size_t i = first; i <= last; i++) {
            const IPt& a = path[i];
            const IPt& b = path[i + 1];
            double len = std::hypot(static_cast<double>(b.x - a.x), static_cast<double>(b.y - a.y));
            snprintf(buf, sizeof(buf), "%s#%lu  (%d,%d) > (%d,%d)  %.0f\n", (i == cur && app.drawingActive()) ? "> " : "  ", static_cast<unsigned long>(i + 1), a.x, a.y, b.x, b.y, len);
            text += buf;
        }
    }
    if (strcmp(lv_label_get_text(commands_), text.c_str()) != 0) lv_label_set_text(commands_, text.c_str());
}

}  // namespace sot

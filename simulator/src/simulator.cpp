#include "sim/simulator.h"

#include <unistd.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "workbench.h"

#if defined(SOT_HAVE_X11)
#include "src/drivers/x11/lv_x11.h"
#endif

extern "C" void sot_lvgl_assert_failed(void) {
    fprintf(stderr, "LVGL assertion failed\n");
    abort();
}

namespace sot {

namespace {
IClock* g_tickClock = nullptr;
bool g_windowClosed = false;
int g_lvglUsers = 0;

uint32_t tickCb() { return g_tickClock ? static_cast<uint32_t>(g_tickClock->nowMs()) : 0; }
void closedCb(lv_event_t*) { g_windowClosed = true; }
}  // namespace

// ---- HeadlessDisplay -------------------------------------------------------------------

HeadlessDisplay::HeadlessDisplay(int w, int h) : w_(w), h_(h), buf_(static_cast<size_t>(w) * static_cast<size_t>(h), 0) {
    disp_ = lv_display_create(w, h);
    lv_display_set_color_format(disp_, LV_COLOR_FORMAT_RGB565);
    // Direct mode: LVGL renders straight into our framebuffer.
    lv_display_set_buffers(disp_, buf_.data(), nullptr, static_cast<uint32_t>(buf_.size() * 2), LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(disp_, flushCb);
    lv_display_set_user_data(disp_, this);
    indev_ = lv_indev_create();
    lv_indev_set_type(indev_, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev_, readCb);
    lv_indev_set_display(indev_, disp_);
    lv_indev_set_user_data(indev_, this);
}

HeadlessDisplay::~HeadlessDisplay() {}

void HeadlessDisplay::flushCb(lv_display_t* d, const lv_area_t*, uint8_t*) { lv_display_flush_ready(d); }

void HeadlessDisplay::readCb(lv_indev_t* indev, lv_indev_data_t* data) {
    HeadlessDisplay* self = static_cast<HeadlessDisplay*>(lv_indev_get_user_data(indev));
    data->point.x = self->tx_;
    data->point.y = self->ty_;
    data->state = self->pressed_ ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

void HeadlessDisplay::setTouch(bool pressed, int x, int y) {
    pressed_ = pressed;
    tx_ = x;
    ty_ = y;
}

bool HeadlessDisplay::screenshot(const std::string& hostPath) const { return savePngRgb565(hostPath, buf_.data(), w_, h_); }

// ---- Simulator ---------------------------------------------------------------------------

Simulator::Simulator(const SimOptions& opt) : opt_(opt), clock_(opt.manualClock) {
    if (opt_.webRoot.empty()) {
#ifdef SOT_WEB_ROOT
        opt_.webRoot = SOT_WEB_ROOT;
#endif
    }
    surface_.create(kSurfaceWidth, kSurfaceHeight, 0xC9);
}

Simulator::~Simulator() {
    if (server_) server_->close();
    ui_.reset();
    bench_.reset();
    cydHeadless_.reset();
    benchHeadless_.reset();
    app_.reset();   // waits for a running background conversion
    if (started_ && --g_lvglUsers == 0) {
        lv_deinit();
        g_tickClock = nullptr;
    }
}

Status Simulator::start() {
    fs_.reset(new PosixFileSystem(opt_.dataDir, opt_.storageBytes));
    link_.reset(new LoopbackNetworkLink(0));
    Platform p;
    p.fs = fs_.get();
    if (!opt_.cardDir.empty()) {   // a memory card: artwork, jobs and scratch files go there, as on the device
        card_.reset(new PosixFileSystem(opt_.cardDir, opt_.cardBytes));
        p.content = card_.get();
    }
    p.clock = &clock_;
    p.system = &system_;
    p.network = opt_.httpPort >= 0 ? link_.get() : nullptr;
    p.tasks = opt_.backgroundProcessing ? &threads_ : nullptr;
    p.limits = opt_.embeddedLimits ? ResourceLimits::embedded() : ResourceLimits::desktop();
    if (opt_.skipWizard) p.defaults.system.firstRunDone = true;
    if (opt_.fullMode) p.defaults.system.kiosk = false;

    // LVGL first: the display object is part of the platform.
    if (g_lvglUsers++ == 0) {
        lv_init();
        g_tickClock = &clock_;
        lv_tick_set_cb(tickCb);
        g_windowClosed = false;
    }
    started_ = true;
    IDisplay* panel = nullptr;
#if defined(SOT_HAVE_X11)
    if (!opt_.headless) {
        cydDisplay_ = lv_x11_window_create("Sketch-O-Tron - touchscreen (320x240)", 320, 240);
        if (cydDisplay_) {
            lv_x11_inputs_create(cydDisplay_, nullptr);
            lv_display_add_event_cb(cydDisplay_, closedCb, LV_EVENT_DELETE, nullptr);
            if (opt_.workbench) {
                benchDisplay_ = lv_x11_window_create("Sketch-O-Tron - virtual Etch A Sketch", kBenchWidth, kBenchHeight);
                if (benchDisplay_) {
                    lv_x11_inputs_create(benchDisplay_, nullptr);
                    lv_display_add_event_cb(benchDisplay_, closedCb, LV_EVENT_DELETE, nullptr);
                }
            }
        }
    }
#endif
    if (!cydDisplay_) {
        cydHeadless_.reset(new HeadlessDisplay(320, 240));
        cydDisplay_ = cydHeadless_->display();
        panel = cydHeadless_.get();
        if (opt_.workbench) {
            benchHeadless_.reset(new HeadlessDisplay(kBenchWidth, kBenchHeight));
            benchDisplay_ = benchHeadless_->display();
        }
    }
    p.display = panel;
    app_.reset(new Application(p));
    Status st = app_->start();
    if (!st.ok()) return st;
    api_.reset(new Api(*app_));
    if (opt_.httpPort >= 0) {
        server_.reset(new HttpServer(*api_, opt_.webRoot));
        server_->setClock(&clock_);
        if (!server_->listen(opt_.httpPort)) {
            server_.reset();
            app_->notify(LogLevel::Warn, "The local web server could not listen on port " + std::to_string(opt_.httpPort));
        } else {
            link_->setPort(server_->port());
            link_->setPageReady(true);
        }
    }
    ui_.reset(new Ui(*app_, panel));
    ui_->begin(cydDisplay_);
    if (benchDisplay_) bench_.reset(new Workbench(*this, benchDisplay_));
    return Status::Ok();
}

void Simulator::setSpeed(double factor) { speed_ = std::min(64.0, std::max(0.25, factor)); }

void Simulator::physicalToSurface(int32_t px, int32_t py, int& sx, int& sy) const {
    // The virtual screen is 25 % larger than the drawing area; the stylus
    // position at start-up sits 10 % in from the top-left corner.
    // The virtual toy is built the way the profile describes: with swapped
    // axes, motor Y turns the horizontal knob.
    const MachineProfile& m = app_->settings().machine;
    const double stepsW = m.drawWidth * m.stepsPerUnitX * 1.25, stepsH = m.drawHeight * m.stepsPerUnitY * 1.25;
    const double ax = m.swapXY ? py : px, ay = m.swapXY ? px : py;
    const double x = (m.invertX ? -ax : ax) + 0.1 * stepsW, y = (m.invertY ? -ay : ay) + 0.1 * stepsH;
    sx = static_cast<int>(std::lround(x / stepsW * (kSurfaceWidth - 1)));
    sy = static_cast<int>(std::lround(y / stepsH * (kSurfaceHeight - 1)));
}

void Simulator::drawSurfaceLine(int x0, int y0, int x1, int y1) {
    int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0);
    int stepX = x0 < x1 ? 1 : -1, stepY = y0 < y1 ? 1 : -1, err = dx + dy;
    for (int guard = 0; guard < 100000; guard++) {
        if (x0 >= 0 && y0 >= 0 && x0 < surface_.width() && y0 < surface_.height()) surface_.at(x0, y0) = 0x2A;
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += stepX; }
        if (e2 <= dx) { err += dx; y0 += stepY; }
    }
}

// Draws what the simulated motors did since the last call: the stylus never
// lifts, so every movement leaves a line.
void Simulator::updateSurface() {
    std::vector<SimStepperDriver::Vertex> fresh;
    size_t total = app_->simDriver().historySince(historyIndex_, fresh);
    if (total < historyIndex_) {   // the history was trimmed or cleared
        historyIndex_ = 0;
        fresh.clear();
        total = app_->simDriver().historySince(0, fresh);
    }
    historyIndex_ = total;
    historyCount_ = total;
    fresh.push_back({app_->simDriver().x(), app_->simDriver().y()});   // the stylus itself
    for (const auto& v : fresh) {
        int sx, sy;
        physicalToSurface(v.x, v.y, sx, sy);
        if (haveLast_) drawSurfaceLine(lastSx_, lastSy_, sx, sy);
        lastSx_ = sx;
        lastSy_ = sy;
        haveLast_ = true;
    }
    offScreen_ = lastSx_ < 0 || lastSy_ < 0 || lastSx_ >= surface_.width() || lastSy_ >= surface_.height();
}

void Simulator::resetSurface() {
    memset(surface_.data(), 0xC9, surface_.size());
    app_->simDriver().clearHistory();
    historyIndex_ = 0;
    historyCount_ = 0;
    haveLast_ = false;
    if (bench_) bench_->update();
}

const std::vector<IPt>& Simulator::inspectedPath() {
    const Workspace& ws = app_->workspace();
    std::string key = app_->currentJob().id;
    if (key.empty() && ws.hasPath) key = "ws" + std::to_string(ws.revision);
    if (key != inspectedJob_) {
        inspectedJob_ = key;
        inspected_.clear();
        if (!app_->currentJob().id.empty()) {
            std::string data;
            DrawingJob job;
            if (app_->library().readJob(app_->currentJob().id, data).ok() && deserializeJob(data, job).ok()) inspected_ = std::move(job.path);
        } else if (ws.hasPath && !app_->processing()) {
            ws.path.toVector(inspected_);
        }
    }
    return inspected_;
}

void Simulator::stepForward() {
    if (!paused_) return;
    const uint32_t before = app_->motion().completedTag();
    const uint64_t stepsBefore = app_->motion().stepsExecuted();
    for (int i = 0; i < 20000; i++) {   // at most 2 s of device time
        app_->motionTick(100);
        simulatedUs_ += 100;
        if ((i % 50) == 0) app_->tick();
        if (app_->motion().completedTag() != before) break;
        if (app_->motion().state() == MotionState::Idle && app_->motion().stepsExecuted() == stepsBefore && i > 100) break;
    }
    app_->tick();
    updateSurface();
    if (bench_) bench_->update();
}

void Simulator::pump(uint32_t elapsedMs) {
    // Motion: the engine is advanced in slices of at most 1 ms of device time.
    if (!paused_) {
        usAccumulator_ += elapsedMs * 1000.0 * speed_;
        while (usAccumulator_ >= 1.0) {
            uint32_t slice = static_cast<uint32_t>(std::min(usAccumulator_, 1000.0));
            app_->motionTick(slice);
            simulatedUs_ += slice;
            usAccumulator_ -= slice;
        }
    }
    msSinceUi_ += elapsedMs;
    if (msSinceUi_ < 5) return;
    msSinceUi_ = 0;
    app_->tick();
    if (server_) {
        server_->setEnabled(link_->active());   // the access point being off drops every client
        link_->setClients(server_->webSocketClients());
        server_->poll();
    }
    // The screens show the address only while the page answers at it
    // (SOT-NET-006): here, while the local web server is listening.
    link_->setPageReady(server_ && server_->listening());
    updateSurface();
    lv_timer_handler();
    if (g_windowClosed) {
        quit_ = true;
        return;
    }
    ui_->tick();
    if (bench_) bench_->update();
}

void Simulator::step(uint32_t ms) {
    for (uint32_t i = 0; i < ms && !quit_; i++) {
        if (opt_.manualClock) clock_.advance(1);
        pump(1);
    }
}

int Simulator::run() {
    uint64_t last = clock_.nowMs();
    while (!quit_) {
        uint64_t now = clock_.nowMs();
        uint32_t dt = static_cast<uint32_t>(std::min<uint64_t>(now - last, 50));
        last = now;
        if (dt) pump(dt);
        if (system_.restartRequested) break;
        usleep(1000);
    }
    return 0;
}

void Simulator::click(int x, int y) {
    if (!cydHeadless_) return;
    cydHeadless_->setTouch(true, x, y);
    step(80);
    cydHeadless_->setTouch(false, x, y);
    step(80);
}

void Simulator::hold(int x, int y, uint32_t ms) {
    if (!cydHeadless_) return;
    cydHeadless_->setTouch(true, x, y);
    for (uint32_t t = 0; t < ms; t += 20) step(20);
    cydHeadless_->setTouch(false, x, y);
    step(80);
}

void Simulator::press(int x, int y) {
    if (!cydHeadless_) return;
    cydHeadless_->setTouch(true, x, y);
    step(20);
}

void Simulator::release(int x, int y) {
    if (!cydHeadless_) return;
    cydHeadless_->setTouch(false, x, y);
    step(20);
}

bool Simulator::screenshot(const std::string& hostPath) {
    if (!cydHeadless_) return false;
    lv_obj_invalidate(lv_display_get_screen_active(cydDisplay_));
    step(60);
    return cydHeadless_->screenshot(hostPath);
}

bool Simulator::workbenchScreenshot(const std::string& hostPath) {
    if (!benchHeadless_) return false;
    lv_obj_invalidate(lv_display_get_screen_active(benchDisplay_));
    step(60);
    return benchHeadless_->screenshot(hostPath);
}

}  // namespace sot

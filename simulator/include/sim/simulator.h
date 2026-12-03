// Sketch-O-Tron desktop simulator (section 12).
//
// Runs the same Application, the same LVGL touchscreen UI and the same
// browser API as the firmware, with simulated motors and a virtual Etch A
// Sketch surface that is drawn from the steps the motion engine actually
// produced. Works in a window (X11) or headless (tests, screenshots).
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "application/app.h"
#include "cyd/ui.h"
#include "network/api.h"
#include "platform/desktop_platform.h"
#include "platform/http_server.h"
#include "platform/posix_fs.h"

namespace sot {

struct SimOptions {
    std::string dataDir = "sim-data";          // host directory used as the device's storage
    std::string cardDir;                       // host directory used as a memory card; empty: no card
    uint64_t cardBytes = 1024ull * 1024 * 1024; // size of the simulated card
    bool headless = false;                     // no windows: render into memory
    bool manualClock = false;                  // time advances only through step() (tests)
    int httpPort = -1;                         // -1: no server, 0: any free port
    uint64_t storageBytes = 1984 * 1024;       // size of the simulated flash filesystem
    bool embeddedLimits = false;               // apply the ESP32 resource limits
    bool workbench = true;                     // second view: virtual Etch A Sketch + debug tools
    bool skipWizard = false;                   // mark first-run setup as done
    bool fullMode = false;                     // start in the full interface instead of the simple mode (system.kiosk = false)
    bool backgroundProcessing = true;          // false: conversions run inline (deterministic tests)
    std::string webRoot;                       // browser UI files (default: ui/web of the source tree)
};

// An LVGL display rendered into memory, with an injectable touch point.
class HeadlessDisplay : public IDisplay {
public:
    HeadlessDisplay(int w, int h);
    ~HeadlessDisplay() override;
    lv_display_t* display() const { return disp_; }
    int width() const override { return w_; }
    int height() const override { return h_; }
    bool supportsBacklight() const override { return true; }
    void setBacklight(int percent) override { backlight_ = percent; }
    int backlight() const { return backlight_; }
    void setTouch(bool pressed, int x, int y);
    const uint16_t* pixels() const { return buf_.data(); }
    bool screenshot(const std::string& hostPath) const;

private:
    static void flushCb(lv_display_t* d, const lv_area_t* area, uint8_t* px);
    static void readCb(lv_indev_t* indev, lv_indev_data_t* data);
    int w_, h_;
    std::vector<uint16_t> buf_;
    lv_display_t* disp_ = nullptr;
    lv_indev_t* indev_ = nullptr;
    bool pressed_ = false;
    int tx_ = 0, ty_ = 0;
    int backlight_ = 100;
};

class Workbench;

class Simulator {
public:
    explicit Simulator(const SimOptions& opt);
    ~Simulator();

    Status start();
    Application& app() { return *app_; }
    Ui& ui() { return *ui_; }
    Api& api() { return *api_; }
    HttpServer* server() { return server_.get(); }
    DesktopClock& clock() { return clock_; }
    const SimOptions& options() const { return opt_; }

    // Advances the simulation by `ms` of device time (motion runs at the
    // simulation speed), running the application, UI and server.
    void step(uint32_t ms);
    // Real-time loop until a window is closed or quit() is called. Returns 0.
    int run();
    void quit() { quit_ = true; }

    // ---- touchscreen automation (headless) ----
    void click(int x, int y);
    // Presses at (x, y) for `ms` of device time, then releases (long press, hold to repeat).
    void hold(int x, int y, uint32_t ms);
    // A touch that stays down while the caller steps the simulation, until release().
    void press(int x, int y);
    void release(int x, int y);
    bool screenshot(const std::string& hostPath);
    bool workbenchScreenshot(const std::string& hostPath);

    // ---- simulation controls ----
    void setSpeed(double factor);            // 0.25 .. 64
    double speed() const { return speed_; }
    void setPaused(bool paused) { paused_ = paused; }
    bool paused() const { return paused_; }
    // Executes one more movement of the queue while paused.
    void stepForward();
    // "Shake to erase": clears the virtual screen and the movement history.
    void resetSurface();

    // ---- virtual Etch A Sketch ----
    const GrayImage& surface() const { return surface_; }
    // Surface pixel of a physical position (steps).
    void physicalToSurface(int32_t px, int32_t py, int& sx, int& sy) const;
    size_t historyVertices() const { return historyCount_; }
    double simulatedSeconds() const { return simulatedUs_ / 1e6; }
    bool stylusOffScreen() const { return offScreen_; }
    // The path of the current job (for the command inspection view).
    const std::vector<IPt>& inspectedPath();

private:
    void updateSurface();
    void drawSurfaceLine(int x0, int y0, int x1, int y1);
    void pump(uint32_t elapsedMs);

    SimOptions opt_;
    DesktopClock clock_;
    DesktopSystem system_;
    ThreadTaskRunner threads_;
    std::unique_ptr<PosixFileSystem> fs_;
    std::unique_ptr<PosixFileSystem> card_;   // optional memory card (SimOptions::cardDir)
    std::unique_ptr<LoopbackNetworkLink> link_;
    std::unique_ptr<Application> app_;
    std::unique_ptr<Api> api_;
    std::unique_ptr<HttpServer> server_;
    std::unique_ptr<HeadlessDisplay> cydHeadless_, benchHeadless_;
    lv_display_t* cydDisplay_ = nullptr;
    lv_display_t* benchDisplay_ = nullptr;
    std::unique_ptr<Ui> ui_;
    std::unique_ptr<Workbench> bench_;
    bool started_ = false;
    bool quit_ = false;
    bool paused_ = false;
    double speed_ = 1.0;
    double usAccumulator_ = 0;
    double simulatedUs_ = 0;
    uint32_t msSinceUi_ = 0;
    GrayImage surface_;
    size_t historyIndex_ = 0, historyCount_ = 0;
    bool haveLast_ = false;
    int lastSx_ = 0, lastSy_ = 0;
    bool offScreen_ = false;
    std::vector<IPt> inspected_;
    std::string inspectedJob_;
};

}  // namespace sot

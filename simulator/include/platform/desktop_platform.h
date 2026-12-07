// Sketch-O-Tron desktop — host implementations of the platform interfaces
// and image-file helpers used by the simulator, the tools and the tests.
#pragma once
#include <atomic>
#include <string>
#include <thread>

#include "hal/hal.h"
#include "image/image.h"

namespace sot {

// Monotonic clock. In manual mode time only moves when advance() is called,
// which makes tests deterministic.
class DesktopClock : public IClock {
public:
    explicit DesktopClock(bool manual = false);
    uint64_t nowMs() override;
    int64_t unixTime() override;
    void advance(uint64_t ms) { manualMs_ += ms; }
    void setUnixTime(int64_t t) { fixedUnix_ = t; }

private:
    bool manual_;
    uint64_t manualMs_ = 0;
    int64_t fixedUnix_ = -1;
    uint64_t startMs_ = 0;
};

class DesktopSystem : public ISystem {
public:
    MemoryInfo memory() override;                      // process RSS is not "heap": reported as unavailable
    std::string hardwareProfile() override { return "Desktop simulator"; }
    void restart() override { restartRequested = true; }
    bool restartRequested = false;
};

// Runs one task at a time on a worker thread.
class ThreadTaskRunner : public ITaskRunner {
public:
    ~ThreadTaskRunner() override;
    bool run(Fn fn, void* ctx) override;
    bool busy() const override { return busy_.load(); }

private:
    std::thread thread_;
    std::atomic<bool> busy_{false};
};

// Stands in for the Wi-Fi access point: "active" means the local HTTP
// server of the simulator accepts connections.
class LoopbackNetworkLink : public INetworkLink {
public:
    explicit LoopbackNetworkLink(int port) : port_(port) {}
    Status start(const std::string& ssid) override;
    void stop() override { active_ = false; }
    NetworkLinkStatus status() override;
    bool active() const { return active_; }
    void setClients(int n) { clients_ = n; }
    void setPort(int port) { port_ = port; }
    // Whether the simulator's web server is listening: the address is shown
    // only then (NetworkLinkStatus::pageReady, SOT-NET-006).
    void setPageReady(bool ready) { pageReady_ = ready; }

private:
    int port_;
    bool active_ = false;
    bool pageReady_ = false;
    int clients_ = 0;
    std::string ssid_;
};

// Image file output (stb_image_write).
std::string encodePng(const GrayImage& img);
std::string encodeJpeg(const GrayImage& img, int quality = 90);
bool savePng(const std::string& hostPath, const GrayImage& img);
// RGB565 framebuffer (LVGL native) to PNG, for UI screenshots.
bool savePngRgb565(const std::string& hostPath, const uint16_t* pixels, int w, int h);

// Peak resident set size of this process in kilobytes (0 when unknown).
long peakRssKb();

}  // namespace sot

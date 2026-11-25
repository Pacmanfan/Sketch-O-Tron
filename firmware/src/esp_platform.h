// Sketch-O-Tron firmware — ESP32 implementations of the platform interfaces.
#pragma once
#include <Arduino.h>

#include "hal/hal.h"
#include "storage/filesystem.h"

namespace sot {

// IFileSystem over the internal LittleFS partition.
class LittleFsFileSystem : public IFileSystem {
public:
    // Mounts the partition (formatting it on first use). False: no usable storage.
    bool begin();
    bool exists(const std::string& path) override;
    int64_t fileSize(const std::string& path) override;
    Status readFile(const std::string& path, std::string& out, size_t maxBytes) override;
    Status writeFile(const std::string& path, const void* data, size_t len) override;
    Status appendFile(const std::string& path, const void* data, size_t len) override;
    Status remove(const std::string& path) override;
    Status rename(const std::string& from, const std::string& to) override;
    Status makeDir(const std::string& path) override;
    Status list(const std::string& dir, std::vector<FileInfo>& out) override;
    std::unique_ptr<IReadStream> openRead(const std::string& path) override;
    uint64_t totalBytes() override;
    uint64_t usedBytes() override;
    const char* kind() const override { return "LittleFS"; }
};

class EspClock : public IClock {
public:
    uint64_t nowMs() override;
    int64_t unixTime() override;      // 0: the device has no real-time clock
};

class EspSystem : public ISystem {
public:
    MemoryInfo memory() override;
    std::string hardwareProfile() override;
    void restart() override { restartAtMs = millis() + 400; }   // let the HTTP reply leave first
    uint32_t restartAtMs = 0;
};

// Open Wi-Fi access point (no password), fixed address 192.168.4.1.
class WifiApLink : public INetworkLink {
public:
    Status start(const std::string& ssid) override;
    void stop() override;
    NetworkLinkStatus status() override;
    bool active() const { return active_; }

private:
    bool active_ = false;
    std::string ssid_;
};

// Runs one background job at a time in its own FreeRTOS task.
class FreeRtosTaskRunner : public ITaskRunner {
public:
    bool run(Fn fn, void* ctx) override;
    bool busy() const override { return busy_; }
    void breathe() override;

private:
    static void entry(void* arg);
    uint32_t lastBreath_ = 0;
    Fn fn_ = nullptr;
    void* ctx_ = nullptr;
    volatile bool busy_ = false;
};

// Backlight on a PWM channel.
class CydPanel : public IDisplay {
public:
    void begin();
    int width() const override;
    int height() const override;
    bool supportsBacklight() const override { return true; }
    void setBacklight(int percent) override;
};

}  // namespace sot

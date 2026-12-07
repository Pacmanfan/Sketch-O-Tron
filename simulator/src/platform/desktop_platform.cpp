#include "platform/desktop_platform.h"

#include <sys/resource.h>

#include <chrono>
#include <ctime>
#include <vector>

#include "platform/posix_fs.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#define STBI_WRITE_NO_STDIO
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wsign-compare"
#include "stb/stb_image_write.h"
#pragma GCC diagnostic pop

namespace sot {

namespace {
uint64_t steadyMs() {
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
}
void appendTo(void* ctx, void* data, int size) { static_cast<std::string*>(ctx)->append(static_cast<const char*>(data), static_cast<size_t>(size)); }
}  // namespace

DesktopClock::DesktopClock(bool manual) : manual_(manual), startMs_(steadyMs()) {}
uint64_t DesktopClock::nowMs() { return manual_ ? manualMs_ : steadyMs() - startMs_; }
int64_t DesktopClock::unixTime() {
    if (fixedUnix_ >= 0) return fixedUnix_ + static_cast<int64_t>(manual_ ? manualMs_ / 1000 : 0);
    return static_cast<int64_t>(time(nullptr));
}

MemoryInfo DesktopSystem::memory() { return MemoryInfo(); }

ThreadTaskRunner::~ThreadTaskRunner() {
    if (thread_.joinable()) thread_.join();
}

bool ThreadTaskRunner::run(Fn fn, void* ctx) {
    if (busy_.load()) return false;
    if (thread_.joinable()) thread_.join();
    busy_.store(true);
    thread_ = std::thread([this, fn, ctx] {
        fn(ctx);
        busy_.store(false);
    });
    return true;
}

Status LoopbackNetworkLink::start(const std::string& ssid) {
    ssid_ = ssid;
    active_ = true;
    return Status::Ok();
}

NetworkLinkStatus LoopbackNetworkLink::status() {
    NetworkLinkStatus s;
    s.supported = true;
    s.active = active_;
    s.ssid = ssid_;
    s.address = active_ ? "127.0.0.1:" + std::to_string(port_) : "";
    s.clients = active_ ? clients_ : 0;
    s.pageReady = pageReady_;
    return s;
}

std::string encodePng(const GrayImage& img) {
    std::string out;
    if (!img.empty()) stbi_write_png_to_func(appendTo, &out, img.width(), img.height(), 1, img.data(), img.width());
    return out;
}

std::string encodeJpeg(const GrayImage& img, int quality) {
    std::string out;
    if (!img.empty()) stbi_write_jpg_to_func(appendTo, &out, img.width(), img.height(), 1, img.data(), quality);
    return out;
}

bool savePng(const std::string& hostPath, const GrayImage& img) {
    std::string data = encodePng(img);
    return !data.empty() && writeHostFile(hostPath, data);
}

bool savePngRgb565(const std::string& hostPath, const uint16_t* pixels, int w, int h) {
    std::vector<uint8_t> rgb(static_cast<size_t>(w) * static_cast<size_t>(h) * 3);
    for (size_t i = 0, n = static_cast<size_t>(w) * static_cast<size_t>(h); i < n; i++) {
        uint16_t c = pixels[i];
        rgb[i * 3] = static_cast<uint8_t>(((c >> 11) & 0x1F) * 255 / 31);
        rgb[i * 3 + 1] = static_cast<uint8_t>(((c >> 5) & 0x3F) * 255 / 63);
        rgb[i * 3 + 2] = static_cast<uint8_t>((c & 0x1F) * 255 / 31);
    }
    std::string out;
    stbi_write_png_to_func(appendTo, &out, w, h, 3, rgb.data(), w * 3);
    return !out.empty() && writeHostFile(hostPath, out);
}

long peakRssKb() {
    struct rusage ru;
    return getrusage(RUSAGE_SELF, &ru) == 0 ? ru.ru_maxrss : 0;
}

}  // namespace sot

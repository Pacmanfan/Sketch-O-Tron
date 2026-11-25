#include "esp_platform.h"

#include <LittleFS.h>
#include <WiFi.h>
#include <time.h>

#include "board.h"
#include "cyd_display.h"

namespace sot {

namespace {
class FsReadStream : public IReadStream {
public:
    explicit FsReadStream(File f) : f_(f) {}
    ~FsReadStream() override { f_.close(); }
    size_t read(uint8_t* buf, size_t n) override { return f_.read(buf, n); }
    uint64_t size() const override { return const_cast<File&>(f_).size(); }
    bool seek(uint64_t pos) override { return f_.seek(static_cast<uint32_t>(pos)); }

private:
    File f_;
};
}  // namespace

bool LittleFsFileSystem::begin() { return LittleFS.begin(true /* format when it cannot be mounted */, "/littlefs", 8, "littlefs"); }

bool LittleFsFileSystem::exists(const std::string& path) { return LittleFS.exists(path.c_str()); }

int64_t LittleFsFileSystem::fileSize(const std::string& path) {
    if (!LittleFS.exists(path.c_str())) return -1;
    File f = LittleFS.open(path.c_str(), "r");
    if (!f || f.isDirectory()) return -1;
    int64_t n = static_cast<int64_t>(f.size());
    f.close();
    return n;
}

Status LittleFsFileSystem::readFile(const std::string& path, std::string& out, size_t maxBytes) {
    if (!LittleFS.exists(path.c_str())) return makeError(ErrorCode::NotFound, "File not found: " + path);
    File f = LittleFS.open(path.c_str(), "r");
    if (!f || f.isDirectory()) return makeError(ErrorCode::NotFound, "File not found: " + path);
    size_t size = f.size();
    if (size > maxBytes) {
        f.close();
        return makeError(ErrorCode::TooLarge, "File too large: " + path);
    }
    if (size > 4096 && heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) < size + 2048) {   // refuse instead of exhausting the heap
        f.close();
        return makeError(ErrorCode::OutOfMemory, "Not enough memory to read " + path);
    }
    out.clear();
    out.resize(size);
    size_t got = size ? f.read(reinterpret_cast<uint8_t*>(&out[0]), size) : 0;
    f.close();
    if (got != size) return makeError(ErrorCode::IoError, "Short read: " + path);
    return Status::Ok();
}

Status LittleFsFileSystem::writeFile(const std::string& path, const void* data, size_t len) {
    if (LittleFS.totalBytes() - LittleFS.usedBytes() < len + 8192) return makeError(ErrorCode::StorageFull, "Storage is full");
    File f = LittleFS.open(path.c_str(), "w", true);
    if (!f) return makeError(ErrorCode::IoError, "Cannot create: " + path);
    size_t written = len ? f.write(static_cast<const uint8_t*>(data), len) : 0;
    f.close();
    if (written != len) {
        LittleFS.remove(path.c_str());
        return makeError(ErrorCode::StorageFull, "Write failed (storage full?): " + path);
    }
    return Status::Ok();
}

Status LittleFsFileSystem::appendFile(const std::string& path, const void* data, size_t len) {
    if (!LittleFS.exists(path.c_str())) return makeError(ErrorCode::NotFound, "File not found: " + path);
    if (LittleFS.totalBytes() - LittleFS.usedBytes() < len + 8192) return makeError(ErrorCode::StorageFull, "Storage is full");
    File f = LittleFS.open(path.c_str(), "a");
    if (!f) return makeError(ErrorCode::IoError, "Cannot open: " + path);
    size_t written = len ? f.write(static_cast<const uint8_t*>(data), len) : 0;
    f.close();
    return written == len ? Status::Ok() : makeError(ErrorCode::StorageFull, "Write failed (storage full?): " + path);
}

Status LittleFsFileSystem::remove(const std::string& path) {
    if (!LittleFS.exists(path.c_str())) return makeError(ErrorCode::NotFound, "File not found: " + path);
    return LittleFS.remove(path.c_str()) ? Status::Ok() : makeError(ErrorCode::IoError, "Cannot delete: " + path);
}

Status LittleFsFileSystem::rename(const std::string& from, const std::string& to) {
    // LittleFS rename replaces the destination atomically.
    return LittleFS.rename(from.c_str(), to.c_str()) ? Status::Ok() : makeError(ErrorCode::IoError, "Cannot rename: " + from);
}

Status LittleFsFileSystem::makeDir(const std::string& path) {
    if (LittleFS.exists(path.c_str())) return Status::Ok();
    return LittleFS.mkdir(path.c_str()) ? Status::Ok() : makeError(ErrorCode::IoError, "Cannot create directory: " + path);
}

Status LittleFsFileSystem::list(const std::string& dir, std::vector<FileInfo>& out) {
    out.clear();
    File d = LittleFS.open(dir.c_str());
    if (!d || !d.isDirectory()) return Status::Ok();
    for (File f = d.openNextFile(); f; f = d.openNextFile()) {
        FileInfo fi;
        fi.name = f.name();
        fi.isDir = f.isDirectory();
        fi.size = fi.isDir ? 0 : f.size();
        out.push_back(fi);
        f.close();
    }
    d.close();
    return Status::Ok();
}

std::unique_ptr<IReadStream> LittleFsFileSystem::openRead(const std::string& path) {
    if (!LittleFS.exists(path.c_str())) return nullptr;
    File f = LittleFS.open(path.c_str(), "r");
    if (!f || f.isDirectory()) return nullptr;
    return std::unique_ptr<IReadStream>(new FsReadStream(f));
}

uint64_t LittleFsFileSystem::totalBytes() { return LittleFS.totalBytes(); }
uint64_t LittleFsFileSystem::usedBytes() { return LittleFS.usedBytes(); }

uint64_t EspClock::nowMs() { return static_cast<uint64_t>(esp_timer_get_time() / 1000); }
int64_t EspClock::unixTime() {
    time_t t = time(nullptr);
    return t > 1600000000 ? static_cast<int64_t>(t) : 0;   // not set: unknown
}

MemoryInfo EspSystem::memory() {
    MemoryInfo m;
    m.available = true;
    // MALLOC_CAP_8BIT is what malloc/new can use. (The "internal" figures of
    // ESP.getMaxAllocHeap() also count a 32-bit-only region and overstate it.)
    m.freeHeap = heap_caps_get_free_size(MALLOC_CAP_8BIT);
    m.minFreeHeap = heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT);
    m.largestBlock = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
    return m;
}

std::string EspSystem::hardwareProfile() {
    char buf[64];
    snprintf(buf, sizeof(buf), "%s, %u MB flash", cydBoard().profile, static_cast<unsigned>(ESP.getFlashChipSize() / (1024 * 1024)));
    return buf;
}

Status WifiApLink::start(const std::string& ssid) {
    WiFi.mode(WIFI_AP);
    // Open network by design (V1): no passphrase. 192.168.4.1 is the soft-AP default.
    if (!WiFi.softAP(ssid.c_str(), nullptr, 6, 0, 4)) {
        WiFi.mode(WIFI_OFF);
        active_ = false;
        return makeError(ErrorCode::IoError, "The access point could not be started");
    }
    ssid_ = ssid;
    active_ = true;
    return Status::Ok();
}

void WifiApLink::stop() {
    if (!active_) return;
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
    active_ = false;
}

NetworkLinkStatus WifiApLink::status() {
    NetworkLinkStatus s;
    s.supported = true;
    s.active = active_;
    s.ssid = ssid_;
    if (active_) {
        s.address = WiFi.softAPIP().toString().c_str();
        s.clients = WiFi.softAPgetStationNum();
    }
    return s;
}

void FreeRtosTaskRunner::entry(void* arg) {
    FreeRtosTaskRunner* self = static_cast<FreeRtosTaskRunner*>(arg);
    self->fn_(self->ctx_);
    self->busy_ = false;
    vTaskDelete(nullptr);
}

// The idle task of this core must run at least every 5 s (task watchdog),
// and a dense conversion computes for longer than that: the job gives up one
// tick a few times a second.
void FreeRtosTaskRunner::breathe() {
    const uint32_t now = millis();
    if (now - lastBreath_ < 250) return;
    lastBreath_ = now;
    vTaskDelay(1);
}

bool FreeRtosTaskRunner::run(Fn fn, void* ctx) {
    if (busy_) return false;
    fn_ = fn;
    ctx_ = ctx;
    busy_ = true;
    // Low priority: image processing never starves the UI or the motion task.
    if (xTaskCreatePinnedToCore(entry, "sot-process", 12288, this, 1, nullptr, 0) != pdPASS) {
        busy_ = false;
        return false;
    }
    return true;
}

void CydPanel::begin() {
    ledcAttach(cydBoard().backlightPin, 5000, 8);
    if (cydBoard().backlightPin2 >= 0) ledcAttach(cydBoard().backlightPin2, 5000, 8);
    setBacklight(80);
}
int CydPanel::width() const { return SOT_SCREEN_WIDTH; }
int CydPanel::height() const { return SOT_SCREEN_HEIGHT; }
void CydPanel::setBacklight(int percent) {
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    ledcWrite(cydBoard().backlightPin, static_cast<uint32_t>(percent * 255 / 100));
    if (cydBoard().backlightPin2 >= 0) ledcWrite(cydBoard().backlightPin2, static_cast<uint32_t>(percent * 255 / 100));
}

}  // namespace sot

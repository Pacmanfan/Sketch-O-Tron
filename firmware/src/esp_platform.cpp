#include "esp_platform.h"

#include <LittleFS.h>
#include <SD.h>
#include <SPI.h>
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


bool ArduinoFileSystem::exists(const std::string& path) { return fs_.exists(path.c_str()); }

int64_t ArduinoFileSystem::fileSize(const std::string& path) {
    if (!fs_.exists(path.c_str())) return -1;
    File f = fs_.open(path.c_str(), "r");
    if (!f || f.isDirectory()) return -1;
    int64_t n = static_cast<int64_t>(f.size());
    f.close();
    return n;
}

Status ArduinoFileSystem::readFile(const std::string& path, std::string& out, size_t maxBytes) {
    if (!fs_.exists(path.c_str())) return makeError(ErrorCode::NotFound, "File not found: " + path);
    File f = fs_.open(path.c_str(), "r");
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
    if (got != size) return ioError("Short read: " + path);
    return Status::Ok();
}

Status ArduinoFileSystem::writeFile(const std::string& path, const void* data, size_t len) {
    if (totalBytes() - usedBytes() < len + 8192) return makeError(ErrorCode::StorageFull, "Storage is full");
    File f = fs_.open(path.c_str(), "w", true);
    if (!f) return ioError("Cannot create: " + path);
    size_t written = len ? f.write(static_cast<const uint8_t*>(data), len) : 0;
    f.close();
    if (written != len) {
        fs_.remove(path.c_str());
        return makeError(ErrorCode::StorageFull, std::string(ioPrefix()) + "Write failed (storage full?): " + path);
    }
    return Status::Ok();
}

Status ArduinoFileSystem::appendFile(const std::string& path, const void* data, size_t len) {
    if (!fs_.exists(path.c_str())) return makeError(ErrorCode::NotFound, "File not found: " + path);
    if (totalBytes() - usedBytes() < len + 8192) return makeError(ErrorCode::StorageFull, "Storage is full");
    File f = fs_.open(path.c_str(), "a");
    if (!f) return ioError("Cannot open: " + path);
    size_t written = len ? f.write(static_cast<const uint8_t*>(data), len) : 0;
    f.close();
    return written == len ? Status::Ok() : makeError(ErrorCode::StorageFull, "Write failed (storage full?): " + path);
}

Status ArduinoFileSystem::remove(const std::string& path) {
    if (!fs_.exists(path.c_str())) return makeError(ErrorCode::NotFound, "File not found: " + path);
    return fs_.remove(path.c_str()) ? Status::Ok() : ioError("Cannot delete: " + path);
}

Status ArduinoFileSystem::rename(const std::string& from, const std::string& to) {
    // LittleFS replaces the destination atomically. FAT does not replace at
    // all: the old file is removed first, so a power cut between the two
    // steps leaves the ".tmp" file, which start-up removes (the previous
    // content of that one file is then lost).
    if (!renameReplaces() && fs_.exists(to.c_str())) fs_.remove(to.c_str());
    return fs_.rename(from.c_str(), to.c_str()) ? Status::Ok() : ioError("Cannot rename: " + from);
}

Status ArduinoFileSystem::makeDir(const std::string& path) {
    if (fs_.exists(path.c_str())) return Status::Ok();
    return fs_.mkdir(path.c_str()) ? Status::Ok() : ioError("Cannot create directory: " + path);
}

Status ArduinoFileSystem::list(const std::string& dir, std::vector<FileInfo>& out) {
    out.clear();
    File d = fs_.open(dir.c_str());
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

std::unique_ptr<IReadStream> ArduinoFileSystem::openRead(const std::string& path) {
    if (!fs_.exists(path.c_str())) return nullptr;
    File f = fs_.open(path.c_str(), "r");
    if (!f || f.isDirectory()) return nullptr;
    return std::unique_ptr<IReadStream>(new FsReadStream(f));
}


Status ArduinoFileSystem::ioError(const std::string& what) const { return makeError(ErrorCode::IoError, std::string(ioPrefix()) + what); }

LittleFsFileSystem::LittleFsFileSystem() : ArduinoFileSystem(LittleFS) {}
bool LittleFsFileSystem::begin() { return LittleFS.begin(true /* format when it cannot be mounted */, "/littlefs", 8, "littlefs"); }
uint64_t LittleFsFileSystem::totalBytes() { return LittleFS.totalBytes(); }
uint64_t LittleFsFileSystem::usedBytes() { return LittleFS.usedBytes(); }

namespace {
SPIClass cardSpi(VSPI);   // the display has HSPI; the resistive touch controller is read by software SPI
}

namespace {
struct CardLock {
    explicit CardLock(SemaphoreHandle_t m) : m_(m) { xSemaphoreTakeRecursive(m_, portMAX_DELAY); }
    ~CardLock() { xSemaphoreGiveRecursive(m_); }
    SemaphoreHandle_t m_;
};
// Read stream of a file on the card: keeps the card mounted while it is open.
class CardReadStream : public IReadStream {
public:
    CardReadStream(std::unique_ptr<IReadStream> in, SdCardFileSystem& card) : in_(std::move(in)), card_(card) {}
    ~CardReadStream() override {
        in_.reset();
        card_.streamClosed();
    }
    size_t read(uint8_t* buf, size_t n) override { return in_->read(buf, n); }
    uint64_t size() const override { return in_->size(); }
    bool seek(uint64_t pos) override { return in_->seek(pos); }

private:
    std::unique_ptr<IReadStream> in_;
    SdCardFileSystem& card_;
};
}  // namespace

SdCardFileSystem::SdCardFileSystem() : ArduinoFileSystem(SD) {}

bool SdCardFileSystem::mount() {
    if (mounted_) return true;
    pinMode(SOT_SD_CS, OUTPUT);
    digitalWrite(SOT_SD_CS, HIGH);
    cardSpi.begin(SOT_SD_SCK, SOT_SD_MISO, SOT_SD_MOSI, SOT_SD_CS);
    // Never format: a card that cannot be mounted is left alone and reported as absent.
    if (!SD.begin(SOT_SD_CS, cardSpi, SOT_SD_SPI_HZ, "/sd", SOT_SD_MAX_FILES, false) || SD.cardType() == CARD_NONE) {
        SD.end();
        return false;
    }
    mounted_ = true;
    mounts_++;
    return true;
}
void SdCardFileSystem::unmount() {
    if (!mounted_) return;
    SD.end();
    mounted_ = false;
}
void SdCardFileSystem::refreshUsage() {
    if (!mounted_) return;
    total_ = SD.totalBytes();
    used_ = SD.usedBytes();
}
Status SdCardFileSystem::gone() const { return makeError(ErrorCode::IoError, "The memory card does not answer (removed?)"); }

bool SdCardFileSystem::begin() {
    if (!lock_) lock_ = xSemaphoreCreateRecursiveMutex();
    CardLock l(lock_);
    present_ = false;
    cardType_ = "none";
    if (!mount()) return false;
    const uint8_t t = SD.cardType();
    cardType_ = t == CARD_SDHC ? "SDHC" : t == CARD_SD ? "SDSC" : t == CARD_MMC ? "MMC" : "unknown";
    refreshUsage();
    present_ = true;
    lastUseMs_ = millis();
    return true;
}

void SdCardFileSystem::relax() {
    if (!lock_) return;
    CardLock l(lock_);
    if (openStreams_ == 0) unmount();
}
void SdCardFileSystem::poll(uint32_t idleMs) {
    if (!lock_ || !mounted_) return;
    if (xSemaphoreTakeRecursive(lock_, 0) != pdTRUE) return;    // in use right now
    if (mounted_ && openStreams_ == 0 && millis() - lastUseMs_ > idleMs) unmount();
    xSemaphoreGiveRecursive(lock_);
}
void SdCardFileSystem::streamClosed() {
    CardLock l(lock_);
    if (openStreams_ > 0) openStreams_--;
    lastUseMs_ = millis();
}

// Every operation: take the lock, mount when needed, do it, note the time.
#define SOT_CARD_OP(failure, what)                                  \
    if (!present_ || !lock_) return failure;                         \
    CardLock l(lock_);                                               \
    if (!mounted_) lastMountFor_ = std::string(__func__) + " " + what; \
    if (!mount()) return failure;                                    \
    lastUseMs_ = millis();

bool SdCardFileSystem::exists(const std::string& path) {
    SOT_CARD_OP(false, path)
    return ArduinoFileSystem::exists(path);
}
int64_t SdCardFileSystem::fileSize(const std::string& path) {
    SOT_CARD_OP(-1, path)
    return ArduinoFileSystem::fileSize(path);
}
Status SdCardFileSystem::readFile(const std::string& path, std::string& out, size_t maxBytes) {
    SOT_CARD_OP(gone(), path)
    return ArduinoFileSystem::readFile(path, out, maxBytes);
}
Status SdCardFileSystem::writeFile(const std::string& path, const void* data, size_t len) {
    SOT_CARD_OP(gone(), path)
    Status st = ArduinoFileSystem::writeFile(path, data, len);
    refreshUsage();
    return st;
}
Status SdCardFileSystem::appendFile(const std::string& path, const void* data, size_t len) {
    SOT_CARD_OP(gone(), path)
    Status st = ArduinoFileSystem::appendFile(path, data, len);
    used_ += st.ok() ? len : 0;     // exact figures follow at the next whole-file write or removal
    return st;
}
Status SdCardFileSystem::remove(const std::string& path) {
    SOT_CARD_OP(gone(), path)
    Status st = ArduinoFileSystem::remove(path);
    refreshUsage();
    return st;
}
Status SdCardFileSystem::rename(const std::string& from, const std::string& to) {
    SOT_CARD_OP(gone(), from)
    Status st = ArduinoFileSystem::rename(from, to);
    refreshUsage();
    return st;
}
Status SdCardFileSystem::makeDir(const std::string& path) {
    SOT_CARD_OP(gone(), path)
    return ArduinoFileSystem::makeDir(path);
}
Status SdCardFileSystem::list(const std::string& dir, std::vector<FileInfo>& out) {
    out.clear();
    SOT_CARD_OP(gone(), dir)
    return ArduinoFileSystem::list(dir, out);
}
std::unique_ptr<IReadStream> SdCardFileSystem::openRead(const std::string& path) {
    SOT_CARD_OP(nullptr, path)
    std::unique_ptr<IReadStream> in = ArduinoFileSystem::openRead(path);
    if (!in) return nullptr;
    openStreams_++;
    return std::unique_ptr<IReadStream>(new CardReadStream(std::move(in), *this));
}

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

#include "esp_platform.h"

#include <LittleFS.h>
#include <SD.h>
#include <esp_cpu_utils.h>
#include <esp_debug_helpers.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <multi_heap.h>

#include <algorithm>
#include <atomic>
#include <cxxabi.h>
#include <cstring>
#include <memory>
#include <mutex>
#include <new>
#include <SPI.h>
#include <esp_event.h>
#include <esp_netif.h>
#include <esp_wifi.h>
#include <esp_wifi_default.h>
#include <time.h>

#include "board.h"
#include "diagnostics/heap_periods.h"
#include "cyd_display.h"

namespace sot {

namespace {
// The C library's buffer of an open file. It would take the file system's
// block size (4,096 bytes on LittleFS) from the heap with the first read,
// write or seek: on the board a conversion appending to its scratch files
// with the access point on asked for 4,096 bytes beside its arena and was
// refused (newlib's __smakebuf_r from fopen("a")'s seek to the end, firmware
// f2023eb, REQ-CHAT-20261205-017). The application reads and writes in its
// own pieces of up to 2 KB, so a small buffer is enough: set before the
// file's first operation, it is the only one the file gets.
constexpr size_t kFileBuffer = 512;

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
    f.setBufferSize(kFileBuffer);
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
    f.setBufferSize(kFileBuffer);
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
    // Opened for update and then moved to its end, not opened for appending:
    // fopen("a") moves to the end itself, which gives the file its 4 KB
    // buffer before the small one can be set.
    File f = fs_.open(path.c_str(), "r+");
    if (!f) return ioError("Cannot open: " + path);
    f.setBufferSize(kFileBuffer);
    if (!f.seek(0, SeekEnd)) {
        f.close();
        return ioError("Cannot open: " + path);
    }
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
    f.setBufferSize(kFileBuffer);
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
    if (!mounted_) snprintf(lastMountFor_, sizeof(lastMountFor_), "%s %s", __func__, (what).c_str()); \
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
    if (++openStreams_ > mostStreams_) mostStreams_ = openStreams_;
    return std::unique_ptr<IReadStream>(new CardReadStream(std::move(in), *this));
}

uint64_t EspClock::nowMs() { return static_cast<uint64_t>(esp_timer_get_time() / 1000); }
int64_t EspClock::unixTime() {
    time_t t = time(nullptr);
    return t > 1600000000 ? static_cast<int64_t>(t) : 0;   // not set: unknown
}

// ---- run-time diagnostics (REQ-CHAT-20261205-018 step 2.1) -------------------
namespace {
std::atomic<uint32_t> gAllocFailures{0}, gLastFailedSize{0};
std::atomic<uint32_t> gProcessRuns{0}, gProcessStackMin{UINT32_MAX};
// The heap's lowest point is measured per period with IDF's local minimum
// monitor. Its first start allocates (and asserts when it cannot), so it is
// started once after start-up and only restarted at each mark, which resets
// the local minimum without allocating. The minimum since start is then the
// lowest of the local minima read before each restart.
//
// What is read is IDF's figure (heap_caps_get_minimum_free_size): every heap
// region keeps a lowest point of its own, and the figure is their sum,
// whenever each region had its own. It is never above the least that was
// free at one moment, and equal to it only in a period that used a single
// region (core/diagnostics/heap_periods.h, REQ-CHAT-20261206-013). So the
// periods are kept short and every one has a name: gPeriods.
std::atomic<bool> gMonitoring{false};
std::atomic<uint32_t> gMin8{UINT32_MAX}, gMinInternal{UINT32_MAX};
std::mutex gStageMu;
HeapPeriods gPeriods;   // under gStageMu
// `heap watch on`: every period's reading is also printed region by region.
std::atomic<bool> gWatchRegions{false};

// The regions malloc can use, as the heap walk names them, each with what
// is free in it now and its own lowest point in the running period. A
// region's handle is its first address (multi_heap_register_impl returns
// the start it was given); readRegions() is trusted only once its sums have
// been compared with heap_caps' own (EspSystem::watchRegions).
constexpr int kMaxRegions = 12;
struct RegionFigures {
    int count = 0;
    bool more = false;
    uint32_t start[kMaxRegions], end[kMaxRegions], freeNow[kMaxRegions], lowest[kMaxRegions];
};
bool oneRegion(walker_heap_into_t heap, walker_block_info_t, void* user) {
    RegionFigures& f = *static_cast<RegionFigures*>(user);
    if (f.count < kMaxRegions) {
        const multi_heap_handle_t handle = reinterpret_cast<multi_heap_handle_t>(heap.start);
        f.start[f.count] = static_cast<uint32_t>(heap.start);
        f.end[f.count] = static_cast<uint32_t>(heap.end);
        f.freeNow[f.count] = static_cast<uint32_t>(multi_heap_free_size(handle));
        f.lowest[f.count] = static_cast<uint32_t>(multi_heap_minimum_free_size(handle));
        f.count++;
    } else {
        f.more = true;
    }
    return false;   // the region's first block was enough: on to the next region
}
void readRegions(RegionFigures& f) { heap_caps_walk(MALLOC_CAP_8BIT, oneRegion, &f); }

// Who asked for the last allocation that failed (EspSystem::lastFailedAllocWhere()).
// Written by the failing task; nothing here may allocate.
constexpr int kFailedPcs = 8;
char gLastFailedTask[16] = {};
uint32_t gLastFailedPc[kFailedPcs] = {};

// The last refused allocations, not only the last one (ADR-000229): on
// 2026-12-06 the board had counted 314 and could say what one of them was.
// A fixed ring (624 bytes), filled by the failing task under a spin lock;
// nothing here allocates. The return addresses kept start at the allocation
// function (the first three frames are always the heap's own). The largest
// free block is a walk over the heap with interrupts off: it is taken at
// most once in kWalkEveryMs, and never from an interrupt.
constexpr int kFailRing = 12;
constexpr int kFailSkip = 3;   // heap_caps_alloc_failed, heap_caps_malloc, heap_caps_malloc_default
constexpr int64_t kWalkEveryMs = 200;
struct FailRecord {
    uint32_t seq, timeMs, size, freeHeap, largestBlock;
    char task[12];
    uint32_t pc[FailedAllocation::kCallers];
};
FailRecord gFailRing[kFailRing] = {};
uint32_t gFailBySize[RuntimeDiagnostics::kFailedSizes] = {};
int64_t gLastWalkMs = -kWalkEveryMs;
portMUX_TYPE gFailMux = portMUX_INITIALIZER_UNLOCKED;

int failedSizeClass(size_t size) { return size < 256 ? 0 : size < 1024 ? 1 : size < 4096 ? 2 : size < 16384 ? 3 : 4; }

void onAllocFailed(size_t size, uint32_t, const char*) {
    const uint32_t seq = gAllocFailures.fetch_add(1, std::memory_order_relaxed) + 1;
    gLastFailedSize.store(static_cast<uint32_t>(size), std::memory_order_relaxed);
    const char* task = pcTaskGetName(nullptr);
    strncpy(gLastFailedTask, task ? task : "?", sizeof gLastFailedTask - 1);
    esp_backtrace_frame_t frame = {};
    esp_backtrace_get_start(&frame.pc, &frame.sp, &frame.next_pc);
    int n = 0;
    while (n < kFailedPcs) {
        gLastFailedPc[n++] = esp_cpu_process_stack_pc(frame.pc);
        if (!frame.next_pc || !esp_backtrace_get_next_frame(&frame)) break;
    }
    while (n < kFailedPcs) gLastFailedPc[n++] = 0;

    FailRecord r = {};
    r.seq = seq;
    const int64_t nowMs = esp_timer_get_time() / 1000;
    r.timeMs = static_cast<uint32_t>(nowMs);
    r.size = static_cast<uint32_t>(size);
    r.freeHeap = static_cast<uint32_t>(heap_caps_get_free_size(MALLOC_CAP_8BIT));
    strncpy(r.task, task ? task : "?", sizeof r.task - 1);
    for (int i = 0; i < FailedAllocation::kCallers && kFailSkip + i < kFailedPcs; i++) r.pc[i] = gLastFailedPc[kFailSkip + i];
    bool walk = false;
    portENTER_CRITICAL_SAFE(&gFailMux);
    if (!xPortInIsrContext() && nowMs - gLastWalkMs >= kWalkEveryMs) {
        gLastWalkMs = nowMs;
        walk = true;
    }
    portEXIT_CRITICAL_SAFE(&gFailMux);
    if (walk) r.largestBlock = static_cast<uint32_t>(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    portENTER_CRITICAL_SAFE(&gFailMux);
    gFailBySize[failedSizeClass(size)]++;
    gFailRing[(seq - 1) % kFailRing] = r;
    portEXIT_CRITICAL_SAFE(&gFailMux);
}
void lowerTo(std::atomic<uint32_t>& v, uint32_t x) {
    uint32_t cur = v.load();
    while (x < cur && !v.compare_exchange_weak(cur, x)) {}
}
// Ends the running period: its reading (returned: the 8-bit heap's) goes
// into the minima since start and a new period begins. One reading serves
// the table and the minimum since start, and the restart follows it
// directly: what another task allocates between the two lines is in neither
// period, which is a few instructions' worth.
uint32_t restartLocalMinimum() {
    const uint32_t lowest = static_cast<uint32_t>(heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT));
    lowerTo(gMinInternal, static_cast<uint32_t>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)));
    heap_caps_monitor_local_minimum_free_size_start();
    lowerTo(gMin8, lowest);
    return lowest;
}
// A mark: the running period ends with its reading (`read`) and `stage`
// begins. Returns the name of the period that ended.
const char* endPeriod(const char* stage, uint32_t largest, uint32_t& read) {
    std::lock_guard<std::mutex> lock(gStageMu);
    read = restartLocalMinimum();
    return gPeriods.mark(stage, read, largest);
}
// The same with `heap watch on`: the period that ends is also printed
// region by region, on one line. The regions are read directly before the
// period's own reading; another task's allocation between the two shows as
// a sum of the regions that differs from `read`. In a function of its own,
// so that its frame is on the conversion's stack only while the watch is on.
__attribute__((noinline)) void endPeriodWatched(const char* stage, uint32_t largest) {
    RegionFigures f;
    readRegions(f);
    uint32_t read = 0;
    const char* ended = endPeriod(stage, largest, read);
    char line[256];
    size_t used = static_cast<size_t>(snprintf(line, sizeof(line), "heap period %s: read %u, lowest", ended, static_cast<unsigned>(read)));
    for (int i = 0; i < f.count && used < sizeof(line); i++)
        used += static_cast<size_t>(snprintf(line + used, sizeof(line) - used, " %u", static_cast<unsigned>(f.lowest[i])));
    if (used < sizeof(line)) used += static_cast<size_t>(snprintf(line + used, sizeof(line) - used, " | free"));
    for (int i = 0; i < f.count && used < sizeof(line); i++)
        used += static_cast<size_t>(snprintf(line + used, sizeof(line) - used, " %u", static_cast<unsigned>(f.freeNow[i])));
    // The line and its end in one write: another task's line cannot come between them.
    used = std::min(used, sizeof(line) - 2);
    line[used++] = '\n';
    Serial.write(reinterpret_cast<const uint8_t*>(line), used);
}
}  // namespace

void EspSystem::begin() { heap_caps_register_failed_alloc_callback(onAllocFailed); }

const char* EspSystem::lastFailedAllocWhere() {
    static char out[16 + kFailedPcs * 11 + 8];
    if (!gLastFailedTask[0]) return "";
    int len = snprintf(out, sizeof out, "%s at", gLastFailedTask);
    for (int i = 0; i < kFailedPcs && gLastFailedPc[i] && len > 0 && static_cast<size_t>(len) < sizeof out; i++)
        len += snprintf(out + len, sizeof out - len, " 0x%08x", static_cast<unsigned>(gLastFailedPc[i]));
    return out;
}

uint32_t EspSystem::allocFailureCount() { return gAllocFailures.load(); }

bool EspSystem::failuresAfter(uint32_t afterSeq, FailureBurst& out) {
    out = FailureBurst();
    portENTER_CRITICAL(&gFailMux);
    for (const FailRecord& r : gFailRing) {
        if (r.seq <= afterSeq) continue;
        out.kept++;
        if (r.seq > out.lastSeq) out.lastSeq = r.seq;
        if (r.size < out.size) continue;
        out.size = r.size;
        out.freeHeap = r.freeHeap;
        out.largestBlock = r.largestBlock;
        memcpy(out.callers, r.pc, sizeof out.callers);
        memcpy(out.task, r.task, sizeof r.task < sizeof out.task ? sizeof r.task : sizeof out.task);
    }
    portEXIT_CRITICAL(&gFailMux);
    if (out.kept == 0) return false;
    out.task[sizeof out.task - 1] = 0;
    out.count = out.lastSeq - afterSeq;
    return true;
}

void EspSystem::startHeapMonitor() {
    if (gMonitoring.load()) return;
    const uint32_t lowest = restartLocalMinimum();
    {
        std::lock_guard<std::mutex> lock(gStageMu);
        gPeriods.begin(lowest);
    }
    gMonitoring.store(true);
}

uint32_t EspSystem::minFreeSinceStart(bool internal) {
    const uint32_t local = static_cast<uint32_t>(heap_caps_get_minimum_free_size(internal ? MALLOC_CAP_INTERNAL : MALLOC_CAP_8BIT));
    if (!gMonitoring.load()) return local;
    const uint32_t before = (internal ? gMinInternal : gMin8).load();
    return local < before ? local : before;
}

namespace {
// A conversion's periods on the console, when it (or one attempt of it) is
// over. In a function of its own: its frame is not on the stack at the
// pipeline's marks.
__attribute__((noinline)) void printPeriods() {
    StageHeapInfo stages[HeapPeriods::kMaxStages];
    size_t count;
    uint32_t dropped;
    {
        std::lock_guard<std::mutex> lock(gStageMu);
        count = gPeriods.stageCount();
        dropped = gPeriods.dropped();
        std::copy(gPeriods.stages(), gPeriods.stages() + count, stages);
    }
    char line[200];
    size_t used = static_cast<size_t>(snprintf(line, sizeof(line), "conversion heap (lowest free / largest block at the end):"));
    for (size_t i = 0; i < count; i++) {
        char part[48];
        const size_t n = static_cast<size_t>(snprintf(part, sizeof(part), " %s %u/%u", stages[i].stage, static_cast<unsigned>(stages[i].minFreeHeap),
                                                      static_cast<unsigned>(stages[i].largestBlockAtEnd)));
        if (used + n >= sizeof(line)) {
            Serial.println(line);
            used = static_cast<size_t>(snprintf(line, sizeof(line), "conversion heap, continued:"));
        }
        used += static_cast<size_t>(snprintf(line + used, sizeof(line) - used, "%s", part));
    }
    Serial.println(line);
    if (dropped) Serial.printf("conversion heap: %u more periods not kept\n", static_cast<unsigned>(dropped));
}
}  // namespace

void EspSystem::stageMark(void*, const char* stage) {
    if (!gMonitoring.load()) return;
    // The walk for the largest block first, so that the period's reading and
    // the restart are next to each other.
    const uint32_t largest = static_cast<uint32_t>(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    uint32_t read = 0;
    if (gWatchRegions.load()) endPeriodWatched(stage, largest);
    else endPeriod(stage, largest, read);
    if (!stage) printPeriods();
}

void EspSystem::lowestWhere(char* out, size_t size) {
    const uint32_t running = static_cast<uint32_t>(heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT));
    HeapPeriods::Where w;
    {
        std::lock_guard<std::mutex> lock(gStageMu);
        w = gPeriods.where(running);
    }
    if (w.stage == HeapPeriods::kStartUp) snprintf(out, size, "during start-up");
    else if (w.stage != HeapPeriods::kBefore) snprintf(out, size, "in %s of conversion %u%s", w.stage, static_cast<unsigned>(w.conversion), w.running ? " (running)" : "");
    else if (!w.running) snprintf(out, size, "before conversion %u", static_cast<unsigned>(w.conversion));
    else if (w.conversion > 1) snprintf(out, size, "since conversion %u ended", static_cast<unsigned>(w.conversion - 1));
    else snprintf(out, size, "since start-up, before any conversion");
}

bool EspSystem::watchRegions(bool on) {
    if (!on) {
        gWatchRegions.store(false);
        return true;
    }
    // The regions are read past heap_caps (a region's handle taken for its
    // first address): believed only when they add up to heap_caps' own
    // figures. Another task may allocate between the readings: three tries.
    for (int attempt = 0; attempt < 3; attempt++) {
        RegionFigures f;
        const uint32_t freeBefore = static_cast<uint32_t>(heap_caps_get_free_size(MALLOC_CAP_8BIT));
        const uint32_t lowBefore = static_cast<uint32_t>(heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT));
        readRegions(f);
        uint32_t freeSum = 0, lowSum = 0;
        for (int i = 0; i < f.count; i++) {
            freeSum += f.freeNow[i];
            lowSum += f.lowest[i];
        }
        if (!f.more && f.count > 0 && freeSum == freeBefore && lowSum == lowBefore
            && freeBefore == static_cast<uint32_t>(heap_caps_get_free_size(MALLOC_CAP_8BIT))) {
            gWatchRegions.store(true);
            return true;
        }
    }
    return false;
}

bool EspSystem::watchingRegions() { return gWatchRegions.load(); }

void EspSystem::printRegions(Print& out) {
    RegionFigures f;
    const uint32_t freeAll = static_cast<uint32_t>(heap_caps_get_free_size(MALLOC_CAP_8BIT));
    const uint32_t lowAll = static_cast<uint32_t>(heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT));
    readRegions(f);
    uint32_t freeSum = 0, lowSum = 0;
    for (int i = 0; i < f.count; i++) {
        freeSum += f.freeNow[i];
        lowSum += f.lowest[i];
    }
    char line[160];
    snprintf(line, sizeof(line), "heap regions: %d%s, free %u (heap_caps %u), lowest in the running period %u (heap_caps %u), watch %s", f.count,
             f.more ? " and more" : "", static_cast<unsigned>(freeSum), static_cast<unsigned>(freeAll), static_cast<unsigned>(lowSum),
             static_cast<unsigned>(lowAll), gWatchRegions.load() ? "on" : "off");
    out.println(line);
    for (int i = 0; i < f.count; i++) {
        snprintf(line, sizeof(line), "  region %d %08x-%08x free %u lowest %u", i, static_cast<unsigned>(f.start[i]), static_cast<unsigned>(f.end[i]),
                 static_cast<unsigned>(f.freeNow[i]), static_cast<unsigned>(f.lowest[i]));
        out.println(line);
    }
    out.println("heap regions end");
}

MemoryInfo EspSystem::memory() {
    MemoryInfo m;
    m.available = true;
    // MALLOC_CAP_8BIT is what malloc/new can use. (The "internal" figures of
    // ESP.getMaxAllocHeap() also count a 32-bit-only region and overstate it.)
    m.freeHeap = heap_caps_get_free_size(MALLOC_CAP_8BIT);
    m.minFreeHeap = minFreeSinceStart(false);
    m.largestBlock = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
    return m;
}

RuntimeDiagnostics EspSystem::runtime() {
    RuntimeDiagnostics d;
    d.available = true;
    d.internal.available = true;
    d.internal.freeHeap = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    d.internal.minFreeHeap = minFreeSinceStart(true);
    d.internal.largestBlock = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL);
    d.allocFailures = gAllocFailures.load();
    d.lastFailedSize = gLastFailedSize.load();
    {
        // Copied out under the lock, made into the answer after it: the
        // strings allocate, and an allocation that fails writes the ring.
        FailRecord ring[kFailRing];
        portENTER_CRITICAL(&gFailMux);
        memcpy(ring, gFailRing, sizeof ring);
        for (int i = 0; i < RuntimeDiagnostics::kFailedSizes; i++) d.failedBySize[i] = gFailBySize[i];
        portEXIT_CRITICAL(&gFailMux);
        std::sort(ring, ring + kFailRing, [](const FailRecord& a, const FailRecord& b) { return a.seq < b.seq; });
        for (const FailRecord& r : ring) {
            if (!r.seq) continue;
            FailedAllocation f;
            f.seq = r.seq;
            f.timeMs = r.timeMs;
            f.size = r.size;
            f.freeHeap = r.freeHeap;
            f.largestBlock = r.largestBlock;
            f.task = r.task;
            for (int i = 0; i < FailedAllocation::kCallers; i++) f.callers[i] = r.pc[i];
            d.failed.push_back(std::move(f));
        }
    }
    d.processRuns = gProcessRuns.load();
    d.processStackFreeMin = d.processRuns ? gProcessStackMin.load() : 0;
    UBaseType_t n = uxTaskGetNumberOfTasks() + 2;   // room for tasks created meanwhile
    std::unique_ptr<TaskStatus_t[]> st(new (std::nothrow) TaskStatus_t[n]);
    if (st) {
        n = uxTaskGetSystemState(st.get(), n, nullptr);
        d.tasks.reserve(n);
        for (UBaseType_t i = 0; i < n; i++) {
            TaskStackInfo t;
            t.name = st[i].pcTaskName ? st[i].pcTaskName : "?";
            t.stackFreeMin = static_cast<uint32_t>(st[i].usStackHighWaterMark);   // bytes: a stack word is a byte here
            t.priority = static_cast<int>(st[i].uxCurrentPriority);
            t.core = st[i].xCoreID == tskNO_AFFINITY ? -1 : static_cast<int>(st[i].xCoreID);
            d.tasks.push_back(std::move(t));
        }
    }
    std::lock_guard<std::mutex> lock(gStageMu);
    d.stages.assign(gPeriods.stages(), gPeriods.stages() + gPeriods.stageCount());
    return d;
}

namespace {
// One value of a task in the pthread layer's list (its value_entry_t): the
// layout the heap map of REQ-CHAT-20261206-014 showed, {key, value, next}.
struct LocalValue {
    uint32_t key;
    void* value;
    LocalValue* next;
};
bool inDataMemory(uintptr_t a) { return a >= 0x3FFAE000u && a < 0x40000000u && (a & 3u) == 0; }
uint32_t gExceptionKey = 0;
bool gExceptionKeyKnown = false;
}  // namespace

size_t espTaskLocalLists(EspTaskLocalList* out, size_t max) {
    UBaseType_t n = uxTaskGetNumberOfTasks() + 2;
    std::unique_ptr<TaskStatus_t[]> st(new (std::nothrow) TaskStatus_t[n]);
    if (!st || !out) return 0;
    size_t count = 0;
    n = uxTaskGetSystemState(st.get(), n, nullptr);
    for (UBaseType_t i = 0; i < n && count < max; i++) {
        const char* name = st[i].pcTaskName ? st[i].pcTaskName : "?";
        if (!strcmp(name, "sot-process")) continue;   // may end while it is read
        // Index 0 is the one the pthread layer uses for its values.
        void* list = pvTaskGetThreadLocalStoragePointer(st[i].xHandle, 0);
        if (!list) continue;
        EspTaskLocalList& l = out[count++];
        strlcpy(l.task, name, sizeof l.task);
        l.list = reinterpret_cast<uintptr_t>(list);
        l.first = reinterpret_cast<uintptr_t>(*static_cast<void* const*>(list));
        l.entryCount = 0;
        l.more = false;
        // Another task's list, read without its lock: only what lies in the
        // data memory and on a word's boundary is followed, and only so far.
        uintptr_t at = l.first;
        while (inDataMemory(at)) {
            if (l.entryCount == EspTaskLocalList::kMaxEntries) {
                l.more = true;
                break;
            }
            const LocalValue* v = reinterpret_cast<const LocalValue*>(at);
            EspTaskLocalList::Entry& e = l.entries[l.entryCount++];
            e.at = at;
            e.key = v->key;
            e.value = reinterpret_cast<uintptr_t>(v->value);
            e.exceptionRecord = gExceptionKeyKnown && v->key == gExceptionKey;
            at = reinterpret_cast<uintptr_t>(v->next);
        }
    }
    return count;
}

uintptr_t espMakeExceptionRecord() {
    // The result is used, in a way the compiler cannot see through: the
    // library declares __cxa_get_globals() free of side effects too.
    volatile uintptr_t made = reinterpret_cast<uintptr_t>(abi::__cxa_get_globals());
    const uintptr_t record = made;
    void* list = pvTaskGetThreadLocalStoragePointer(nullptr, 0);
    if (!list) return 0;
    // Which key is the record's: the entry of this task that holds it.
    uintptr_t at = reinterpret_cast<uintptr_t>(*static_cast<void* const*>(list));
    for (int i = 0; i < 16 && inDataMemory(at); i++) {
        const LocalValue* v = reinterpret_cast<const LocalValue*>(at);
        if (reinterpret_cast<uintptr_t>(v->value) == record) {
            gExceptionKey = v->key;
            gExceptionKeyKnown = true;
            return record;
        }
        at = reinterpret_cast<uintptr_t>(v->next);
    }
    return 0;
}

std::string EspSystem::hardwareProfile() {
    char buf[64];
    snprintf(buf, sizeof(buf), "%s, %u MB flash", cydBoard().profile, static_cast<unsigned>(ESP.getFlashChipSize() / (1024 * 1024)));
    return buf;
}

namespace {
void wifiHeap(const char* what) {
    Serial.printf("wifi heap: %-10s free %u largest %u | internal free %u\n", what, static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_8BIT)),
                  static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)), static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
}
}  // namespace

Status WifiApLink::start(const std::string& ssid) {
    if (active_) stop();
    wifiHeap("before on");
    esp_err_t e = ESP_OK;
    const char* step = "IP stack";
    do {
        if (!stackUp_) {
            if ((e = esp_netif_init()) != ESP_OK) break;
            stackUp_ = true;
        }
        step = "event loop";
        e = esp_event_loop_create_default();
        if (e == ESP_OK)
            ownLoop_ = true;
        else if (e == ESP_ERR_INVALID_STATE)
            e = ESP_OK;   // made by someone else: theirs to keep
        else
            break;
        if (beforeRadio_) beforeRadio_();
        // The interface as esp_netif_create_default_wifi_ap() makes it
        // (192.168.4.1/24, DHCP server), with every failure an error instead of an abort.
        step = "interface";
        esp_netif_config_t ncfg = ESP_NETIF_DEFAULT_WIFI_AP();
        esp_netif_t* nif = esp_netif_new(&ncfg);
        if (!nif) {
            e = ESP_ERR_NO_MEM;
            break;
        }
        netif_ = nif;
        if ((e = esp_netif_attach_wifi_ap(nif)) != ESP_OK) break;
        if ((e = esp_wifi_set_default_wifi_ap_handlers()) != ESP_OK) break;
        // One phone (Arduino's defaults were 4 static and up to 32 + 32
        // dynamic buffers, and aggregation, sized for throughput). A full
        // buffer drops a frame and TCP sends it again: slower, never wrong.
        step = "radio";
        wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
        cfg.static_rx_buf_num = 3;     // about 1.6 KB each, held while the radio is on
        cfg.dynamic_rx_buf_num = 10;   // the most received frames waiting for the IP stack at once
        cfg.tx_buf_type = 1;           // dynamic: allocated per frame sent
        cfg.static_tx_buf_num = 0;
        cfg.dynamic_tx_buf_num = 10;   // the most frames waiting to be sent at once
        cfg.ampdu_rx_enable = 0;       // no aggregation: no reorder buffers per station
        cfg.ampdu_tx_enable = 0;
        cfg.amsdu_tx_enable = 0;
        cfg.nvs_enable = 0;            // nothing of the radio's state is kept in flash
        cfg.mgmt_sbuf_num = 10;        // management short buffers (6..32)
        if ((e = esp_wifi_init(&cfg)) != ESP_OK) break;
        radioUp_ = true;
        esp_wifi_set_storage(WIFI_STORAGE_RAM);
        if ((e = esp_wifi_set_mode(WIFI_MODE_AP)) != ESP_OK) break;
        // Open network by design (V1): no passphrase.
        wifi_config_t ap = {};
        const size_t n = ssid.size() < sizeof(ap.ap.ssid) ? ssid.size() : sizeof(ap.ap.ssid);
        memcpy(ap.ap.ssid, ssid.data(), n);
        ap.ap.ssid_len = static_cast<uint8_t>(n);
        ap.ap.channel = 6;
        ap.ap.authmode = WIFI_AUTH_OPEN;
        ap.ap.max_connection = kMaxStations;
        ap.ap.beacon_interval = 100;
        if ((e = esp_wifi_set_config(WIFI_IF_AP, &ap)) != ESP_OK) break;
        e = esp_wifi_start();
    } while (false);
    if (e != ESP_OK) {
        Serial.printf("wifi: %s failed: %s\n", step, esp_err_to_name(e));
        teardown();
        wifiHeap("failed");
        return makeError(e == ESP_ERR_NO_MEM ? ErrorCode::OutOfMemory : ErrorCode::IoError, std::string("The access point could not be started (") + step + ")");
    }
    ssid_ = ssid;
    active_ = true;
    wifiHeap("on");
    return Status::Ok();
}

void WifiApLink::teardown() {
    if (radioUp_) {
        esp_wifi_stop();
        // The event loop's task stops the interface's DHCP server on the
        // radio's stop event: let it do so before the interface goes.
        vTaskDelay(pdMS_TO_TICKS(30));
        esp_wifi_deinit();
        radioUp_ = false;
    }
    if (netif_) {
        esp_netif_destroy_default_wifi(netif_);
        netif_ = nullptr;
    }
    if (ownLoop_) {
        esp_event_loop_delete_default();
        ownLoop_ = false;
    }
}

void WifiApLink::stop() {
    if (!active_ && !radioUp_ && !netif_ && !ownLoop_) return;
    wifiHeap("before off");
    teardown();
    active_ = false;
    wifiHeap("off");
}

NetworkLinkStatus WifiApLink::status() {
    NetworkLinkStatus s;
    s.supported = true;
    s.active = active_;
    s.ssid = ssid_;
    if (active_ && netif_) {
        esp_netif_ip_info_t ip;
        if (esp_netif_get_ip_info(static_cast<esp_netif_t*>(netif_), &ip) == ESP_OK) {
            char buf[16];
            snprintf(buf, sizeof(buf), IPSTR, IP2STR(&ip.ip));
            s.address = buf;
        }
        wifi_sta_list_t list;
        if (esp_wifi_ap_get_sta_list(&list) == ESP_OK) s.clients = list.num;
    }
    if (active_ && pageReady_) s.pageReady = pageReady_();
    return s;
}

void FreeRtosTaskRunner::entry(void* arg) {
    FreeRtosTaskRunner* self = static_cast<FreeRtosTaskRunner*>(arg);
    self->fn_(self->ctx_);
    // Its stack high-water mark, before the task is gone (REQ-CHAT-20261205-018 step 2.1).
    const uint32_t never = static_cast<uint32_t>(uxTaskGetStackHighWaterMark(nullptr));
    lowerTo(gProcessStackMin, never);
    gProcessRuns.fetch_add(1);
    Serial.printf("sot-process: stack never used %u of %u bytes\n", static_cast<unsigned>(never), static_cast<unsigned>(kStackBytes));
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
    if (xTaskCreatePinnedToCore(entry, "sot-process", kStackBytes, this, 1, nullptr, 0) != pdPASS) {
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

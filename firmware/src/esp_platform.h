// Sketch-O-Tron firmware — ESP32 implementations of the platform interfaces.
#pragma once
#include <Arduino.h>
#include <FS.h>

#include "hal/hal.h"
#include "storage/filesystem.h"

namespace sot {

// IFileSystem over an Arduino file system object (LittleFS, SD).
class ArduinoFileSystem : public IFileSystem {
public:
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

protected:
    explicit ArduinoFileSystem(fs::FS& fs) : fs_(fs) {}
    // Text put in front of an I/O error (names the medium: a card can be pulled out).
    virtual const char* ioPrefix() const { return ""; }
    // True when rename() replaces an existing destination itself.
    virtual bool renameReplaces() const { return true; }
    fs::FS& fs_;

private:
    Status ioError(const std::string& what) const;
};

// The internal LittleFS partition.
class LittleFsFileSystem : public ArduinoFileSystem {
public:
    LittleFsFileSystem();
    // Mounts the partition (formatting it on first use). False: no usable storage.
    bool begin();
    uint64_t totalBytes() override;
    uint64_t usedBytes() override;
    const char* kind() const override { return "LittleFS"; }
};

// A microSD card (FAT) on the board's card slot, on its own hardware SPI bus.
// Optional: begin() returns false when no card answers, and the device then
// keeps everything on the internal store.
//
// The card is mounted ON DEMAND. A mounted card costs about 26 KB of heap
// (the FAT driver reserves a 4 KB buffer per file that may be open), which a
// conversion with Wi-Fi on cannot spare. So the card is mounted by the first
// operation that needs it and unmounted again by relax() (the application
// calls it before a conversion) or after a few idle seconds (poll()), unless
// a file is still being read. Capacity figures are cached so that status
// queries do not mount it.
class SdCardFileSystem : public ArduinoFileSystem {
public:
    SdCardFileSystem();
    // Looks for a card and mounts it once; false: no usable card.
    bool begin();
    bool present() const { return present_; }       // a card was found at start-up
    bool mounted() const { return mounted_; }       // right now
    unsigned mountCount() const { return mounts_; }
    int openStreams() const { return openStreams_; }
    int mostStreams() const { return mostStreams_; }   // read streams open at once, most since start
    const char* lastMountFor() const { return lastMountFor_; }   // the operation that last had to mount the card (bring-up)
    // "SDHC", "SDSC", "MMC" or "none" (as found by begin()).
    const char* cardType() const { return cardType_; }
    // Unmounts after `idleMs` without an operation (call from the main loop).
    void poll(uint32_t idleMs = 3000);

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
    uint64_t totalBytes() override { return total_; }
    uint64_t usedBytes() override { return used_; }
    const char* kind() const override { return "microSD (FAT)"; }
    void relax() override;
    void streamClosed();    // internal: a read stream of this card was closed

protected:
    const char* ioPrefix() const override { return "Memory card (removed?): "; }
    bool renameReplaces() const override { return false; }   // FAT: the destination must not exist

private:
    bool mount();           // with the lock held
    void unmount();
    void refreshUsage();
    Status gone() const;
    SemaphoreHandle_t lock_ = nullptr;
    bool present_ = false, mounted_ = false;
    int openStreams_ = 0;
    int mostStreams_ = 0;
    unsigned mounts_ = 0;
    uint32_t lastUseMs_ = 0;
    uint64_t total_ = 0, used_ = 0;
    const char* cardType_ = "none";
    // A fixed buffer: the card may be mounted while a conversion runs, and a
    // string made then would stay in the block its arena was cut from.
    char lastMountFor_[64] = {};
};

class EspClock : public IClock {
public:
    uint64_t nowMs() override;
    int64_t unixTime() override;      // 0: the device has no real-time clock
};

class EspSystem : public ISystem {
public:
    // Counts failed allocations from now on (call first thing at start).
    void begin();
    // Starts measuring the heap's lowest point per period (call once
    // start-up is done; REQ-CHAT-20261205-018 step 2.1).
    void startHeapMonitor();
    // ResourceLimits::stageMark: closes the running period with the lowest
    // free heap since it began and opens the next (nullptr: the conversion,
    // or one attempt of it, ended, and the time before the next one begins);
    // prints the conversion's periods on the console at the end.
    static void stageMark(void* ctx, const char* stage);
    // The lowest free heap since start; internal RAM when `internal`. It is
    // the lowest of the periods' readings, and a period's reading adds up
    // every heap region's own lowest point in it: never above the least
    // that was free at one moment, and below it whenever two regions were
    // low at different moments of one period (REQ-CHAT-20261206-013).
    static uint32_t minFreeSinceStart(bool internal);
    // In which period that lowest reading (not internal) was made, as a
    // short text: "during start-up", "before conversion 2", "since
    // conversion 2 ended", "in plan of conversion 2".
    static void lowestWhere(char* out, size_t size);
    // `heap watch on|off`: every period's reading also printed region by
    // region on the console as the period ends ("heap period <name>: read
    // <its figure>, lowest <one per region> | free <one per region>"), which shows whether the
    // regions were low together. Keeps nothing: no heap, and a frame on the
    // conversion's stack only while it is on; a line takes the conversion's
    // task about 15 ms at each mark. False: the regions do not add up to
    // heap_caps' figures, and nothing is watched.
    static bool watchRegions(bool on);
    static bool watchingRegions();
    // `heap regions`: every region with what is free in it now and its own
    // lowest point in the running period.
    static void printRegions(Print& out);
    // Where the last failed allocation was asked for: the task's name and
    // the first return addresses ("sot-process at 0x400d1234 0x400e5678 ...";
    // decode them with the toolchain's addr2line against firmware.elf of the
    // same build). Empty before the first failure. Whether a failure was one
    // of the conversion's planned attempts (its task, sot-process, trying a
    // tier or a picture size) or the radio's (the Wi-Fi and IP tasks).
    static const char* lastFailedAllocWhere();
    // The failed allocations after number `afterSeq` (REQ-CHAT-20261206-014):
    // how many, and the largest of those still kept (the last twelve are),
    // without allocating anything: the main loop writes one log line for
    // each burst from it. False when there is none.
    struct FailureBurst {
        uint32_t count = 0;        // failures after afterSeq
        uint32_t lastSeq = 0;      // the number of the last one
        uint32_t kept = 0;         // how many of them are still kept
        uint32_t size = 0;         // the largest kept request
        uint32_t freeHeap = 0;     // free heap when it failed
        uint32_t largestBlock = 0; // largest free block near that moment; 0: not read
        uint32_t callers[FailedAllocation::kCallers] = {};
        char task[16] = {};
    };
    static bool failuresAfter(uint32_t afterSeq, FailureBurst& out);
    static uint32_t allocFailureCount();
    MemoryInfo memory() override;
    RuntimeDiagnostics runtime() override;
    std::string hardwareProfile() override;
    void restart() override { restartAtMs = millis() + 400; }   // let the HTTP reply leave first
    uint32_t restartAtMs = 0;
};

// Open Wi-Fi access point (no password), fixed address 192.168.4.1.
// The access point, on ESP-IDF directly (REQ-CHAT-20261205-018). The radio
// is configured for one phone: few buffers, no frame aggregation, its state
// kept in RAM rather than in flash. stop() gives everything back: radio,
// interface, and the event loop if it was made here. Only what ESP-IDF
// cannot end stays after the first start: the IP stack's task, and the web
// server's task (made by the beforeRadio hook before the radio, so that what
// the radio frees joins the rest of the free heap).
// The access point being on does not mean that the browser page answers:
// the web server is a separate thing that is started with it, and whether it
// is listening is asked through the pageReady hook and reported as
// NetworkLinkStatus::pageReady (SOT-NET-006).
class WifiApLink : public INetworkLink {
public:
    static constexpr int kMaxStations = 2;   // the owner's phone and one more
    Status start(const std::string& ssid) override;
    void stop() override;
    NetworkLinkStatus status() override;
    bool active() const { return active_; }
    void setBeforeRadio(void (*fn)()) { beforeRadio_ = fn; }
    void setPageReady(bool (*fn)()) { pageReady_ = fn; }

private:
    void teardown();
    bool active_ = false;
    bool stackUp_ = false;   // esp_netif_init() done: lwIP's task stays from here on
    bool ownLoop_ = false;   // the default event loop was created by start()
    bool radioUp_ = false;   // esp_wifi_init() done
    void* netif_ = nullptr;  // esp_netif_t*
    void (*beforeRadio_)() = nullptr;
    bool (*pageReady_)() = nullptr;   // whether the web server is listening (none: taken as listening)
    std::string ssid_;
};

// Runs one background job at a time in its own FreeRTOS task.
class FreeRtosTaskRunner : public ITaskRunner {
public:
    static constexpr uint32_t kStackBytes = 12288;   // "sot-process"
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

// The tasks that have a list of thread-local values, with the list's
// entries (console `tasks`). The C++ library keeps a task's exception
// record there: 8 bytes and a 12-byte entry, made at the task's first
// exception and kept as long as the task lives. Made in the middle of a
// browser's session, the main loop's pair lay where the Picture screen's
// buffer belongs and the largest free block stayed at 37 KB instead of
// 51 KB afterwards (REQ-CHAT-20261206-014). A lone used block
// `{<key>, <address>, 0}` in a heap map is the entry of the task this
// names. The libraries keep values of their own in the same lists (the
// radio's event task has one while the access point is on). The
// conversion's own task is left out: it ends, and its values with it.
struct EspTaskLocalList {
    struct Entry {
        uintptr_t at;      // the entry's address (in a heap map: 8 bytes after its block's)
        uint32_t key;
        uintptr_t value;   // what the key holds for this task
        bool exceptionRecord;   // the key is the C++ library's for a task's exception record
    };
    static constexpr size_t kMaxEntries = 4;
    char task[16];
    uintptr_t list;    // what the task's pointer holds
    uintptr_t first;   // the first entry of the list (the newest value)
    Entry entries[kMaxEntries];
    size_t entryCount;   // how many of them `entries` holds
    bool more;           // the list goes on after them
};
size_t espTaskLocalLists(EspTaskLocalList* out, size_t max);

// Makes the calling task's C++ exception record now, where the heap is as it
// is now, and returns its address; 0 when the task has no thread-local list
// afterwards, i.e. when nothing was made. The main loop calls it first thing:
// left to the library the record is made at the task's first exception, which
// for the main loop is the first allocation refused with a browser's session
// under way, and it then lies wherever the heap had 8 and 12 bytes at that
// moment for as long as the firmware runs. `(void)std::uncaught_exceptions();`
// stood in setup() for this from REQ-CHAT-20261205-017 on and made nothing:
// the library declares that function free of side effects, so the compiler
// leaves out a call whose result is not used (the board's `tasks` showed no
// thread-local value at the start, and the image had no such call).
uintptr_t espMakeExceptionRecord();

}  // namespace sot

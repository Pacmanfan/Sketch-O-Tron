// Sketch-O-Tron firmware — ESP32-2432S028R (CYD) entry point.
//
// Execution contexts:
//   loop task      LVGL, the touchscreen UI and Application::tick(); setup() and
//                  Application::start() too. 16 KB of stack (kLoopStackBytes),
//                  not the Arduino default 8 KB: with the default, decoding the
//                  gallery's PNG starters at start (stb_image keeps its zlib
//                  tables on the stack, about 8 KB) overflowed it and the board
//                  reset at every boot (REQ-CHAT-20261205-014). The gallery is
//                  no longer decoded (format 2, REQ-CHAT-20261205-015), but any
//                  image decoded on this task needs that room
//   motion task    Application::motionTick(): the only place steps are made
//   sot-step       V3: plays the motion task's steps out through the MCP23017 at
//                  their deadlines (esp_mcp.cpp; core 1, above the motion task)
//   process task   image conversion / path planning (created on demand)
//   async_tcp      HTTP/WebSocket; enters the application under appLock
#include <Arduino.h>

#include <esp_heap_caps.h>

#include <algorithm>
#include <cstring>
#include <exception>
#include <mutex>
#include <new>

#include "application/app.h"
#include "board.h"
#include "cyd/ui.h"
#include "cyd_display.h"
#include "esp_mcp.h"
#include "esp_platform.h"
#include "library_set.h"
#include "network/api.h"
#include "web_server.h"

using namespace sot;

// The loop task's stack (see the top of this file). The ready line reports how
// much of it was never used; measure before changing it.
constexpr size_t kLoopStackBytes = 16 * 1024;
SET_LOOP_TASK_STACK_SIZE(kLoopStackBytes);

namespace {
LittleFsFileSystem fileSystem;
SdCardFileSystem sdCard;       // optional: found at start-up
EspClock espClock;
EspSystem espSystem;
WifiApLink wifiLink;
FreeRtosTaskRunner taskRunner;
CydPanel panel;
CydTouchCalibrator touchCalibrator;
std::mutex appLock;
Application* app = nullptr;
Api* api = nullptr;
Ui* ui = nullptr;
bool storageOk = false;

// The heap as malloc sees it (MALLOC_CAP_8BIT), asked before a picture is
// decoded: a decode that cannot fit is refused before it allocates
// (ResourceLimits::heapNow, core/image/decode.h, REQ-CHAT-20261205-018 step 2.3).
bool heapNow(void*, size_t& freeBytes, size_t& largestBlock) {
    freeBytes = heap_caps_get_free_size(MALLOC_CAP_8BIT);
    largestBlock = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
    return true;
}

// The heap after each step of start-up, as malloc sees it (8-bit) and with
// the 32-bit-only IRAM region the boot line's figure includes (internal): the
// difference from one line to the next is what that step keeps
// (REQ-CHAT-20261205-018).
void bootHeap(const char* phase) {
    Serial.printf("boot heap: %-9s free %u largest %u | internal free %u\n", phase, static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_8BIT)),
                  static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)), static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
}

// ---- heapmap (console): what splits the heap's large free blocks ----------------
// After a conversion the block its arena was cut from should be whole again
// (REQ-CHAT-20261205-017). This lists, per heap region, every free block of
// 2 KB or more and, between two of them, the few used blocks that keep them
// apart, with their address, size and first bytes: text shows what made it
// (a log line, a file name), a word like 3f4xxxxx or 400dxxxx is a pointer
// to look up in firmware.elf of the same build (xtensa-esp32-elf-addr2line
// or nm). Longer runs of used blocks are only counted. The walk holds the
// heap's lock, so it records into a list on this task's stack and prints
// afterwards; it allocates nothing.
struct HeapMapEntry {
    uint32_t addr, size;
    uint8_t kind;          // 0 free, 1 used, 2 region (size: its length), 3 a run of used blocks (size: their bytes, head[0]: their number)
    uint8_t head[32];      // a used block's first bytes (with heap poisoning, 8 of them are the allocator's header)
};
struct HeapMap {
    static const int kRun = 6;
    HeapMapEntry* out;
    int cap = 0, count = 0, dropped = 0;
    HeapMapEntry run[kRun];   // the used (and small free) blocks since the last large free block
    uint32_t from = 0, span = 0;   // "heapmap <address> <bytes>": every block that starts in this range, one by one
    int runCount = 0;
    uint32_t runBytes = 0;
    bool afterLarge = false;  // a large free block came before them
    intptr_t region = 0;
    void add(const HeapMapEntry& e) {
        if (count < cap) out[count++] = e;
        else dropped++;
    }
};
const uint32_t kMapLargeFree = 2048;
bool heapMapWalk(walker_heap_into_t heap, walker_block_info_t b, void* user) {
    HeapMap& m = *static_cast<HeapMap*>(user);
    if (m.span) {
        const uint32_t at = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(b.ptr));
        if (at >= m.from && at - m.from < m.span) {
            HeapMapEntry e = {};
            e.addr = at;
            e.size = static_cast<uint32_t>(b.size);
            e.kind = b.used ? 1 : 0;
            if (b.used) memcpy(e.head, b.ptr, std::min<size_t>(sizeof(e.head), b.size));
            m.add(e);
        }
        return true;
    }
    if (heap.start != m.region) {
        m.region = heap.start;
        m.runCount = 0;
        m.runBytes = 0;
        m.afterLarge = false;
        HeapMapEntry r = {};
        r.addr = static_cast<uint32_t>(heap.start);
        r.size = static_cast<uint32_t>(heap.end - heap.start);
        r.kind = 2;
        m.add(r);
    }
    if (!b.used && b.size >= kMapLargeFree) {
        if (m.afterLarge && m.runCount <= HeapMap::kRun && m.runBytes <= kMapLargeFree) {
            for (int i = 0; i < m.runCount; i++) m.add(m.run[i]);   // what splits two large free blocks
        } else if (m.runCount) {
            HeapMapEntry r = {};
            r.addr = m.run[0].addr;
            r.size = m.runBytes;
            r.kind = 3;
            r.head[0] = static_cast<uint8_t>(std::min(m.runCount, 255));
            m.add(r);
        }
        HeapMapEntry f = {};
        f.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(b.ptr));
        f.size = static_cast<uint32_t>(b.size);
        m.add(f);
        m.afterLarge = true;
        m.runCount = 0;
        m.runBytes = 0;
        return true;
    }
    if (m.runCount < HeapMap::kRun) {
        HeapMapEntry& e = m.run[m.runCount];
        e = HeapMapEntry();
        e.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(b.ptr));
        e.size = static_cast<uint32_t>(b.size);
        e.kind = b.used ? 1 : 0;
        if (b.used) memcpy(e.head, b.ptr, std::min<size_t>(sizeof(e.head), b.size));
    }
    m.runCount++;
    m.runBytes += static_cast<uint32_t>(b.size);
    return true;
}
// `span` > 0: every block, free or used, that starts in [from, from + span),
// one by one (a place in the heap looked at closely: what fills the Picture
// screen's buffer's place, REQ-CHAT-20261205-017).
void printHeapMap(uint32_t from = 0, uint32_t span = 0) {
    HeapMapEntry list[72];
    HeapMap m;
    m.out = list;
    m.cap = static_cast<int>(sizeof(list) / sizeof(list[0]));
    m.from = from;
    m.span = span;
    heap_caps_walk(MALLOC_CAP_8BIT, heapMapWalk, &m);
    if (span)
        Serial.printf("heapmap: free %u largest %u (every block from %08x for %u bytes)\n", static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_8BIT)),
                      static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)), static_cast<unsigned>(from), static_cast<unsigned>(span));
    else
        Serial.printf("heapmap: free %u largest %u (free blocks of %u bytes and more, and the used blocks between them)\n",
                      static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_8BIT)), static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)),
                      static_cast<unsigned>(kMapLargeFree));
    for (int i = 0; i < m.count; i++) {
        const HeapMapEntry& e = list[i];
        if (e.kind == 2) {
            Serial.printf("region %08x-%08x %u bytes\n", static_cast<unsigned>(e.addr), static_cast<unsigned>(e.addr + e.size), static_cast<unsigned>(e.size));
        } else if (e.kind == 3) {
            Serial.printf("  ... %u blocks, %u bytes, from %08x\n", static_cast<unsigned>(e.head[0]), static_cast<unsigned>(e.size), static_cast<unsigned>(e.addr));
        } else if (e.kind == 0) {
            Serial.printf("  free %6u at %08x\n", static_cast<unsigned>(e.size), static_cast<unsigned>(e.addr));
        } else {
            char text[sizeof(e.head) + 1];
            const size_t n = std::min<size_t>(sizeof(e.head), e.size);
            for (size_t k = 0; k < n; k++) text[k] = e.head[k] >= 32 && e.head[k] < 127 ? static_cast<char>(e.head[k]) : '.';
            text[n] = 0;
            uint32_t w[6] = {};
            memcpy(w, e.head, std::min<size_t>(sizeof(w), n));
            Serial.printf("  used %6u at %08x  %08x %08x %08x %08x %08x %08x  \"%s\"\n", static_cast<unsigned>(e.size), static_cast<unsigned>(e.addr),
                          static_cast<unsigned>(w[0]), static_cast<unsigned>(w[1]), static_cast<unsigned>(w[2]), static_cast<unsigned>(w[3]),
                          static_cast<unsigned>(w[4]), static_cast<unsigned>(w[5]), text);
        }
    }
    Serial.printf("heapmap end: %d entries%s\n", m.count, m.dropped ? " (more not shown)" : "");
}

void logSink(const LogEntry& e, void*) {
    Serial.printf("[%8.3f] %-5s %-8s %s\n", static_cast<double>(e.timeMs) / 1000.0, logLevelName(e.level), e.tag.c_str(), e.message.c_str());
}

void motionTask(void*) {
    int64_t last = esp_timer_get_time();
    TickType_t wake = xTaskGetTickCount();
    for (;;) {
        vTaskDelayUntil(&wake, 1);   // 1 ms period
        int64_t now = esp_timer_get_time();
        app->motionTick(static_cast<uint32_t>(now - last));
        last = now;
    }
}

// Serial console (115200 baud) for bring-up, measurement and automated
// checks of the real device. It goes through the same validated API as the
// browser; it is not a second control path.
//   status | diag | heap | heap regions | heap watch on|off | heapmap [<hex address> <bytes>] | libs | web | lvmem | where | screen <n> | settings <category> | tap <x> <y>
//   api <METHOD> <path> [json-body]
bool touchLog = false;   // console "touchlog 1": print raw touch readings

// A step of the main loop that cannot get memory is cut short and counted:
// a failed C++ allocation there is an exception, and one that nothing
// catches ends the firmware and restarts the board, which also ends a
// drawing for good (SOT-STO-003, SOT-PROD-004). The requests of the page are
// answered with their own message (Api::handle); this is for what has no
// caller to tell: the screen, the application's tick, the status sent to
// the page, the console. Console `heap` shows the counts.
enum LoopStep : uint8_t { kStepScreen, kStepTick, kStepUi, kStepStatus, kStepConsole, kStepCount };
const char* const kLoopStepNames[kStepCount] = {"screen", "tick", "ui", "status", "console"};
uint32_t loopCutShort[kStepCount] = {};
uint32_t loopCutShortOther = 0;   // an exception that is not a lack of memory
uint32_t loopCutShortSaid = 0;
template <typename F>
void loopStep(LoopStep which, F&& f) {
    try {
        f();
    } catch (const std::bad_alloc&) {
        loopCutShort[which]++;
    } catch (...) {
        loopCutShort[which]++;
        loopCutShortOther++;
    }
}
uint32_t loopCutShortTotal() {
    uint32_t n = 0;
    for (uint32_t c : loopCutShort) n += c;
    return n;
}
void printLoopCutShort() {
    Serial.printf("  main loop steps cut short for want of memory: %u", static_cast<unsigned>(loopCutShortTotal()));
    for (int i = 0; i < kStepCount; i++)
        if (loopCutShort[i]) Serial.printf(", %s %u", kLoopStepNames[i], static_cast<unsigned>(loopCutShort[i]));
    if (loopCutShortOther) Serial.printf(" (%u of them by an exception that is not a lack of memory)", static_cast<unsigned>(loopCutShortOther));
    Serial.printf("; web server's task %u\n", static_cast<unsigned>(webServerCutShort()));
}

void serialConsole() {
    static std::string line;
    while (Serial.available()) {
        char c = static_cast<char>(Serial.read());
        if (c == '\r') continue;
        if (c != '\n') {
            if (line.size() < 700) line += c;
            continue;
        }
        std::string cmd;
        cmd.swap(line);
        if (cmd.empty() || !app || !api) continue;
        if (cmd.compare(0, 7, "screen ") == 0 && ui) {
            ui->goNow(static_cast<Screen>(atoi(cmd.c_str() + 7)));
            Serial.printf("screen %s\n", screenName(ui->current()));
        } else if (cmd.compare(0, 9, "settings ") == 0 && ui) {
            ui->setSettingsCategory(atoi(cmd.c_str() + 9));
            ui->goNow(Screen::SettingsPage);
            Serial.printf("screen settings %d\n", ui->settingsCategory());
        } else if (cmd.compare(0, 4, "tap ") == 0) {
            int x = 0, y = 0;
            if (sscanf(cmd.c_str() + 4, "%d %d", &x, &y) == 2) cydInjectTouch(x, y, 120);
            Serial.printf("tap %d %d\n", x, y);
        } else if (cmd.compare(0, 5, "hold ") == 0) {
            // A long press (the simple mode's gear is held for 2 s to open full mode).
            int x = 0, y = 0, ms = 0;
            if (sscanf(cmd.c_str() + 5, "%d %d %d", &x, &y, &ms) == 3 && ms > 0 && ms <= 10000) cydInjectTouch(x, y, static_cast<uint32_t>(ms));
            Serial.printf("hold %d %d %d\n", x, y, ms);
        } else if (cmd == "where" && ui) {
            Serial.printf("screen %s modal %d\n", screenName(ui->current()), ui->modalOpen() ? 1 : 0);
        } else if (cmd == "lvmem") {
            lv_mem_monitor_t mon;
            lv_mem_monitor(&mon);
            Serial.printf("lvmem total %u free %u max_used %u frag %u%%\n", static_cast<unsigned>(mon.total_size), static_cast<unsigned>(mon.free_size), static_cast<unsigned>(mon.max_used), static_cast<unsigned>(mon.frag_pct));
        } else if (cmd == "panel") {
            // Raw register read-back: ID (04), status (09), power mode (0A),
            // MADCTL (0B), pixel format (0C), ILI9341 ID4 (D3).
            static const uint8_t regs[] = {0x04, 0x09, 0x0A, 0x0B, 0x0C, 0xD3};
            for (uint8_t reg : regs) {
                uint8_t b[5] = {0};
                cydPanelReadRaw(reg, b, sizeof b);
                Serial.printf("panel reg %02X: %02X %02X %02X %02X %02X\n", reg, b[0], b[1], b[2], b[3], b[4]);
            }
            Serial.printf("panel board '%s', backlight pin %d duty %u of 255\n", cydBoard().profile, cydBoard().backlightPin, static_cast<unsigned>(ledcRead(cydBoard().backlightPin)));
        } else if (cmd.compare(0, 7, "invert ") == 0) {
            cydPanelSetInvert(atoi(cmd.c_str() + 7) != 0);
            Serial.printf("invert %d (until restart)\n", atoi(cmd.c_str() + 7) != 0);
        } else if (cmd == "touchcal" || cmd == "touchcal reset") {
            // Recovery: back to the built-in calibration without using the screen.
            Settings st = app->settings();
            if (cmd != "touchcal") {
                st.display.touch = TouchCalibration();
                app->updateSettings(st);
            }
            const TouchCalibration& c = st.display.touch;
            if (c.valid) Serial.printf("touchcal stored: x %d..%d y %d..%d swap %d invert %d %d\n", c.xMin, c.xMax, c.yMin, c.yMax, c.swapXY, c.invertX, c.invertY);
            else Serial.println("touchcal: built-in values");
        } else if (cmd.compare(0, 9, "touchlog ") == 0) {
            touchLog = atoi(cmd.c_str() + 9) != 0;
            Serial.printf("touchlog %d\n", touchLog ? 1 : 0);
        } else if (cmd == "touchspi") {
            cydTouchSpiProbe(Serial);
        } else if (cmd == "touchscan") {
            cydTouchBusScan(Serial);
        } else if (cmd == "touchraw") {
            uint16_t rx = 0, ry = 0;
            bool pressed = cydTouchRaw(rx, ry);
            Serial.printf("touchraw pressed %d x %u y %u irq %d responding %d\n", pressed ? 1 : 0, rx, ry, digitalRead(SOT_TOUCH_IRQ), cydTouchResponding() ? 1 : 0);
        } else if (cmd.compare(0, 3, "bl ") == 0) {
            panel.setBacklight(atoi(cmd.c_str() + 3));
            Serial.printf("backlight %d\n", atoi(cmd.c_str() + 3));
        } else if (cmd.rfind("sd ls", 0) == 0) {
            // Lists a directory of the store that holds artwork and jobs (bring-up: shows where files land).
            std::string dir = cmd.size() > 6 ? cmd.substr(6) : "/";
            std::vector<FileInfo> files;
            IFileSystem* store = app->platform().contentFs();
            Status st = store->list(dir, files);
            Serial.printf("%s %s: %s, %u entr%s\n", store->kind(), dir.c_str(), st.ok() ? "ok" : st.message.c_str(), static_cast<unsigned>(files.size()), files.size() == 1 ? "y" : "ies");
            for (const auto& f : files) Serial.printf("  %s%s %llu\n", f.name.c_str(), f.isDir ? "/" : "", static_cast<unsigned long long>(f.size));
        } else if (cmd == "sd") {
            // Which store holds artwork and jobs (decided at start-up) and its size.
            if (sdCard.present())
                Serial.printf("sd: %s card, total %llu bytes, used %llu bytes; artwork and jobs are on the card; mounted now: %d, mounts since start: %u (last for: %s); "
                              "read streams open %d, most at once %d, file slots %d\n",
                              sdCard.cardType(), sdCard.totalBytes(), sdCard.usedBytes(), sdCard.mounted() ? 1 : 0, sdCard.mountCount(), sdCard.lastMountFor(),
                              sdCard.openStreams(), sdCard.mostStreams(), SOT_SD_MAX_FILES);
            else
                Serial.printf("sd: no card was found at start-up; internal storage in use (%u of %u bytes used)\n",
                              static_cast<unsigned>(fileSystem.usedBytes()), static_cast<unsigned>(fileSystem.totalBytes()));
        } else if (cmd == "heap") {
            // 8-bit: what malloc/new can use; internal: internal RAM only. min = lowest since start:
            // the lowest of the periods' readings, each the sum of every heap region's own lowest
            // point in that period (REQ-CHAT-20261206-013: not the least that was free at one moment).
            const RuntimeDiagnostics d = espSystem.runtime();
            const MemoryInfo m = espSystem.memory();
            Serial.printf("heap free %u largest %u min %u | internal free %u largest %u min %u | failed allocations %u (last %u bytes)\n",
                          static_cast<unsigned>(m.freeHeap), static_cast<unsigned>(m.largestBlock), static_cast<unsigned>(m.minFreeHeap),
                          static_cast<unsigned>(d.internal.freeHeap), static_cast<unsigned>(d.internal.largestBlock), static_cast<unsigned>(d.internal.minFreeHeap),
                          static_cast<unsigned>(d.allocFailures), static_cast<unsigned>(d.lastFailedSize));
            if (*EspSystem::lastFailedAllocWhere()) Serial.printf("  last failed allocation in %s\n", EspSystem::lastFailedAllocWhere());
            if (d.allocFailures)
                Serial.printf("  failed allocations by size: under 256 B %u, under 1 KB %u, under 4 KB %u, under 16 KB %u, 16 KB and more %u (`heap fails`: the last %u)\n",
                              static_cast<unsigned>(d.failedBySize[0]), static_cast<unsigned>(d.failedBySize[1]), static_cast<unsigned>(d.failedBySize[2]),
                              static_cast<unsigned>(d.failedBySize[3]), static_cast<unsigned>(d.failedBySize[4]), static_cast<unsigned>(d.failed.size()));
            {
                char where[48];
                EspSystem::lowestWhere(where, sizeof(where));
                Serial.printf("  min read %s (each heap region's own lowest point of that period, added up)\n", where);
            }
            for (const StageHeapInfo& st : d.stages)
                Serial.printf("  last conversion, %-8s lowest free %u, largest block at its end %u\n", st.stage, static_cast<unsigned>(st.minFreeHeap),
                              static_cast<unsigned>(st.largestBlockAtEnd));
            printLoopCutShort();
        } else if (cmd == "heap regions") {
            // Every heap region with what is free in it now and its own lowest
            // point in the running period: what `min` adds up.
            EspSystem::printRegions(Serial);
        } else if (cmd == "heap watch on" || cmd == "heap watch off") {
            // On: each period of a conversion is also printed region by region
            // as it ends ("heap period <name>: read ..., lowest ... | free ..."), so that
            // one can see whether the regions were low together. Nothing is kept.
            const bool on = cmd == "heap watch on";
            if (EspSystem::watchRegions(on)) Serial.printf("heap watch: %s\n", on ? "on" : "off");
            else Serial.println("heap watch: off (the regions do not add up to the heap's own figures)");
        } else if (cmd == "heap fails") {
            // The last failed allocations, oldest first (REQ-CHAT-20261206-014):
            // when, how large, who asked (the task and the return addresses
            // above malloc: addr2line against this build's firmware.elf), and
            // the heap at that moment. "largest -": not read for that one (the
            // heap is walked for it at most five times a second).
            const RuntimeDiagnostics d = espSystem.runtime();
            Serial.printf("failed allocations: %u in all, the last %u:\n", static_cast<unsigned>(d.allocFailures), static_cast<unsigned>(d.failed.size()));
            for (const FailedAllocation& f : d.failed) {
                Serial.printf("  #%u at %u ms: %u bytes in %s, free %u, largest ", static_cast<unsigned>(f.seq), static_cast<unsigned>(f.timeMs), static_cast<unsigned>(f.size),
                              f.task.c_str(), static_cast<unsigned>(f.freeHeap));
                if (f.largestBlock) Serial.printf("%u", static_cast<unsigned>(f.largestBlock));
                else Serial.print("-");
                Serial.print(", from");
                for (uint32_t pc : f.callers)
                    if (pc) Serial.printf(" 0x%08x", static_cast<unsigned>(pc));
                Serial.println();
            }
        } else if (cmd == "heapmap") {
            printHeapMap();
        } else if (cmd.compare(0, 8, "heapmap ") == 0) {
            unsigned from = 0, span = 0;
            if (sscanf(cmd.c_str() + 8, "%x %u", &from, &span) == 2 && span > 0) printHeapMap(from, span);
            else Serial.println("usage: heapmap <hex address> <bytes>");
        } else if (cmd == "libs") {
            // Which ESP-IDF libraries this image was compiled for (ADR-000225):
            // the name of the `ready:` line, the constant the build tool
            // finds in the image, and the settings the name is made from,
            // read from the sdkconfig.h of this build.
            Serial.printf("libraries %s | \"%s\" | FAT sector %d, buffer in every open file %s, Bluetooth %s, TCP send buffer %d and window %d, "
                          "sockets %d, esp_timer stack %d, event stack %d\n",
                          sot::libraryName(), sot::libraryMarker(), CONFIG_WL_SECTOR_SIZE, SOT_LIB_FAT_CACHE ? "no" : "yes", SOT_LIB_BT ? "off" : "on",
                          CONFIG_LWIP_TCP_SND_BUF_DEFAULT, CONFIG_LWIP_TCP_WND_DEFAULT, CONFIG_LWIP_MAX_SOCKETS, CONFIG_ESP_TIMER_TASK_STACK_SIZE,
                          CONFIG_ESP_SYSTEM_EVENT_TASK_STACK_SIZE);
        } else if (cmd == "tasks") {
            // Every task's stack high-water mark (bytes never used), lowest first.
            RuntimeDiagnostics d = espSystem.runtime();
            std::sort(d.tasks.begin(), d.tasks.end(), [](const TaskStackInfo& a, const TaskStackInfo& b) { return a.stackFreeMin < b.stackFreeMin; });
            for (const TaskStackInfo& t : d.tasks)
                Serial.printf("task %-16s prio %2d core %2d stack never used %u\n", t.name.c_str(), t.priority, t.core, static_cast<unsigned>(t.stackFreeMin));
            Serial.printf("sot-process (ends with each conversion): %u run(s), stack never used %u of %u bytes at the lowest\n",
                          static_cast<unsigned>(d.processRuns), static_cast<unsigned>(d.processStackFreeMin), static_cast<unsigned>(FreeRtosTaskRunner::kStackBytes));
            // Which tasks have thread-local values, and where: a task's
            // exception record is one (esp_platform.h).
            EspTaskLocalList lists[16];
            const size_t have = espTaskLocalLists(lists, 16);
            for (size_t i = 0; i < have; i++) {
                Serial.printf("task %-16s thread-local values: list at 0x%08x, first entry at 0x%08x\n", lists[i].task, static_cast<unsigned>(lists[i].list),
                              static_cast<unsigned>(lists[i].first));
                for (size_t k = 0; k < lists[i].entryCount; k++) {
                    const EspTaskLocalList::Entry& e = lists[i].entries[k];
                    Serial.printf("  entry at 0x%08x: key %u, value at 0x%08x%s\n", static_cast<unsigned>(e.at), static_cast<unsigned>(e.key), static_cast<unsigned>(e.value),
                                  e.exceptionRecord ? " (the task's exception record)" : "");
                }
                if (lists[i].more) Serial.println("  ... and more");
            }
            Serial.printf("%u task(s) with thread-local values\n", static_cast<unsigned>(have));
        } else if (cmd == "wifi on" || cmd == "wifi off") {
            // Switches the access point through the settings, as the touchscreen
            // and PUT /settings do: also when the browser cannot be reached.
            Status ws;
            try {
                ws = app->setNetworkEnabled(cmd == "wifi on");
            } catch (const std::bad_alloc&) {
                ws = makeError(ErrorCode::OutOfMemory, "not enough memory");
            }
            const NetworkLinkStatus n = app->networkStatus();
            Serial.printf("wifi: %s%s%s%s\n", n.active ? "access point on" : "access point off", n.active && !n.pageReady ? ", the page is NOT answering (see `web`)" : "",
                          ws.ok() ? "" : " - ", ws.ok() ? "" : ws.message.c_str());
        } else if (cmd == "web") {
            // The browser page's server: whether it listens, how its starts
            // went, and the IP stack's connections of its port (SOT-NET-006).
            webServerReport(Serial);
        } else if (cmd == "status") {
            Serial.println(api->statusText().c_str());
        } else if (cmd == "diag") {
            Serial.println(api->diagnosticsJson().dump().c_str());
        } else if (mcpConsole(cmd, !app->motion().moving())) {
            // V3 motor output: i2cscan | i2cdiag | mcp | mcptest (esp_mcp.h)
        } else if (cmd.compare(0, 4, "api ") == 0) {
            ApiRequest req;
            size_t a = cmd.find(' ', 4);
            req.method = cmd.substr(4, a == std::string::npos ? std::string::npos : a - 4);
            size_t b = a == std::string::npos ? std::string::npos : cmd.find(' ', a + 1);
            std::string target = a == std::string::npos ? "" : cmd.substr(a + 1, b == std::string::npos ? std::string::npos : b - a - 1);
            size_t q = target.find('?');
            req.path = std::string(kApiPrefix) + target.substr(0, q);
            if (q != std::string::npos) parseQuery(target.substr(q + 1), req.query);
            if (b != std::string::npos) req.body = cmd.substr(b + 1);
            req.session = "serial";
            ApiResponse r = api->handle(req);
            if (r.contentType == "application/json") Serial.printf("%d %s\n", r.status, r.body.c_str());
            else Serial.printf("%d <%s, %u bytes>\n", r.status, r.contentType.c_str(), static_cast<unsigned>(r.body.size()));
        } else {
            Serial.println("commands: status | diag | heap | heap fails | heap regions | heap watch on|off | heapmap [<hex address> <bytes>] | tasks | libs | web | wifi on|off | panel | invert <0|1> | bl <percent> | touchcal [reset] | touchlog <0|1> | i2cscan | i2cdiag | mcp | mcptest <rate> <s> [x|y|xy|alt] [model] | api <METHOD> <path> [json]");
        }
    }
}

void fatalScreen(const char* message) {
    // The display works without storage: say what is wrong instead of a blank screen.
    lv_obj_t* scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x17191C), 0);
    lv_obj_t* l = lv_label_create(scr);
    lv_obj_set_width(l, 300);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(l, lv_color_hex(0xE5484D), 0);
    lv_label_set_text(l, message);
    lv_obj_center(l);
}
}  // namespace

// LVGL ran out of its memory pool or hit an internal assertion: say so and
// restart cleanly (a drawing in progress is then reported as interrupted).
extern "C" void sot_lvgl_assert_failed(void) {
    Serial.println("FATAL: LVGL assertion failed (out of LVGL memory?) - restarting");
    Serial.flush();
    delay(100);
    ESP.restart();
}

void setup() {
    espSystem.begin();   // counts failed allocations from the start
    // This task's exception record, made now. The C++ library makes it with
    // the task's first exception (8 bytes, and 12 for its thread-local entry),
    // and it stays as long as the task: made the first time the main loop
    // caught a lack of memory, with the access point on and the heap at its
    // tightest, it landed in the Picture screen's buffer's place and kept the
    // buffer from being made there again (the 24-byte block {1, 0x3ffbd91c,
    // 0} in tmp/memtest/apcycle-e694f8e.log, REQ-CHAT-20261205-017; and again
    // at 3fff1574 in REQ-CHAT-20261206-014, because the call that stood here
    // was one the compiler leaves out: esp_platform.h).
    const uintptr_t exceptionRecord = espMakeExceptionRecord();
    // rand() has no state per task in this firmware (task_state.cpp).
    Serial.begin(115200);
    delay(50);
    if (!exceptionRecord) Serial.println("WARNING: the main loop's exception record was not made at the start (console `tasks`)");
    Serial.printf("\nSketch-O-Tron %s on %s\n", SOT_VERSION, cydBoard().profile);
    Serial.printf("flash %u MB, free heap %u, largest block %u\n", static_cast<unsigned>(ESP.getFlashChipSize() >> 20), ESP.getFreeHeap(), ESP.getMaxAllocHeap());
    bootHeap("boot");

    panel.begin();
    lv_display_t* display = cydDisplayBegin();
    if (!display) {
        Serial.println("FATAL: display buffer could not be allocated");
        return;
    }
    bootHeap("display");
    storageOk = fileSystem.begin();
    Serial.printf("storage: %s, %u of %u bytes used\n", storageOk ? "LittleFS mounted" : "MOUNT FAILED", static_cast<unsigned>(fileSystem.usedBytes()),
                  static_cast<unsigned>(fileSystem.totalBytes()));
    if (!storageOk) {
        fatalScreen("Sketch-O-Tron\n\nThe internal storage could not be mounted. The device cannot start.");
        return;
    }

    // Memory card: when one is in the slot and can be mounted, the artwork
    // library and the jobs live on it; otherwise everything stays on the
    // internal store. Nothing is moved between the two. Settings and scratch
    // files are always internal.
    bootHeap("littlefs");
    const bool cardOk = sdCard.begin();
    if (cardOk)
        Serial.printf("card: %s found, %llu MB, %llu MB used -> artwork and jobs on the card\n", sdCard.cardType(),
                      sdCard.totalBytes() >> 20, sdCard.usedBytes() >> 20);
    else
        Serial.println("card: none found -> everything on the internal storage");
    bootHeap(cardOk && sdCard.mounted() ? "card" : "no card");

    Platform p;
    p.fs = &fileSystem;
    p.content = cardOk ? &sdCard : nullptr;
    p.clock = &espClock;
    p.system = &espSystem;
    p.network = &wifiLink;
    p.tasks = &taskRunner;
    p.display = &panel;
    p.limits = ResourceLimits::embedded();
    p.limits.heapNow = heapNow;
    p.limits.stageMark = EspSystem::stageMark;   // the heap's lowest point per conversion stage
    p.simHistory = 0;   // no path history on the device: nothing draws it
    // V3: the A4988 drivers through the MCP23017 on IO21/IO22, used by the
    // "V3 hardware" machine profile (nullptr on a board without the motor bus).
    p.hardwareStepper = mcpMotorBegin();
    // The device starts with motion unavailable until a profile is chosen:
    // the V3 hardware (MCP23017) once it is built, or the simulated-motor
    // demonstration (setup wizard, Settings, Machine).
    p.defaults.machine = builtinMachineProfiles()[1];
    app = new Application(p);
    bootHeap("app made");
    app->log().setSink(logSink, nullptr);
    Status st = app->start();
    bootHeap(wifiLink.active() ? "start+AP" : "start");
    if (!st.ok()) {
        fatalScreen(("Sketch-O-Tron\n\nStart-up failed: " + st.message).c_str());
        return;
    }
    api = new Api(*app);
    webServerBegin(*api, &app->log());
    // From the second start of the access point on, the web server's task (it
    // stays once created) is made before the radio's buffers, so that they
    // are given back in one piece when the access point is switched off.
    wifiLink.setBeforeRadio([] { webServerSetActive(true); });
    // The access point reports whether the page answers, not only that the
    // radio is on (SOT-NET-006): the screens show the address only then.
    wifiLink.setPageReady([] { return webServerListening(); });
    bootHeap("api");
    ui = new Ui(*app, &panel);
    if (!cydBoard().capacitive) ui->setTouchCalibrator(&touchCalibrator);   // a capacitive panel needs none
    ui->begin(display);
    bootHeap("ui");
    xTaskCreatePinnedToCore(motionTask, "sot-motion", 4096, nullptr, 3, nullptr, 1);
    bootHeap("motion");
    // The line ends with the libraries this image was compiled for (`stock`:
    // the framework's own; else the items of firmware/sdk_build.py), so that
    // a board can be asked which of the two builds it runs: `pio run -t
    // upload` always writes the first (ADR-000225, firmware/devtool.py boot).
    Serial.printf("ready: free heap %u, largest block %u, min free %u, loop stack never used %u of %u, libraries %s\n", static_cast<unsigned>(ESP.getFreeHeap()),
                  static_cast<unsigned>(ESP.getMaxAllocHeap()), static_cast<unsigned>(ESP.getMinFreeHeap()), static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)),
                  static_cast<unsigned>(kLoopStackBytes), sot::libraryName());
    espSystem.startHeapMonitor();   // from here the lowest free heap is also measured per conversion stage
}

// One log line for each burst of failed allocations (REQ-CHAT-20261206-014).
// The count alone said that 314 had failed, and only the last one's size and
// caller; a reading taken minutes later could not say what the others were,
// nor whether a phone was joined when they failed. The line is written when a
// burst has been quiet for a second, or has lasted five, and only while a
// block is free for its text; until then the burst waits and grows.
void reportFailedAllocations(uint32_t nowMs) {
    static uint32_t reported = 0, seen = 0, firstMs = 0, lastMs = 0;
    const uint32_t n = EspSystem::allocFailureCount();
    if (n == reported) return;
    if (n != seen) {
        if (seen == reported) firstMs = nowMs;
        seen = n;
        lastMs = nowMs;
    }
    if (nowMs - lastMs < 1000 && nowMs - firstMs < 5000) return;
    // Asked at most twice a second: the answer walks the heap with interrupts off.
    static uint32_t askedMs = 0;
    if (nowMs - askedMs < 500) return;
    askedMs = nowMs;
    if (heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) < 2048) return;
    EspSystem::FailureBurst b;
    const bool any = EspSystem::failuresAfter(reported, b);
    char line[240];
    int len = snprintf(line, sizeof line, "%u allocation(s) failed in %u ms", static_cast<unsigned>(n - reported), static_cast<unsigned>(lastMs - firstMs));
    if (any) {
        len += snprintf(line + len, sizeof line - len, "; the largest of the last %u: %u bytes in %s (free %u", static_cast<unsigned>(b.kept), static_cast<unsigned>(b.size), b.task,
                        static_cast<unsigned>(b.freeHeap));
        if (b.largestBlock && len < static_cast<int>(sizeof line)) len += snprintf(line + len, sizeof line - len, ", largest block %u", static_cast<unsigned>(b.largestBlock));
        if (len < static_cast<int>(sizeof line)) len += snprintf(line + len, sizeof line - len, ") from");
        for (uint32_t pc : b.callers)
            if (pc && len < static_cast<int>(sizeof line)) len += snprintf(line + len, sizeof line - len, " 0x%08x", static_cast<unsigned>(pc));
    }
    if (len < static_cast<int>(sizeof line)) {
        const NetworkLinkStatus net = wifiLink.status();
        snprintf(line + len, sizeof line - len, "; Wi-Fi %s, %d joined, %d page socket(s)", net.active ? "on" : "off", net.active ? net.clients : 0, webServerClients());
    }
    reported = n;
    app->log().log(LogLevel::Warn, "memory", line);
}

void loop() {
    static uint32_t lastReport = 0;
    {
        std::lock_guard<std::mutex> lock(appLock);
        loopStep(kStepScreen, [] { lv_timer_handler(); });
        if (app && ui) {
            loopStep(kStepTick, [] { app->tick(); });
            loopStep(kStepUi, [] { ui->tick(); });
            webServerSetActive(wifiLink.active());
            webServerService();   // the browser's request, if one is waiting
            loopStep(kStepStatus, [] { webServerPushStatus(millis()); });
            loopStep(kStepConsole, [] { serialConsole(); });
            loopStep(kStepConsole, [] { reportFailedAllocations(millis()); });
        }
    }
    // Said once a second at most, in a line that needs no memory.
    {
        static uint32_t saidMs = 0;
        const uint32_t total = loopCutShortTotal() + webServerCutShort();
        if (total != loopCutShortSaid && millis() - saidMs > 1000) {
            saidMs = millis();
            Serial.printf("memory: %u step(s) cut short since the last line\n", static_cast<unsigned>(total - loopCutShortSaid));
            loopCutShortSaid = total;
        }
    }
    sdCard.poll();   // gives the card's buffers back after a few idle seconds
    if (espSystem.restartAtMs && millis() > espSystem.restartAtMs) ESP.restart();
if (touchLog) {
        static uint32_t lastTouch = 0;
        uint16_t rx, ry;
        if (millis() - lastTouch > 200 && cydTouchRaw(rx, ry)) {
            lastTouch = millis();
            Serial.printf("touch raw x=%u y=%u screen %s\n", rx, ry, ui ? screenName(ui->current()) : "-");
        }
    }
    if (millis() - lastReport > 60000) {
        lastReport = millis();
        Serial.printf("heap free %u, largest %u, min %u, loop stack never used %u\n", static_cast<unsigned>(ESP.getFreeHeap()),
                      static_cast<unsigned>(ESP.getMaxAllocHeap()), static_cast<unsigned>(EspSystem::minFreeSinceStart(true)),
                      static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
    }
    delay(5);
}

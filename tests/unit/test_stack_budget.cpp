// The conversion task's stack against a budget (SOT-STO-003;
// REQ-CHAT-20261206-009, ADR-000227).
//
// On the device a conversion runs on the task "sot-process", whose stack is
// 12,288 bytes (firmware/src/esp_platform.h); a chain of calls deeper than
// that restarts the board. This file runs what that task runs, the whole of
// it: Application's processing entry, on the device's limits and paths (the
// scratch arena, the strokes in scratch storage, the path written to its
// scratch file from its first point, the joins routed), on a stack that was
// painted beforehand (tests/support/stack_probe.h), and holds the bytes used
// to a budget.
//
// What the figure is, and what it is not:
//   * It is the application's own chain in the host's frames (x86-64, the
//     build's optimization), not the device's (Xtensa, -Os): the same code
//     takes other amounts there. The budget below is a host figure, set
//     from the measured one with a little room; the device's figures for
//     the same chain are in docs/PERFORMANCE.md beside it.
//   * It has no file system below it. On the device every write and read of
//     a scratch file goes down through the Arduino file class, newlib, the
//     VFS, LittleFS and the flash driver on the same stack, and the deepest
//     point of a conversion is such a write: the path's, from inside the
//     route. By the board's figures that takes 2.0 to 2.4 KB below the
//     application's chain, by the frames of the firmware's code 3.2 KB at
//     most (an estimate from its call graph), and it is not the same from
//     one conversion to the next: some hundred bytes, with what LittleFS
//     has to do for that write and whether an interrupt's frame falls on
//     it. Here the store is MemFileSystem, a few small frames. So a change
//     of the device's margin that comes from below the application does
//     not show here (the 248 bytes between two firmware builds that led to
//     this test were such a change: the application's frames along the
//     chain were the same in both). A change of the application's chain
//     does show, and that is what this test holds: a stage's locals put
//     back into a frame that stays under the planner, a larger buffer on
//     the way to the path's writes, a recursion.
//
// SOT_STACK_REPORT=1 runs every picture of the gallery (examples/artwork,
// examples/gallery/vector, examples/gallery/generated, each also as the
// gallery gives it when it has a line drawing in examples/gallery/svg, and
// the gallery's own line art there) and prints each figure; without it the
// four pictures the board is checked with run.
#include <dirent.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "application/app.h"
#include "drawing/svg.h"
#include "fixtures.h"
#include "image/decode.h"
#include "image/looks.h"
#include "platform/desktop_platform.h"
#include "platform/posix_fs.h"
#include "stack_probe.h"
#include "storage/gallery.h"
#include "storage/library.h"
#include "test.h"

using namespace sot;
using namespace sot_test;

namespace {

// The host's budget for the conversion task's stack, one for every look
// (bytes; see the head of this file). It is Crosshatch's figure over the
// whole gallery with 512 bytes of room, measured with GCC 13.3 on x86-64
// (SOT_STACK_REPORT=1; the four pictures alone give the same within 32 to
// 344 bytes):
//
//                     Debug build            Release build
//                     before    after        before    after
//   Crosshatch        12,160    10,880       11,048     9,240
//   Lines             12,432    11,152       11,080     8,984
//   Pattern            5,424     4,496        5,640     3,696
//
// "before" is the code before REQ-CHAT-20261206-009, when the pipeline's
// stages were one function and planPathTo() held every branch's locals:
// 1,280 bytes more in a Debug build, 1,808 in a Release build (on the
// device 1,792: docs/PERFORMANCE.md). So the budget fails when 512 bytes
// of that come back. Lines' largest figure is an SVG's own lines sent as
// an upload (they are joined by the same route as Crosshatch's strokes); a
// photograph's line drawing takes 9,808 (Debug) and 8,368 (Release), a
// gallery line drawing drawn as it is 5,584 and 4,016. Another compiler
// gives other figures: measure both columns again with it before changing
// the budget.
#if defined(NDEBUG)
constexpr size_t kHostStackBudget = 9240 + 512;
#else
constexpr size_t kHostStackBudget = 10880 + 512;
#endif

// The conversion's task: what Application starts in the background runs here
// to its end on a painted stack, as it does on the device's task.
struct ProbedTask : ITaskRunner {
    size_t used = 0;
    bool run(Fn fn, void* ctx) override {
        used = runOnProbedStack([&] { fn(ctx); });
        return true;
    }
    bool busy() const override { return false; }
};

// The heap's figures as the board reports them while it is idle (firmware
// 097e104: 103,328 bytes free and the largest block 57,332 with the access
// point off, 67,580 and 45,044 with it on). They make the conversion take
// the device's paths: its arena, its work memory, the route split to fit.
// The model of the heap itself is tests/unit/test_memory.cpp's.
struct BoardHeap : ISystem {
    uint32_t free = 103328, largest = 57332;
    MemoryInfo memory() override {
        MemoryInfo m;
        m.available = true;
        m.freeHeap = m.minFreeHeap = free;
        m.largestBlock = largest;
        return m;
    }
    std::string hardwareProfile() override { return "test"; }
    void restart() override {}
};

struct Picture {
    std::string id;
    std::string file;    // the picture: a photograph or an SVG
    std::string lines;   // the gallery's line drawing of it, or empty
};

bool endsWith(const std::string& s, const char* tail) {
    const std::string t(tail);
    return s.size() >= t.size() && s.compare(s.size() - t.size(), t.size(), t) == 0;
}

std::string sourcePath(const std::string& rel) { return std::string(SOT_SOURCE_DIR) + "/" + rel; }

// A picture as the device stores it (160 pixels on the long side).
bool storedPicture(const std::string& file, GrayImage& stored) {
    std::string bytes;
    if (!readHostFile(file, bytes)) return false;
    if (endsWith(file, ".svg")) {
        StringReadStream rs(bytes);
        return renderSvg(rs, ResourceLimits::embedded().maxNormalizedDim, 20000, stored).ok();
    }
    GrayImage full;
    if (!decodeImage(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size(), ResourceLimits::desktop(), full).ok()) return false;
    return fitWithin(full, ResourceLimits::embedded().maxNormalizedDim, stored).ok();
}

struct Figure {
    std::string picture, look, how;
    size_t stack = 0;
    uint32_t points = 0;
    Status status;
};

// One picture in the three looks, on the device's limits. `asGallery`: taken
// from the gallery on the card (with its line drawing, which the Lines look
// then draws as it is); otherwise sent to the device as an upload (a
// photograph at the stored size, an SVG as it is: Lines draws an SVG's own
// lines and makes a photograph's on the device).
void convertPicture(const Picture& pic, bool asGallery, const BoardHeap& heap, std::vector<Figure>& out) {
    MemFileSystem internal(2031616);
    MemFileSystem card(64 * 1024 * 1024);
    DesktopClock clock(true);
    BoardHeap system = heap;
    ProbedTask task;
    Platform p;
    p.fs = &internal;
    p.content = &card;
    p.clock = &clock;
    p.system = &system;
    p.tasks = &task;
    p.limits = ResourceLimits::embedded();
    Figure base;
    base.picture = pic.id;
    base.how = asGallery ? "gallery" : "upload";
    GrayImage stored;
    if (!storedPicture(pic.file, stored)) {
        base.status = makeError(ErrorCode::IoError, "the picture could not be read");
        out.push_back(base);
        return;
    }
    bool hasSvg = false;
    if (asGallery) {
        (void)card.makeDir("/gallery");
        GrayImage thumb;
        (void)fitWithin(stored, kGalleryThumbW, thumb);
        std::string svg;
        hasSvg = !pic.lines.empty() && readHostFile(pic.lines, svg);
        const std::string index = "#sot-gallery\t2\t1\nC\ttest\tTest\nP\t" + pic.id + "\ttest\t" + pic.id + "\teasy\t10\t" +
                                  (hasSvg ? "lines,photo" : "photo") + "\t" + (hasSvg ? "vector" : "raster") + "\t" + std::to_string(stored.width()) +
                                  "x" + std::to_string(stored.height()) + "\t" + (hasSvg ? "svg" : "") + "\tA picture.\ttest\ttest\n";
        (void)writeGrayFile(card, "/gallery/" + pic.id + ".gray", stored);
        (void)writeGrayFile(card, "/gallery/" + pic.id + ".t.gray", thumb);
        if (hasSvg) (void)card.writeFile("/gallery/" + pic.id + ".svg", svg.data(), svg.size());
        (void)card.writeFile("/gallery/index.tsv", index.data(), index.size());
    }
    Application app(p);
    base.status = app.start();
    ArtworkMeta meta;
    if (base.status.ok()) {
        if (asGallery) {
            base.status = app.useGalleryPicture(pic.id, &meta);
        } else {
            std::string upload;
            if (endsWith(pic.file, ".svg")) (void)readHostFile(pic.file, upload);
            else upload = encodePng(stored);
            hasSvg = endsWith(pic.file, ".svg");
            base.status = app.importArtwork(reinterpret_cast<const uint8_t*>(upload.data()), upload.size(), pic.id, meta);
            if (base.status.ok()) base.status = app.selectArtwork(meta.id);
        }
    }
    if (!base.status.ok()) {
        out.push_back(base);
        return;
    }
    for (const char* key : {"lines", "pattern", "crosshatch"}) {
        Figure f = base;
        f.look = key;
        const int li = lookIndex(key);
        if (li < 0) {
            f.status = makeError(ErrorCode::NotFound, "no such look");
            out.push_back(f);
            continue;
        }
        int choice[kLookControls];
        lookStartChoices(looks()[static_cast<size_t>(li)], choice);
        f.status = app.setWorkingSettings(applyLook(looks()[static_cast<size_t>(li)], app.workspace().settings, choice, hasSvg));
        task.used = 0;
        if (f.status.ok()) f.status = app.startProcessing(true);
        if (f.status.ok()) f.status = app.processingStatus();
        f.stack = task.used;
        if (f.status.ok()) {
            const Workspace& ws = app.workspace();
            f.points = ws.stats.points;
            // The device's paths were taken: the path is in its scratch
            // file, and the arena was lent and given back (an SVG's own
            // lines are drawn without one: nothing of theirs is an image).
            const bool ownLines = hasSvg && std::string(key) == "lines";
            if (!ws.hasPath || !ws.path.onStorage() || app.scratch().reserved() || (!ownLines && app.scratch().lastCapacity() == 0))
                f.status = makeError(ErrorCode::InvalidState, std::string("the conversion did not take the device's paths:") + (ws.hasPath ? "" : " no path") +
                                                                  (ws.path.onStorage() ? "" : " path in memory") + (app.scratch().reserved() ? " arena kept" : "") +
                                                                  (app.scratch().lastCapacity() ? "" : " no arena"));
        }
        out.push_back(f);
    }
}

void listDir(const std::string& rel, const char* ext, std::vector<std::string>& ids) {
    DIR* d = opendir(sourcePath(rel).c_str());
    if (!d) return;
    const std::string tail(ext);
    while (const dirent* e = readdir(d)) {
        const std::string name = e->d_name;
        if (name.size() > tail.size() && endsWith(name, ext)) ids.push_back(name.substr(0, name.size() - tail.size()));
    }
    closedir(d);
    std::sort(ids.begin(), ids.end());
}

// The pictures: the four the board is checked with, or the whole gallery.
std::vector<Picture> pictures(bool all) {
    std::vector<Picture> out;
    auto add = [&](const std::string& id, const std::string& rel) {
        Picture p;
        p.id = id;
        p.file = sourcePath(rel);
        const std::string lines = sourcePath("examples/gallery/svg/" + id + ".svg");
        std::string probe;
        if (p.file != lines && readHostFile(lines, probe)) p.lines = lines;
        out.push_back(p);
    };
    if (!all) {
        add("pagoda", "examples/artwork/pagoda.jpeg");
        add("cat", "examples/artwork/cat.jpeg");
        add("celtic-knot", "examples/artwork/celtic-knot.jpeg");
        add("f1-jet", "examples/gallery/vector/f1-jet.svg");
        return out;
    }
    std::vector<std::string> ids;
    for (const char* ext : {".jpeg", ".png"}) {
        ids.clear();
        listDir("examples/artwork", ext, ids);
        for (const auto& id : ids) add(id, "examples/artwork/" + id + ext);
    }
    ids.clear();
    listDir("examples/gallery/generated", ".png", ids);
    for (const auto& id : ids) add(id, "examples/gallery/generated/" + id + ".png");
    ids.clear();
    listDir("examples/gallery/vector", ".svg", ids);
    for (const auto& id : ids) add(id, "examples/gallery/vector/" + id + ".svg");
    // The gallery's own line art: the SVG is the picture and its line drawing.
    const size_t known = out.size();
    ids.clear();
    listDir("examples/gallery/svg", ".svg", ids);
    for (const auto& id : ids) {
        bool drawingOfAnother = false;
        for (size_t i = 0; i < known; i++) drawingOfAnother = drawingOfAnother || out[i].id == id;
        if (drawingOfAnother) continue;
        Picture p;
        p.id = id;
        p.file = p.lines = sourcePath("examples/gallery/svg/" + id + ".svg");
        out.push_back(p);
    }
    return out;
}

}  // namespace

// The stack a conversion's task uses stays within the budget in every look:
// Crosshatch, the deepest (its hatch strokes are joined by the route, which
// writes the path from inside it), Pattern and Lines, for a photograph sent
// to the device, an SVG, and a gallery picture drawn from its line drawing;
// with the heap's figures of the access point off and on (less memory: a
// smaller arena, the route in more parts; the access point itself is not on).
TEST(stack_budget_a_conversion_task_stays_within_its_stack_budget_in_every_look) {
    const bool all = getenv("SOT_STACK_REPORT") != nullptr;
    BoardHeap off, on;
    on.free = 67580;
    on.largest = 45044;
    std::vector<Figure> figs;
    for (const Picture& pic : pictures(all)) {
        convertPicture(pic, false, off, figs);
        if (!pic.lines.empty()) convertPicture(pic, true, off, figs);
        if (!all && pic.id == "pagoda") {   // the board's deepest picture once more, with the heap the access point leaves
            const size_t at = figs.size();
            convertPicture(pic, false, on, figs);
            for (size_t i = at; i < figs.size(); i++) figs[i].how += ", less heap";
        }
    }
    REQUIRE(!figs.empty());
    size_t worst[3] = {0, 0, 0};
    std::string worstOf[3];
    const char* keys[3] = {"lines", "pattern", "crosshatch"};
    size_t converted = 0;
    for (const Figure& f : figs) {
        if (all)
            printf("    %-22s %-10s %-26s stack %6zu B, %6u points%s%s\n", f.picture.c_str(), f.look.c_str(), f.how.c_str(), f.stack, f.points,
                   f.status.ok() ? "" : ": ", f.status.ok() ? "" : f.status.message.c_str());
        // In the whole gallery a picture the device refuses (an SVG larger
        // than an upload may be) is listed, not a failure of the budget.
        if (!all) CHECK_OK(f.status);
        if (!f.status.ok()) continue;
        converted++;
        for (int k = 0; k < 3; k++)
            if (f.look == keys[k] && f.stack > worst[k]) {
                worst[k] = f.stack;
                worstOf[k] = f.picture + " (" + f.how + ")";
            }
#if !defined(__SANITIZE_ADDRESS__)
        CHECK(f.stack > 0);
        if (f.stack > kHostStackBudget)
            printf("    over the budget: %s %s (%s) %zu B\n", f.picture.c_str(), f.look.c_str(), f.how.c_str(), f.stack);
        CHECK(f.stack <= kHostStackBudget);
#endif
    }
    CHECK(converted >= 12);
    printf("    conversion task stack on the host probe, budget %zu B: Lines %zu B (%s), Pattern %zu B (%s), Crosshatch %zu B (%s); %zu conversions\n",
           kHostStackBudget, worst[0], worstOf[0].c_str(), worst[1], worstOf[1].c_str(), worst[2], worstOf[2].c_str(), converted);
}

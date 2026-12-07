// Sketch-O-Tron tests — shared fixtures: synthetic images and a complete
// application wired to in-memory storage, a manual clock and simulated motors.
#pragma once
#include <functional>
#include <memory>
#include <string>

#include "application/app.h"
#include "platform/desktop_platform.h"
#include "storage/filesystem.h"

namespace sot_test {

// Deterministic synthetic images.
sot::GrayImage gradientImage(int w, int h);              // black (left) to white (right)
sot::GrayImage discImage(int w, int h);                  // black disc on white
sot::GrayImage photoImage(int w, int h);                 // smooth tones with detail
sot::GrayImage filledImage(int w, int h, uint8_t v);

// Scratch directory unique to this process, removed by the caller if wanted.
std::string scratchDir(const std::string& name);

// A small built-in gallery under /gallery of `fs` (format 2 of
// tools/gallery/build_gallery.py: stored-format pictures): category "animals" with 8 pictures
// (a0..a6 and c0; a0 and a3 are starters, a0 recommends crosshatch) and
// "calibration" with c0. Returns the picture ids in index order.
std::vector<std::string> writeTestGallery(sot::IFileSystem& fs);

// A small line drawing as tools/vectorize writes it: 160 x 120 user units, its
// shapes in drawing order (data-sot-order="as-written"): a frame, a diagonal
// and a circle.
std::string lineDrawingSvg();
// Gives picture `id` of writeTestGallery its line drawing, as
// tools/gallery/build_gallery.py does: the "svg" flag, `looks` as its
// recommended looks and, unless withFile is false, <id>.svg.
void addGalleryLines(sot::MemFileSystem& fs, const std::string& id, const std::string& looks = "lines,photo", bool withFile = true);
// Everything a stream gives.
std::string readAll(sot::IReadStream& in);

struct TestNetwork : sot::INetworkLink {
    bool active = false;
    bool failStart = false;
    std::string ssid;
    int clients = 0;
    bool pageReady = true;   // the web server is listening (NetworkLinkStatus::pageReady, SOT-NET-006)
    sot::Status start(const std::string& s) override;
    void stop() override { active = false; }
    sot::NetworkLinkStatus status() override;
};

// A started Application over a MemFileSystem (kept by the rig, so a second
// rig can "restart" on the same storage).
struct AppRig {
    // hardware: an optional real motor driver for the "mcp23017" profile (V3 tests).
    // limits: the platform's resource limits (default: the desktop's).
    explicit AppRig(std::shared_ptr<sot::MemFileSystem> storage = nullptr, bool withNetwork = true, sot::IStepperDriver* hardware = nullptr,
                    const sot::ResourceLimits* limits = nullptr);
    std::shared_ptr<sot::MemFileSystem> fs;
    sot::DesktopClock clock{true};
    sot::DesktopSystem system;
    TestNetwork network;
    std::unique_ptr<sot::Application> app;
    // Called after every 1 ms motion tick (V3 tests: run the step executor).
    std::function<void()> afterMotionTick;

    // Advances simulated time: motion in 1 ms slices, application tick every 10 ms.
    void run(uint64_t ms);
    // Runs until the predicate holds or the timeout passes; returns whether it held.
    template <typename Pred>
    bool runUntil(Pred pred, uint64_t timeoutMs = 600000) {
        for (uint64_t t = 0; t < timeoutMs; t += 10) {
            if (pred()) return true;
            run(10);
        }
        return pred();
    }
    // Imports a synthetic image; returns the artwork id ("" on failure).
    std::string addArtwork(const std::string& name = "Test art");
    // Selects an artwork, applies a profile, generates the path and saves the job.
    sot::Status prepareJob(const std::string& artworkId, const std::string& profile, std::string* jobId = nullptr);
    // Sets the origin at the current position.
    sot::Status originHere();
};

}  // namespace sot_test

#include "fixtures.h"

#include <unistd.h>

#include <cmath>

#include "platform/posix_fs.h"

namespace sot_test {

using namespace sot;

GrayImage gradientImage(int w, int h) {
    GrayImage img;
    img.create(w, h);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) img.at(x, y) = static_cast<uint8_t>(x * 255 / (w - 1));
    return img;
}

GrayImage discImage(int w, int h) {
    GrayImage img;
    img.create(w, h, 255);
    double r = std::min(w, h) * 0.3;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            if (std::hypot(x - w * 0.5, y - h * 0.5) < r) img.at(x, y) = 0;
    return img;
}

GrayImage photoImage(int w, int h) {
    GrayImage img;
    img.create(w, h);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            double v = 0.5 + 0.3 * std::sin(x * 0.11) * std::cos(y * 0.07) + 0.2 * std::sin((x + y) * 0.031);
            double d = std::hypot(x - w * 0.6, y - h * 0.4) / (h * 0.35);
            if (d < 1) v *= 0.35 + 0.65 * d;
            if (x > w * 0.12 && x < w * 0.34 && y > h * 0.55 && y < h * 0.85) v = 0.15;   // a hard-edged object
            img.at(x, y) = static_cast<uint8_t>(std::min(255.0, std::max(0.0, v * 255.0)));
        }
    return img;
}

GrayImage filledImage(int w, int h, uint8_t v) {
    GrayImage img;
    img.create(w, h, v);
    return img;
}

std::string scratchDir(const std::string& name) {
    std::string dir = std::string(SOT_SOURCE_DIR) + "/tmp/tests/" + name + "-" + std::to_string(getpid());
    removeHostTree(dir);
    makeHostDirs(dir);
    return dir;
}

Status TestNetwork::start(const std::string& s) {
    if (failStart) return makeError(ErrorCode::IoError, "radio failure");
    active = true;
    ssid = s;
    return Status::Ok();
}

NetworkLinkStatus TestNetwork::status() {
    NetworkLinkStatus st;
    st.supported = true;
    st.active = active;
    st.ssid = ssid;
    st.address = active ? "192.168.4.1" : "";
    st.clients = clients;
    return st;
}

std::vector<std::string> writeTestGallery(IFileSystem& fs) {
    (void)fs.makeDir("/gallery");
    std::vector<std::string> ids;
    std::string index = "#sot-gallery\t1\t8\nC\tanimals\tAnimals\nC\tcalibration\tCalibration & Test\n# a comment\n";
    const char* difficulty[3] = {"easy", "medium", "advanced"};
    for (int i = 0; i < 8; i++) {
        const bool chart = i == 7;
        const std::string id = chart ? "c0" : "a" + std::to_string(i);
        const std::string cats = chart ? "calibration,animals" : "animals";
        const std::string looks = i == 0 ? "crosshatch,photo" : chart ? "line_art" : "photo,halftone";
        const std::string flags = (i == 0 || i == 3) ? "starter" : "";
        index += "P\t" + id + "\t" + cats + "\t" + (chart ? std::string("Chart") : "Picture " + std::to_string(i)) + "\t" + difficulty[i % 3] +
                 "\t" + std::to_string(2 + i) + ".5\t" + looks + "\t" + (chart ? "vector" : "raster") + "\t160x120\t" + flags +
                 "\tA test picture.\ttest fixture\ttest licence\n";
        const std::string png = encodePng(photoImage(160, 120)), thumb = encodePng(photoImage(64, 48));
        (void)fs.writeFile("/gallery/" + id + ".png", png.data(), png.size());
        (void)fs.writeFile("/gallery/" + id + ".t.png", thumb.data(), thumb.size());
        ids.push_back(id);
    }
    (void)fs.writeFile("/gallery/index.tsv", index.data(), index.size());
    return ids;
}

AppRig::AppRig(std::shared_ptr<MemFileSystem> storage, bool withNetwork, IStepperDriver* hardware) : fs(storage ? storage : std::make_shared<MemFileSystem>()) {
    clock.setUnixTime(1700000000);
    Platform p;
    p.fs = fs.get();
    p.clock = &clock;
    p.system = &system;
    p.network = withNetwork ? &network : nullptr;
    p.limits = ResourceLimits::desktop();
    p.hardwareStepper = hardware;
    app.reset(new Application(p));
    app->start();
}

void AppRig::run(uint64_t ms) {
    for (uint64_t i = 0; i < ms; i++) {
        clock.advance(1);
        app->motionTick(1000);
        if (afterMotionTick) afterMotionTick();
        if ((i % 10) == 9) app->tick();
    }
    app->tick();
}

std::string AppRig::addArtwork(const std::string& name) {
    ArtworkMeta meta;
    std::string png = encodePng(photoImage(200, 150));
    if (!app->importArtwork(reinterpret_cast<const uint8_t*>(png.data()), png.size(), name, meta).ok()) return "";
    return meta.id;
}

Status AppRig::prepareJob(const std::string& artworkId, const std::string& profile, std::string* jobId) {
    Status st = app->selectArtwork(artworkId);
    if (!st.ok()) return st;
    st = app->applyProfile(profile);
    if (!st.ok()) return st;
    st = app->startProcessing(true);
    if (!st.ok()) return st;
    if (!app->processingStatus().ok()) return app->processingStatus();
    return app->saveJob("", jobId);
}

Status AppRig::originHere() { return app->setOrigin(kTouchController); }

}  // namespace sot_test

#include "fixtures.h"

#include <fcntl.h>
#include <unistd.h>

#include <cmath>

#include "platform/posix_fs.h"
#include "test.h"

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

const char* const kBoardInternal = "_littlefs";
const char* const kBoardCard = "_sd";

BoardDir::BoardDir(const std::string& name) : path(scratchDir(name)) {
    back_ = open(".", O_RDONLY | O_DIRECTORY);
    entered = back_ >= 0 && chdir(path.c_str()) == 0;
}

void BoardDir::leave() {
    if (back_ < 0) return;
    if (entered && fchdir(back_) != 0) fail(__FILE__, __LINE__, "the working directory could not be restored after a case's run in its scratch directory");
    close(back_);
    back_ = -1;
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
    st.pageReady = pageReady;
    return st;
}

std::vector<std::string> writeTestGallery(IFileSystem& fs) {
    (void)fs.makeDir("/gallery");
    std::vector<std::string> ids;
    std::string index = "#sot-gallery\t2\t8\nC\tanimals\tAnimals\nC\tcalibration\tCalibration & Test\n# a comment\n";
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
        (void)writeGrayFile(fs, "/gallery/" + id + ".gray", photoImage(160, 120));
        (void)writeGrayFile(fs, "/gallery/" + id + ".t.gray", photoImage(64, 48));
        ids.push_back(id);
    }
    (void)fs.writeFile("/gallery/index.tsv", index.data(), index.size());
    return ids;
}

std::string lineDrawingSvg() {
    return "<?xml version=\"1.0\"?>\n"
           "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 160 120\" data-sot-order=\"as-written\">\n"
           "<path d=\"M10 10 H150 V110 H10 Z\"/>\n"
           "<path d=\"M10 10 L150 110\"/>\n"
           "<circle cx=\"80\" cy=\"60\" r=\"30\"/>\n"
           "</svg>\n";
}

void addGalleryLines(MemFileSystem& fs, const std::string& id, const std::string& looks, bool withFile) {
    std::string* index = fs.raw("/gallery/index.tsv");
    if (!index) return;
    const size_t rec = index->find("P\t" + id + "\t");
    if (rec == std::string::npos) return;
    const size_t end = index->find('\n', rec);
    std::vector<std::string> f;
    for (size_t at = rec; at <= end;) {
        size_t tab = index->find('\t', at);
        if (tab == std::string::npos || tab > end) tab = end;
        f.push_back(index->substr(at, tab - at));
        at = tab + 1;
    }
    if (f.size() < 13) return;
    f[6] = looks;                                       // "P" is field 0: the looks are field 6, the flags field 9
    f[9] = f[9].empty() ? "svg" : f[9] + ",svg";
    std::string line;
    for (size_t i = 0; i < f.size(); i++) line += (i ? "\t" : "") + f[i];
    index->replace(rec, end - rec, line);
    if (withFile) {
        const std::string svg = lineDrawingSvg();
        (void)fs.writeFile("/gallery/" + id + ".svg", svg.data(), svg.size());
    }
}

std::string readAll(IReadStream& in) {
    std::string out;
    uint8_t buf[512];
    for (size_t n; (n = in.read(buf, sizeof buf)) > 0;) out.append(reinterpret_cast<const char*>(buf), n);
    return out;
}

AppRig::AppRig(std::shared_ptr<MemFileSystem> storage, bool withNetwork, IStepperDriver* hardware, const ResourceLimits* limits)
    : fs(storage ? storage : std::make_shared<MemFileSystem>()) {
    clock.setUnixTime(1700000000);
    Platform p;
    p.fs = fs.get();
    p.clock = &clock;
    p.system = &system;
    p.network = withNetwork ? &network : nullptr;
    p.limits = limits ? *limits : ResourceLimits::desktop();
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

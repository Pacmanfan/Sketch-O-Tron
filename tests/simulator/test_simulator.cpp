// Simulator tests: the touchscreen UI driven by simulated touches, the
// virtual Etch A Sketch, and the HTTP/WebSocket server over real sockets.
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <cstring>
#include <thread>

#include "configuration/settings.h"
#include "fixtures.h"
#include "image/decode.h"
#include "image/looks.h"
#include "platform/posix_fs.h"
#include "sim/simulator.h"
#include "sim/tools.h"
#include "src/libs/qrcode/qrcodegen.h"
#include "test.h"

using namespace sot;
using namespace sot_test;

namespace {
SimOptions headless(const std::string& name, int port = -1) {
    SimOptions o;
    o.dataDir = scratchDir(name);
    o.headless = true;
    o.manualClock = true;
    o.httpPort = port;
    o.skipWizard = true;
    o.backgroundProcessing = false;
    o.fullMode = true;   // these tests drive the full interface; the simple mode has its own (sim_kiosk_*)
    return o;
}

// Touch targets of the 320x240 layout (screen coordinates).
struct Tap { int x, y; };
const Tap kMainArtwork{35, 150}, kMainManual{159, 150}, kMainSettings{283, 150}, kMainStart{160, 203};
const Tap kBrowserFirst{55, 102}, kDetailPrepare{240, 174}, kBack{20, 13};
const Tap kPrepareSave{250, 189}, kPreparePosition{49, 222}, kPrepareReady{250, 222};
const Tap kManualRight{134, 109}, kManualDown{82, 163}, kManualSetOrigin{56, 217}, kManualPrepare{264, 217}, kManualGoToOrigin{240, 175};
const Tap kDrawingPause{80, 210}, kDrawingStop{240, 210}, kConfirmOk{225, 168};

size_t distinctColours(const uint16_t* px, size_t n) {
    std::vector<uint16_t> seen;
    for (size_t i = 0; i < n && seen.size() < 64; i += 7) {
        bool found = false;
        for (uint16_t c : seen) found = found || c == px[i];
        if (!found) seen.push_back(px[i]);
    }
    return seen.size();
}

// ---- tiny blocking-with-pump HTTP client ----
struct Client {
    int fd = -1;
    Simulator& sim;
    Client(Simulator& s, int port) : sim(s) {
        fd = socket(AF_INET, SOCK_STREAM, 0);
        sockaddr_in a;
        memset(&a, 0, sizeof(a));
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        a.sin_port = htons(static_cast<uint16_t>(port));
        if (connect(fd, reinterpret_cast<sockaddr*>(&a), sizeof(a)) != 0) {
            ::close(fd);
            fd = -1;
        } else {
            fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
        }
    }
    ~Client() { if (fd >= 0) ::close(fd); }
    void sendAll(const std::string& data) {
        size_t off = 0;
        for (int guard = 0; off < data.size() && guard < 100000; guard++) {
            ssize_t n = ::send(fd, data.data() + off, data.size() - off, MSG_NOSIGNAL);
            if (n > 0) off += static_cast<size_t>(n);
            else sim.step(1);
        }
    }
    // Reads until the peer closes or `ms` of simulated time passed.
    std::string readFor(uint32_t ms, bool untilClose = true) {
        std::string out;
        char buf[8192];
        for (uint32_t t = 0; t < ms; t += 2) {
            sim.step(2);
            for (;;) {
                ssize_t n = recv(fd, buf, sizeof(buf), 0);
                if (n > 0) { out.append(buf, static_cast<size_t>(n)); continue; }
                if (n == 0 && untilClose) return out;
                break;
            }
        }
        return out;
    }
    bool closedByPeer() {
        char b;
        ssize_t n = recv(fd, &b, 1, MSG_PEEK);
        return n == 0;
    }
};

std::string httpRequest(Simulator& sim, const std::string& method, const std::string& target, const std::string& body = "", const std::string& headers = "") {
    Client c(sim, sim.server()->port());
    if (c.fd < 0) return "";
    c.sendAll(method + " " + target + " HTTP/1.1\r\nHost: sim\r\nContent-Length: " + std::to_string(body.size()) + "\r\n" + headers + "\r\n" + body);
    return c.readFor(3000);
}
int statusOf(const std::string& response) { return response.size() > 12 ? atoi(response.c_str() + 9) : 0; }
std::string bodyOf(const std::string& response) {
    size_t p = response.find("\r\n\r\n");
    return p == std::string::npos ? "" : response.substr(p + 4);
}
}  // namespace

TEST(sim_touchscreen_shows_main_screen_without_wifi) {
    Simulator sim(headless("main"));
    REQUIRE_OK(sim.start());
    sim.step(200);
    CHECK(sim.ui().current() == Screen::Main);
    CHECK(sim.server() == nullptr);                              // no network at all
    CHECK(!sim.app().networkStatus().supported);
    std::string png = sim.options().dataDir + "/main.png";
    REQUIRE(sim.screenshot(png));
    std::string file;
    REQUIRE(readHostFile(png, file));
    CHECK(file.size() > 1000);
    CHECK(file.compare(1, 3, "PNG") == 0);
    removeHostTree(sim.options().dataDir);
}

TEST(sim_first_run_shows_the_setup_wizard_and_finishes_without_wifi) {
    SimOptions o = headless("wizard");
    o.skipWizard = false;
    Simulator sim(o);
    REQUIRE_OK(sim.start());
    sim.step(100);
    CHECK(sim.ui().current() == Screen::Wizard);
    for (int i = 0; i < 8; i++) sim.click(255, 26 + 172 + 19);    // Next ... Finish, never enabling Wi-Fi
    CHECK(sim.ui().current() == Screen::Main);
    CHECK(sim.app().settings().system.firstRunDone);
    CHECK(!sim.app().settings().network.apEnabled);              // setup completes without any network
    removeHostTree(o.dataDir);
}

TEST(sim_standalone_workflow_by_touch_only) {
    Simulator sim(headless("workflow"));
    REQUIRE_OK(sim.start());
    Application& app = sim.app();
    sim.step(100);
    // Start Drawing is not possible yet: tapping it does nothing.
    sim.click(kMainStart.x, kMainStart.y);
    CHECK(app.jobState() == JobState::Empty);
    // Browse the library, open the first artwork, prepare the drawing.
    sim.click(kMainArtwork.x, kMainArtwork.y);
    CHECK(sim.ui().current() == Screen::Browser);
    sim.click(kBrowserFirst.x, kBrowserFirst.y);
    CHECK(sim.ui().current() == Screen::Detail);
    sim.click(kDetailPrepare.x, kDetailPrepare.y);
    sim.step(300);
    CHECK(sim.ui().current() == Screen::Prepare);
    REQUIRE(app.workspace().hasPath);                             // the actual connected path exists
    CHECK(app.jobState() == JobState::Prepared);
    sim.click(kPrepareSave.x, kPrepareSave.y);
    CHECK_EQ(app.library().jobs().size(), static_cast<size_t>(1));
    // "Ready to Draw" is refused without an origin.
    sim.click(kPrepareReady.x, kPrepareReady.y);
    CHECK(app.jobState() == JobState::Prepared);
    // Manual positioning: jog, then set the origin.
    sim.click(kPreparePosition.x, kPreparePosition.y);
    CHECK(sim.ui().current() == Screen::Manual);
    // The arrows move while held and stop when released.
    sim.hold(kManualRight.x, kManualRight.y, 500);
    sim.step(1500);
    sim.hold(kManualDown.x, kManualDown.y, 500);
    sim.step(1500);
    CHECK(!app.motion().moving());
    const int32_t heldX = app.position().physicalX(), heldY = app.position().physicalY();
    CHECK(heldX > 0);
    CHECK(heldY > 0);
    CHECK(!app.position().valid());
    sim.click(kManualSetOrigin.x, kManualSetOrigin.y);
    CHECK(app.position().valid());
    CHECK_EQ(app.position().physicalX(), heldX);                 // counters untouched
    sim.click(kManualPrepare.x, kManualPrepare.y);
    CHECK(sim.ui().current() == Screen::Prepare);
    sim.click(kPrepareReady.x, kPrepareReady.y);
    CHECK(app.jobState() == JobState::Ready);
    sim.click(kPrepareReady.x, kPrepareReady.y);                  // the same button is now "Start"
    CHECK(app.jobState() == JobState::Running);
    CHECK(sim.ui().current() == Screen::Drawing);
    // Watch the virtual Etch A Sketch draw.
    sim.setSpeed(8);
    sim.step(3000);
    size_t dark = 0;
    for (size_t i = 0; i < sim.surface().size(); i++) dark += sim.surface().data()[i] < 0x60;
    CHECK(dark > 200);
    CHECK(sim.historyVertices() > 5);
    // Pause, resume and stop from the touchscreen.
    sim.click(kDrawingPause.x, kDrawingPause.y);
    CHECK(app.jobState() == JobState::Paused);
    sim.step(1000);
    uint64_t held = app.simDriver().stepCount();
    sim.step(1000);
    CHECK_EQ(app.simDriver().stepCount(), held);
    sim.click(kDrawingPause.x, kDrawingPause.y);
    CHECK(app.jobState() == JobState::Running);
    sim.click(kDrawingStop.x, kDrawingStop.y);
    CHECK(sim.ui().modalOpen());                                  // stopping asks for confirmation
    CHECK(app.jobState() == JobState::Running);
    sim.click(kConfirmOk.x, kConfirmOk.y);
    CHECK(app.jobState() == JobState::Stopped);
    sim.step(2000);
    held = app.simDriver().stepCount();
    sim.step(2000);
    CHECK_EQ(app.simDriver().stepCount(), held);
    removeHostTree(sim.options().dataDir);
}

TEST(sim_manual_go_to_origin_returns_to_the_origin) {
    Simulator sim(headless("manual-home"));
    REQUIRE_OK(sim.start());
    Application& app = sim.app();
    sim.step(300);
    sim.click(kMainManual.x, kMainManual.y);
    REQUIRE(sim.ui().current() == Screen::Manual);
    sim.click(kManualGoToOrigin.x, kManualGoToOrigin.y);              // no origin yet: nothing moves
    sim.step(300);
    CHECK(!app.motion().moving());
    CHECK_EQ(app.position().physicalX(), 0);
    sim.click(kManualSetOrigin.x, kManualSetOrigin.y);
    REQUIRE(app.position().valid());
    sim.hold(kManualRight.x, kManualRight.y, 500);
    sim.hold(kManualDown.x, kManualDown.y, 500);
    for (int i = 0; i < 100 && app.motion().moving(); i++) sim.step(50);
    REQUIRE(!app.atOrigin());
    sim.click(kManualGoToOrigin.x, kManualGoToOrigin.y);
    for (int i = 0; i < 200 && app.motion().moving(); i++) sim.step(50);
    sim.step(200);
    CHECK(app.atOrigin());
    CHECK_NEAR(app.position().logicalX(), 0, 0.01);
    CHECK_NEAR(app.position().logicalY(), 0, 0.01);
}

// Shapes around the stylus (SOT-UI-005, ADR-000223): from the Manual screen's
// Shape button, a star drawn by touch, the stylus back at its centre.
TEST(sim_shape_is_drawn_around_the_stylus_from_the_manual_screen) {
    const Tap kManualShape{134, 163}, kShapesStar{221, 50}, kShapesPlus{292, 93}, kShapesDraw{264, 217};
    Simulator sim(headless("shapes"));
    REQUIRE_OK(sim.start());
    Application& app = sim.app();
    sim.step(300);
    sim.click(kMainManual.x, kMainManual.y);
    REQUIRE(sim.ui().current() == Screen::Manual);
    sim.click(kManualShape.x, kManualShape.y);
    REQUIRE(sim.ui().current() == Screen::Shapes);
    sim.click(kShapesDraw.x, kShapesDraw.y);                   // no origin yet: Draw is disabled, nothing moves
    sim.step(300);
    CHECK(!app.shapeActive());
    CHECK_EQ(app.simDriver().stepCount(), 0ull);
    sim.click(kBack.x, kBack.y);
    REQUIRE(sim.ui().current() == Screen::Manual);
    sim.click(kManualSetOrigin.x, kManualSetOrigin.y);
    REQUIRE(app.position().valid());
    REQUIRE_OK(app.jog(200, 150, 100, kTouchController));     // the arrows' work, faster
    for (int i = 0; i < 200 && app.motion().moving(); i++) sim.step(50);
    sim.step(1200);
    const int32_t px = app.position().physicalX(), py = app.position().physicalY();
    sim.resetSurface();
    sim.click(kManualShape.x, kManualShape.y);
    REQUIRE(sim.ui().current() == Screen::Shapes);
    sim.click(kShapesStar.x, kShapesStar.y);
    sim.click(kShapesPlus.x, kShapesPlus.y);                   // 40 -> 45 mm
    sim.click(kShapesDraw.x, kShapesDraw.y);
    REQUIRE(app.shapeActive());
    ShapeStatus st = app.shapeStatus();
    CHECK(st.kind == ShapeKind::Star);
    CHECK_NEAR(st.sizeMm, 45, 1e-9);
    sim.setSpeed(8);
    for (int i = 0; i < 400 && app.shapeActive(); i++) sim.step(100);
    REQUIRE(!app.shapeActive());
    CHECK_EQ(std::string(app.shapeStatus().result), std::string("completed"));
    CHECK_EQ(app.position().physicalX(), px);                   // back at the centre, to the step
    CHECK_EQ(app.position().physicalY(), py);
    // The star is on the virtual surface: its top point, 0.526 x 180 units above the centre.
    const MachineProfile& m = app.settings().machine;
    int sx, sy;
    sim.physicalToSurface(px, py - static_cast<int32_t>(std::lround(0.5257311121191336 * 180 * m.stepsPerUnitY)), sx, sy);
    uint8_t darkest = 0xFF;
    for (int dy = -2; dy <= 2; dy++)
        for (int dx = -2; dx <= 2; dx++)
            darkest = std::min(darkest, sim.surface().get(sx + dx, sy + dy));
    CHECK(darkest < 0x60);
    sim.step(500);
    CHECK(sim.ui().current() == Screen::Shapes);
}

TEST(sim_manual_arrows_move_while_held_and_stop_on_release) {
    Simulator sim(headless("manual-hold"));
    REQUIRE_OK(sim.start());
    Application& app = sim.app();
    sim.step(300);
    sim.click(kMainManual.x, kMainManual.y);
    REQUIRE(sim.ui().current() == Screen::Manual);
    const MachineProfile& m = app.settings().machine;
    // Held for 1.2 s: one continuous movement, never idle in between.
    sim.press(kManualRight.x, kManualRight.y);
    bool idleWhileHeld = false;
    for (int t = 0; t < 1200; t += 20) {
        sim.step(20);
        if (t > 100 && !app.motion().moving()) idleWhileHeld = true;
    }
    CHECK(!idleWhileHeld);
    const int32_t atRelease = app.position().physicalX();
    sim.release(kManualRight.x, kManualRight.y);
    for (int i = 0; i < 100 && app.motion().moving(); i++) sim.step(20);
    CHECK(!app.motion().moving());
    const int32_t stopped = app.position().physicalX();
    CHECK(atRelease > static_cast<int32_t>(30 * m.stepsPerUnitX));          // farther than any old increment step in 1.2 s
    CHECK(stopped >= atRelease);
    CHECK(stopped - atRelease < static_cast<int32_t>(30 * m.stepsPerUnitX));  // it decelerates; it does not run on
    CHECK_EQ(app.position().physicalY(), 0);
    sim.step(1000);
    CHECK_EQ(app.position().physicalX(), stopped);
    // With an origin, a held arrow stops at the travel limit even while still held.
    sim.click(kManualSetOrigin.x, kManualSetOrigin.y);
    REQUIRE(app.position().valid());
    Settings s = app.settings();
    s.machine.travelMaxX = 40;
    REQUIRE_OK(app.updateSettings(s));
    sim.press(kManualRight.x, kManualRight.y);
    for (int t = 0; t < 3000; t += 20) sim.step(20);
    CHECK(!app.motion().moving());
    CHECK_NEAR(app.position().logicalX(), 40, 0.5);
    sim.release(kManualRight.x, kManualRight.y);
    // Pressing toward the limit again moves nothing; the other way works.
    const uint64_t steps = app.motion().stepsExecuted();
    sim.hold(kManualRight.x, kManualRight.y, 400);
    sim.step(300);
    CHECK_EQ(app.motion().stepsExecuted(), steps);
    sim.hold(kManualDown.x, kManualDown.y, 400);
    for (int i = 0; i < 100 && app.motion().moving(); i++) sim.step(20);
    CHECK(app.position().logicalY() > 0);
    CHECK(app.position().valid());                               // a released hold never costs the position
    removeHostTree(sim.options().dataDir);
}

TEST(sim_machine_settings_edit_the_edge_safe_zone) {
    Simulator sim(headless("safe_zone"));
    REQUIRE_OK(sim.start());
    Settings s = sim.app().settings();
    s.machine.margin = 20;
    REQUIRE_OK(sim.app().updateSettings(s));
    sim.ui().setSettingsCategory(0);                                 // Machine, page 1, fourth row: "Edge safe zone"
    sim.ui().setListPage(0);
    sim.ui().goNow(Screen::SettingsPage);
    sim.step(50);
    sim.click(288, 182);                                             // +
    CHECK_EQ(sim.app().settings().machine.margin, 24);
    sim.click(240, 182);                                             // - twice
    sim.click(240, 182);
    CHECK_EQ(sim.app().settings().machine.margin, 16);
    removeHostTree(sim.options().dataDir);
}

TEST(sim_restart_keeps_data_and_invalidates_position) {
    SimOptions o = headless("restart");
    std::string jobId;
    {
        Simulator sim(o);
        REQUIRE_OK(sim.start());
        Application& app = sim.app();
        std::string art = app.library().artworks().front().id;
        REQUIRE_OK(app.selectArtwork(art));
        REQUIRE_OK(app.applyProfile("Logo"));
        REQUIRE_OK(app.startProcessing(true));
        REQUIRE_OK(app.saveJob("", &jobId));
        REQUIRE_OK(app.setOrigin(kTouchController));
        REQUIRE_OK(app.startDrawing(kTouchController));
        sim.step(2000);
        CHECK(app.jobState() == JobState::Running);
    }   // the application is killed mid-drawing
    Simulator sim(o);
    REQUIRE_OK(sim.start());
    sim.step(200);
    Application& app = sim.app();
    CHECK(app.interruptedAtStartup());
    CHECK(app.jobState() == JobState::Interrupted);
    CHECK(!app.position().valid());
    CHECK(sim.ui().current() == Screen::Main);                    // back on the main screen
    CHECK_EQ(app.library().artworks().size(), sampleArtworks().size());
    CHECK(app.library().findJob(jobId) != nullptr);
    CHECK(app.settings().system.firstRunDone);
    sim.step(3000);
    CHECK_EQ(app.simDriver().stepCount(), 0ull);                  // never resumes on its own
    sim.click(kMainStart.x, kMainStart.y);
    CHECK(app.jobState() == JobState::Interrupted);
    removeHostTree(o.dataDir);
}

TEST(sim_virtual_surface_shows_connecting_lines_and_can_be_erased) {
    Simulator sim(headless("surface"));
    REQUIRE_OK(sim.start());
    Application& app = sim.app();
    auto dark = [&] {
        size_t n = 0;
        for (size_t i = 0; i < sim.surface().size(); i++) n += sim.surface().data()[i] < 0x60;
        return n;
    };
    CHECK_EQ(dark(), static_cast<size_t>(0));
    // Any movement draws: a plain jog leaves a line.
    REQUIRE_OK(app.jog(100, 0, 100, kTouchController));
    sim.step(4000);
    size_t afterJog = dark();
    CHECK(afterJog > 50);
    int sx0, sy0, sx1, sy1;
    sim.physicalToSurface(0, 0, sx0, sy0);
    sim.physicalToSurface(app.position().physicalX(), 0, sx1, sy1);
    CHECK(sim.surface().at((sx0 + sx1) / 2, sy0) < 0x60);         // the line lies where the stylus went
    CHECK_EQ(sy0, sy1);
    // Simulation pause and single-step.
    sim.setPaused(true);
    REQUIRE_OK(app.jog(0, 50, 100, kTouchController));
    sim.step(1000);
    CHECK_EQ(dark(), afterJog);                                   // paused: nothing is drawn
    sim.stepForward();
    CHECK(dark() > afterJog);                                     // one movement executed
    sim.setPaused(false);
    // Shake to erase.
    sim.resetSurface();
    CHECK_EQ(dark(), static_cast<size_t>(0));
    CHECK(sim.historyVertices() <= 1);
    CHECK(sim.workbenchScreenshot(sim.options().dataDir + "/bench.png"));
    sim.setSpeed(1000);
    CHECK_NEAR(sim.speed(), 64, 1e-9);                            // speed is clamped
    removeHostTree(sim.options().dataDir);
}

TEST(sim_every_screen_renders) {
    std::string dir = scratchDir("shots");
    std::vector<std::string> names;
    int n = toolScreenshots(dir + "/out", dir + "/data", &names);
    CHECK(n >= 30);
    for (const char* required : {"main-empty", "browser", "detail", "convert-path", "params", "prepare-ready", "manual-origin-set", "drawing-running",
                                 "settings", "settings-machine", "settings-power", "diagnostics", "wizard-1", "wizard-8", "jobs", "import", "workbench-drawing"}) {
        bool found = false;
        for (const auto& name : names) found = found || name == required;
        if (!found) sot_test::fail(__FILE__, __LINE__, std::string("missing screenshot ") + required);
    }
    removeHostTree(dir);
}

TEST(sim_screens_are_not_blank) {
    Simulator sim(headless("blank"));
    REQUIRE_OK(sim.start());
    for (Screen s : {Screen::Main, Screen::Browser, Screen::Manual, Screen::Settings, Screen::Diagnostics, Screen::Jobs, Screen::Import, Screen::Prepare, Screen::Convert}) {
        sim.ui().goNow(s);
        sim.step(150);
        // Reach into the framebuffer through a screenshot-sized probe.
        std::string png = sim.options().dataDir + "/probe.png";
        REQUIRE(sim.screenshot(png));
        std::string file;
        REQUIRE(readHostFile(png, file));
        if (file.size() < 1500) sot_test::fail(__FILE__, __LINE__, std::string("screen looks blank: ") + screenName(s));
    }
    (void)distinctColours;
    removeHostTree(sim.options().dataDir);
}

TEST(sim_display_dims_after_timeout_while_drawing_continues) {
    Simulator sim(headless("dim"));
    REQUIRE_OK(sim.start());
    Application& app = sim.app();
    Settings s = app.settings();
    s.display.timeoutSeconds = 15;
    s.display.brightness = 70;
    REQUIRE_OK(app.updateSettings(s));
    std::string art = app.library().artworks().front().id;
    REQUIRE_OK(app.selectArtwork(art));
    REQUIRE_OK(app.applyProfile("Photograph"));
    REQUIRE_OK(app.startProcessing(true));
    REQUIRE_OK(app.saveJob("", nullptr));
    REQUIRE_OK(app.setOrigin(kTouchController));
    REQUIRE_OK(app.startDrawing(kTouchController));
    sim.step(17000);
    uint64_t steps = app.simDriver().stepCount();
    sim.step(2000);
    CHECK(app.jobState() == JobState::Running);
    CHECK(app.simDriver().stepCount() > steps);                   // motion is unaffected by the dimmed display
    CHECK(!app.sleepAllowed());
    sim.click(160, 120);                                          // a touch wakes the display
    app.stopDrawing();
    removeHostTree(sim.options().dataDir);
}

// ---- network ---------------------------------------------------------------------------

TEST(net_server_serves_api_and_refuses_when_wifi_is_off) {
    Simulator sim(headless("net1", 0));
    REQUIRE_OK(sim.start());
    REQUIRE(sim.server() != nullptr);
    // Wi-Fi is off by default: connections are dropped, the device is unaffected.
    std::string off = httpRequest(sim, "GET", "/api/v1/status");
    CHECK(off.empty());
    CHECK(sim.ui().current() == Screen::Main);
    REQUIRE_OK(sim.app().setNetworkEnabled(true));
    sim.step(50);
    std::string r = httpRequest(sim, "GET", "/api/v1/status");
    CHECK_EQ(statusOf(r), 200);
    Json j;
    REQUIRE(Json::parse(bodyOf(r), j));
    CHECK_EQ(j.get("device").get("name").asString(""), std::string("Sketch-O-Tron"));
    CHECK(j.get("network").get("active").asBool(false));
    CHECK(r.find("Content-Type: application/json") != std::string::npos);
    CHECK_EQ(statusOf(httpRequest(sim, "GET", "/api/v1/nope")), 404);
    CHECK_EQ(statusOf(httpRequest(sim, "BREW", "/api/v1/status")), 405);
    CHECK_EQ(statusOf(httpRequest(sim, "GET", "/api/v1/status HTTP/1.1 extra junk")), 400);
    removeHostTree(sim.options().dataDir);
}

TEST(net_upload_over_http_and_oversized_body_is_refused_early) {
    Simulator sim(headless("net2", 0));
    REQUIRE_OK(sim.start());
    REQUIRE_OK(sim.app().setNetworkEnabled(true));
    sim.step(50);
    size_t before = sim.app().library().artworks().size();
    std::string png = encodePng(photoImage(160, 120));
    std::string r = httpRequest(sim, "POST", "/api/v1/artworks?name=Net%20upload", png);
    CHECK_EQ(statusOf(r), 201);
    Json j;
    REQUIRE(Json::parse(bodyOf(r), j));
    CHECK_EQ(j.get("name").asString(""), std::string("Net upload"));
    CHECK_EQ(sim.app().library().artworks().size(), before + 1);
    CHECK_EQ(statusOf(httpRequest(sim, "POST", "/api/v1/artworks?name=bad", "not an image")), 415);
    // A declared body beyond the limit is rejected from the headers alone.
    Client c(sim, sim.server()->port());
    REQUIRE(c.fd >= 0);
    c.sendAll("POST /api/v1/settings HTTP/1.1\r\nHost: sim\r\nContent-Length: 99999999\r\n\r\n");
    std::string resp = c.readFor(2000);
    CHECK_EQ(statusOf(resp), 413);
    CHECK_EQ(sim.app().library().artworks().size(), before + 1);
    removeHostTree(sim.options().dataDir);
}

TEST(net_static_files_cannot_escape_the_web_root) {
    std::string web = scratchDir("webroot");
    writeHostFile(web + "/index.html", "<html>hello</html>");
    writeHostFile(web + "/app.js", "console.log(1)");
    writeHostFile(web + "/../secret-" + std::to_string(getpid()) + ".txt", "TOP SECRET");
    SimOptions o = headless("net3", 0);
    o.webRoot = web;
    Simulator sim(o);
    REQUIRE_OK(sim.start());
    REQUIRE_OK(sim.app().setNetworkEnabled(true));
    sim.step(50);
    std::string r = httpRequest(sim, "GET", "/");
    CHECK_EQ(statusOf(r), 200);
    CHECK(bodyOf(r) == "<html>hello</html>");
    CHECK(httpRequest(sim, "GET", "/app.js").find("application/javascript") != std::string::npos);
    const std::string secret = "secret-" + std::to_string(getpid()) + ".txt";
    const std::vector<std::string> attempts = {"/../" + secret, "/%2e%2e/" + secret, "/..%2f" + secret, "/sub/../../" + secret,
                                               std::string("//etc/passwd"), std::string("/.hidden"), "/index.html/../../" + secret};
    for (const std::string& path : attempts) {
        std::string resp = httpRequest(sim, "GET", path);
        CHECK(statusOf(resp) == 404 || statusOf(resp) == 400);
        CHECK(resp.find("TOP SECRET") == std::string::npos);
        CHECK(resp.find("root:") == std::string::npos);
    }
    CHECK_EQ(statusOf(httpRequest(sim, "POST", "/index.html", "x")), 405);
    ::unlink((web + "/../" + secret).c_str());
    removeHostTree(web);
    removeHostTree(o.dataDir);
}

TEST(net_websocket_status_disconnect_and_reconnect_while_drawing) {
    Simulator sim(headless("net4", 0));
    REQUIRE_OK(sim.start());
    Application& app = sim.app();
    REQUIRE_OK(app.setNetworkEnabled(true));
    std::string art = app.library().artworks().front().id;
    REQUIRE_OK(app.selectArtwork(art));
    REQUIRE_OK(app.applyProfile("Photograph"));
    REQUIRE_OK(app.startProcessing(true));
    REQUIRE_OK(app.saveJob("", nullptr));
    REQUIRE_OK(app.setOrigin(kTouchController));
    sim.step(50);
    CHECK_EQ(webSocketAccept("dGhlIHNhbXBsZSBub25jZQ=="), std::string("s3pPLMBiTxaQ9kYGzzhZRbK+xOo="));   // RFC 6455 example
    const std::string upgrade = "GET /ws HTTP/1.1\r\nHost: sim\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n";
    {
        Client ws(sim, sim.server()->port());
        REQUIRE(ws.fd >= 0);
        ws.sendAll(upgrade);
        std::string hello = ws.readFor(300, false);
        CHECK(hello.find("101 Switching Protocols") != std::string::npos);
        CHECK(hello.find("s3pPLMBiTxaQ9kYGzzhZRbK+xOo=") != std::string::npos);
        CHECK(hello.find("\"state\":\"prepared\"") != std::string::npos);   // status arrives right after the handshake
        CHECK_EQ(sim.server()->webSocketClients(), 1);
        CHECK_EQ(app.networkStatus().clients, 1);
        REQUIRE_OK(app.startDrawing(kTouchController));
        std::string live = ws.readFor(1500, false);
        CHECK(live.find("\"state\":\"running\"") != std::string::npos);     // changes are pushed
    }   // the browser vanishes without saying goodbye
    sim.step(500);
    CHECK_EQ(sim.server()->webSocketClients(), 0);
    uint64_t steps = app.simDriver().stepCount();
    sim.step(2000);
    CHECK(app.jobState() == JobState::Running);                   // the device never needed the socket
    CHECK(app.simDriver().stepCount() > steps);
    // Reconnect: the current status is available again, over WebSocket and HTTP.
    Client again(sim, sim.server()->port());
    REQUIRE(again.fd >= 0);
    again.sendAll(upgrade);
    std::string hello = again.readFor(300, false);
    CHECK(hello.find("\"state\":\"running\"") != std::string::npos);
    Json j;
    REQUIRE(Json::parse(bodyOf(httpRequest(sim, "GET", "/api/v1/job")), j));
    CHECK_EQ(j.get("state").asString(""), std::string("running"));
    CHECK(j.get("progress").get("total").asInt() > 0);
    // Switching Wi-Fi off drops the client; the drawing still continues.
    REQUIRE_OK(app.setNetworkEnabled(false));
    sim.step(300);
    CHECK_EQ(sim.server()->connections(), 0);
    steps = app.simDriver().stepCount();
    sim.step(1000);
    CHECK(app.simDriver().stepCount() > steps);
    app.stopDrawing();
    removeHostTree(sim.options().dataDir);
}

TEST(net_user_manual_is_served_over_http_from_the_card) {
    SimOptions o = headless("net-manual", 0);
    o.cardDir = scratchDir("net-manual-card");
    Simulator sim(o);
    REQUIRE_OK(sim.start());
    REQUIRE_OK(sim.app().setNetworkEnabled(true));
    sim.step(50);
    CHECK_EQ(statusOf(httpRequest(sim, "GET", "/manual/")), 404);              // not copied yet: a page that says so
    // The manual folder copied to the card's root, as the owner would.
    REQUIRE(makeHostDirs(o.cardDir + "/manual/img"));
    REQUIRE(writeHostFile(o.cardDir + "/manual/index.html", "<h1>Sketch-O-Tron manual</h1>"));
    REQUIRE(writeHostFile(o.cardDir + "/manual/img/a.png", std::string("\x89PNG\r\n", 6)));
    std::string r = httpRequest(sim, "GET", "/manual/");
    CHECK_EQ(statusOf(r), 200);
    CHECK(r.find("text/html") != std::string::npos);
    CHECK(bodyOf(r) == "<h1>Sketch-O-Tron manual</h1>");
    r = httpRequest(sim, "GET", "/manual/img/a.png");
    CHECK_EQ(statusOf(r), 200);
    CHECK(r.find("image/png") != std::string::npos);
    CHECK_EQ(statusOf(httpRequest(sim, "GET", "/manual/../cfg/settings")), 404);
    CHECK_EQ(statusOf(httpRequest(sim, "GET", "/")), 200);                         // the browser interface is unchanged
    Json device;
    REQUIRE(Json::parse(bodyOf(httpRequest(sim, "GET", "/api/v1/device")), device));
    CHECK(device.get("manual").asBool(false));
    removeHostTree(sim.options().dataDir);
    removeHostTree(o.cardDir);
}

TEST(net_conflicting_browser_commands_over_http) {
    Simulator sim(headless("net5", 0));
    REQUIRE_OK(sim.start());
    REQUIRE_OK(sim.app().setNetworkEnabled(true));
    sim.step(50);
    const std::string a = "X-SOT-Session: alpha\r\n", b = "X-SOT-Session: beta\r\n";
    CHECK_EQ(statusOf(httpRequest(sim, "POST", "/api/v1/manual/jog", "{\"dx\":5,\"dy\":0}", a)), 403);
    CHECK_EQ(statusOf(httpRequest(sim, "POST", "/api/v1/control/acquire", "{}", a)), 200);
    CHECK_EQ(statusOf(httpRequest(sim, "POST", "/api/v1/control/acquire", "{}", b)), 409);
    CHECK_EQ(statusOf(httpRequest(sim, "POST", "/api/v1/manual/jog", "{\"dx\":5,\"dy\":0}", b)), 403);
    CHECK_EQ(statusOf(httpRequest(sim, "POST", "/api/v1/manual/jog", "{\"dx\":5,\"dy\":0}", a)), 200);
    sim.step(1500);
    CHECK(sim.app().position().physicalX() > 0);
    // Touching the screen takes control back from the browser.
    sim.click(kMainManual.x, kMainManual.y);
    sim.click(kManualSetOrigin.x, kManualSetOrigin.y);
    CHECK(sim.app().position().valid());
    CHECK_EQ(statusOf(httpRequest(sim, "POST", "/api/v1/manual/jog", "{\"dx\":5,\"dy\":0}", a)), 403);
    removeHostTree(sim.options().dataDir);
}

TEST(tool_pipeline_and_batch_conversion) {
    PipelineResult r;
    REQUIRE_OK(runPipeline(photoImage(240, 172), *findBuiltinProfile("Portrait"), ResourceLimits::desktop(), r));
    CHECK(r.stats.movements > 50);
    CHECK(r.estimatedSeconds > 0);
    std::string dir = scratchDir("convert");
    std::string png = dir + "/in.png";
    REQUIRE(savePng(png, photoImage(300, 200)));
    CHECK_EQ(toolConvert(png, "Line Art", {"detail=6"}, dir + "/out", false), 0);
    std::string job, stats;
    REQUIRE(readHostFile(dir + "/out/job.sotj", job));
    DrawingJob parsed;
    REQUIRE_OK(deserializeJob(job, parsed));
    CHECK(parsed.header.validated);
    REQUIRE(readHostFile(dir + "/out/stats.json", stats));
    Json j;
    REQUIRE(Json::parse(stats, j));
    CHECK_EQ(j.get("movements").asInt(), static_cast<long long>(parsed.path.size() - 1));
    CHECK_EQ(toolConvert(png, "No Such Profile", {}, dir + "/out2", false), 2);
    CHECK_EQ(toolConvert(dir + "/missing.png", "Logo", {}, dir + "/out3", false), 2);
    removeHostTree(dir);
}

// ---- touch calibration procedure ------------------------------------------------
namespace {
// A resistive panel whose true mapping has both axes reversed. While
// `pressed`, it returns the raw reading of screen position (x, y).
struct FakePanel : ITouchCalibrator {
    bool pressed = false;
    int x = 0, y = 0;
    TouchCalibration applied;
    int applyCount = 0;
    bool readRaw(RawTouch& raw) override {
        if (!pressed) return false;
        raw.u = 3680 - (3680 - 150) * x / 319;
        raw.v = 3800 - (3800 - 220) * y / 239;
        return true;
    }
    void applyCalibration(const TouchCalibration& cal) override {
        applied = cal;
        applyCount++;
    }
};

// Presses the four targets one after the other.
void pressTargets(Simulator& sim, FakePanel& panel, bool missLast = false) {
    static const int tx[4] = {20, 299, 299, 20}, ty[4] = {20, 20, 219, 219};
    for (int i = 0; i < 4; i++) {
        panel.pressed = false;
        sim.step(150);
        panel.x = (missLast && i == 3) ? 160 : tx[i];
        panel.y = ty[i];
        panel.pressed = true;
        sim.step(400);
    }
    panel.pressed = false;
    sim.step(100);
}
}  // namespace

TEST(sim_touch_calibration_is_tried_out_before_it_is_stored) {
    Simulator sim(headless("touchcal"));
    REQUIRE_OK(sim.start());
    Application& app = sim.app();
    Ui& ui = sim.ui();

    // Without a calibrator (this display needs none) nothing starts.
    ui.startTouchCalibration();
    CHECK_EQ(ui.calibrationStep(), -1);

    FakePanel panel;
    ui.setTouchCalibrator(&panel);
    CHECK(!panel.applied.valid);                                  // built-in values until calibrated

    // 1. Not confirmed: the previous calibration comes back and nothing is stored.
    ui.startTouchCalibration();
    CHECK_EQ(ui.calibrationStep(), 0);
    pressTargets(sim, panel);
    CHECK_EQ(ui.calibrationStep(), 4);
    CHECK(panel.applied.valid);                                   // the new one is being tried out
    CHECK(panel.applied.invertX && panel.applied.invertY && !panel.applied.swapXY);
    CHECK_NEAR(panel.applied.xMin, 150, 30);
    CHECK_NEAR(panel.applied.xMax, 3680, 30);
    CHECK(!app.settings().display.touch.valid);
    sim.step(11000);
    CHECK_EQ(ui.calibrationStep(), -1);
    CHECK(!panel.applied.valid);
    CHECK(!app.settings().display.touch.valid);

    // 2. A missed target is refused and changes nothing.
    ui.startTouchCalibration();
    pressTargets(sim, panel, true);
    CHECK_EQ(ui.calibrationStep(), -1);
    CHECK(!panel.applied.valid);

    // 3. Confirmed with the button: stored, and it survives a settings round trip.
    ui.startTouchCalibration();
    pressTargets(sim, panel);
    CHECK_EQ(ui.calibrationStep(), 4);
    sim.click(160, 138);                                          // "Keep calibration"
    sim.step(100);
    CHECK_EQ(ui.calibrationStep(), -1);
    CHECK(app.settings().display.touch.valid);
    CHECK(app.settings().display.touch == panel.applied);

    // 4. Removing the stored calibration (factory reset, console) restores the built-in values.
    Settings s = app.settings();
    s.display.touch = TouchCalibration();
    REQUIRE_OK(app.updateSettings(s));
    sim.step(50);
    CHECK(!panel.applied.valid);

    // 5. No touch at all: the procedure gives up by itself.
    ui.startTouchCalibration();
    sim.step(21000);
    CHECK_EQ(ui.calibrationStep(), -1);
}

TEST(sim_memory_card_option_puts_artwork_and_jobs_on_the_card) {
    // The simulator's --card option: the same policy as on the device.
    SimOptions o = headless("card");
    o.cardDir = o.dataDir + "-card";
    {
        Simulator sim(o);
        REQUIRE_OK(sim.start());
        sim.step(200);
        CHECK(sim.app().platform().contentOnCard());
        CHECK(sim.app().library().artworks().size() >= 1);
        std::string meta;
        CHECK(readHostFile(o.cardDir + "/art/" + sim.app().library().artworks()[0].id + ".meta", meta));   // the samples are on the card
        CHECK(!readHostFile(o.dataDir + "/art/" + sim.app().library().artworks()[0].id + ".meta", meta));  // and not on the internal store
        CHECK_EQ(sim.app().library().usage().total, o.cardBytes);
    }
    {
        SimOptions without = o;                                   // the card is taken out: an empty internal library with its own samples
        without.cardDir.clear();
        Simulator sim(without);
        REQUIRE_OK(sim.start());
        sim.step(100);
        CHECK(!sim.app().platform().contentOnCard());
    }
    removeHostTree(o.dataDir);
    removeHostTree(o.cardDir);
}


// ---- simple (kiosk) mode (SOT-UI-010..015) --------------------------------------------------------

namespace {
SimOptions kioskOptions(const std::string& name, int port = -1, bool background = false) {
    SimOptions o = headless(name, port);
    o.fullMode = false;
    o.backgroundProcessing = background;
    return o;
}
// Touch targets of the simple mode (screen coordinates, docs/ux/KIOSK_UX_AUDIT_SPEC.md).
const Tap kKPrev{34, 108}, kKNext{286, 108}, kKPicture{160, 99}, kKLeft{81, 213}, kKRight{239, 214};
const Tap kKGallery{41, 213}, kKPhone{120, 213};   // the Picture screen's two sources (with Wi-Fi; without it Gallery is kKLeft)
const Tap kKCategory[6] = {{54, 84}, {160, 84}, {266, 84}, {54, 152}, {160, 152}, {266, 152}};   // gallery: subjects, 3 x 2
const Tap kKTile[4] = {{81, 84}, {239, 84}, {81, 152}, {239, 152}};                               // gallery: pictures, 2 x 2
const Tap kKPageNext{286, 213}, kKPagePrev{130, 213}, kKGalleryBack{52, 213};
const Tap kKPreview{100, 100}, kKControl1{258, 73}, kKControl2{258, 123}, kKDetail{116, 213}, kKStyleBack{35, 213};
const Tap kKStartPoint{258, 73}, kKErase{258, 123}, kKGoToStart{258, 133};
const Tap kKUp{96, 55}, kKJogRight{159, 105}, kKJogDown{96, 155};
const Tap kKGear{292, 20}, kKConfirmOk{239, 174}, kKConfirmCancel{81, 175}, kKSimpleMode{173, 13};

void settle(Simulator& sim) {
    for (int i = 0; i < 600; i++) {
        sim.step(50);
        if (!sim.app().processing() && i > 2) break;
        if (sim.options().backgroundProcessing) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    sim.step(200);
}
int currentLook(Simulator& sim, int* choice = nullptr) {
    int ch[kLookControls];
    const int l = findLook(sim.app().workspace().settings, ch);
    if (choice)
        for (int i = 0; i < kLookControls; i++) choice[i] = ch[i];
    return l;
}
// The preview on the screen is the planned path of the workspace, rendered as the full interface renders it.
bool previewIsThePath(Simulator& sim) {
    const Workspace& ws = sim.app().workspace();
    if (!ws.hasPath) return false;
    GrayImage ref;
    if (!ref.create(168, 120, 0xC9)) return false;
    memset(ref.data(), 0xC9, ref.size());
    ws.path.render(ws.drawWidth, ws.drawHeight, ref);
    const GrayImage& shown = sim.ui().previewImage();
    return shown.width() == ref.width() && shown.height() == ref.height() && memcmp(shown.data(), ref.data(), ref.size()) == 0;
}
void collect(lv_obj_t* o, const lv_obj_class_t* cls, std::vector<lv_obj_t*>& out) {
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return;
    if (lv_obj_check_type(o, cls)) out.push_back(o);
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) collect(lv_obj_get_child(o, static_cast<int32_t>(i)), cls, out);
}
// SOT-UI-014: every target at least 46 px tall, primary at least 154 x 48, inside the screen,
// no overlaps, at least 4 px apart; no label's text larger than its box. Returns the problems.
std::vector<std::string> geometryProblems(Simulator& sim, const std::string& where) {
    std::vector<std::string> problems;
    lv_obj_t* root = sim.ui().rootObject();
    lv_obj_update_layout(root);
    lv_obj_t* top = lv_obj_get_parent(root) ? nullptr : nullptr;
    (void)top;
    std::vector<lv_obj_t*> buttons, labels;
    lv_obj_t* layer = lv_display_get_layer_top(lv_obj_get_display(root));
    if (sim.ui().modalOpen()) {
        lv_obj_update_layout(layer);
        collect(layer, &lv_button_class, buttons);   // a dialog covers the screen: only its buttons can be pressed
        collect(layer, &lv_label_class, labels);
    } else {
        collect(root, &lv_button_class, buttons);
        collect(root, &lv_label_class, labels);
    }
    std::vector<lv_area_t> areas;
    for (lv_obj_t* b : buttons) {
        lv_area_t a;
        lv_obj_get_coords(b, &a);
        const int w = lv_area_get_width(&a), h = lv_area_get_height(&a);
        char buf[160];
        if (h < 46) snprintf(buf, sizeof(buf), "%s: target %d,%d %dx%d is less than 46 px tall", where.c_str(), a.x1, a.y1, w, h), problems.push_back(buf);
        if (lv_obj_has_flag(b, LV_OBJ_FLAG_USER_1) && (h < 48 || w < 154))
            snprintf(buf, sizeof(buf), "%s: primary %d,%d %dx%d is smaller than 154 x 48", where.c_str(), a.x1, a.y1, w, h), problems.push_back(buf);
        if (a.x1 < 0 || a.y1 < 0 || a.x2 > 319 || a.y2 > 239)
            snprintf(buf, sizeof(buf), "%s: target %d,%d %dx%d leaves the screen", where.c_str(), a.x1, a.y1, w, h), problems.push_back(buf);
        areas.push_back(a);
    }
    for (size_t i = 0; i < areas.size(); i++)
        for (size_t j = i + 1; j < areas.size(); j++) {
            const lv_area_t &a = areas[i], &b = areas[j];
            const int gap = std::max(std::max(b.x1 - a.x2 - 1, a.x1 - b.x2 - 1), std::max(b.y1 - a.y2 - 1, a.y1 - b.y2 - 1));
            if (gap < 4) {
                char buf[160];
                snprintf(buf, sizeof(buf), "%s: targets at %d,%d and %d,%d are %d px apart", where.c_str(), a.x1, a.y1, b.x1, b.y1, gap);
                problems.push_back(buf);
            }
        }
    for (lv_obj_t* l : labels) {
        const char* text = lv_label_get_text(l);
        if (!text || !*text) continue;
        lv_area_t a;
        lv_obj_get_coords(l, &a);
        const lv_font_t* font = lv_obj_get_style_text_font(l, LV_PART_MAIN);
        lv_point_t size;
        lv_text_get_size(&size, text, font, lv_obj_get_style_text_letter_space(l, LV_PART_MAIN), lv_obj_get_style_text_line_space(l, LV_PART_MAIN),
                         lv_area_get_width(&a), LV_TEXT_FLAG_NONE);
        if (size.y > lv_area_get_height(&a) + 1) problems.push_back(where + ": text does not fit: '" + text + "'");
    }
    return problems;
}
// Some label on the screen contains `text`.
bool screenHas(Simulator& sim, const std::string& text) {
    std::vector<lv_obj_t*> labels;
    collect(sim.ui().rootObject(), &lv_label_class, labels);
    for (lv_obj_t* l : labels) {
        const char* t = lv_label_get_text(l);
        if (t && std::string(t).find(text) != std::string::npos) return true;
    }
    return false;
}
void checkGeometry(Simulator& sim, const std::string& where) {
    for (const auto& p : geometryProblems(sim, where)) printf("    %s\n", p.c_str());
    CHECK(geometryProblems(sim, where).empty());
}
}  // namespace

TEST(sim_kiosk_starts_at_power_on_and_full_mode_is_optional) {
    {
        Simulator sim(kioskOptions("kiosk_boot"));
        REQUIRE_OK(sim.start());
        sim.step(100);
        CHECK(sim.ui().current() == Screen::KioskPicture);              // normal boot: the simple mode
        CHECK(sim.app().settings().system.kiosk);
        removeHostTree(sim.options().dataDir);
    }
    {
        SimOptions o = kioskOptions("kiosk_first");
        o.skipWizard = false;
        Simulator sim(o);
        REQUIRE_OK(sim.start());
        sim.step(100);
        CHECK(sim.ui().current() == Screen::Wizard);                    // first boot: the setup wizard first
        sim.ui().setWizardStep(7);
        sim.ui().goNow(Screen::Wizard);
        sim.click(255, 217);                                             // Finish
        sim.step(100);
        CHECK(sim.ui().current() == Screen::KioskPicture);              // then the simple mode
        removeHostTree(sim.options().dataDir);
    }
    const SimOptions pref = kioskOptions("kiosk_pref");   // one storage for both power-ons (scratchDir empties it)
    const std::string dir = pref.dataDir;
    {
        Simulator sim(pref);
        REQUIRE_OK(sim.start());
        sim.step(100);
        sim.hold(kKGear.x, kKGear.y, kUnlockHoldMs + 300);
        sim.click(kKConfirmOk.x, kKConfirmOk.y);
        CHECK(sim.ui().current() == Screen::Main);
        CHECK(sim.app().settings().system.kiosk);                       // opening full mode changes no preference
        sim.ui().setSettingsCategory(7);                                 // System, page 2: "Start in simple mode"
        sim.ui().setListPage(1);
        sim.ui().goNow(Screen::SettingsPage);
        sim.click(260, 138);
        CHECK(!sim.app().settings().system.kiosk);
    }
    {
        Simulator sim(pref);
        REQUIRE_OK(sim.start());
        sim.step(100);
        CHECK(sim.ui().current() == Screen::Main);                      // the stored preference: full mode at power-on
    }
    removeHostTree(dir);
}

TEST(sim_kiosk_workflow_by_touch_only) {
    Simulator sim(kioskOptions("kiosk_flow"));
    REQUIRE_OK(sim.start());
    Application& app = sim.app();
    sim.step(100);
    const auto list = app.library().filtered(ArtworkFilter::All);
    REQUIRE(list.size() >= 2);
    CHECK(app.workspace().artworkId.empty());                            // browsing selects nothing
    sim.click(kKNext.x, kKNext.y);                                       // next picture, then back, then next again
    sim.click(kKPrev.x, kKPrev.y);
    sim.click(kKPicture.x, kKPicture.y);                                 // tapping the picture shows the next one
    CHECK(app.workspace().artworkId.empty());
    CHECK(sim.ui().current() == Screen::KioskPicture);
    sim.click(kKRight.x, kKRight.y);                                     // Next: Style chooses it
    CHECK(sim.ui().current() == Screen::KioskStyle);
    CHECK_EQ(app.workspace().artworkId, list[1]->id);
    settle(sim);
    REQUIRE(app.workspace().hasPath);
    CHECK(previewIsThePath(sim));                                        // the preview is the planned drawing
    sim.click(kKRight.x, kKRight.y);                                     // Next: Draw
    CHECK(sim.ui().current() == Screen::KioskDraw);
    CHECK(!app.position().valid());
    sim.click(kKRight.x, kKRight.y);                                     // Start is not possible yet
    CHECK(app.jobState() != JobState::Running);
    sim.click(kKStartPoint.x, kKStartPoint.y);                           // 1: set the start point
    CHECK(sim.ui().current() == Screen::KioskStart);
    const MachineProfile& m = app.settings().machine;
    sim.click(kKJogRight.x, kKJogRight.y);                               // tap: one 10-unit move
    sim.step(1500);
    CHECK_EQ(app.position().physicalX(), static_cast<int32_t>(10 * m.stepsPerUnitX));
    sim.hold(kKJogDown.x, kKJogDown.y, 1500);                            // hold: repeated moves
    sim.step(1500);
    CHECK(app.position().physicalY() >= static_cast<int32_t>(20 * m.stepsPerUnitY));
    sim.click(kKRight.x, kKRight.y);                                     // Start here
    CHECK(sim.ui().current() == Screen::KioskDraw);
    CHECK(app.position().valid());
    CHECK(app.atOrigin());
    CHECK(!sim.ui().kioskErased());
    sim.click(kKRight.x, kKRight.y);                                     // still not: the screen is not erased
    CHECK(app.jobState() != JobState::Running);
    sim.click(kKErase.x, kKErase.y);                                     // 2: erased (the user's word)
    CHECK(sim.ui().kioskErased());
    sim.click(kKStartPoint.x, kKStartPoint.y);                           // changing the start point withdraws it
    CHECK(sim.ui().current() == Screen::KioskStart);
    CHECK(!sim.ui().kioskErased());
    sim.click(kKLeft.x, kKLeft.y);                                       // Cancel
    CHECK(sim.ui().current() == Screen::KioskDraw);
    CHECK(!sim.ui().kioskErased());
    sim.click(kKErase.x, kKErase.y);
    sim.click(kKRight.x, kKRight.y);                                     // Start drawing
    CHECK(sim.ui().current() == Screen::KioskDrawing);
    CHECK(app.jobState() == JobState::Running);
    REQUIRE(app.hasCurrentJob());
    const std::string job = app.currentJob().id;
    CHECK(app.library().isManagedJob(job));                              // saved as a simple-mode job
    sim.setSpeed(8);
    sim.step(1500);
    sim.click(kKLeft.x, kKLeft.y);                                       // Pause
    CHECK(app.jobState() == JobState::Paused);
    sim.click(kKLeft.x, kKLeft.y);                                       // Resume
    CHECK(app.jobState() == JobState::Running);
    sim.click(kKRight.x, kKRight.y);                                     // Stop asks first
    CHECK(sim.ui().modalOpen());
    CHECK(app.jobState() == JobState::Running);
    sim.click(kKConfirmOk.x, kKConfirmOk.y);
    CHECK(app.jobState() == JobState::Stopped);
    sim.step(300);
    CHECK(sim.ui().current() == Screen::KioskDrawing);                   // an honest end screen
    sim.click(kKRight.x, kKRight.y);                                     // Draw again: the same drawing, from the start
    CHECK(sim.ui().current() == Screen::KioskDraw);
    CHECK(app.jobState() == JobState::Prepared);
    CHECK(app.position().valid() && !app.atOrigin());
    sim.click(kKErase.x, kKErase.y);                                     // erasing before returning is not offered
    CHECK(!sim.ui().kioskErased());
    sim.click(kKStartPoint.x, kKStartPoint.y);                           // 1: Return to start (draws a line)
    for (int i = 0; i < 100 && app.motion().moving(); i++) sim.step(200);
    sim.step(300);
    CHECK(app.atOrigin());
    sim.click(kKErase.x, kKErase.y);                                     // 2: then erase
    CHECK(sim.ui().kioskErased());
    sim.click(kKRight.x, kKRight.y);
    CHECK(app.jobState() == JobState::Running);
    for (int i = 0; i < 4000 && app.drawingActive(); i++) sim.step(500);
    sim.step(300);
    CHECK(app.jobState() == JobState::Completed);
    CHECK(sim.ui().current() == Screen::KioskDrawing);                   // Finished
    CHECK_EQ(app.library().jobs().size(), static_cast<size_t>(1));       // the same job was drawn twice
    sim.click(kKLeft.x, kKLeft.y);                                       // New picture
    CHECK(sim.ui().current() == Screen::KioskPicture);
    CHECK(app.jobState() == JobState::Empty);
    CHECK(!app.networkStatus().active);                                  // Wi-Fi was never needed
    removeHostTree(sim.options().dataDir);
}

TEST(sim_kiosk_tapping_the_picture_cycles_the_looks) {
    {
        Simulator sim(kioskOptions("kiosk_looks"));
        REQUIRE_OK(sim.start());
        Application& app = sim.app();
        sim.step(100);
        sim.click(kKRight.x, kKRight.y);
        settle(sim);
        const int first = currentLook(sim);
        CHECK_EQ(first, lookIndex("lines"));                             // the default profile is the Lines look (ADR-000215)
        CHECK(app.workspace().settings.algorithm() == Algorithm::LineDrawing);   // a raster picture: the line drawing made here
        CHECK(app.workspace().hasPath);
        CHECK(previewIsThePath(sim));
        CHECK_EQ(looks().size(), static_cast<size_t>(3));                // Lines, Pattern, Crosshatch (REQ-CHAT-20261205-017)
        for (int i = 1; i <= 3; i++) {                                   // the other two looks, and Lines again
            sim.click(kKPreview.x, kKPreview.y);
            settle(sim);
            CHECK_EQ(currentLook(sim), i % 3);
            CHECK(screenHas(sim, looks()[static_cast<size_t>(i % 3)].label));
            CHECK(app.workspace().hasPath);
            CHECK(previewIsThePath(sim));
        }
        sim.click(kKPreview.x, kKPreview.y);                             // on to Pattern, whose controls are tried
        settle(sim);
        CHECK_EQ(currentLook(sim), lookIndex("pattern"));
        // Each control cycles its values, and only its parameter changes.
        for (int slot : {1, 2, 0}) {
            int before[kLookControls];
            const int look = currentLook(sim, before);
            const LookControl& ctl = looks()[static_cast<size_t>(look)].controls[slot];
            const Tap tap = slot == 1 ? kKControl1 : slot == 2 ? kKControl2 : kKDetail;
            for (int k = 1; k <= ctl.count; k++) {
                sim.click(tap.x, tap.y);
                settle(sim);
                int now[kLookControls];
                CHECK_EQ(currentLook(sim, now), look);
                CHECK_EQ(now[slot], (before[slot] + k) % ctl.count);
                CHECK_EQ(app.workspace().settings.get(ctl.param), ctl.choices[now[slot]].value);
                CHECK(previewIsThePath(sim));
            }
        }
        checkGeometry(sim, "style");
        removeHostTree(sim.options().dataDir);
    }
    {
        // Rapid taps while previews are prepared in the background: the newest choice wins, nothing stale is shown,
        // and no tap is lost to a screen rebuilt between its press and its release.
        Simulator sim(kioskOptions("kiosk_rapid", -1, true));
        REQUIRE_OK(sim.start());
        sim.step(100);
        sim.click(kKRight.x, kKRight.y);
        settle(sim);
        for (int i = 0; i < 5; i++) sim.click(kKPreview.x, kKPreview.y);
        settle(sim);
        settle(sim);
        CHECK_EQ(currentLook(sim), 5 % 3);
        CHECK(sim.app().workspace().hasPath);
        CHECK(previewIsThePath(sim));
        CHECK(!sim.app().processing());
        removeHostTree(sim.options().dataDir);
    }
}

TEST(sim_kiosk_lines_says_when_the_memory_allowed_less_detail) {
    // With the device's limits the line drawing is made at a lower tier; the
    // simple mode says so in its short words, the long note stays for the
    // other interfaces (ADR-000215).
    SimOptions o = kioskOptions("kiosk_lines_tier");
    o.embeddedLimits = true;
    Simulator sim(o);
    REQUIRE_OK(sim.start());
    sim.step(100);
    sim.click(kKRight.x, kKRight.y);
    settle(sim);
    CHECK_EQ(currentLook(sim), lookIndex("lines"));
    CHECK(sim.app().workspace().hasPath);
    CHECK(sim.app().workspace().note.find("line drawing tier") != std::string::npos);
    CHECK(screenHas(sim, "Less detail: memory is low."));
    CHECK(!screenHas(sim, "line drawing tier"));
    CHECK(!screenHas(sim, "Detail"));   // Lines has no Detail control
    removeHostTree(sim.options().dataDir);
}

TEST(sim_kiosk_phone_upload_selects_the_picture_and_turns_wifi_off) {
    Simulator sim(kioskOptions("kiosk_phone", 0));
    REQUIRE_OK(sim.start());
    Application& app = sim.app();
    sim.step(100);
    CHECK(!app.networkStatus().active);
    sim.click(kKPhone.x, kKPhone.y);                                     // From phone
    CHECK(sim.ui().current() == Screen::KioskPhone);
    CHECK(app.networkStatus().active);                                   // Wi-Fi on for the upload
    sim.click(kKRight.x, kKRight.y);                                     // Continue: nothing received yet
    CHECK(sim.ui().current() == Screen::KioskPhone);
    CHECK_EQ(statusOf(httpRequest(sim, "POST", "/api/v1/artworks?name=bad", "not an image")), 415);   // a failed upload
    sim.step(200);
    CHECK(sim.ui().current() == Screen::KioskPhone);
    const size_t before = app.library().artworks().size();
    const std::string png = encodePng(photoImage(160, 120));
    CHECK_EQ(statusOf(httpRequest(sim, "POST", "/api/v1/artworks?name=Phone%20picture", png)), 201);   // the browser's upload
    sim.step(300);
    CHECK_EQ(app.library().artworks().size(), before + 1);
    CHECK(sim.ui().current() == Screen::KioskPhone);                     // "Picture received": waits for Continue
    CHECK(app.networkStatus().active);
    checkGeometry(sim, "phone-received");
    sim.click(kKRight.x, kKRight.y);                                     // Continue
    CHECK(!app.networkStatus().active);                                  // Wi-Fi is off before the picture is prepared
    CHECK(sim.ui().current() == Screen::KioskStyle);
    REQUIRE(app.library().find(app.workspace().artworkId) != nullptr);
    CHECK_EQ(app.library().find(app.workspace().artworkId)->name, std::string("Phone picture"));
    sim.click(kKStyleBack.x, kKStyleBack.y);
    CHECK(sim.ui().current() == Screen::KioskPicture);
    sim.click(kKPhone.x, kKPhone.y);                                     // From phone, then Cancel: Wi-Fi off again
    CHECK(app.networkStatus().active);
    sim.click(kKLeft.x, kKLeft.y);
    CHECK(sim.ui().current() == Screen::KioskPicture);
    CHECK(!app.networkStatus().active);
    sim.click(kKPhone.x, kKPhone.y);                                     // From phone, then away by the gear: Wi-Fi off too
    CHECK(app.networkStatus().active);
    sim.hold(kKGear.x, kKGear.y, kUnlockHoldMs + 300);
    sim.click(kKConfirmOk.x, kKConfirmOk.y);
    CHECK(sim.ui().current() == Screen::Main);
    CHECK(!app.networkStatus().active);
    removeHostTree(sim.options().dataDir);
}

namespace {
// The QR code widgets on the screen.
std::vector<lv_obj_t*> qrCodes(Simulator& sim) {
    std::vector<lv_obj_t*> out;
    collect(sim.ui().rootObject(), &lv_qrcode_class, out);
    return out;
}
// The screen shows exactly one QR code, and it is `text`'s own encoding (ECC
// medium, in `version`, as LVGL's widget makes it), checked on the screen's
// pixels (a screenshot read back): its buffer 1 bit a pixel, every module
// `px` x `px` black on white, inside a white quiet zone of `quiet` modules.
// Returns the number of wrong pixels; -1 when there is not exactly one code,
// or not one of that version and module size.
int qrPixelsWrong(Simulator& sim, const std::string& text, int version, int px, int quiet) {
    const std::vector<lv_obj_t*> qrs = qrCodes(sim);
    if (qrs.size() != 1 || version < 1 || version > 6) return -1;
    const lv_draw_buf_t* buf = lv_canvas_get_draw_buf(qrs[0]);
    const int n = 17 + 4 * version;
    if (!buf || buf->header.cf != LV_COLOR_FORMAT_I1 || static_cast<int>(buf->header.w) != n * px) return -1;
    uint8_t qr[qrcodegen_BUFFER_LEN_FOR_VERSION(6)], work[qrcodegen_BUFFER_LEN_FOR_VERSION(6)];
    if (text.size() > sizeof(work)) return -1;
    memcpy(work, text.data(), text.size());
    if (!qrcodegen_encodeBinary(work, text.size(), qr, qrcodegen_Ecc_MEDIUM, version, version, qrcodegen_Mask_AUTO, true)) return -1;
    if (qrcodegen_getSize(qr) != n) return -1;
    const std::string png = sim.options().dataDir + "/phone-qr.png";
    std::string file;
    GrayImage screen;
    if (!sim.screenshot(png) || !readHostFile(png, file)) return -1;
    if (!decodeImage(reinterpret_cast<const uint8_t*>(file.data()), file.size(), ResourceLimits::desktop(), screen).ok()) return -1;
    lv_area_t a;
    lv_obj_get_coords(qrs[0], &a);
    const int q = quiet * px;
    if (screen.width() != 320 || screen.height() != 240 || a.x1 - q < 0 || a.y1 - q < 0 || a.x1 + n * px + q > 320 || a.y1 + n * px + q > 240) return -1;
    int wrong = 0;
    for (int y = -q; y < n * px + q; y++)
        for (int x = -q; x < n * px + q; x++) {
            const bool dark = x >= 0 && y >= 0 && qrcodegen_getModule(qr, x / px, y / px);   // outside the code: light
            const uint8_t v = screen.at(a.x1 + x, a.y1 + y);
            if (dark ? v > 32 : v < 223) wrong++;
        }
    return wrong;
}
// How many labels on the screen show exactly `text`.
int labelsShowing(Simulator& sim, const std::string& text) {
    std::vector<lv_obj_t*> labels;
    collect(sim.ui().rootObject(), &lv_label_class, labels);
    int shown = 0;
    for (lv_obj_t* l : labels) shown += text == lv_label_get_text(l);
    return shown;
}
// A phone on the access point, as the simulator has one: a browser that
// holds the status socket of the simulator's server (LoopbackNetworkLink
// reports those as the link's clients). It leaves when the object goes.
struct JoinedPhone {
    Client ws;
    explicit JoinedPhone(Simulator& sim) : ws(sim, sim.server()->port()) {
        ws.sendAll("GET /ws HTTP/1.1\r\nHost: sim\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n"
                   "Sec-WebSocket-Version: 13\r\n\r\n");
        for (int i = 0; i < 1000 && sim.app().networkStatus().clients == 0; i++) sim.step(2);
    }
};
// Steps until the access point reports nobody (the server has noticed a closed socket).
void untilNobodyIsJoined(Simulator& sim) {
    for (int i = 0; i < 1000 && sim.app().networkStatus().clients > 0; i++) sim.step(2);
}
// Bytes of LVGL's pool in use.
size_t poolUsed() {
    lv_mem_monitor_t m;
    lv_mem_monitor(&m);
    return m.total_size - m.free_size;
}
}  // namespace

// SOT-UI-011 (REQ-CHAT-20261205-004): once a phone is on the access point,
// beside the address a QR code of exactly the text shown, checked on the
// screen's pixels against that text's own encoding (ECC medium, the smallest
// version, as LVGL's widget makes it): every module 3 x 3 px, black on white,
// a white quiet zone of 4 modules. Its buffer is 1 bit a pixel; it is there
// while the address is, and goes with the screen. (An independent decode of
// the screenshot is in the evidence.)
TEST(sim_kiosk_phone_shows_a_qr_code_of_the_address) {
    Simulator sim(kioskOptions("kiosk_phone_qr", 0));
    REQUIRE_OK(sim.start());
    Application& app = sim.app();
    sim.step(100);
    CHECK(qrCodes(sim).empty());
    sim.click(kKPhone.x, kKPhone.y);
    REQUIRE(sim.ui().current() == Screen::KioskPhone);
    REQUIRE(app.networkStatus().active);
    JoinedPhone phone(sim);                                              // the address code is the joined phone's
    REQUIRE(app.networkStatus().clients == 1);
    sim.step(300);
    const std::string url = "http://" + app.networkStatus().address;
    CHECK_EQ(labelsShowing(sim, url), 1);                                // the address, as it is shown
    const std::vector<lv_obj_t*> qrs = qrCodes(sim);
    REQUIRE(qrs.size() == 1);
    const lv_draw_buf_t* buf = lv_canvas_get_draw_buf(qrs[0]);
    REQUIRE(buf != nullptr);
    CHECK(buf->header.cf == LV_COLOR_FORMAT_I1);                         // 1 bit a pixel
    CHECK_EQ(static_cast<int>(buf->header.w), 75);                       // version 2: 25 modules of 3 px
    CHECK_EQ(static_cast<int>(buf->data_size), 75 * 10 + 8);             // 10 bytes a row and the 2-colour palette
    CHECK_EQ(qrPixelsWrong(sim, url, 2, 3, 4), 0);
    CHECK(qrPixelsWrong(sim, url + "/", 2, 3, 4) > 0);                   // the check can fail: another text is another code
    checkGeometry(sim, "phone-qr");
    // A picture that could not be used: the reason fits beside the code.
    ArtworkMeta meta;
    const std::string bad = "this is not a picture";
    CHECK(!app.importArtwork(reinterpret_cast<const uint8_t*>(bad.data()), bad.size(), "bad", meta).ok());
    sim.step(200);
    CHECK(screenHas(sim, "That picture could not be used"));
    CHECK_EQ(qrCodes(sim).size(), static_cast<size_t>(1));
    checkGeometry(sim, "phone-qr-problem");
    // Gone with the screen.
    sim.click(kKLeft.x, kKLeft.y);                                       // Cancel
    CHECK(sim.ui().current() == Screen::KioskPicture);
    CHECK(qrCodes(sim).empty());
    removeHostTree(sim.options().dataDir);
}

// SOT-UI-011 (REQ-CHAT-20261206-005, the owner's "join code, then address"):
// one QR code at a time. While the access point reports nobody, the code
// that joins a phone to it: the Wi-Fi QR text of the name the access point
// reports (open: "nopass", no password field). While it reports a phone, the
// code of the address. When the phone has left, the join code again. The
// screen is not built again under a finger. Every valid name has a code: a
// longer text keeps 3 px modules with a narrower quiet zone, the longest has
// modules of 2 px. Each is checked on the screen's pixels against its text's
// own encoding. (An independent decode of the screenshots is in the evidence.)
TEST(sim_kiosk_phone_shows_the_join_code_until_a_phone_has_joined) {
    Simulator sim(kioskOptions("kiosk_phone_join", 0));
    REQUIRE_OK(sim.start());
    Application& app = sim.app();
    sim.step(100);
    sim.click(kKPhone.x, kKPhone.y);
    REQUIRE(sim.ui().current() == Screen::KioskPhone);
    REQUIRE(app.networkStatus().active);
    CHECK_EQ(app.networkStatus().clients, 0);
    const std::string name = app.networkStatus().ssid, url = "http://" + app.networkStatus().address;
    const std::string join = "WIFI:T:nopass;S:Sketch-O-Tron;;";
    CHECK_EQ(wifiJoinText(name), join);                                  // built from the name the access point reports
    // Nobody has joined: the join code (version 3, 29 modules of 3 px, quiet zone 4), step 1 the bright one.
    CHECK_EQ(qrPixelsWrong(sim, join, 3, 3, 4), 0);
    CHECK(qrPixelsWrong(sim, url, 3, 3, 4) > 0);                         // and not the address in that size
    REQUIRE(qrCodes(sim).size() == 1);
    CHECK_EQ(static_cast<int>(lv_canvas_get_draw_buf(qrCodes(sim)[0])->data_size), 87 * 11 + 8);   // 965 bytes in LVGL's pool
    CHECK_EQ(labelsShowing(sim, "1  Join the Wi-Fi"), 1);
    CHECK_EQ(labelsShowing(sim, name), 1);                               // the name and the address stay readable in both states
    CHECK_EQ(labelsShowing(sim, url), 1);
    CHECK_EQ(labelsShowing(sim, "Scan the code to join."), 1);
    checkGeometry(sim, "phone-join");
    const size_t usedJoin = poolUsed();
    size_t usedAddress = 0;
    {
        JoinedPhone phone(sim);                                          // a phone joins: the address code takes its place
        REQUIRE(app.networkStatus().clients == 1);
        sim.step(300);
        CHECK_EQ(qrPixelsWrong(sim, url, 2, 3, 4), 0);                   // one code, version 2 as before
        CHECK(screenHas(sim, "Phone joined"));
        CHECK_EQ(labelsShowing(sim, name), 1);
        CHECK_EQ(labelsShowing(sim, url), 1);
        CHECK_EQ(labelsShowing(sim, "Now scan to open the page."), 1);
        CHECK_EQ(labelsShowing(sim, "Scan the code to join."), 0);
        checkGeometry(sim, "phone-joined");
        usedAddress = poolUsed();
        sim.press(160, 100);                                             // a finger on the screen while the phone leaves
    }
    untilNobodyIsJoined(sim);
    sim.step(600);
    CHECK_EQ(app.networkStatus().clients, 0);
    CHECK_EQ(qrPixelsWrong(sim, url, 2, 3, 4), 0);                       // nothing is built again under a finger
    sim.release(160, 100);
    sim.step(300);
    CHECK_EQ(qrPixelsWrong(sim, join, 3, 3, 4), 0);                      // the phone has left: the join code again
    CHECK_EQ(labelsShowing(sim, "Scan the code to join."), 1);
    CHECK(!screenHas(sim, "Phone joined"));
    // One code at a time, and nothing of the other one is kept: the pool is
    // used as it was in each state, however often the phone comes and goes.
    CHECK_EQ(poolUsed(), usedJoin);
    for (int i = 0; i < 6; i++) {
        {
            JoinedPhone again(sim);
            sim.step(300);
            CHECK_EQ(qrCodes(sim).size(), static_cast<size_t>(1));
            CHECK_EQ(static_cast<int>(lv_canvas_get_draw_buf(qrCodes(sim)[0])->header.w), 75);
            CHECK_EQ(poolUsed(), usedAddress);
        }
        untilNobodyIsJoined(sim);
        sim.step(300);
        CHECK_EQ(qrCodes(sim).size(), static_cast<size_t>(1));
        CHECK_EQ(static_cast<int>(lv_canvas_get_draw_buf(qrCodes(sim)[0])->header.w), 87);
        CHECK_EQ(poolUsed(), usedJoin);
    }
    printf("    LVGL pool on this (64-bit) host: join code shown %u bytes used, address code shown %u\n", static_cast<unsigned>(usedJoin),
           static_cast<unsigned>(usedAddress));
    // A picture that could not be used: the reason fits beside the larger code too.
    ArtworkMeta meta;
    const std::string bad = "this is not a picture";
    CHECK(!app.importArtwork(reinterpret_cast<const uint8_t*>(bad.data()), bad.size(), "bad", meta).ok());
    sim.step(200);
    CHECK(screenHas(sim, "That picture could not be used"));
    CHECK_EQ(qrPixelsWrong(sim, join, 3, 3, 4), 0);
    checkGeometry(sim, "phone-join-problem");
    // A received picture takes the screen: no code, with or without a phone on the access point.
    const std::string png = encodePng(photoImage(160, 120));
    REQUIRE_OK(app.importArtwork(reinterpret_cast<const uint8_t*>(png.data()), png.size(), "Phone picture", meta));
    sim.step(300);
    CHECK(screenHas(sim, "Picture received"));
    CHECK(qrCodes(sim).empty());
    {
        JoinedPhone late(sim);
        sim.step(300);
        CHECK(screenHas(sim, "Picture received"));
        CHECK(qrCodes(sim).empty());
    }
    untilNobodyIsJoined(sim);
    sim.click(kKLeft.x, kKLeft.y);                                       // Cancel: Wi-Fi off, the code gone with the screen
    CHECK(sim.ui().current() == Screen::KioskPicture);
    CHECK(!app.networkStatus().active);
    CHECK(qrCodes(sim).empty());
    // Every valid name has a join code. 32 characters: version 4, 3 px modules, a quiet zone of 3 modules.
    Settings s = app.settings();
    s.network.ssid = "Sketch-O-Tron in the living room";
    REQUIRE(s.network.ssid.size() == 32);
    REQUIRE_OK(app.updateSettings(s));
    sim.step(100);
    sim.click(kKPhone.x, kKPhone.y);
    REQUIRE(sim.ui().current() == Screen::KioskPhone);
    CHECK_EQ(app.networkStatus().ssid, s.network.ssid);
    CHECK_EQ(qrPixelsWrong(sim, "WIFI:T:nopass;S:Sketch-O-Tron in the living room;;", 4, 3, 3), 0);
    CHECK_EQ(static_cast<int>(lv_canvas_get_draw_buf(qrCodes(sim)[0])->data_size), 99 * 13 + 8);
    CHECK_EQ(labelsShowing(sim, url), 1);                                // the address is still whole beside it
    checkGeometry(sim, "phone-join-long-name");
    sim.click(kKLeft.x, kKLeft.y);
    // The longest text, 32 characters that each need a backslash: version 5, modules of 2 px, quiet zone 4.
    s.network.ssid = "\\;,:\"\\;,:\"\\;,:\"\\;,:\"\\;,:\"\\;,:\"\\;";
    REQUIRE(s.network.ssid.size() == 32);
    REQUIRE_OK(app.updateSettings(s));
    sim.step(100);
    sim.click(kKPhone.x, kKPhone.y);
    REQUIRE(sim.ui().current() == Screen::KioskPhone);
    const std::string longest = wifiJoinText(app.networkStatus().ssid);
    CHECK_EQ(longest.size(), static_cast<size_t>(82));
    CHECK_EQ(qrPixelsWrong(sim, longest, 5, 2, 4), 0);
    CHECK_EQ(static_cast<int>(lv_canvas_get_draw_buf(qrCodes(sim)[0])->data_size), 74 * 10 + 8);
    checkGeometry(sim, "phone-join-longest-name");
    sim.click(kKLeft.x, kKLeft.y);
    CHECK(qrCodes(sim).empty());
    removeHostTree(sim.options().dataDir);
}

// SOT-NET-006 (REQ-CHAT-20261206-011): the access point being on does not
// mean that the page answers at its address. On the board the web server's
// start was refused without a word, and the phone screen showed an address
// code that no browser could open. While the server is not listening the
// phone screen shows no address and no address code, and says to a phone
// that has joined that the page is not ready; when the server listens, the
// address and its code are there without a touch. Joining the Wi-Fi is right
// in both cases: the join code stays. (Here the simulator's own server stops
// listening while its client stays connected, which is the same to the
// screens as the board's refused start: the link reports the page as not
// ready. That the firmware's server starts, and is started again, is the
// keeper's: tests/unit/test_listen_keeper.cpp.)
TEST(sim_kiosk_phone_shows_no_address_while_the_page_does_not_answer) {
    Simulator sim(kioskOptions("kiosk_phone_page", 0));
    REQUIRE_OK(sim.start());
    Application& app = sim.app();
    sim.step(100);
    sim.click(kKPhone.x, kKPhone.y);
    REQUIRE(sim.ui().current() == Screen::KioskPhone);
    REQUIRE(app.networkStatus().active);
    REQUIRE(app.networkStatus().pageReady);
    const int port = sim.server()->port();
    const std::string url = "http://" + app.networkStatus().address;
    const std::string join = "WIFI:T:nopass;S:Sketch-O-Tron;;";
    CHECK_EQ(labelsShowing(sim, url), 1);
    const size_t usedJoin = poolUsed();
    // Nobody has joined and the page does not answer: the join code, and no address.
    sim.server()->stopListening();
    sim.step(300);
    CHECK(app.networkStatus().active);
    CHECK(!app.networkStatus().pageReady);
    CHECK_EQ(labelsShowing(sim, url), 0);
    CHECK_EQ(labelsShowing(sim, "(starting...)"), 1);
    CHECK_EQ(qrPixelsWrong(sim, join, 3, 3, 4), 0);
    CHECK_EQ(labelsShowing(sim, "Scan the code to join."), 1);
    checkGeometry(sim, "phone-join-page-not-ready");
    REQUIRE(sim.server()->listen(port));                                 // it listens: the address is back
    sim.step(300);
    CHECK(app.networkStatus().pageReady);
    CHECK_EQ(labelsShowing(sim, url), 1);
    CHECK_EQ(labelsShowing(sim, "(starting...)"), 0);
    CHECK_EQ(poolUsed(), usedJoin);
    // A phone has joined: the address code.
    JoinedPhone phone(sim);
    REQUIRE(app.networkStatus().clients == 1);
    sim.step(300);
    CHECK_EQ(qrPixelsWrong(sim, url, 2, 3, 4), 0);
    CHECK_EQ(labelsShowing(sim, "Now scan to open the page."), 1);
    const size_t usedAddress = poolUsed();
    // The page stops answering while the phone is on the access point: what
    // the board showed as an address that refused every connection.
    sim.server()->stopListening();
    sim.press(160, 100);                                                 // not under a finger
    sim.step(300);
    CHECK_EQ(qrPixelsWrong(sim, url, 2, 3, 4), 0);
    sim.release(160, 100);
    sim.step(300);
    CHECK_EQ(app.networkStatus().clients, 1);
    CHECK(!app.networkStatus().pageReady);
    CHECK(qrCodes(sim).empty());                                         // no code of an address that does not answer
    CHECK_EQ(labelsShowing(sim, url), 0);                                // and no address
    CHECK(screenHas(sim, "Phone joined"));
    CHECK_EQ(labelsShowing(sim, "(starting...)"), 1);
    CHECK_EQ(labelsShowing(sim, "The page is not ready yet. One moment."), 1);
    CHECK_EQ(labelsShowing(sim, "Now scan to open the page."), 0);
    checkGeometry(sim, "phone-joined-page-not-ready");
    {   // the status document says the same
        const std::string status = sim.api().statusText();
        CHECK(status.find("\"page\":false") != std::string::npos);
        CHECK(status.find("\"active\":true") != std::string::npos);
    }
    const size_t usedWaiting = poolUsed();
    sim.step(2000);                                                      // it stays so, and is not built again on every pass
    CHECK_EQ(poolUsed(), usedWaiting);
    CHECK(qrCodes(sim).empty());
    REQUIRE(sim.server()->listen(port));                                 // the server listens again
    sim.step(300);
    CHECK(app.networkStatus().pageReady);
    CHECK_EQ(app.networkStatus().clients, 1);
    CHECK_EQ(qrPixelsWrong(sim, url, 2, 3, 4), 0);                       // the address code, without a touch
    CHECK_EQ(labelsShowing(sim, url), 1);
    CHECK_EQ(labelsShowing(sim, "Now scan to open the page."), 1);
    CHECK_EQ(labelsShowing(sim, "The page is not ready yet. One moment."), 0);
    CHECK_EQ(poolUsed(), usedAddress);
    CHECK(sim.api().statusText().find("\"page\":true") != std::string::npos);
    sim.click(kKLeft.x, kKLeft.y);                                       // Cancel: Wi-Fi off
    CHECK(!app.networkStatus().active);
    CHECK(sim.api().statusText().find("\"page\":false") != std::string::npos);   // off: no page
    removeHostTree(sim.options().dataDir);
}

// SOT-NET-006: the full interface's screens that show the address (Import,
// the Wi-Fi settings, the wizard's Wi-Fi step) show it only while the page
// answers, and follow it without a touch.
TEST(sim_full_mode_shows_no_address_while_the_page_does_not_answer) {
    Simulator sim(headless("page_not_ready", 0));
    REQUIRE_OK(sim.start());
    Application& app = sim.app();
    Ui& ui = sim.ui();
    REQUIRE_OK(app.setNetworkEnabled(true));
    sim.step(100);
    REQUIRE(app.networkStatus().active);
    REQUIRE(app.networkStatus().pageReady);
    const int port = sim.server()->port();
    const std::string url = "http://" + app.networkStatus().address;
    // Some page of the Wi-Fi settings shows `text`.
    auto settingsShow = [&](const std::string& text) {
        ui.setSettingsCategory(4);
        ui.goNow(Screen::SettingsPage);
        const int pages = ui.listPageCount();
        bool shown = false;
        for (int p = 0; p < pages; p++) {
            ui.setListPage(p);
            ui.goNow(Screen::SettingsPage);
            sim.step(60);                                                // drawn: a label has its text
            shown = shown || screenHas(sim, text);
        }
        ui.setListPage(0);
        return shown;
    };
    ui.goNow(Screen::Import);
    sim.step(300);
    CHECK(screenHas(sim, "2. Browse to: " + url));
    sim.server()->stopListening();
    sim.step(300);                                                       // the screen follows without a touch
    CHECK(!app.networkStatus().pageReady);
    CHECK(!screenHas(sim, url));
    CHECK(screenHas(sim, "2. The page is starting. One moment."));
    CHECK(!settingsShow(url));
    CHECK(settingsShow("On, the page is starting"));
    CHECK(settingsShow("(starting...)"));
    ui.setWizardStep(3);
    ui.goNow(Screen::Wizard);
    sim.step(300);
    CHECK(!screenHas(sim, url));
    CHECK(screenHas(sim, "The page is starting. One moment."));
    REQUIRE(sim.server()->listen(port));
    sim.step(300);                                                       // the wizard's step follows too
    CHECK(app.networkStatus().pageReady);
    CHECK(screenHas(sim, "Address " + url));
    ui.setWizardStep(0);
    CHECK(settingsShow(url));
    CHECK(settingsShow("Running"));
    ui.goNow(Screen::Import);
    sim.step(300);
    CHECK(screenHas(sim, "2. Browse to: " + url));
    // Off: no address anywhere, and nothing is "starting".
    REQUIRE_OK(app.setNetworkEnabled(false));
    sim.step(300);
    CHECK(!screenHas(sim, url));
    CHECK(!screenHas(sim, "starting"));
    CHECK(screenHas(sim, "Wi-Fi is off."));
    removeHostTree(sim.options().dataDir);
}

// The Picture screen shows the stored 160 px picture from the Style screen's
// preview buffer (168 x 120): one block, made once and kept across rebuilds,
// conversions and the way to Style and back (given up while the Wi-Fi is on),
// instead of the
// picture's own 25 KB block that was read again on every rebuild and on the
// board split the 56 KB block a conversion needs (REQ-CHAT-20261205-017).
// Another picture is read into it only while the heap is quiet: not while a
// conversion runs or the Wi-Fi is on, and only a moment after either ended;
// meanwhile its thumbnail stands in.
TEST(sim_kiosk_picture_is_kept_and_read_only_while_the_heap_is_quiet) {
    Simulator sim(kioskOptions("kiosk_quiet", 0, true));
    REQUIRE_OK(sim.start());
    Application& app = sim.app();
    sim.step(100);
    REQUIRE(sim.ui().current() == Screen::KioskPicture);
    REQUIRE(app.library().filtered(ArtworkFilter::All).size() >= 2);
    REQUIRE(sim.ui().kioskPictureShown());
    const uint8_t* buffer = sim.ui().previewBuffer().data();   // where it is; it stays there
    CHECK_EQ(sim.ui().previewBuffer().width(), 168);
    CHECK_EQ(sim.ui().previewBuffer().height(), 120);
    // Rebuilt by a change of the application's state: the same buffer.
    REQUIRE_OK(app.setNetworkEnabled(false));
    Settings s = app.settings();
    s.display.timeoutSeconds = s.display.timeoutSeconds == 60 ? 61 : 60;
    REQUIRE_OK(app.updateSettings(s));
    sim.step(300);
    CHECK(sim.ui().kioskPictureShown());
    CHECK(sim.ui().previewBuffer().data() == buffer);
    // Wi-Fi on: the buffer is given up (the thumbnail stands in); it is made
    // again as soon as the radio is off (where it was), and the picture is
    // read into it once the heap has settled.
    REQUIRE_OK(app.setNetworkEnabled(true));
    sim.step(300);
    CHECK(!sim.ui().kioskPictureShown());
    CHECK(sim.ui().previewBuffer().empty());
    sim.click(kKNext.x, kKNext.y);
    CHECK(!sim.ui().kioskPictureShown());
    REQUIRE_OK(app.setNetworkEnabled(false));
    sim.step(600);
    CHECK(!sim.ui().kioskPictureShown());
    CHECK(!sim.ui().previewBuffer().empty());
    CHECK_EQ(sim.ui().previewBuffer().width(), 168);
    sim.step(2500);
    CHECK(sim.ui().kioskPictureShown());
    buffer = sim.ui().previewBuffer().data();
    // A conversion (started from the browser): the picture shown stays; the
    // next one waits until a moment after it.
    const auto list = app.library().filtered(ArtworkFilter::All);
    REQUIRE_OK(app.selectArtwork(list.front()->id));
    sim.step(300);
    REQUIRE(sim.ui().kioskPictureShown());
    REQUIRE_OK(app.startProcessing(true));
    bool seenRunning = false;
    for (int i = 0; i < 2000 && app.processing(); i++) {
        sim.step(50);
        if (app.processing()) {
            if (!seenRunning) {
                CHECK(sim.ui().kioskPictureShown());
                sim.click(kKNext.x, kKNext.y);
            }
            seenRunning = true;
            CHECK(!sim.ui().kioskPictureShown());
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    REQUIRE(!app.processing());
    if (getenv("SOT_SIM_VERBOSE")) printf("conversion seen running: %d\n", seenRunning);
    if (seenRunning) {
        sim.step(400);
        CHECK(!sim.ui().kioskPictureShown());
    }
    sim.step(2500);
    CHECK(sim.ui().kioskPictureShown());
    CHECK(sim.ui().previewBuffer().data() == buffer);
    // To Style and back: the same buffer holds its preview, then the picture.
    sim.click(kKRight.x, kKRight.y);
    settle(sim);
    CHECK(sim.ui().current() == Screen::KioskStyle);
    CHECK(sim.ui().previewBuffer().data() == buffer);
    sim.click(kKStyleBack.x, kKStyleBack.y);
    CHECK(sim.ui().current() == Screen::KioskPicture);
    sim.step(2500);
    CHECK(sim.ui().kioskPictureShown());
    CHECK(sim.ui().previewBuffer().data() == buffer);
    removeHostTree(sim.options().dataDir);
}

TEST(sim_kiosk_unlock_and_lock) {
    Simulator sim(kioskOptions("kiosk_unlock"));
    REQUIRE_OK(sim.start());
    Application& app = sim.app();
    sim.step(100);
    sim.click(kKGear.x, kKGear.y);                                       // a short tap does nothing
    CHECK(!sim.ui().modalOpen());
    sim.hold(kKGear.x, kKGear.y, 1200);                                  // nor a press shorter than 2 s
    CHECK(!sim.ui().modalOpen());
    sim.hold(kKGear.x, kKGear.y, kUnlockHoldMs + 300);
    CHECK(sim.ui().modalOpen());                                         // 2 s: asks first
    checkGeometry(sim, "unlock-dialog");
    sim.click(kKConfirmCancel.x, kKConfirmCancel.y);
    CHECK(sim.ui().current() == Screen::KioskPicture);
    // A picture and a look chosen in the simple mode are what the full interface shows.
    sim.click(kKRight.x, kKRight.y);
    settle(sim);
    sim.click(kKPreview.x, kKPreview.y);
    settle(sim);
    const std::string art = app.workspace().artworkId;
    const ConversionSettings chosen = app.workspace().settings;
    sim.hold(kKGear.x, kKGear.y, kUnlockHoldMs + 300);
    sim.click(kKConfirmOk.x, kKConfirmOk.y);
    CHECK(sim.ui().current() == Screen::Main);
    CHECK_EQ(app.workspace().artworkId, art);
    CHECK(app.workspace().settings == chosen);
    // Settings made in full mode are not changed by returning to the simple mode.
    REQUIRE_OK(app.applyProfile("High Contrast"));                       // threshold + raster: no look
    const ConversionSettings custom = app.workspace().settings;
    sim.click(kKSimpleMode.x, kKSimpleMode.y);                            // "Simple mode"
    CHECK(sim.ui().current() == Screen::KioskPicture);
    sim.click(kKRight.x, kKRight.y);                                     // the same picture: Style
    settle(sim);
    CHECK(sim.ui().current() == Screen::KioskStyle);
    CHECK(app.workspace().settings == custom);
    CHECK_EQ(currentLook(sim), -1);
    // During a drawing the full interface opens on its drawing screen; the drawing goes on.
    sim.click(kKRight.x, kKRight.y);
    sim.click(kKStartPoint.x, kKStartPoint.y);
    sim.click(kKRight.x, kKRight.y);                                     // Start here
    sim.click(kKErase.x, kKErase.y);
    sim.click(kKRight.x, kKRight.y);
    REQUIRE(app.jobState() == JobState::Running);
    sim.hold(kKGear.x, kKGear.y, kUnlockHoldMs + 300);
    sim.click(kKConfirmOk.x, kKConfirmOk.y);
    CHECK(sim.ui().current() == Screen::Drawing);
    CHECK(app.jobState() == JobState::Running);
    sim.ui().goNow(Screen::Main);
    sim.click(kKSimpleMode.x, kKSimpleMode.y);
    CHECK(sim.ui().current() == Screen::KioskDrawing);
    CHECK(app.jobState() == JobState::Running);
    app.stopDrawing();
    removeHostTree(sim.options().dataDir);
}

TEST(sim_kiosk_start_point_goes_back_to_the_start) {
    Simulator sim(kioskOptions("kiosk_go_to_start", 0));
    REQUIRE_OK(sim.start());
    Application& app = sim.app();
    sim.step(100);
    REQUIRE_OK(app.setOrigin(kTouchController));
    REQUIRE_OK(app.jog(60, 40, 100, kTouchController));
    for (int i = 0; i < 100 && app.motion().moving(); i++) sim.step(100);
    REQUIRE(app.position().valid() && !app.atOrigin());
    sim.ui().goNow(Screen::KioskStart);
    sim.step(200);
    checkGeometry(sim, "start-point-go-to-start");
    sim.click(kKGoToStart.x, kKGoToStart.y);
    for (int i = 0; i < 100 && app.motion().moving(); i++) sim.step(100);
    sim.step(300);
    CHECK(app.atOrigin());
    CHECK(sim.ui().current() == Screen::KioskStart);                    // still there: Start here confirms it
    removeHostTree(sim.options().dataDir);
}

TEST(sim_kiosk_touch_targets_are_large_and_do_not_overlap) {
    Simulator sim(kioskOptions("kiosk_geometry", 0));
    REQUIRE_OK(sim.start());
    Application& app = sim.app();
    sim.step(100);
    checkGeometry(sim, "picture");
    sim.click(kKPhone.x, kKPhone.y);
    checkGeometry(sim, "phone");
    sim.click(kKLeft.x, kKLeft.y);
    sim.click(kKRight.x, kKRight.y);
    settle(sim);
    for (int i = 0; i < 8; i++) {                                        // every look's controls
        checkGeometry(sim, "style-look-" + std::to_string(currentLook(sim)));
        sim.click(kKPreview.x, kKPreview.y);
        settle(sim);
    }
    sim.click(kKRight.x, kKRight.y);
    checkGeometry(sim, "draw-start-point");
    sim.click(kKStartPoint.x, kKStartPoint.y);
    checkGeometry(sim, "start-point");
    sim.click(kKRight.x, kKRight.y);
    checkGeometry(sim, "draw-erase");
    sim.click(kKErase.x, kKErase.y);
    checkGeometry(sim, "draw-ready");
    sim.click(kKRight.x, kKRight.y);
    sim.step(500);
    checkGeometry(sim, "drawing");
    sim.click(kKRight.x, kKRight.y);
    checkGeometry(sim, "stop-dialog");
    sim.click(kKConfirmOk.x, kKConfirmOk.y);
    sim.step(300);
    checkGeometry(sim, "stopped");
    // An empty library: an understandable screen with the upload.
    for (const auto& a : std::vector<ArtworkMeta>(app.library().artworks())) app.deleteArtwork(a.id);
    sim.ui().goNow(Screen::KioskPicture);
    sim.step(200);
    checkGeometry(sim, "picture-empty");
    sim.click(kKRight.x, kKRight.y);                                     // its only action: From phone
    CHECK(sim.ui().current() == Screen::KioskPhone);
    removeHostTree(sim.options().dataDir);
}

TEST(sim_kiosk_travel_limits_and_an_interrupted_drawing) {
    {
        Simulator sim(kioskOptions("kiosk_travel"));
        REQUIRE_OK(sim.start());
        Application& app = sim.app();
        Settings s = app.settings();
        s.machine.travelMaxX = 300;                                      // smaller than the 560-unit drawing
        REQUIRE_OK(app.updateSettings(s));
        sim.step(100);
        sim.click(kKRight.x, kKRight.y);
        settle(sim);
        sim.click(kKRight.x, kKRight.y);
        sim.click(kKStartPoint.x, kKStartPoint.y);
        sim.click(kKRight.x, kKRight.y);                                 // Start here
        sim.click(kKErase.x, kKErase.y);
        sim.click(kKRight.x, kKRight.y);                                 // Start: refused by the same check as full mode
        CHECK(app.jobState() != JobState::Running);
        CHECK(sim.ui().current() == Screen::KioskDraw);
        CHECK_CODE(app.startBlocker(true), ErrorCode::OutOfRange);
        CHECK(app.library().jobs().empty());
        removeHostTree(sim.options().dataDir);
    }
    const SimOptions power = kioskOptions("kiosk_power");   // one storage across the power cut
    const std::string dir = power.dataDir;
    {
        Simulator sim(power);
        REQUIRE_OK(sim.start());
        sim.step(100);
        sim.click(kKRight.x, kKRight.y);
        settle(sim);
        sim.click(kKRight.x, kKRight.y);
        sim.click(kKStartPoint.x, kKStartPoint.y);
        sim.click(kKRight.x, kKRight.y);
        sim.click(kKErase.x, kKErase.y);
        sim.click(kKRight.x, kKRight.y);
        REQUIRE(sim.app().jobState() == JobState::Running);
        sim.step(800);
    }   // the power goes off mid-drawing
    {
        Simulator sim(power);
        REQUIRE_OK(sim.start());
        Application& app = sim.app();
        sim.step(200);
        CHECK(app.interruptedAtStartup());
        CHECK(app.jobState() == JobState::Interrupted);
        CHECK(sim.ui().current() == Screen::KioskDrawing);               // explained, never resumed
        CHECK(!app.drawingActive());
        CHECK(!app.position().valid());
        if (app.hasCurrentJob() && app.library().findJob(app.currentJob().id)) {
            sim.click(kKRight.x, kKRight.y);                             // Draw again
            CHECK(sim.ui().current() == Screen::KioskDraw);
            CHECK(!sim.ui().kioskErased());                              // a fresh start point and erase are needed
            sim.click(kKRight.x, kKRight.y);
            CHECK(app.jobState() != JobState::Running);
        } else {
            sim.click(kKRight.x, kKRight.y);                             // New picture
            CHECK(sim.ui().current() == Screen::KioskPicture);
        }
    }
    removeHostTree(dir);
}

TEST(sim_kiosk_gallery_by_touch_categories_pictures_and_on_to_style) {
    SimOptions o = kioskOptions("kiosk_gallery", 0);
    o.cardDir = scratchDir("kiosk-gallery-card");
    {
        PosixFileSystem card(o.cardDir);
        writeTestGallery(card);
    }
    Simulator sim(o);
    REQUIRE_OK(sim.start());
    Application& app = sim.app();
    sim.step(100);
    REQUIRE(app.gallery().available());
    CHECK_EQ(app.library().artworks().size(), static_cast<size_t>(2));   // the starters instead of the samples
    CHECK(sim.ui().current() == Screen::KioskPicture);
    checkGeometry(sim, "picture-with-gallery");
    sim.click(kKGallery.x, kKGallery.y);
    CHECK(sim.ui().current() == Screen::KioskGallery);
    checkGeometry(sim, "gallery-categories");
    CHECK(screenHas(sim, "Animals"));
    CHECK(screenHas(sim, "Calibration & Test"));
    CHECK(screenHas(sim, "8 pictures"));
    sim.click(kKCategory[0].x, kKCategory[0].y);                         // Animals: 8 pictures, two pages of four
    checkGeometry(sim, "gallery-pictures");
    CHECK(screenHas(sim, "Gallery: Animals"));
    CHECK(screenHas(sim, "Picture 0"));
    CHECK(screenHas(sim, "Picture 3"));
    CHECK(screenHas(sim, "1 / 2"));
    CHECK(screenHas(sim, "Easy"));
    sim.click(kKPageNext.x, kKPageNext.y);
    CHECK(screenHas(sim, "2 / 2"));
    CHECK(screenHas(sim, "Chart"));
    CHECK(!screenHas(sim, "Picture 0"));
    sim.click(kKPageNext.x, kKPageNext.y);                               // round again to the first page
    CHECK(screenHas(sim, "Picture 0"));
    sim.click(kKPagePrev.x, kKPagePrev.y);                               // and back to the last
    CHECK(screenHas(sim, "2 / 2"));
    sim.click(kKPagePrev.x, kKPagePrev.y);
    sim.click(kKTile[0].x, kKTile[0].y);                                 // Picture 0 suggests Crosshatch (and the retired Photo)
    CHECK(screenHas(sim, "Picture 0"));
    CHECK(screenHas(sim, "Try: Crosshatch."));
    sim.click(kKGalleryBack.x, kKGalleryBack.y);
    CHECK(screenHas(sim, "1 / 2"));
    sim.click(kKTile[1].x, kKTile[1].y);                                 // Picture 1: shown large with what it is
    checkGeometry(sim, "gallery-picture");
    CHECK(screenHas(sim, "Picture 1"));
    CHECK(screenHas(sim, "A test picture."));
    CHECK(!screenHas(sim, "Try: "));   // its bundle names only retired looks (Photo, Halftone): nothing to suggest
    CHECK(screenHas(sim, "Medium"));
    const size_t before = app.library().artworks().size();
    CHECK(app.jobState() != JobState::Running);
    sim.click(kKRight.x, kKRight.y);                                     // Next: Style
    settle(sim);
    CHECK(sim.ui().current() == Screen::KioskStyle);
    CHECK_EQ(app.library().artworks().size(), before + 1);
    const ArtworkMeta* chosen = app.library().find(app.workspace().artworkId);
    REQUIRE(chosen != nullptr);
    CHECK_EQ(chosen->parentId, std::string("gallery:a1"));
    CHECK(app.workspace().hasConversion);                                // the Style screen prepares its preview
    CHECK(app.jobState() != JobState::Running);                          // nothing starts without the Start button
    // Back: from the Style screen to the Picture screen, which shows the copy.
    sim.click(kKStyleBack.x, kKStyleBack.y);
    CHECK(sim.ui().current() == Screen::KioskPicture);
    CHECK(screenHas(sim, "Picture 1"));
    // Back from a picture to its subject, from there to the subjects, then to the Picture screen.
    sim.click(kKGallery.x, kKGallery.y);
    sim.click(kKCategory[1].x, kKCategory[1].y);                         // Calibration & Test
    CHECK(screenHas(sim, "Gallery: Calibration & Test"));
    sim.click(kKTile[0].x, kKTile[0].y);
    CHECK(screenHas(sim, "Chart"));
    CHECK(!screenHas(sim, "Gallery: "));
    sim.click(kKGalleryBack.x, kKGalleryBack.y);
    CHECK(screenHas(sim, "Gallery: Calibration & Test"));
    sim.click(kKGalleryBack.x, kKGalleryBack.y);
    CHECK(screenHas(sim, "choose a subject"));
    sim.click(kKGalleryBack.x, kKGalleryBack.y);
    CHECK(sim.ui().current() == Screen::KioskPicture);
    // A picture whose file is missing says so and cannot be chosen.
    REQUIRE(removeHostTree(o.cardDir + "/gallery/a2.gray"));
    sim.click(kKGallery.x, kKGallery.y);
    sim.click(kKCategory[0].x, kKCategory[0].y);
    sim.click(kKTile[2].x, kKTile[2].y);
    CHECK(screenHas(sim, "Picture 2"));
    CHECK(screenHas(sim, "missing"));
    const size_t now = app.library().artworks().size();
    sim.click(kKRight.x, kKRight.y);
    CHECK(sim.ui().current() == Screen::KioskGallery);
    CHECK_EQ(app.library().artworks().size(), now);
    removeHostTree(sim.options().dataDir);
    removeHostTree(o.cardDir);
}

TEST(sim_kiosk_gallery_without_a_card_folder_says_how_to_add_it) {
    Simulator sim(kioskOptions("kiosk_no_gallery"));
    REQUIRE_OK(sim.start());
    sim.step(100);
    CHECK(!sim.app().gallery().available());
    sim.click(kKLeft.x, kKLeft.y);                                       // without Wi-Fi the Gallery button is the whole left
    CHECK(sim.ui().current() == Screen::KioskGallery);
    CHECK(screenHas(sim, "No gallery found"));
    checkGeometry(sim, "gallery-missing");
    sim.click(kKLeft.x, kKLeft.y);
    CHECK(sim.ui().current() == Screen::KioskPicture);
    removeHostTree(sim.options().dataDir);
}

TEST(sim_kiosk_geometry_check_finds_small_targets) {
    // The check itself must be able to fail: the full interface's 26 px header buttons are below 46 px.
    Simulator sim(headless("kiosk_check"));
    REQUIRE_OK(sim.start());
    sim.step(100);
    CHECK(sim.ui().current() == Screen::Main);
    CHECK(!geometryProblems(sim, "main").empty());
    removeHostTree(sim.options().dataDir);
}

TEST(sim_kiosk_an_svg_picture_also_cycles_to_its_lines) {
    // REQ-CHAT-20261205-016: a picture with its own SVG lines starts at the Lines look,
    // which draws them, and tapping cycles the other looks and Lines; for a raster
    // picture Lines is the line drawing made here (sim_kiosk_tapping_the_picture_cycles_the_looks).
    Simulator sim(kioskOptions("kiosk_lines"));
    REQUIRE_OK(sim.start());
    Application& app = sim.app();
    const std::string svg = lineDrawingSvg();
    ArtworkMeta m;
    REQUIRE_OK(app.importArtwork(reinterpret_cast<const uint8_t*>(svg.data()), svg.size(), "Lines", m));
    sim.step(100);
    const auto list = app.library().filtered(ArtworkFilter::All);
    size_t at = 0;
    while (at < list.size() && list[at]->id != m.id) at++;
    REQUIRE(at < list.size());
    for (size_t i = 0; i < at; i++) sim.click(kKNext.x, kKNext.y);
    sim.click(kKRight.x, kKRight.y);                                     // Next: Style
    REQUIRE(app.workspace().artworkId == m.id);
    settle(sim);
    const int lines = lookIndex("lines");
    CHECK_EQ(currentLook(sim), lines);                                   // its own lines first
    CHECK(app.workspace().settings.algorithm() == Algorithm::Vector);
    CHECK(app.workspace().hasPath);
    CHECK(previewIsThePath(sim));
    const int n = static_cast<int>(looks().size());
    for (int i = 1; i <= n; i++) {                                       // the other looks, then its lines again
        sim.click(kKPreview.x, kKPreview.y);
        settle(sim);
        CHECK_EQ(currentLook(sim), (lines + i) % n);
        // The other looks convert its picture, which is its lines one pixel wide: a look
        // that fills dark areas (Crosshatch) finds nothing and says so.
        CHECK(app.workspace().hasPath || !app.processingStatus().ok());
        if (app.workspace().hasPath) CHECK(previewIsThePath(sim));
    }
    CHECK(app.workspace().hasPath);                                      // its lines again
    CHECK(previewIsThePath(sim));
    checkGeometry(sim, "style");
    removeHostTree(sim.options().dataDir);
}

// Power on, Home, draw (SOT-POS-003, REQ-CHAT-20261205-022): a clean stop is kept across a
// restart, and the Draw screen's start point offers Home instead of setting it again.
TEST(sim_kiosk_home_after_a_restart_makes_the_machine_ready_to_draw) {
    const SimOptions o = kioskOptions("kiosk_home");   // one storage for both power-ons
    {
        Simulator sim(o);
        REQUIRE_OK(sim.start());
        Application& app = sim.app();
        sim.step(100);
        sim.click(kKRight.x, kKRight.y);                                 // Next: Style
        settle(sim);
        sim.click(kKRight.x, kKRight.y);                                 // Next: Draw
        REQUIRE(sim.ui().current() == Screen::KioskDraw);
        sim.click(kKStartPoint.x, kKStartPoint.y);                       // 1: set the start point by hand
        REQUIRE(sim.ui().current() == Screen::KioskStart);
        sim.click(kKRight.x, kKRight.y);                                 // Start here
        REQUIRE(app.position().valid());
        CHECK(app.position().originSource() == OriginSource::Set);
        REQUIRE_OK(app.jog(60, 40, 100, kTouchController));              // away from it, as after a drawing
        for (int i = 0; i < 100 && app.motion().moving(); i++) sim.step(200);
        sim.step(1500);                                                  // at rest: saved
        REQUIRE(app.savedPosition().state == SavedMotion::Idle);
    }   // switched off
    Simulator sim(o);
    REQUIRE_OK(sim.start());
    sim.step(200);
    Application& app = sim.app();
    CHECK(sim.ui().current() == Screen::KioskPicture);
    REQUIRE(app.position().valid());
    CHECK(app.position().originSource() == OriginSource::Restored);
    CHECK(!app.atOrigin());
    CHECK_EQ(app.simDriver().stepCount(), 0ull);                         // nothing moved by itself
    sim.click(kKRight.x, kKRight.y);                                     // Style
    settle(sim);
    sim.click(kKRight.x, kKRight.y);                                     // Draw
    REQUIRE(sim.ui().current() == Screen::KioskDraw);
    CHECK(screenHas(sim, "Home"));
    CHECK(screenHas(sim, "Kept from the last stop"));
    checkGeometry(sim, "draw, restored start point");
    sim.click(kKStartPoint.x, kKStartPoint.y);                           // 1: Home
    CHECK(sim.ui().current() == Screen::KioskDraw);                      // no detour through the start-point screen
    for (int i = 0; i < 100 && app.motion().moving(); i++) sim.step(200);
    sim.step(300);
    CHECK(app.atOrigin());
    CHECK(app.position().originSource() == OriginSource::Restored);      // the kept start point, not a new one
    sim.click(kKErase.x, kKErase.y);                                     // 2: erased
    CHECK(sim.ui().kioskErased());
    sim.click(kKRight.x, kKRight.y);                                     // Start drawing
    CHECK(app.jobState() == JobState::Running);
    CHECK(sim.ui().current() == Screen::KioskDrawing);
    removeHostTree(o.dataDir);
}

// ---- the touchscreen's own memory: LVGL's pool (SOT-UI-017, ADR-000224, REQ-CRASH-20261206-002) ----
// These four cases also run in the device-pool build (-DSOT_DEVICE_POOL=ON:
// 32-bit, LV_MEM_SIZE as on the device), where the pool is the board's and the
// figures printed are the ones the board's `lvmem` gives (docs/BUILD_AND_TEST.md).
namespace {
SimOptions poolOptions(const std::string& name, bool fullMode = true) {
    SimOptions o = headless(name);
    o.fullMode = fullMode;
    o.workbench = false;   // the pool holds the touchscreen alone, as on the device
    return o;
}
struct PoolFigures {
    size_t total, used, free, biggest, maxUsed;
};
PoolFigures poolNow() {
    lv_mem_monitor_t m;
    lv_mem_monitor(&m);
    return {m.total_size, m.total_size - m.free_size, m.free_size, m.free_biggest_size, m.max_used};
}
int widgetsBelow(lv_obj_t* o) {
    int n = 1;
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) n += widgetsBelow(lv_obj_get_child(o, static_cast<int32_t>(i)));
    return n;
}
lv_obj_t* topLayer(Simulator& sim) { return lv_display_get_layer_top(lv_obj_get_display(sim.ui().rootObject())); }
// The screen's widgets and those of a dialog or notice over it.
int widgetsShown(Simulator& sim) { return widgetsBelow(sim.ui().rootObject()) + widgetsBelow(topLayer(sim)) - 1; }
std::vector<std::string> labelTexts(lv_obj_t* below) {
    std::vector<lv_obj_t*> labels;
    collect(below, &lv_label_class, labels);
    std::vector<std::string> out;
    for (lv_obj_t* l : labels) out.push_back(lv_label_get_text(l));
    return out;
}
bool has(const std::vector<std::string>& texts, const std::string& part) {
    for (const auto& t : texts)
        if (t.find(part) != std::string::npos) return true;
    return false;
}
// A saved job named `name` (three points: the list shows "2 moves").
std::string storeNamedJob(Application& app, const std::string& name) {
    DrawingJob j;
    j.header.id = app.library().newJobId();
    j.header.name = name;
    j.header.created = 1700000000 + static_cast<int64_t>(app.library().jobs().size());
    j.header.width = 100;
    j.header.height = 100;
    j.path = {{0, 0}, {10, 0}, {10, 10}};
    return app.library().saveJob(j).ok() ? j.header.id : std::string();
}
std::string numbered(const char* what, int i) {
    char buf[48];
    snprintf(buf, sizeof(buf), "%s %02d", what, i);
    return buf;
}
// The names of the jobs the Jobs screen lists, top to bottom: a row is a
// button with three labels (name, moves and time, style), the name first.
std::vector<std::string> jobRows(Simulator& sim) {
    std::vector<lv_obj_t*> buttons;
    collect(sim.ui().rootObject(), &lv_button_class, buttons);
    std::vector<std::string> out;
    for (lv_obj_t* b : buttons)
        if (lv_obj_get_child_count(b) == 3) out.push_back(lv_label_get_text(lv_obj_get_child(b, 0)));
    return out;
}
// Touch targets of the full interface's paged lists and menus (screen coordinates).
const Tap kJobsPrev{26, 221}, kJobsNext{116, 221};
const Tap kJobRow[3] = {{160, 106}, {160, 145}, {160, 184}};
const Tap kMenuRow[4] = {{156, 58}, {156, 98}, {156, 138}, {156, 178}};
const Tap kMenuPrev{115, 215}, kMenuNext{205, 215};
const Tap kConvertProfile{247, 56}, kDetailMore{265, 216}, kParamsSave{186, 221};
// The choices a menu shows now: its buttons' texts without the close button and the page arrows.
std::vector<std::string> menuChoices(Simulator& sim) {
    std::vector<lv_obj_t*> buttons;
    collect(topLayer(sim), &lv_button_class, buttons);
    std::vector<std::string> out;
    for (lv_obj_t* b : buttons) {
        lv_obj_t* l = lv_obj_get_child(b, 0);
        const std::string t = l ? lv_label_get_text(l) : "";
        if (t != LV_SYMBOL_CLOSE && t != LV_SYMBOL_LEFT && t != LV_SYMBOL_RIGHT) out.push_back(t);
    }
    return out;
}
// Takes the pool away until `leave` bytes are free, in one piece, and nothing
// else that is worth a widget. The blocks taken are returned; freeing them
// gives the pool back.
std::vector<void*> takePool(size_t leave) {
    std::vector<void*> taken;
    void* keep = lv_malloc(leave);                    // the piece that stays free
    if (!keep) return taken;
    for (int guard = 0; guard < 100000; guard++) {
        size_t want = poolNow().biggest;
        void* p = nullptr;
        while (want >= 8 && !(p = lv_malloc(want))) want -= std::max<size_t>(want / 16, 4);   // a block's size class may be below its size
        if (!p) break;
        taken.push_back(p);
    }
    lv_free(keep);
    return taken;
}
void givePool(std::vector<void*>& taken) {
    for (void* p : taken) lv_free(p);
    taken.clear();
}
// Makes the pool short for every screen: `above` bytes more than the floor
// are free while the short-pool notice is shown. (A screen is built after
// the one before it was deleted, so the pool is taken in two steps: first
// with a small screen shown, until the large one `big` no longer fits and
// gives the notice, then the rest with the notice shown.)
bool makePoolShort(Simulator& sim, Screen big, size_t above, std::vector<void*>& taken) {
    taken = takePool(kUiPoolFloor + above);
    sim.ui().goNow(big);
    if (!sim.ui().poolShort()) return false;
    const std::vector<void*> more = takePool(kUiPoolFloor + above);
    taken.insert(taken.end(), more.begin(), more.end());
    return true;
}
const char* kPoolNotice = "Not enough display memory";
}  // namespace

// The crash of REQ-CRASH-20261206-002: the Jobs screen made a row (a button
// and three labels, about 1,180 bytes of the device's pool) for every saved
// job, and with 19 jobs LVGL had nothing left to draw the screen with. Now
// three jobs to a page: with the store full (64) the screen has the widgets
// and the pool use it has with four jobs, every job is on exactly one page,
// a row's menu acts on that row's job, and a page that no longer exists
// gives way to the last one.
TEST(sim_pool_jobs_list_is_paged_and_does_not_grow_with_the_number_of_jobs) {
    Simulator sim(poolOptions("pool_jobs"));
    REQUIRE_OK(sim.start());
    Application& app = sim.app();
    Ui& ui = sim.ui();
    std::vector<std::string> ids;
    for (int i = 0; i < kJobsPerPage + 1; i++) ids.push_back(storeNamedJob(app, numbered("Saved job", i)));
    ui.goNow(Screen::Jobs);
    sim.step(200);
    CHECK_EQ(jobRows(sim).size(), static_cast<size_t>(kJobsPerPage));          // a full page and the page control
    CHECK(screenHas(sim, "1 / 2"));
    const int widgetsFew = widgetsShown(sim);
    const size_t usedFew = poolNow().used;
    while (app.library().jobs().size() < kMaxJobs) {
        ids.push_back(storeNamedJob(app, numbered("Saved job", static_cast<int>(ids.size()))));
        REQUIRE(!ids.back().empty());
    }
    ui.goNow(Screen::Jobs);
    sim.step(200);
    CHECK(!ui.poolShort());
    const int pages = (static_cast<int>(kMaxJobs) + kJobsPerPage - 1) / kJobsPerPage;
    CHECK_EQ(jobRows(sim).size(), static_cast<size_t>(kJobsPerPage));
    CHECK(screenHas(sim, "1 / " + std::to_string(pages)));
    CHECK_EQ(widgetsShown(sim), widgetsFew);                                   // 64 jobs: not one widget more than with 4
    const PoolFigures full = poolNow();
    printf("    jobs screen: %d widgets, pool used %zu with 4 jobs, %zu with %zu jobs (free %zu, in one piece %zu)\n", widgetsFew, usedFew, full.used,
           static_cast<size_t>(kMaxJobs), full.free, full.biggest);
    CHECK(full.used <= usedFew + 64);                                          // a digit more in "1 / 22" and in the count
    // Every job is on exactly one page, in the store's order.
    std::vector<std::string> seen;
    for (int p = 0; p < pages; p++) {
        CHECK(screenHas(sim, std::to_string(p + 1) + " / " + std::to_string(pages)));
        const std::vector<std::string> rows = jobRows(sim);
        CHECK_EQ(rows.size(), static_cast<size_t>(p < pages - 1 ? kJobsPerPage : static_cast<int>(kMaxJobs) - kJobsPerPage * (pages - 1)));
        seen.insert(seen.end(), rows.begin(), rows.end());
        CHECK(widgetsShown(sim) <= widgetsFew);
        sim.click(kJobsNext.x, kJobsNext.y);                                   // on the last page: disabled, nothing happens
        sim.step(100);
    }
    CHECK_EQ(ui.jobsPage(), pages - 1);
    REQUIRE(seen.size() == kMaxJobs);
    for (size_t i = 0; i < seen.size(); i++) CHECK_EQ(seen[i], app.library().jobs()[i].name);
    // Back to the second page; its second row's menu loads that row's job.
    for (int p = pages - 1; p > 1; p--) {
        sim.click(kJobsPrev.x, kJobsPrev.y);
        sim.step(100);
    }
    CHECK_EQ(ui.jobsPage(), 1);
    const std::string wantId = app.library().jobs()[static_cast<size_t>(kJobsPerPage + 1)].id;
    const std::string wantName = app.library().jobs()[static_cast<size_t>(kJobsPerPage + 1)].name;
    CHECK_EQ(jobRows(sim)[1], wantName);
    sim.click(kJobRow[1].x, kJobRow[1].y);
    sim.step(100);
    REQUIRE(ui.modalOpen());
    CHECK(has(labelTexts(topLayer(sim)), wantName));                           // the menu's title is the job
    CHECK_EQ(menuChoices(sim).size(), static_cast<size_t>(2));                 // Load, Delete: no page control
    sim.click(kMenuRow[0].x, kMenuRow[0].y);                                   // Load
    sim.step(200);
    CHECK(!ui.modalOpen());
    CHECK(ui.current() == Screen::Prepare);
    REQUIRE(app.hasCurrentJob());
    CHECK_EQ(app.currentJob().id, wantId);
    // Delete the only job of the last page: asked first, then gone, and the last page is now the one before.
    ui.goNow(Screen::Jobs);
    sim.step(100);
    for (int p = ui.jobsPage(); p < pages - 1; p++) {
        sim.click(kJobsNext.x, kJobsNext.y);
        sim.step(100);
    }
    REQUIRE(jobRows(sim).size() == 1);
    const std::string lastId = app.library().jobs().back().id;
    sim.click(kJobRow[0].x, kJobRow[0].y);
    sim.step(100);
    REQUIRE(ui.modalOpen());
    sim.click(kMenuRow[1].x, kMenuRow[1].y);                                   // Delete
    sim.step(100);
    REQUIRE(ui.modalOpen());                                                   // the question, not the menu
    CHECK(has(labelTexts(topLayer(sim)), "Delete job?"));
    CHECK(app.library().findJob(lastId) != nullptr);                           // nothing is deleted before the answer
    sim.click(kConfirmOk.x, kConfirmOk.y);
    sim.step(200);
    CHECK(!ui.modalOpen());
    CHECK(app.library().findJob(lastId) == nullptr);
    CHECK_EQ(app.library().jobs().size(), static_cast<size_t>(kMaxJobs - 1));
    CHECK_EQ(ui.jobsPage(), pages - 2);
    CHECK_EQ(jobRows(sim).size(), static_cast<size_t>(kJobsPerPage));
    CHECK(screenHas(sim, std::to_string(pages - 1) + " / " + std::to_string(pages - 1)));
    removeHostTree(sim.options().dataDir);
}

// A menu made a button for every choice: the conversion profile menu (10
// built-in profiles and up to 24 of the user's, about 610 bytes of the
// device's pool each) ran the pool out over the Convert screen at about 22
// choices. Now four choices to a page. Every choice is on exactly one page,
// a tap picks the choice it shows, and a choice that opens a dialog (rename,
// delete) gets its dialog: the menu is gone before the choice is carried out.
TEST(sim_pool_menus_are_paged_and_pick_the_right_entry_on_every_page) {
    Simulator sim(poolOptions("pool_menus"));
    REQUIRE_OK(sim.start());
    Application& app = sim.app();
    Ui& ui = sim.ui();
    REQUIRE(!app.library().artworks().empty());
    REQUIRE_OK(app.selectArtwork(app.library().artworks().front().id));
    for (int i = 0; i < 24; i++) {                                             // the user's profiles, to the store's limit
        ConversionSettings p = app.workspace().settings;
        p.name = numbered("My own profile number", i);
        REQUIRE_OK(app.settingsStore().saveProfile(p));
    }
    std::vector<std::string> names;
    for (const auto& p : app.settingsStore().allProfiles()) names.push_back(p.name);
    REQUIRE(names.size() > 30);
    const int pages = (static_cast<int>(names.size()) + kMenuPerPage - 1) / kMenuPerPage;
    ui.goNow(Screen::Convert);
    sim.step(200);
    const PoolFigures screen = poolNow();
    const int screenWidgets = widgetsShown(sim);
    sim.click(kConvertProfile.x, kConvertProfile.y);
    sim.step(100);
    REQUIRE(ui.modalOpen());
    CHECK(!ui.poolShort());
    const int menuWidgets = widgetsShown(sim) - screenWidgets;
    const size_t menuUsed = poolNow().used - screen.used;
    printf("    profile menu of %zu choices over the Convert screen: %d widgets, %zu bytes of the pool (free in one piece %zu)\n", names.size(), menuWidgets,
           menuUsed, poolNow().biggest);
    // backdrop, box, title, close (2), four choices (8), page control (5)
    CHECK_EQ(menuWidgets, 5 + 2 * kMenuPerPage + 5);
    std::vector<std::string> seen;
    for (int p = 0; p < pages; p++) {
        CHECK(has(labelTexts(topLayer(sim)), std::to_string(p + 1) + " / " + std::to_string(pages)));
        const std::vector<std::string> shown = menuChoices(sim);
        CHECK(shown.size() <= static_cast<size_t>(kMenuPerPage));
        seen.insert(seen.end(), shown.begin(), shown.end());
        CHECK(widgetsShown(sim) - screenWidgets <= menuWidgets);
        CHECK(poolNow().used - screen.used <= menuUsed + 64);                  // no page costs more than the first
        if (p < pages - 1) {
            sim.click(kMenuNext.x, kMenuNext.y);
            sim.step(100);
            REQUIRE(ui.modalOpen());
        }
    }
    REQUIRE(seen.size() == names.size());
    for (size_t i = 0; i < names.size(); i++) CHECK_EQ(seen[i], names[i]);
    // The last page's last choice, then (menu opened again, at its first page) the third page's second.
    const size_t lastRow = (names.size() - 1) % kMenuPerPage;
    sim.click(kMenuRow[lastRow].x, kMenuRow[lastRow].y);
    sim.step(200);
    CHECK(!ui.modalOpen());
    CHECK_EQ(app.workspace().settings.name, names.back());
    sim.click(kConvertProfile.x, kConvertProfile.y);
    sim.step(100);
    REQUIRE(ui.modalOpen());
    CHECK_EQ(menuChoices(sim)[0], names[0]);
    for (int p = 0; p < 2; p++) {
        sim.click(kMenuNext.x, kMenuNext.y);
        sim.step(100);
    }
    sim.click(kMenuPrev.x, kMenuPrev.y);                                       // and one back: the second page
    sim.step(100);
    CHECK_EQ(menuChoices(sim)[0], names[static_cast<size_t>(kMenuPerPage)]);
    sim.click(kMenuNext.x, kMenuNext.y);
    sim.step(100);
    sim.click(kMenuRow[1].x, kMenuRow[1].y);
    sim.step(200);
    CHECK(!ui.modalOpen());
    CHECK_EQ(app.workspace().settings.name, names[static_cast<size_t>(2 * kMenuPerPage + 1)]);
    // The handlers made for a dialog go with it: turning pages does not pile them up on the heap.
    // (Counted through the pool: the screen below is as it was.)
    CHECK(poolNow().used <= screen.used + 64);
    // A choice that opens a dialog. The artwork's menu: Rename, Duplicate,
    // Reprocess, Save as New Version | Delete (and Load Saved Job with a job).
    ui.goNow(Screen::Main);
    sim.step(100);
    sim.click(kMainArtwork.x, kMainArtwork.y);
    sim.step(100);
    sim.click(kBrowserFirst.x, kBrowserFirst.y);
    sim.step(100);
    REQUIRE(ui.current() == Screen::Detail);
    const size_t artworks = app.library().artworks().size();
    sim.click(kDetailMore.x, kDetailMore.y);
    sim.step(100);
    REQUIRE(ui.modalOpen());
    CHECK_EQ(menuChoices(sim).size(), static_cast<size_t>(kMenuPerPage));
    CHECK_EQ(menuChoices(sim)[0], std::string("Rename"));
    sim.click(kMenuRow[0].x, kMenuRow[0].y);                                   // Rename: the keyboard
    sim.step(100);
    REQUIRE(ui.modalOpen());
    std::vector<lv_obj_t*> keyboards;
    collect(topLayer(sim), &lv_keyboard_class, keyboards);
    CHECK_EQ(keyboards.size(), static_cast<size_t>(1));
    CHECK(has(labelTexts(topLayer(sim)), "Rename artwork"));
    lv_obj_send_event(keyboards[0], LV_EVENT_CANCEL, nullptr);                 // the keyboard's close key
    sim.step(100);
    CHECK(!ui.modalOpen());
    sim.click(kDetailMore.x, kDetailMore.y);
    sim.step(100);
    sim.click(kMenuNext.x, kMenuNext.y);
    sim.step(100);
    REQUIRE(ui.modalOpen());
    CHECK_EQ(menuChoices(sim)[0], std::string("Delete"));
    sim.click(kMenuRow[0].x, kMenuRow[0].y);
    sim.step(100);
    REQUIRE(ui.modalOpen());
    CHECK(has(labelTexts(topLayer(sim)), "Delete artwork?"));
    CHECK_EQ(app.library().artworks().size(), artworks);
    sim.click(kConfirmOk.x, kConfirmOk.y);
    sim.step(200);
    CHECK(!ui.modalOpen());
    CHECK_EQ(app.library().artworks().size(), artworks - 1);
    removeHostTree(sim.options().dataDir);
}

// With every store at its limit (64 artworks, 64 jobs, 24 user profiles, a
// gallery on the card, names of the longest length) every screen, every page
// of its lists and every menu, dialog and keyboard over it is built and
// drawn: none shows the short-pool notice, none has more than 64 widgets. In
// the device-pool build each also leaves the floor free in one piece once it
// is built, and the pool's high-water mark over the whole walk stays 2 KB
// below its size; the figures printed there are the board's.
TEST(sim_pool_every_screen_with_full_stores_keeps_the_floor_free) {
    SimOptions o = headless("pool_full", 0);                                   // with Wi-Fi: the phone screen and its code
    o.workbench = false;
    o.cardDir = scratchDir("pool-full-card");
    {
        PosixFileSystem card(o.cardDir);
        writeTestGallery(card);
    }
    Simulator sim(o);
    REQUIRE_OK(sim.start());
    Application& app = sim.app();
    Ui& ui = sim.ui();
    const std::string png = encodePng(photoImage(160, 120));
    for (int i = 0; app.library().artworks().size() < kMaxArtworks && i < 200; i++) {
        ArtworkMeta meta;
        REQUIRE_OK(app.importArtwork(reinterpret_cast<const uint8_t*>(png.data()), png.size(), numbered("A picture with a name of forty letters", i), meta));
    }
    REQUIRE(app.library().artworks().size() == kMaxArtworks);
    while (app.library().jobs().size() < kMaxJobs - 1)
        REQUIRE(!storeNamedJob(app, numbered("Saved job with a name of forty letter", static_cast<int>(app.library().jobs().size()))).empty());
    REQUIRE_OK(app.selectArtwork(app.library().artworks().front().id));
    for (int i = 0; i < 24; i++) {
        ConversionSettings p = app.workspace().settings;
        p.name = numbered("A profile with a name of forty letter", i);
        REQUIRE_OK(app.settingsStore().saveProfile(p));
    }
    REQUIRE_OK(app.startProcessing(true));                                     // a preview and a path: the Convert and Prepare screens at their fullest
    settle(sim);
    REQUIRE_OK(app.saveJob("The job that is drawn, forty letters long"));        // the 64th job, and the current one
    REQUIRE(app.library().jobs().size() == kMaxJobs);
    for (int i = 0; i < 12; i++) app.log().log(LogLevel::Warn, "test", std::string(150, 'm'));   // the log page's nine longest entries

    struct Row {
        std::string what;
        int widgets;
        PoolFigures built;
    };
    std::vector<Row> rows;
    size_t lowestTotal = SIZE_MAX;
    auto measure = [&](const std::string& what) {
        CHECK(!ui.poolShort());
        if (ui.poolShort()) printf("    %s: the pool was too short\n", what.c_str());
        const Row r{what, widgetsShown(sim), poolNow()};
        sim.step(200);                                                         // drawn
        lowestTotal = std::min(lowestTotal, r.built.total);
        if (r.widgets > 64) sot_test::fail(__FILE__, __LINE__, what + ": " + std::to_string(r.widgets) + " widgets");
#if defined(SOT_LVGL_DEVICE_POOL)
        if (r.built.biggest < kUiPoolFloor) sot_test::fail(__FILE__, __LINE__, what + ": " + std::to_string(r.built.biggest) + " bytes free in one piece");
#endif
        rows.push_back(r);
    };
    auto closeDialog = [&] {
        ui.goNow(ui.current());                                                // a rebuild deletes the dialog
        sim.step(50);
    };
    for (int s = 0; s < static_cast<int>(Screen::Count); s++) {
        const Screen screen = static_cast<Screen>(s);
        if (screen == Screen::Detail) continue;                                // below, with its picture
        ui.setListPage(0);
        ui.goNow(screen);
        measure(screenName(screen));
        if (screen == Screen::Params || screen == Screen::Diagnostics)
            for (int p = 1; p < ui.listPageCount(); p++) {
                ui.setListPage(p);
                ui.goNow(screen);
                measure(std::string(screenName(screen)) + " page " + std::to_string(p + 1));
            }
    }
    for (int c = 0; c < 8; c++) {
        ui.setSettingsCategory(c);
        ui.goNow(Screen::SettingsPage);
        const int pages = ui.listPageCount();
        for (int p = 0; p < pages; p++) {
            ui.setListPage(p);
            ui.goNow(Screen::SettingsPage);
            measure("settings " + std::to_string(c) + " page " + std::to_string(p + 1));
        }
    }
    for (int w = 0; w < 8; w++) {
        ui.setWizardStep(w);
        ui.goNow(Screen::Wizard);
        measure("wizard step " + std::to_string(w + 1));
    }
    ui.setWizardStep(0);
    // Dialogs over the fullest screens they are opened from.
    ui.goNow(Screen::Convert);
    sim.step(100);
    sim.click(kConvertProfile.x, kConvertProfile.y);
    sim.step(50);
    CHECK(ui.modalOpen());
    measure("convert + profile menu");
    closeDialog();
    ui.setListPage(0);
    ui.goNow(Screen::Params);
    sim.step(100);
    sim.click(kParamsSave.x, kParamsSave.y);
    sim.step(50);
    CHECK(ui.modalOpen());
    measure("params + keyboard");
    closeDialog();
    ui.goNow(Screen::Jobs);
    sim.step(100);
    sim.click(kJobRow[0].x, kJobRow[0].y);
    sim.step(50);
    CHECK(ui.modalOpen());
    measure("jobs + job menu");
    sim.click(kMenuRow[1].x, kMenuRow[1].y);
    sim.step(50);
    CHECK(ui.modalOpen());
    measure("jobs + delete question");
    closeDialog();
    ui.goNow(Screen::Main);
    sim.step(50);
    sim.click(kMainArtwork.x, kMainArtwork.y);
    sim.step(100);
    measure("browser, six of 64");
    sim.click(kBrowserFirst.x, kBrowserFirst.y);
    sim.step(100);
    CHECK(ui.current() == Screen::Detail);
    measure("detail");
    sim.click(kDetailMore.x, kDetailMore.y);
    sim.step(50);
    CHECK(ui.modalOpen());
    measure("detail + artwork menu");
    closeDialog();
    // The simple mode: its picture, the gallery's lists and one picture, the question of the gear.
    ui.goNow(Screen::KioskPicture);
    sim.step(2500);                                                            // the stored picture, once the heap is quiet
    measure("kiosk picture, stored picture");
    sim.hold(kKGear.x, kKGear.y, kUnlockHoldMs + 300);
    sim.step(50);
    CHECK(ui.modalOpen());
    measure("kiosk picture + full mode question");
    closeDialog();
    sim.click(kKGallery.x, kKGallery.y);
    sim.step(100);
    CHECK(ui.current() == Screen::KioskGallery);
    measure("kiosk gallery, subjects");
    sim.click(kKCategory[0].x, kKCategory[0].y);
    sim.step(100);
    measure("kiosk gallery, four pictures");
    sim.click(kKTile[0].x, kKTile[0].y);
    sim.step(100);
    measure("kiosk gallery, one picture");
    // A drawing that runs: both drawing screens and their stop questions.
    ui.goNow(Screen::Main);
    sim.step(100);
    REQUIRE_OK(app.setOrigin(kTouchController));
    REQUIRE_OK(app.startDrawing(kTouchController));
    ui.goNow(Screen::Drawing);
    measure("drawing, running");
    sim.click(kDrawingStop.x, kDrawingStop.y);
    sim.step(50);
    CHECK(ui.modalOpen());
    measure("drawing + stop question");
    closeDialog();
    ui.goNow(Screen::KioskDrawing);
    measure("kiosk drawing, running");
    sim.click(kKRight.x, kKRight.y);                                           // Stop
    sim.step(50);
    CHECK(ui.modalOpen());
    measure("kiosk drawing + stop question");
    closeDialog();
    CHECK(app.jobState() == JobState::Running);
    REQUIRE_OK(app.stopDrawing());
    ui.goNow(Screen::Main);
    sim.step(100);

    const PoolFigures end = poolNow();
    size_t leastFree = SIZE_MAX;
    std::string fullest;
    for (const Row& r : rows) {
        printf("    %-36s %2d widgets  used %6zu  free %6zu  in one piece %6zu\n", r.what.c_str(), r.widgets, r.built.used, r.built.free, r.built.biggest);
        if (r.built.biggest < leastFree) {
            leastFree = r.built.biggest;
            fullest = r.what;
        }
    }
    printf("    %zu states; fullest: %s (%zu bytes free in one piece); high-water mark %zu of %zu (pointers of %zu bytes, LV_MEM_SIZE %u)\n", rows.size(),
           fullest.c_str(), leastFree, end.maxUsed, lowestTotal, sizeof(void*), static_cast<unsigned>(LV_MEM_SIZE));
    CHECK(rows.size() >= 50);
#if defined(SOT_LVGL_DEVICE_POOL)
    CHECK(leastFree >= kUiPoolFloor);
    CHECK(end.maxUsed + 2048 <= lowestTotal);                                  // drawing included, the pool never came within 2 KB of full
#endif
    removeHostTree(o.dataDir);
    removeHostTree(o.cardDir);
}

// The guard: a pool that is short for any reason gives a notice with a way
// back, not a restart. The pool is taken away with blocks of the test's own.
TEST(sim_pool_short_gives_a_notice_instead_of_a_restart) {
    std::vector<void*> taken;
    std::vector<lv_obj_t*> buttons;
    lv_area_t a;
    {
    Simulator sim(poolOptions("pool_short"));
    REQUIRE_OK(sim.start());
    Application& app = sim.app();
    Ui& ui = sim.ui();
    for (int i = 0; i < 2; i++) REQUIRE(!storeNamedJob(app, numbered("Saved job", i)).empty());
    ui.goNow(Screen::Main);
    sim.step(100);
    CHECK(!ui.poolShort());
    CHECK(!screenHas(sim, kPoolNotice));
    const uint32_t warnings = app.log().warningCount();
    // A little more than the floor is free: no screen fits, every one gives the notice and is drawn.
    ui.goNow(Screen::Import);                                                  // a small screen
    REQUIRE(makePoolShort(sim, Screen::Params, 300, taken));
    sim.step(60);
    const PoolFigures shortPool = poolNow();
    printf("    pool made short: %zu bytes free, %zu in one piece, with the notice shown (%d widgets)\n", shortPool.free, shortPool.biggest, widgetsShown(sim));
    for (int s = 0; s < static_cast<int>(Screen::Count); s++) {
        ui.goNow(static_cast<Screen>(s));
        if (!ui.poolShort()) sot_test::fail(__FILE__, __LINE__, std::string("no notice on ") + screenName(static_cast<Screen>(s)));
        CHECK(ui.current() == static_cast<Screen>(s));
        sim.step(60);
    }
    CHECK(screenHas(sim, kPoolNotice));
    CHECK(app.log().warningCount() > warnings);                                // the lack is logged
    CHECK(widgetsShown(sim) <= 6);
    // The notice's button goes back; with the pool still short the screen it goes back to gives the notice too.
    ui.goNow(Screen::Main);
    ui.goNow(Screen::Jobs);
    sim.step(60);
    REQUIRE(ui.poolShort());
    collect(ui.rootObject(), &lv_button_class, buttons);
    REQUIRE(buttons.size() == 1);
    lv_obj_get_coords(buttons[0], &a);
    sim.click((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2);
    sim.step(100);
    CHECK(ui.current() == Screen::Main);
    CHECK(ui.poolShort());
    // The pool is back: the screen is.
    givePool(taken);
    ui.goNow(Screen::Jobs);
    sim.step(100);
    CHECK(!ui.poolShort());
    CHECK(!screenHas(sim, kPoolNotice));
    CHECK_EQ(jobRows(sim).size(), static_cast<size_t>(2));
    // A dialog that does not fit is not opened, and says so; the screen stays.
    taken = takePool(kUiPoolFloor + 300);
    sim.click(kJobRow[0].x, kJobRow[0].y);
    sim.step(100);
    CHECK(!ui.modalOpen());
    CHECK(!ui.poolShort());
    CHECK(has(labelTexts(topLayer(sim)), kPoolNotice));
    CHECK_EQ(jobRows(sim).size(), static_cast<size_t>(2));
    givePool(taken);
    sim.step(6000);                                                            // the message has gone
    sim.click(kJobRow[0].x, kJobRow[0].y);
    sim.step(100);
    CHECK(ui.modalOpen());
    CHECK_EQ(menuChoices(sim).size(), static_cast<size_t>(2));
    removeHostTree(sim.options().dataDir);
    }

    // The simple mode's notice has a target of the simple mode's size.
    Simulator kiosk(poolOptions("pool_short_kiosk", false));
    REQUIRE_OK(kiosk.start());
    kiosk.step(100);
    REQUIRE(kiosk.ui().current() == Screen::KioskPicture);
    REQUIRE(makePoolShort(kiosk, Screen::KioskStart, 300, taken));
    kiosk.ui().goNow(Screen::KioskStyle);
    kiosk.step(100);
    CHECK(kiosk.ui().poolShort());
    CHECK(screenHas(kiosk, kPoolNotice));
    checkGeometry(kiosk, "pool-short notice");
    givePool(taken);
    buttons.clear();
    collect(kiosk.ui().rootObject(), &lv_button_class, buttons);
    REQUIRE(buttons.size() == 1);
    lv_obj_get_coords(buttons[0], &a);
    kiosk.click((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2);
    kiosk.step(200);
    CHECK(kiosk.ui().current() == Screen::KioskPicture);                       // back to the simple mode's first screen
    CHECK(!kiosk.ui().poolShort());
    removeHostTree(kiosk.options().dataDir);
}

// The guard only sees the widgets that are made through it. A bare LVGL
// create call in the interface's sources would make a widget the floor does
// not count: there are seven, all in ui.cpp, and they are the ones that must
// not be checked (the root screen, made once at the start; the message over
// the screen, two; the short-pool notice, four).
TEST(sim_pool_every_widget_is_made_through_the_guard) {
    const char* files[] = {"ui.cpp", "ui_work.cpp", "ui_settings.cpp", "ui_kiosk.cpp", "ui_touchcal.cpp"};
    for (const char* file : files) {
        std::string text;
        REQUIRE(readHostFile(std::string(SOT_SOURCE_DIR) + "/ui/cyd/" + file, text));
        int bare = 0, guarded = 0;
        size_t lineStart = 0;
        while (lineStart < text.size()) {
            size_t lineEnd = text.find('\n', lineStart);
            if (lineEnd == std::string::npos) lineEnd = text.size();
            const std::string line = text.substr(lineStart, lineEnd - lineStart);
            lineStart = lineEnd + 1;
            const size_t create = line.find("_create(");
            if (create == std::string::npos || line.find("lv_") == std::string::npos) continue;
            const size_t comment = line.find("//");
            if (comment != std::string::npos && comment < create) continue;
            bare++;
        }
        for (size_t at = text.find("uiNew("); at != std::string::npos; at = text.find("uiNew(", at + 1)) guarded++;
        const int allowed = std::string(file) == "ui.cpp" ? 7 : 0;
        if (bare != allowed)
            sot_test::fail(__FILE__, __LINE__, std::string(file) + ": " + std::to_string(bare) + " bare lv_..._create calls, " + std::to_string(allowed) +
                                                   " expected (make widgets with uiNew or the helpers of Ui)");
        CHECK(guarded > 0);
    }
}

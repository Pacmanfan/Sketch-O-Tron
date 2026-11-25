// Simulator tests: the touchscreen UI driven by simulated touches, the
// virtual Etch A Sketch, and the HTTP/WebSocket server over real sockets.
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstring>

#include "fixtures.h"
#include "platform/posix_fs.h"
#include "sim/simulator.h"
#include "sim/tools.h"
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
    return o;
}

// Touch targets of the 320x240 layout (screen coordinates).
struct Tap { int x, y; };
const Tap kMainArtwork{35, 150}, kMainManual{159, 150}, kMainSettings{283, 150}, kMainStart{160, 203};
const Tap kBrowserFirst{55, 102}, kDetailPrepare{240, 174}, kBack{20, 13};
const Tap kPrepareSave{250, 189}, kPreparePosition{49, 222}, kPrepareReady{250, 222};
const Tap kManualRight{134, 109}, kManualDown{82, 163}, kManualSetOrigin{56, 217}, kManualPrepare{264, 217};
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
    sim.click(kManualRight.x, kManualRight.y);
    sim.step(1500);
    sim.click(kManualDown.x, kManualDown.y);
    sim.step(1500);
    const MachineProfile& m = app.settings().machine;
    CHECK_EQ(app.position().physicalX(), static_cast<int32_t>(10 * m.stepsPerUnitX));   // medium step = 10 units
    CHECK_EQ(app.position().physicalY(), static_cast<int32_t>(10 * m.stepsPerUnitY));
    CHECK(!app.position().valid());
    sim.click(kManualSetOrigin.x, kManualSetOrigin.y);
    CHECK(app.position().valid());
    CHECK_EQ(app.position().physicalX(), static_cast<int32_t>(10 * m.stepsPerUnitX));   // counters untouched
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

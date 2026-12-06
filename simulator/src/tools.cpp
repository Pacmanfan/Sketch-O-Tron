#include "sim/tools.h"

#include <arpa/inet.h>
#include <dirent.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>

#include "application/pipeline.h"
#include "common/util.h"
#include "configuration/settings.h"
#include "image/decode.h"
#include "image/looks.h"
#include "hal/mcp23017_model.h"
#include "jobs/job.h"
#include "motion/mcp_stepper.h"
#include "motion/motion_engine.h"
#include "sim/simulator.h"

namespace sot {

namespace {
double msSince(const std::chrono::steady_clock::time_point& t0) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}
}  // namespace

Status runPipeline(const GrayImage& source, const ConversionSettings& settings, const ResourceLimits& limits, PipelineResult& out) {
    Settings defaults;
    DesktopClock clock;
    PipelineInput in;
    in.source = &source;
    in.settings = settings;
    in.drawWidth = defaults.machine.drawWidth;
    in.drawHeight = defaults.machine.drawHeight;
    in.limits = limits;
    in.kinematics = defaults.motion.kinematics(qualitySpeedFactor(settings.quality()));
    in.clock = &clock;
    PipelineOutput po;
    auto t0 = std::chrono::steady_clock::now();
    Status st = runConversionPipeline(in, po);
    if (!st.ok()) return st;
    out.converted = std::move(po.converted);
    out.path = std::move(po.path);
    out.stats = po.stats;
    out.estimatedSeconds = po.estimatedSeconds;
    out.drawWidth = in.drawWidth;
    out.drawHeight = in.drawHeight;
    // Sub-millisecond resolution for the report: split the measured total by the stage ratio.
    double total = msSince(t0), parts = po.convertMs + po.pathMs;
    out.convertMs = parts > 0 ? total * po.convertMs / parts : total * 0.5;
    out.pathMs = total - out.convertMs;
    return Status::Ok();
}

bool savePathPng(const std::string& hostPath, const std::vector<IPt>& path, int drawWidth, int drawHeight, int pixelWidth) {
    GrayImage img;
    int h = std::max(1, pixelWidth * drawHeight / std::max(1, drawWidth));
    if (!img.create(pixelWidth, h, 0xC9)) return false;
    renderPath(path, drawWidth, drawHeight, img);
    return savePng(hostPath, img);
}

int toolConvert(const std::string& imagePath, const std::string& profile, const std::vector<std::string>& overrides,
                const std::string& outDir, bool embeddedLimits) {
    std::string file;
    if (!readHostFile(imagePath, file)) {
        fprintf(stderr, "cannot read %s\n", imagePath.c_str());
        return 2;
    }
    const ResourceLimits limits = embeddedLimits ? ResourceLimits::embedded() : ResourceLimits::desktop();
    GrayImage source;
    Status st = decodeImage(reinterpret_cast<const uint8_t*>(file.data()), file.size(), limits, source);
    if (!st.ok()) {
        fprintf(stderr, "image rejected: %s\n", st.message.c_str());
        return 2;
    }
    GrayImage normalized;
    st = fitWithin(source, limits.maxNormalizedDim, normalized);
    ConversionSettings settings;
    if (const ConversionSettings* found = findBuiltinProfile(profile)) {
        settings = *found;
    } else {
        fprintf(stderr, "unknown profile '%s'. Built-in profiles:\n", profile.c_str());
        for (const auto& p : builtinProfiles()) fprintf(stderr, "  %s\n", p.name.c_str());
        return 2;
    }
    Json j = settings.toJson();
    for (const auto& o : overrides) {
        size_t eq = o.find('=');
        if (eq == std::string::npos || !findParam(o.substr(0, eq))) {
            fprintf(stderr, "unknown setting '%s'\n", o.c_str());
            return 2;
        }
        j.set(o.substr(0, eq), atoi(o.c_str() + eq + 1));
    }
    j.set("name", settings.name);
    st = ConversionSettings::fromJson(j, settings);
    if (!st.ok()) {
        fprintf(stderr, "invalid settings: %s\n", st.message.c_str());
        return 2;
    }
    PipelineResult r;
    st = runPipeline(normalized, settings, limits, r);
    if (!st.ok()) {
        fprintf(stderr, "conversion failed: %s\n", st.message.c_str());
        return 1;
    }
    makeHostDirs(outDir);
    savePng(outDir + "/converted.png", r.converted.preview());
    savePathPng(outDir + "/path.png", r.path, r.drawWidth, r.drawHeight);
    DrawingJob job;
    job.header.id = "job-export";
    job.header.name = sanitizeName(settings.name);
    job.header.settings = settings;
    job.header.width = r.drawWidth;
    job.header.height = r.drawHeight;
    job.header.pathLength = r.stats.length;
    job.header.directionChanges = r.stats.directionChanges;
    job.header.estimatedSeconds = r.estimatedSeconds;
    job.header.validated = validateJob(job, nullptr).ok();
    job.path = r.path;
    job.header.validated = validateJob(job, nullptr).ok();
    std::string data = serializeJob(job);
    writeHostFile(outDir + "/job.sotj", data);
    Json stats = Json::object();
    stats.set("profile", settings.name).set("algorithm", algorithmKey(settings.algorithm())).set("style", styleKey(settings.style()));
    stats.set("working_width", r.converted.tone.width()).set("working_height", r.converted.tone.height());
    stats.set("movements", r.stats.movements).set("path_length", r.stats.length).set("connector_length", r.stats.connectorLength);
    stats.set("direction_changes", r.stats.directionChanges).set("estimated_seconds", r.estimatedSeconds);
    stats.set("convert_ms", r.convertMs).set("path_ms", r.pathMs).set("job_bytes", static_cast<unsigned long long>(data.size()));
    writeHostFile(outDir + "/stats.json", stats.dump(true) + "\n");
    printf("%s: %u movements, length %.0f units, est. %s, job %zu bytes -> %s\n", settings.name.c_str(), static_cast<unsigned>(r.stats.movements),
           r.stats.length, formatDuration(r.estimatedSeconds).c_str(), data.size(), outDir.c_str());
    return 0;
}

namespace {
// A browser that opens the simulator's page: it holds the status socket of
// the simulator's own server (a real loopback connection), which is what the
// simulator's network link counts as a phone on the access point
// (LoopbackNetworkLink). Gone when the object is.
struct LoopbackBrowser {
    int fd = -1;
    explicit LoopbackBrowser(Simulator& sim) {
        if (!sim.server()) return;
        fd = socket(AF_INET, SOCK_STREAM, 0);
        sockaddr_in a;
        memset(&a, 0, sizeof(a));
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        a.sin_port = htons(static_cast<uint16_t>(sim.server()->port()));
        const std::string hello = "GET /ws HTTP/1.1\r\nHost: sim\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                                  "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n";
        if (fd < 0 || connect(fd, reinterpret_cast<sockaddr*>(&a), sizeof(a)) != 0 ||
            send(fd, hello.data(), hello.size(), MSG_NOSIGNAL) != static_cast<ssize_t>(hello.size())) {
            close();
            return;
        }
        for (int i = 0; i < 400 && sim.app().networkStatus().clients == 0; i++) sim.step(5);   // the server answers on its next polls
    }
    ~LoopbackBrowser() { close(); }
    void close() {
        if (fd >= 0) ::close(fd);
        fd = -1;
    }
};

// A complete simple-mode session driven by touches only, as a person would:
// Picture, Style (every look), Draw, start point, erase, Start, Drawing,
// Finished, New picture; then an upload from a phone; then full mode by the
// gear. Every screenshot is the simulator's real output at 320 x 240.
int kioskSession(const std::string& outDir, const std::string& dataDir, std::vector<std::string>* names) {
    removeHostTree(dataDir);
    SimOptions opt;
    opt.dataDir = dataDir;
    opt.headless = true;
    opt.manualClock = true;
    opt.httpPort = 0;
    opt.skipWizard = true;
    opt.backgroundProcessing = false;
    Simulator sim(opt);
    if (!sim.start().ok()) return 0;
    Application& app = sim.app();
    Ui& ui = sim.ui();
    int count = 0;
    auto shot = [&](const std::string& name) {
        sim.step(150);
        if (sim.screenshot(outDir + "/" + name + ".png")) {
            count++;
            if (names) names->push_back(name);
        }
    };
    auto settle = [&] {
        for (int i = 0; i < 200 && (app.processing() || ui.current() == Screen::Count); i++) sim.step(50);
        sim.step(200);
    };
    shot("kiosk-1-picture");
    sim.click(286, 108);                        // next picture
    shot("kiosk-1-picture-next");
    sim.click(239, 214);                        // Next: Style
    settle();
    shot("kiosk-2-style");
    // A new picture starts on Lines (kiosk-2-style); tapping the picture shows
    // the two other looks (REQ-CHAT-20261205-017). Their file names are the
    // ones the documents have used: Pattern is 1, Crosshatch 4.
    for (int i = 0; i < 2; i++) {
        sim.click(100, 100);
        settle();
        shot(i == 0 ? "kiosk-look-1" : "kiosk-look-4");
    }
    sim.click(100, 100);                        // back to Lines, then Pattern
    settle();
    sim.click(100, 100);
    settle();
    sim.click(258, 73);                         // a look control
    settle();
    shot("kiosk-2-style-control");
    sim.click(239, 214);                        // Next: Draw
    settle();
    shot("kiosk-3-draw-start-point");
    sim.click(258, 73);                         // 1 Start point
    shot("kiosk-3b-start-point");
    sim.click(159, 105);                        // right
    sim.step(1500);
    sim.click(96, 155);                         // down
    sim.step(1500);
    sim.click(239, 214);                        // Start here
    shot("kiosk-3-draw-erase");
    sim.click(258, 123);                        // 2 Erase screen: done
    shot("kiosk-3-draw-ready");
    sim.click(239, 214);                        // Start drawing
    sim.setSpeed(8);
    sim.step(6000);
    shot("kiosk-4-drawing");
    sim.click(81, 214);                         // Pause
    sim.step(1000);
    shot("kiosk-4-drawing-paused");
    sim.click(81, 214);                         // Resume
    for (int i = 0; i < 4000 && app.drawingActive(); i++) sim.step(500);
    shot("kiosk-5-finished");
    sim.ui().goNow(Screen::KioskStart);         // the start point with the stylus elsewhere: Go to start
    settle();
    shot("kiosk-3c-go-to-start");
    sim.ui().goNow(Screen::KioskDrawing);       // back to Finished
    settle();
    sim.click(81, 213);                         // New picture
    shot("kiosk-1-picture-again");
    // Upload from a phone: the browser's POST /artworks ends in Application::importArtwork.
    sim.click(120, 213);                        // From phone
    shot("kiosk-6-phone-waiting");              // nobody on the access point yet: the code that joins it
    {
        LoopbackBrowser phone(sim);             // a phone has joined: the code of the address
        shot("kiosk-6-phone-joined");
    }
    for (int i = 0; i < 400 && app.networkStatus().clients > 0; i++) sim.step(5);   // and has left again
    GrayImage img;
    if (img.create(200, 150, 0xF0)) {
        for (int y = 30; y < 120; y++)
            for (int x = 50; x < 150; x++) img.at(x, y) = static_cast<uint8_t>((x + y) % 64 < 32 ? 0x30 : 0xB0);
        const std::string bmp = encodeBmp(img);
        ArtworkMeta meta;
        app.importArtwork(reinterpret_cast<const uint8_t*>(bmp.data()), bmp.size(), "From my phone", meta);
    }
    sim.step(300);
    shot("kiosk-6-phone-received");
    sim.click(239, 214);                        // Continue: Wi-Fi off, then Style
    settle();
    shot("kiosk-6-phone-style");
    // Full mode: hold the gear, confirm.
    sim.hold(292, 20, kUnlockHoldMs + 300);
    shot("kiosk-7-unlock-confirm");
    sim.click(239, 174);                        // Open
    shot("kiosk-7-full-mode-main");
    lv_mem_monitor_t mon;
    lv_mem_monitor(&mon);
    printf("LVGL pool, simple-mode session: peak use %u bytes on this (64-bit) host\n", static_cast<unsigned>(mon.max_used));
    return count;
}
}  // namespace

int toolLooks(const std::string& outDir) {
    makeHostDirs(outDir);
    std::string tsv = "sample\tlook\tcase\tsettings\tmovements\tlength\tconnector\test_s\tconvert_ms\tpath_ms\tfile\n";
    int cases = 0;
    for (const SampleArtwork& sample : sampleArtworks()) {
        GrayImage rendered, source;
        if (!rendered.create(240, 172)) return 0;   // as the application renders its samples
        sample.render(rendered);
        // As stored by the library: 160 px on the long side.
        const int w = 160, h = std::max(1, rendered.height() * 160 / rendered.width());
        if (!resizeImage(rendered, w, h, source).ok()) return 0;
        std::string sampleKey = sample.name;
        for (char& ch : sampleKey) ch = ch == ' ' || ch == '-' ? '_' : static_cast<char>(tolower(ch));
        for (const Look& look : looks()) {
            struct Case { std::string name; int choice[kLookControls]; };
            std::vector<Case> list;
            Case start;
            start.name = "start";
            lookStartChoices(look, start.choice);
            list.push_back(start);
            for (int slot = 0; slot < kLookControls; slot++) {
                const LookControl& ctl = look.controls[slot];
                if (!ctl.label) continue;
                for (int k : {0, ctl.count - 1}) {
                    if (k == ctl.start) continue;
                    Case c = start;
                    c.choice[slot] = k;
                    c.name = std::string(ctl.label) + "=" + ctl.choices[k].label;
                    list.push_back(c);
                }
            }
            for (const Case& c : list) {
                const ConversionSettings s = applyLook(look, ConversionSettings(), c.choice, false);   // raster samples
                PipelineResult r;
                Status st = runPipeline(source, s, ResourceLimits::embedded(), r);
                std::string caseKey = c.name;
                for (char& ch : caseKey) ch = isalnum(static_cast<unsigned char>(ch)) ? static_cast<char>(tolower(ch)) : '_';
                const std::string file = sampleKey + "-" + look.key + "-" + caseKey + ".png";
                std::string values;
                for (int slot = 0; slot < kLookControls; slot++)
                    if (look.controls[slot].label)
                        values += std::string(values.empty() ? "" : " ") + paramTable()[static_cast<int>(look.controls[slot].param)].key + "=" +
                                  std::to_string(s.get(look.controls[slot].param));
                if (!st.ok()) {
                    tsv += sampleKey + "\t" + look.key + "\t" + c.name + "\t" + values + "\tERROR " + st.message + "\n";
                    continue;
                }
                savePathPng(outDir + "/" + file, r.path, r.drawWidth, r.drawHeight, 168);
                char row[256];
                snprintf(row, sizeof(row), "%u\t%.0f\t%.0f\t%.0f\t%.1f\t%.1f\t", static_cast<unsigned>(r.stats.movements), r.stats.length,
                         r.stats.connectorLength, r.estimatedSeconds, r.convertMs, r.pathMs);
                tsv += sampleKey + "\t" + look.key + "\t" + c.name + "\t" + values + "\t" + row + file + "\n";
                cases++;
            }
        }
    }
    writeHostFile(outDir + "/looks.tsv", tsv);
    printf("%d look case(s) written to %s\n", cases, outDir.c_str());
    return cases;
}

namespace {
// ---- V3 bus report ------------------------------------------------------------
struct BusBins {
    VirtualMicroClock* clock = nullptr;
    std::vector<double> busUs, events;   // per 100 ms of virtual time
    void add(const StepExecutor::Trace& t) {
        const uint64_t start = clock->now64() - static_cast<uint32_t>(clock->nowUs() - t.startUs);
        const size_t bin = static_cast<size_t>(start / 100000);
        if (bin >= busUs.size()) {
            busUs.resize(bin + 1, 0);
            events.resize(bin + 1, 0);
        }
        busUs[bin] += static_cast<double>(t.endUs - t.startUs);
        if (t.kind == StepEventKind::Pulse) events[bin] += 1;
    }
};
void busSink(void* ctx, const StepExecutor::Trace& t) { static_cast<BusBins*>(ctx)->add(t); }

struct BusCase {
    uint64_t stepsX = 0, stepsY = 0, pulses = 0, lost = 0;
    double seconds = 0, meanRate = 0, peakRate = 0, utilMean = 0, utilPeak = 0;
    uint32_t lateMax = 0, lagMax = 0;
    bool fault = false;
};

BusCase runOnModeledBus(const std::vector<IPt>& path, double unitsPerSecond, double maxRate, int overheadUs) {
    BusCase out;
    VirtualMicroClock clock;
    I2cTimingModel tm;
    tm.overheadUs = static_cast<uint32_t>(std::max(0, overheadUs));
    McpRegisterModel model(mcp::kAddress, tm);
    model.setClock(&clock);
    McpMotionOutput output(model);
    StepExecutor exec(output, clock);
    McpStepperDriver drv(output, exec, clock);
    McpStepperDriver::Config cfg;
    cfg.maxStepRate = maxRate;
    drv.configure(cfg);
    Logger log(16);
    PositionManager pos;
    MachineProfile m;                    // 4 steps per unit, 560 x 400 units
    pos.configure(m);
    MotionSettings ms;
    ms.maxSpeed = unitsPerSecond;
    ms.defaultSpeed = unitsPerSecond;    // the engine cruises at the default speed
    Kinematics k = ms.kinematics(1.0);
    const double scale = 0.5 * (m.stepsPerUnitX + m.stepsPerUnitY);   // as Application::stepKinematics
    k.maxSpeed *= scale;
    k.accel *= scale;
    k.decel *= scale;
    k.minSpeed *= scale;
    k.junctionDeviation *= scale;
    MotionEngine engine(pos, log);
    engine.setDriver(&drv);
    engine.setKinematics(k);
    if (!engine.initialize().ok()) {
        out.fault = true;
        return out;
    }
    pos.setOrigin();
    BusBins bins;
    bins.clock = &clock;
    exec.setTrace(busSink, &bins);
    const uint64_t begin = clock.now64();
    uint64_t tick = begin, last = begin;
    size_t next = 0;
    for (uint64_t guard = 0; guard < 6ull * 3600 * 1000; guard++) {
        while (next < path.size() && engine.queueFree() > 0) {
            MotionCommand cmd;
            cmd.x = static_cast<int32_t>(std::lround(path[next].x * m.stepsPerUnitX));
            cmd.y = static_cast<int32_t>(std::lround(path[next].y * m.stepsPerUnitY));
            engine.enqueue(cmd);
            next++;
        }
        const uint64_t now = clock.now64();
        engine.advance(static_cast<uint32_t>(now - last));
        last = now;
        const uint64_t nextTick = tick + 1000;
        for (int g = 0; g < 100000; g++) {
            exec.service();
            uint32_t dl = 0;
            if (!exec.nextDeadline(dl)) break;
            const int32_t ahead = static_cast<int32_t>(dl - static_cast<uint32_t>(nextTick));
            if (ahead > 0) break;
            const int32_t wait = static_cast<int32_t>(dl - clock.nowUs());
            if (wait > 0) clock.advance(static_cast<uint64_t>(wait));
        }
        tick = nextTick;
        if (clock.now64() < tick) clock.set(tick);
        const MotionState st = engine.state();
        if (st == MotionState::Fault) {
            out.fault = true;
            break;
        }
        if (next >= path.size() && st == MotionState::Idle && exec.pending() == 0) break;
    }
    const StepExecutorStats s = exec.stats();
    out.stepsX = s.stepsX;
    out.stepsY = s.stepsY;
    out.pulses = s.pulses;
    out.lost = s.lostSteps;
    out.lateMax = s.lateMaxUs;
    out.lagMax = s.lagMaxUs;
    out.seconds = static_cast<double>(clock.now64() - begin) / 1e6;
    out.meanRate = out.seconds > 0 ? static_cast<double>(s.pulses) / out.seconds : 0;
    out.utilMean = out.seconds > 0 ? 100.0 * static_cast<double>(model.busUs()) / (out.seconds * 1e6) : 0;
    for (size_t i = 0; i < bins.busUs.size(); i++) {
        out.utilPeak = std::max(out.utilPeak, bins.busUs[i] / 1000.0);   // % of a 100 ms bin
        out.peakRate = std::max(out.peakRate, bins.events[i] * 10.0);
    }
    return out;
}
}  // namespace

int toolMotionBus(const std::string& outDir, double unitsPerSecond, double maxRate, int overheadUs) {
    makeHostDirs(outDir);
    I2cTimingModel tm;
    tm.overheadUs = static_cast<uint32_t>(std::max(0, overheadUs));
    printf("V3 motion output on the MODELED bus (not a measurement): %u Hz SCL, %d us overhead per transaction, pulse write %u us (%.0f pulses/s at 100 %% bus)\n",
           tm.sclHz, overheadUs, tm.pulseUs(), tm.maxPulsesPerSecond());
    printf("drawing speed %.0f units/s (%.0f steps/s), driver limit %.0f step events/s\n", unitsPerSecond, unitsPerSecond * 4, maxRate);
    std::string tsv = "sample\tlook\tsteps_x\tsteps_y\tpulse_writes\tseconds\tmean_rate\tpeak_rate_100ms\tbus_mean_pct\tbus_peak_pct\tlate_max_us\tlag_max_us\tlost\tverdict\n";
    int cases = 0, over = 0;
    double worstPeak = 0, worstRate = 0;
    for (const SampleArtwork& sample : sampleArtworks()) {
        GrayImage rendered, source;
        if (!rendered.create(240, 172)) return 0;
        sample.render(rendered);
        const int w = 160, h = std::max(1, rendered.height() * 160 / rendered.width());
        if (!resizeImage(rendered, w, h, source).ok()) return 0;
        std::string sampleKey = sample.name;
        for (char& ch : sampleKey) ch = ch == ' ' || ch == '-' ? '_' : static_cast<char>(tolower(ch));
        for (const Look& look : looks()) {
            int choice[kLookControls];
            lookStartChoices(look, choice);
            const ConversionSettings s = applyLook(look, ConversionSettings(), choice, false);   // raster samples
            PipelineResult r;
            if (!runPipeline(source, s, ResourceLimits::embedded(), r).ok()) continue;
            const BusCase c = runOnModeledBus(r.path, unitsPerSecond, maxRate, overheadUs);
            const bool bad = c.fault || c.lost || c.utilPeak > 50.0;
            over += bad ? 1 : 0;
            worstPeak = std::max(worstPeak, c.utilPeak);
            worstRate = std::max(worstRate, c.peakRate);
            char row[320];
            snprintf(row, sizeof row, "%s\t%s\t%llu\t%llu\t%llu\t%.1f\t%.0f\t%.0f\t%.1f\t%.1f\t%u\t%u\t%llu\t%s\n", sampleKey.c_str(), look.key,
                     static_cast<unsigned long long>(c.stepsX), static_cast<unsigned long long>(c.stepsY), static_cast<unsigned long long>(c.pulses), c.seconds,
                     c.meanRate, c.peakRate, c.utilMean, c.utilPeak, c.lateMax, c.lagMax, static_cast<unsigned long long>(c.lost),
                     c.fault ? "FAULT" : bad ? "over budget" : "ok");
            tsv += row;
            cases++;
        }
    }
    writeHostFile(outDir + "/motionbus.tsv", tsv);
    printf("%d case(s): %d over budget; worst peak bus %.1f %%, worst peak rate %.0f step events/s; %s/motionbus.tsv\n", cases, over, worstPeak, worstRate,
           outDir.c_str());
    return cases;
}

namespace {
int fullModeScreens(const std::string& outDir, const std::string& dataDir, std::vector<std::string>* names) {
    removeHostTree(dataDir);
    makeHostDirs(outDir);
    SimOptions opt;
    opt.dataDir = dataDir;
    opt.headless = true;
    opt.manualClock = true;
    opt.httpPort = 0;
    opt.backgroundProcessing = false;
    opt.fullMode = true;   // the full interface's screens; the simple mode follows at the end
    Simulator sim(opt);
    if (!sim.start().ok()) return 0;
    int count = 0;
    auto shot = [&](const std::string& name) {
        sim.step(120);
        if (sim.screenshot(outDir + "/" + name + ".png")) {
            count++;
            if (names) names->push_back(name);
        }
    };
    Application& app = sim.app();
    Ui& ui = sim.ui();
    // First-run wizard (the store is new).
    for (int s = 0; s < 8; s++) {
        ui.setWizardStep(s);
        ui.goNow(Screen::Wizard);
        char name[32];
        snprintf(name, sizeof(name), "wizard-%d", s + 1);
        shot(name);
    }
    // The Wi-Fi step again with the access point on: it then shows the network and address.
    if (app.setNetworkEnabled(true).ok()) {
        ui.setWizardStep(3);
        ui.goNow(Screen::Wizard);
        shot("wizard-4-wifi-on");
        app.setNetworkEnabled(false);
    }
    Settings st = app.settings();
    st.system.firstRunDone = true;
    app.updateSettings(st);
    ui.goNow(Screen::Main);
    shot("main-empty");
    ui.goNow(Screen::Browser);
    shot("browser");
    const auto& arts = app.library().artworks();
    if (arts.empty()) return count;
    const std::string art = arts.front().id;
    sim.click(55, 26 + 36 + 40);   // first thumbnail -> detail
    shot("detail");
    app.selectArtwork(art);
    app.applyProfile("Crosshatched Sketch");
    app.startProcessing(true);
    ui.goNow(Screen::Convert);
    shot("convert-after");
    sim.click(6 + 2 * 57 + 20, 26 + 130 + 12);   // "Path" preview mode
    shot("convert-path");
    ui.setListPage(0);
    ui.goNow(Screen::Params);
    shot("params");
    ui.goNow(Screen::Prepare);
    shot("prepare-unsaved");
    app.saveJob("", nullptr);
    ui.goNow(Screen::Manual);
    shot("manual-no-origin");
    app.jog(40, 30, 100, kTouchController);
    sim.step(4000);
    app.setOrigin(kTouchController);
    shot("manual-origin-set");
    app.makeReady();
    ui.goNow(Screen::Prepare);
    shot("prepare-ready");
    ui.goNow(Screen::Main);
    shot("main-ready");
    app.startDrawing(kTouchController);
    sim.setSpeed(8);
    sim.step(15000);
    ui.goNow(Screen::Drawing);
    shot("drawing-running");
    if (sim.workbenchScreenshot(outDir + "/workbench-drawing.png")) {
        count++;
        if (names) names->push_back("workbench-drawing");
    }
    app.pauseDrawing(kTouchController);
    sim.step(1500);
    shot("drawing-paused");
    app.resumeDrawing(kTouchController);
    for (int i = 0; i < 4000 && app.jobState() == JobState::Running; i++) sim.step(500);
    shot("drawing-completed");
    if (sim.workbenchScreenshot(outDir + "/workbench-completed.png")) {
        count++;
        if (names) names->push_back("workbench-completed");
    }
    // Shapes around the stylus (SOT-UI-005): the screen, one drawing, then
    // concentric shapes around the same centre on a clean surface.
    app.jog(240 - app.position().logicalX(), 170 - app.position().logicalY(), 100, kTouchController);
    for (int i = 0; i < 100 && app.motion().moving(); i++) sim.step(200);
    sim.step(6000);   // at rest, the drawing's notice gone
    sim.resetSurface();
    ui.goNow(Screen::Shapes);
    shot("manual-shapes");
    const struct {
        ShapeKind kind;
        double mm;
    } shapes[] = {{ShapeKind::Circle, 76}, {ShapeKind::Triangle, 60}, {ShapeKind::Square, 40}, {ShapeKind::Star, 36}, {ShapeKind::Heart, 20}};
    for (const auto& s : shapes) {
        if (!app.drawShape(s.kind, s.mm, kTouchController).ok()) break;
        if (s.kind == ShapeKind::Circle) {
            sim.step(1200);
            shot("manual-shapes-drawing");
        }
        for (int i = 0; i < 600 && app.shapeActive(); i++) sim.step(200);
    }
    sim.step(6000);   // the notice gone: the screen's own line says it
    shot("manual-shapes-done");
    if (sim.workbenchScreenshot(outDir + "/workbench-shapes.png")) {
        count++;
        if (names) names->push_back("workbench-shapes");
    }
    ui.goNow(Screen::Jobs);
    shot("jobs");
    ui.goNow(Screen::Import);
    shot("import");
    ui.goNow(Screen::Settings);
    shot("settings");
    static const char* cats[8] = {"machine", "motion", "drawing", "display", "network", "storage", "power", "system"};
    for (int c = 0; c < 8; c++) {
        ui.setSettingsCategory(c);
        ui.goNow(Screen::SettingsPage);
        shot(std::string("settings-") + cats[c]);
        for (int page = 1; page < ui.listPageCount(); page++) {   // further pages of the category
            ui.setListPage(page);
            ui.goNow(Screen::SettingsPage);
            shot(std::string("settings-") + cats[c] + "-" + std::to_string(page + 1));
        }
    }
    {
        // Touch calibration as a resistive panel shows it: the setting, a target, the confirmation.
        struct DemoPanel : ITouchCalibrator {
            bool pressed = false;
            RawTouch at;
            bool readRaw(RawTouch& raw) override { raw = at; return pressed; }
            void applyCalibration(const TouchCalibration&) override {}
        } demo;
        ui.setTouchCalibrator(&demo);
        ui.setSettingsCategory(3);
        ui.setListPage(1);
        ui.goNow(Screen::SettingsPage);
        shot("settings-display-2-resistive");
        ui.startTouchCalibration();
        shot("touch-calibration-target");
        static const int u[4] = {3500, 400, 400, 3500}, v[4] = {3500, 3500, 400, 400};
        for (int i = 0; i < 4; i++) {
            demo.pressed = false;
            sim.step(100);
            demo.at.u = u[i];
            demo.at.v = v[i];
            demo.pressed = true;
            sim.step(400);
        }
        demo.pressed = false;
        shot("touch-calibration-confirm");
        sim.step(11000);   // not confirmed: nothing is stored
        ui.setTouchCalibrator(nullptr);
    }
    ui.setListPage(0);
    ui.goNow(Screen::Diagnostics);
    shot("diagnostics");
    ui.setListPage(ui.listPageCount() - 1);
    ui.goNow(Screen::Diagnostics);
    shot("diagnostics-log");
    lv_mem_monitor_t mon;
    lv_mem_monitor(&mon);
    printf("LVGL pool: peak use %u bytes on this (64-bit) host\n", static_cast<unsigned>(mon.max_used));
    return count;
}
}  // namespace

// One simulator at a time: each owns the LVGL display and its touch input.
// The built-in gallery (SOT-GAL-004): a card holding a copy of the bundle
// folder galleryDir (tools/gallery/build_gallery.py), browsed by touch from
// the Picture screen to the Style screen.
int gallerySession(const std::string& outDir, const std::string& dataDir, const std::string& galleryDir, std::vector<std::string>* names) {
    removeHostTree(dataDir);
    removeHostTree(dataDir + "-card");
    if (!makeHostDirs(dataDir + "-card/gallery")) return 0;
    DIR* d = opendir(galleryDir.c_str());
    if (!d) return 0;
    while (dirent* e = readdir(d)) {
        std::string data;
        const std::string n = e->d_name;
        if (n != "." && n != ".." && readHostFile(galleryDir + "/" + n, data)) writeHostFile(dataDir + "-card/gallery/" + n, data);
    }
    closedir(d);
    SimOptions opt;
    opt.dataDir = dataDir;
    opt.cardDir = dataDir + "-card";
    opt.headless = true;
    opt.manualClock = true;
    opt.httpPort = 0;
    opt.skipWizard = true;
    opt.backgroundProcessing = false;
    Simulator sim(opt);
    if (!sim.start().ok() || !sim.app().gallery().available()) return 0;
    int count = 0;
    auto shot = [&](const std::string& name) {
        sim.step(150);
        if (sim.screenshot(outDir + "/" + name + ".png")) {
            count++;
            if (names) names->push_back(name);
        }
    };
    shot("kiosk-8-gallery-starter");            // the first start: the gallery's starter pictures
    sim.click(41, 213);                         // Gallery
    shot("kiosk-8-gallery-subjects");
    // The subject with the most pictures on the first page (tiles 3 x 2), then its second picture (tiles 2 x 2).
    const auto& cats = sim.app().gallery().categories();
    size_t pick = 0;
    for (size_t k = 1; k < cats.size() && k < 6; k++)
        if (cats[k].count > cats[pick].count) pick = k;
    static const int catX[3] = {54, 160, 266}, rowY[2] = {84, 152};
    sim.click(catX[pick % 3], rowY[pick / 3]);
    shot("kiosk-8-gallery-pictures");
    sim.click(cats.empty() || cats[pick].count < 2 ? 81 : 239, 84);
    shot("kiosk-8-gallery-picture");
    sim.click(239, 214);                        // Next: Style
    for (int i = 0; i < 200 && sim.app().processing(); i++) sim.step(50);
    shot("kiosk-8-gallery-style");
    removeHostTree(dataDir + "-card");
    return count;
}

int toolScreenshots(const std::string& outDir, const std::string& dataDir, std::vector<std::string>* names, const std::string& galleryDir) {
    const int full = fullModeScreens(outDir, dataDir, names);
    if (full == 0) return 0;
    const int kiosk = kioskSession(outDir, dataDir + "-kiosk", names);
    return full + kiosk + (galleryDir.empty() ? 0 : gallerySession(outDir, dataDir + "-gallery", galleryDir, names));
}

int toolBench(const std::string& outFile, const std::string& imageDir) {
    struct Source {
        std::string name;
        GrayImage img;
    };
    std::vector<Source> sources;
    if (DIR* d = opendir(imageDir.c_str())) {
        std::vector<std::string> files;
        while (dirent* e = readdir(d)) {
            std::string n = e->d_name;
            if (n.size() > 4 && n.compare(n.size() - 4, 4, ".png") == 0) files.push_back(n);
        }
        closedir(d);
        std::sort(files.begin(), files.end());
        for (const auto& f : files) {
            std::string data;
            Source s;
            s.name = f.substr(0, f.size() - 4);
            if (readHostFile(imageDir + "/" + f, data) &&
                decodeImage(reinterpret_cast<const uint8_t*>(data.data()), data.size(), ResourceLimits::desktop(), s.img).ok()) {
                GrayImage norm;
                if (fitWithin(s.img, ResourceLimits::desktop().maxNormalizedDim, norm).ok()) s.img = std::move(norm);
                sources.push_back(std::move(s));
            }
        }
    }
    if (sources.empty()) {
        fprintf(stderr, "no PNG images in %s\n", imageDir.c_str());
        return 2;
    }
    std::string md;
    char line[512];
    for (int pass = 0; pass < 2; pass++) {
        const bool embedded = pass == 1;
        const ResourceLimits limits = embedded ? ResourceLimits::embedded() : ResourceLimits::desktop();
        snprintf(line, sizeof(line), "\n### %s limits (working width <= %d px, marks held in memory <= %zu)\n\n", embedded ? "ESP32 (embedded)" : "Desktop",
                 limits.maxWorkingWidth, limits.maxMarkPoints);
        md += line;
        md += "| Image | Profile | Movements | Path length (units) | Joins (units) | Est. drawing time | Processing (ms) | Job size |\n|---|---|---:|---:|---:|---:|---:|---:|\n";
        for (const auto& src : sources) {
            for (const auto& profile : builtinProfiles()) {
                PipelineResult r;
                Status st = runPipeline(src.img, profile, limits, r);
                if (!st.ok()) {
                    snprintf(line, sizeof(line), "| %s | %s | - | - | - | - | - | refused: %s |\n", src.name.c_str(), profile.name.c_str(), errorCodeName(st.code));
                    md += line;
                    continue;
                }
                DrawingJob job;
                job.header.id = "bench";
                job.header.name = "bench";
                job.header.settings = profile;
                job.header.width = r.drawWidth;
                job.header.height = r.drawHeight;
                job.path = r.path;
                size_t bytes = serializeJob(job).size();
                snprintf(line, sizeof(line), "| %s | %s | %u | %.0f | %.0f | %s | %.1f | %s |\n", src.name.c_str(), profile.name.c_str(),
                         static_cast<unsigned>(r.stats.movements), r.stats.length, r.stats.connectorLength, formatDuration(r.estimatedSeconds).c_str(),
                         r.convertMs + r.pathMs, formatBytes(bytes).c_str());
                md += line;
            }
        }
    }
    snprintf(line, sizeof(line), "\nPeak resident memory of the benchmark process: %ld KB (desktop; includes all images held at once).\n", peakRssKb());
    md += line;
    if (!writeHostFile(outFile, md)) return 2;
    printf("wrote %s\n", outFile.c_str());
    return 0;
}

}  // namespace sot

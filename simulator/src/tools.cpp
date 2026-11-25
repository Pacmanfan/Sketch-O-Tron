#include "sim/tools.h"

#include <dirent.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>

#include "application/pipeline.h"
#include "common/util.h"
#include "configuration/settings.h"
#include "image/decode.h"
#include "jobs/job.h"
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

int toolScreenshots(const std::string& outDir, const std::string& dataDir, std::vector<std::string>* names) {
    removeHostTree(dataDir);
    makeHostDirs(outDir);
    SimOptions opt;
    opt.dataDir = dataDir;
    opt.headless = true;
    opt.manualClock = true;
    opt.httpPort = 0;
    opt.backgroundProcessing = false;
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

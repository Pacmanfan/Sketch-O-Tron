// Sketch-O-Tron touchscreen UI — settings, diagnostics and the first-run
// setup wizard. Controls that depend on hardware which is not configured
// are shown as unavailable, never as working.
#include <cmath>
#include <cstdio>
#include <cstring>

#include "common/util.h"
#include "ui.h"

namespace sot {

using namespace theme;

namespace {
const char* kCategories[8] = {"Machine", "Motors & Motion", "Drawing", "Display", "Wi-Fi & Network", "Storage", "Power", "System"};
const char* kCategoryIcons[8] = {LV_SYMBOL_HOME, LV_SYMBOL_REFRESH, LV_SYMBOL_EDIT, LV_SYMBOL_EYE_OPEN, LV_SYMBOL_WIFI, LV_SYMBOL_SD_CARD, LV_SYMBOL_BATTERY_FULL, LV_SYMBOL_LIST};
const char* kNeedsHardware = "Needs motor hardware";

std::string num(double v, const char* unit = "") {
    char buf[32];
    if (v == static_cast<long>(v)) snprintf(buf, sizeof(buf), "%ld%s", static_cast<long>(v), unit);
    else snprintf(buf, sizeof(buf), "%.2f%s", v, unit);
    return buf;
}

lv_obj_t* makeList(lv_obj_t* parent) {
    lv_obj_t* list = uiNew(lv_obj_create, parent);
    lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(list, 0, 0);
    lv_obj_set_style_pad_all(list, 0, 0);
    lv_obj_set_pos(list, 6, 4);
    lv_obj_set_size(list, 308, 174);
    lv_obj_remove_flag(list, LV_OBJ_FLAG_SCROLLABLE);
    return list;
}
}  // namespace

void Ui::applySettings(const Settings& s) {
    Status st = app_.updateSettings(s);
    report(st);
    rebuild();
}

void Ui::buildSettings() {
    header("Settings", true);
    lv_obj_t* c = content();
    for (int i = 0; i < 8; i++) {
        lv_obj_t* b = button(c, "", 6 + (i % 2) * 156, 6 + (i / 2) * 51, 152, 47, [this, i] {
            settingsCategory_ = i;
            listPage_ = 0;
            go(Screen::SettingsPage);
        });
        lv_obj_clean(b);
        lv_obj_t* ic = label(b, kCategoryIcons[i], 8, 0, 0, &lv_font_montserrat_20, kAccent);
        lv_obj_align(ic, LV_ALIGN_LEFT_MID, 6, 0);
        lv_obj_t* tx = label(b, kCategories[i], 0, 0, 108, &lv_font_montserrat_12);
        lv_obj_align(tx, LV_ALIGN_LEFT_MID, 38, 0);
    }
}

void Ui::buildSettingsPage() {
    const int cat = clampT(settingsCategory_, 0, 7);
    header(kCategories[cat], true);
    lv_obj_t* c = content();
    lv_obj_t* list = makeList(c);
    rowIndex_ = rowsShown_ = 0;
    const Settings& cur = app_.settings();
    typedef std::function<void(Settings&)> Edit;
    auto edit = [this](Edit f) {
        return [this, f] {
            Settings s = app_.settings();
            f(s);
            applySettings(s);
        };
    };
    // A row whose value is changed by an action button instead of -/+.
    auto actionRow = [this, list](const std::string& name, const std::string& value, const char* text, Fn fn, int kind) {
        int y;
        if (!nextRow(y)) return;
        lv_obj_t* row = panel(list, 0, y, 308, 40);
        label(row, name, 8, 3, 188, &lv_font_montserrat_12, kMuted);
        label(row, value, 8, 19, 188, &lv_font_montserrat_14);
        lv_obj_t* b = button(row, text, 204, 3, 100, 34, std::move(fn), kind);
        lv_obj_set_style_text_font(b, &lv_font_montserrat_12, 0);
    };
    const bool motors = cur.machine.hasMotors();

    switch (cat) {
        case 0: {   // Machine
            const auto& profiles = builtinMachineProfiles();
            actionRow("Machine profile", cur.machine.name, "Change", [this, &profiles] {
                std::vector<std::string> names;
                for (const auto& p : profiles) names.push_back(p.name);
                menu("Machine profile", names, [this, &profiles](int pick) {
                    Settings s = app_.settings();
                    s.machine.name = profiles[static_cast<size_t>(pick)].name;
                    s.machine.driver = profiles[static_cast<size_t>(pick)].driver;
                    applySettings(s);
                });
            }, 0);
            settingRow(list, "Drawing width (units)", num(cur.machine.drawWidth), edit([](Settings& s) { s.machine.drawWidth -= 10; }), edit([](Settings& s) { s.machine.drawWidth += 10; }));
            settingRow(list, "Drawing height (units)", num(cur.machine.drawHeight), edit([](Settings& s) { s.machine.drawHeight -= 10; }), edit([](Settings& s) { s.machine.drawHeight += 10; }));
            // The margin: a safe zone along the edges that no drawing enters (4 units, about 1 mm, per press).
            settingRow(list, "Edge safe zone (units)", num(cur.machine.margin), edit([](Settings& s) { s.machine.margin -= 4; }), edit([](Settings& s) { s.machine.margin += 4; }));
            settingRow(list, "X travel limit (units)", num(cur.machine.travelMinX) + " .. " + num(cur.machine.travelMaxX), edit([](Settings& s) { s.machine.travelMaxX -= 10; }), edit([](Settings& s) { s.machine.travelMaxX += 10; }));
            settingRow(list, "Y travel limit (units)", num(cur.machine.travelMinY) + " .. " + num(cur.machine.travelMaxY), edit([](Settings& s) { s.machine.travelMaxY -= 10; }), edit([](Settings& s) { s.machine.travelMaxY += 10; }));
            actionRow("X axis direction", cur.machine.invertX ? "Inverted" : "Normal", "Flip", edit([](Settings& s) { s.machine.invertX = !s.machine.invertX; }), 0);
            actionRow("Y axis direction", cur.machine.invertY ? "Inverted" : "Normal", "Flip", edit([](Settings& s) { s.machine.invertY = !s.machine.invertY; }), 0);
            settingRow(list, "X steps per unit", num(cur.machine.stepsPerUnitX), edit([](Settings& s) { s.machine.stepsPerUnitX -= 0.5; }), edit([](Settings& s) { s.machine.stepsPerUnitX += 0.5; }));
            settingRow(list, "Y steps per unit", num(cur.machine.stepsPerUnitY), edit([](Settings& s) { s.machine.stepsPerUnitY -= 0.5; }), edit([](Settings& s) { s.machine.stepsPerUnitY += 0.5; }));
            {
                // Millimetres per unit: the scale of the sizes given in mm (the Shapes screen). Set it from a
                // measured shape: a 40 mm circle that measures 41 mm needs 41/40 of the value.
                char mm[24];
                snprintf(mm, sizeof(mm), "%.3f", cur.machine.mmPerUnit);
                auto stepMm = [](Settings& s, int dir) { s.machine.mmPerUnit = std::round((s.machine.mmPerUnit + dir * 0.005) * 1000) / 1000; };
                settingRow(list, "Millimetres per unit", mm, edit([stepMm](Settings& s) { stepMm(s, -1); }), edit([stepMm](Settings& s) { stepMm(s, 1); }));
            }
            infoRow(list, "Axis calibration", cur.machine.calibrated ? "Calibrated" : "UNCALIBRATED - placeholder scale", cur.machine.calibrated ? kOk : kWarn);
            infoRow(list, "Logical origin", "Stylus position at 'Set Drawing Origin'");
            break;
        }
        case 1: {   // Motors and motion
            if (!motors) infoRow(list, "Motor hardware", "Not configured - motion is unavailable", kWarn);
            else if (cur.machine.simulated()) infoRow(list, "Motor hardware", "Simulated motors (demonstration)", kWarn);
            settingRow(list, "Maximum speed (units/s)", num(cur.motion.maxSpeed), edit([](Settings& s) { s.motion.maxSpeed -= 10; }), edit([](Settings& s) { s.motion.maxSpeed += 10; }));
            settingRow(list, "Default speed (units/s)", num(cur.motion.defaultSpeed), edit([](Settings& s) { s.motion.defaultSpeed -= 5; }), edit([](Settings& s) { s.motion.defaultSpeed += 5; }));
            settingRow(list, "Acceleration (units/s2)", num(cur.motion.acceleration), edit([](Settings& s) { s.motion.acceleration -= 50; }), edit([](Settings& s) { s.motion.acceleration += 50; }));
            settingRow(list, "Deceleration (units/s2)", num(cur.motion.deceleration), edit([](Settings& s) { s.motion.deceleration -= 50; }), edit([](Settings& s) { s.motion.deceleration += 50; }));
            settingRow(list, "Movement smoothing", num(cur.motion.smoothing, "%"), edit([](Settings& s) { s.motion.smoothing -= 10; }), edit([](Settings& s) { s.motion.smoothing += 10; }));
            actionRow("Motors when idle", cur.motion.holdMotorsWhenIdle ? "Stay energized" : "Released", "Toggle", edit([](Settings& s) { s.motion.holdMotorsWhenIdle = !s.motion.holdMotorsWhenIdle; }), 0);
            settingRow(list, "Backlash compensation", kNeedsHardware, nullptr, nullptr, false);
            settingRow(list, "Step configuration", kNeedsHardware, nullptr, nullptr, false);
            break;
        }
        case 2: {   // Drawing defaults
            actionRow("Default conversion profile", cur.drawing.profile, "Change", [this] {
                std::vector<std::string> names;
                for (const auto& p : app_.settingsStore().allProfiles()) names.push_back(p.name);
                menu("Default profile", names, [this, names](int pick) {
                    Settings s = app_.settings();
                    s.drawing.profile = names[static_cast<size_t>(pick)];
                    applySettings(s);
                });
            }, 0);
            ConversionSettings def;
            app_.settingsStore().findProfile(cur.drawing.profile, def);
            infoRow(list, "Default algorithm / style", std::string(algorithmLabel(def.algorithm())) + " / " + styleLabel(def.style()));
            static const char* qualities[3] = {"Maximum quality", "Balanced", "Fastest drawing"};
            actionRow("Default quality and speed", qualities[clampT(cur.drawing.quality, 0, 2)], "Change", edit([](Settings& s) { s.drawing.quality = (s.drawing.quality + 1) % 3; }), 0);
            infoRow(list, "Default path optimization", "Simplify " + num(def.get(Param::Simplify) / 10.0) + ", " + (def.connect() == Connect::Artistic ? "artistic joins" : "shortest joins"));
            infoRow(list, "Default drawing size", num(cur.machine.drawWidth) + " x " + num(cur.machine.drawHeight) + " units (Machine)");
            infoRow(list, "User profiles", num(static_cast<double>(app_.settingsStore().userProfiles().size())) + " saved, 9 built-in");
            break;
        }
        case 3: {   // Display
            const bool bl = panel_ && panel_->supportsBacklight();
            if (bl) settingRow(list, "Brightness", num(cur.display.brightness, "%"), edit([](Settings& s) { s.display.brightness = clampT(s.display.brightness - 10, 10, 100); }), edit([](Settings& s) { s.display.brightness = clampT(s.display.brightness + 10, 10, 100); }));
            else settingRow(list, "Brightness", "Not adjustable on this display", nullptr, nullptr, false);
            static const int timeouts[6] = {0, 30, 60, 120, 300, 600};
            auto stepTimeout = [](Settings& s, int dir) {
                int idx = 0;
                for (int i = 0; i < 6; i++)
                    if (timeouts[i] == s.display.timeoutSeconds) idx = i;
                s.display.timeoutSeconds = timeouts[clampT(idx + dir, 0, 5)];
            };
            settingRow(list, "Screen timeout", cur.display.timeoutSeconds ? formatDuration(cur.display.timeoutSeconds) : std::string("Never"),
                       edit([stepTimeout](Settings& s) { stepTimeout(s, -1); }), edit([stepTimeout](Settings& s) { stepTimeout(s, 1); }));
            infoRow(list, "Theme", "Graphite and amber");
            infoRow(list, "While dimmed", "Drawing continues; touch to wake");
            if (calibrator_) actionRow("Touch calibration", cur.display.touch.valid ? "Calibrated on this device" : "Built-in values", "Calibrate", [this] { startTouchCalibration(); }, 0);
            else settingRow(list, "Touch calibration", "Not needed on this display", nullptr, nullptr, false);
            break;
        }
        case 4: {   // Wi-Fi and network
            NetworkLinkStatus n = app_.networkStatus();
            const bool page = pageAnswers(n);   // the address only while the page answers at it (SOT-NET-006)
            if (!n.supported) {
                infoRow(list, "Wi-Fi", "Not available on this device", kWarn);
                break;
            }
            actionRow("Access point", cur.network.apEnabled ? "Enabled" : "Disabled", cur.network.apEnabled ? "Turn off" : "Turn on",
                      edit([](Settings& s) { s.network.apEnabled = !s.network.apEnabled; }), cur.network.apEnabled ? 0 : 1);
            actionRow("Access point name", cur.network.ssid, "Rename", [this] {
                textInput("Access point name", app_.settings().network.ssid, [this](const std::string& text) {
                    Settings s = app_.settings();
                    s.network.ssid = text;
                    applySettings(s);
                });
            }, 0);
            infoRow(list, "Security", "Open network - no password", kWarn);
            infoRow(list, "Status", !n.active ? "Off" : page ? "Running" : "On, the page is starting", !n.active ? kMuted : page ? kOk : kWarn);
            infoRow(list, "Device address", page ? "http://" + n.address : n.active ? std::string("(starting...)") : std::string("-"));
            infoRow(list, "Connected clients", n.active ? num(n.clients) : std::string("-"));
            break;
        }
        case 5: {   // Storage
            StorageUsage u = app_.library().usage();
            infoRow(list, "Total / used / free", formatBytes(u.total) + " / " + formatBytes(u.used) + " / " + formatBytes(u.free));
            infoRow(list, "Artwork", num(static_cast<double>(u.artworkCount)) + " of " + num(static_cast<double>(kMaxArtworks)));
            infoRow(list, "Drawing jobs", num(static_cast<double>(u.jobCount)) + " of " + num(static_cast<double>(kMaxJobs)));
            actionRow("Temporary files", "Scratch data of processing", "Clear", [this] {
                int n = app_.library().clearTemp();
                toast(std::to_string(n) + " temporary file(s) removed", kOk);
            }, 0);
            actionRow("Delete artwork", "In the artwork library", "Open", [this] { go(Screen::Browser); }, 0);
            infoRow(list, "Import / export", "Through the browser interface (Wi-Fi)");
            infoRow(list, "Storage medium", app_.platform().contentOnCard() ? std::string("Memory card (") + app_.platform().contentFs()->kind() + ")"
                                                                             : std::string("Internal (") + app_.platform().fs->kind() + "); no memory card found");
            break;
        }
        case 6: {   // Power
            PowerStatus p = app_.powerStatus();
            if (!p.available) {
                infoRow(list, "Power monitoring", "No power-monitoring hardware", kWarn);
                settingRow(list, "Battery level", "Unavailable", nullptr, nullptr, false);
                settingRow(list, "Charging status", "Unavailable", nullptr, nullptr, false);
                settingRow(list, "Low-battery warning", "Unavailable", nullptr, nullptr, false);
                settingRow(list, "Safe shutdown", "Unavailable", nullptr, nullptr, false);
            } else {
                infoRow(list, "Battery level", p.batteryPercent >= 0 ? num(p.batteryPercent, "%") : std::string("Unknown"));
                infoRow(list, "Charging", p.charging ? "Yes" : "No");
                infoRow(list, "External power", p.externalPower ? "Connected" : "Not connected");
                infoRow(list, "Low battery", p.lowBattery ? "Yes" : "No", p.lowBattery ? kWarn : kOk);
            }
            infoRow(list, "Idle behaviour", "Screen dims; no sleep while drawing");
            break;
        }
        default: {   // System
            infoRow(list, "Software / firmware version", std::string("Sketch-O-Tron ") + app_.version());
            infoRow(list, "Hardware profile", app_.hardwareProfile());
            actionRow("Diagnostics", "System status and log", "Open", [this] { listPage_ = 0; go(Screen::Diagnostics); }, 0);
            actionRow("Setup wizard", "Run the first-run setup again", "Run", [this] {
                wizardStep_ = 0;
                go(Screen::Wizard);
            }, 0);
            actionRow("Restart", "Restart the device", "Restart", [this] {
                confirm("Restart?", "The device restarts. A running drawing is stopped and cannot be resumed.", "Restart", [this] { app_.requestRestart(); });
            }, 0);
            actionRow("Factory reset", "Erase artwork, jobs and settings", "Reset", [this] {
                confirm("Factory reset?", "ALL artwork, jobs, profiles and settings are erased. This cannot be undone.", "Erase all", [this] {
                    Status st = app_.factoryReset();
                    report(st);
                    if (st.ok()) {
                        wizardStep_ = 0;
                        go(Screen::Wizard);
                    }
                });
            }, 2);
            // Persistent: where the device starts (SOT-UI-015). Opening full mode by the gear does not change it.
            actionRow("Start in simple mode", cur.system.kiosk ? "On: simple mode at power-on" : "Off: full mode at power-on", cur.system.kiosk ? "Turn off" : "Turn on",
                      edit([](Settings& s) { s.system.kiosk = !s.system.kiosk; }), 0);
            break;
        }
    }
    listPager(c, 95);
}

void Ui::buildDiagnostics() {
    header("Diagnostics", true);
    lv_obj_t* c = content();
    lv_obj_t* list = makeList(c);
    rowIndex_ = rowsShown_ = 0;
    MemoryInfo mem = app_.memoryInfo();
    StorageUsage u = app_.library().usage();
    NetworkLinkStatus n = app_.networkStatus();
    MotionEngine& me = app_.motion();
    infoRow(list, "Firmware / hardware", std::string(app_.version()) + " on " + app_.hardwareProfile());
    infoRow(list, "Available memory", mem.available ? formatBytes(mem.freeHeap) + " free, largest block " + formatBytes(mem.largestBlock) : std::string("Not reported on this platform"));
    infoRow(list, "Storage", formatBytes(u.used) + " used of " + formatBytes(u.total));
    infoRow(list, "Wi-Fi", !n.supported ? std::string("Not available") : n.active ? "On - " + n.ssid + " - " + std::to_string(n.clients) + " client(s)" : std::string("Off"));
    infoRow(list, "Active job / state", (app_.hasCurrentJob() ? app_.currentJob().name : std::string("none")) + " / " + jobStateName(app_.jobState()));
    infoRow(list, "Position",
            !app_.position().valid() ? "Invalid: " + app_.position().invalidReason()
            : app_.position().originSource() == OriginSource::Restored ? std::string("Valid, restored from the last stop")
                                                                       : std::string("Valid"),
            app_.position().valid() ? kOk : kWarn);
    infoRow(list, "Motion subsystem", std::string(motionStateName(me.state())) + ", driver " + (me.driver() ? me.driver()->name() : "none") +
                                          (me.faultMessage().empty() ? std::string() : " - " + me.faultMessage()),
            me.state() == MotionState::Fault ? kError : 0);
    infoRow(list, "Errors / warnings", std::to_string(app_.log().errorCount()) + " / " + std::to_string(app_.log().warningCount()), app_.log().errorCount() ? kError : 0);
    if (!app_.settingsStore().loadProblem().empty()) infoRow(list, "Settings", app_.settingsStore().loadProblem(), kError);
    // The last page is the recent log.
    const int rowPages = (rowIndex_ + 3) / 4;
    if (listPage_ >= rowPages) {
        std::string text;
        for (const auto& e : app_.log().recent(9)) {
            char head[32];
            snprintf(head, sizeof(head), "%.1fs %s", static_cast<double>(e.timeMs) / 1000.0, e.level == LogLevel::Error ? "ERR " : e.level == LogLevel::Warn ? "WRN " : "");
            text += head + e.message + "\n";
        }
        lv_obj_t* log = uiNew(lv_label_create, list, static_cast<uint32_t>(text.size()));   // nine entries: up to 1.6 KB
        lv_obj_set_pos(log, 2, 0);
        lv_obj_set_size(log, 304, 172);
        lv_label_set_long_mode(log, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_text_font(log, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(log, lv_color_hex(kMuted), 0);
        lv_label_set_text(log, text.empty() ? "No messages." : text.c_str());
    }
    listPager(c, 6, 1);
    button(c, LV_SYMBOL_REFRESH, 140, 180, 44, 30, [this] { rebuild(); });
    if (me.state() == MotionState::Fault || app_.jobState() == JobState::Fault)
        button(c, "Clear fault", 190, 180, 124, 30, [this] { report(app_.clearMotionFault()); rebuild(); }, 2);
}

// ---- first-run setup wizard ---------------------------------------------------------------------------

void Ui::buildWizard() {
    static const char* titles[8] = {"Welcome", "Device", "Machine profile", "Wi-Fi (optional)", "Storage check", "Calibration", "Test drawing", "All set"};
    const int step = clampT(wizardStep_, 0, 7);
    char title[40];
    snprintf(title, sizeof(title), "%d/8  %s", step + 1, titles[step]);
    header(title, false);
    lv_obj_t* c = content();
    lv_obj_t* text = uiNew(lv_label_create, c);
    lv_obj_set_pos(text, 10, 8);
    lv_obj_set_width(text, 300);
    lv_label_set_long_mode(text, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_font(text, &lv_font_montserrat_12, 0);
    const Settings& cur = app_.settings();
    auto setText = [text](const std::string& s) { lv_label_set_text(text, s.c_str()); };

    switch (step) {
        case 0:
            label(c, "Sketch-O-Tron", 10, 6, 300, &lv_font_montserrat_28, kAccent);
            lv_obj_set_pos(text, 10, 50);
            setText("An automatic drawing machine for the Etch A Sketch.\n\nThis short setup checks the device. Everything works on this touchscreen alone; Wi-Fi is optional and can be skipped.");
            break;
        case 1: {
            StorageUsage u = app_.library().usage();
            setText("Software: Sketch-O-Tron " + std::string(app_.version()) + "\nHardware: " + app_.hardwareProfile() + "\nStorage: " + formatBytes(u.total) +
                    " internal\nArtwork in the library: " + std::to_string(u.artworkCount));
            break;
        }
        case 2: {
            setText("Choose how this machine moves: the V3 hardware (A4988 drivers through the MCP23017), or the demonstration with simulated motors to try everything without it.");
            const auto& profiles = builtinMachineProfiles();
            for (size_t i = 0; i < profiles.size(); i++) {
                const bool active = cur.machine.driver == profiles[i].driver;
                button(c, profiles[i].name.c_str(), 10, 76 + static_cast<int>(i) * 44, 300, 38, [this, &profiles, i] {
                    Settings s = app_.settings();
                    s.machine.name = profiles[i].name;
                    s.machine.driver = profiles[i].driver;
                    report(app_.updateSettings(s));
                    rebuild();
                }, active ? 1 : 0);
            }
            break;
        }
        case 3: {
            NetworkLinkStatus n = app_.networkStatus();
            const bool page = pageAnswers(n);   // the address only while the page answers at it (SOT-NET-006)
            if (!n.supported) {
                setText("This device has no Wi-Fi. Nothing is missing: every function works from the touchscreen.");
            } else {
                setText("Wi-Fi lets a phone or computer upload images. It creates its own open network (no password, no internet). You can leave it off and turn it on later in Settings.");
                const bool on = cur.network.apEnabled;
                button(c, on ? "Wi-Fi is ON - turn off" : "Turn Wi-Fi on", 10, 96, 300, 40, [this, on] {
                    report(app_.setNetworkEnabled(!on));
                    rebuild();
                }, on ? 0 : 1);
                if (n.active) {   // two lines: one line does not fit the 320 px screen
                    label(c, "Network '" + n.ssid + "'", 10, 139, 300, &lv_font_montserrat_12, kAccent);
                    label(c, page ? "Address http://" + n.address : std::string("The page is starting. One moment."), 10, 154, 300, &lv_font_montserrat_12,
                          page ? kAccent : kWarn);
                }
            }
            break;
        }
        case 4: {
            StorageUsage u = app_.library().usage();
            const bool ok = u.total > 0 && u.free > 64 * 1024 && app_.library().problems().empty();
            setText(std::string(app_.platform().contentOnCard() ? "Memory card: " : "Internal storage: ") + formatBytes(u.total) + " total, " + formatBytes(u.free) + " free.\nArtwork: " + std::to_string(u.artworkCount) + ", jobs: " +
                    std::to_string(u.jobCount) + ".\n" + (app_.library().problems().empty() ? "No damaged files were found." : std::to_string(app_.library().problems().size()) + " damaged file(s) were skipped; see Diagnostics."));
            label(c, ok ? LV_SYMBOL_OK " Storage is working" : LV_SYMBOL_WARNING " Storage needs attention", 10, 110, 300, &lv_font_montserrat_16, ok ? kOk : kWarn);
            break;
        }
        case 5: {
            std::string s;
            if (!cur.machine.hasMotors()) s = "No motor hardware is configured, so there is nothing to calibrate. Drawing and jogging are unavailable; conversion, previews and jobs work.";
            else if (cur.machine.simulated()) s = "The motors are simulated. The scale (" + num(cur.machine.stepsPerUnitX) + " steps per unit) is a placeholder, not a calibration.";
            else s = cur.machine.calibrated ? "The machine reports a stored calibration." : "The machine is not calibrated.";
            setText(s + "\n\nPhysical calibration becomes available with the motor hardware.");
            label(c, cur.machine.calibrated ? "Calibrated" : "UNCALIBRATED", 10, 120, 300, &lv_font_montserrat_16, cur.machine.calibrated ? kOk : kWarn);
            break;
        }
        case 6: {
            const Workspace& ws = app_.workspace();
            if (app_.processing()) {
                setText("Generating a test drawing...");
            } else if (ws.hasPath) {
                lv_obj_set_width(text, 124);
                setText("This is the real path the stylus would follow, including the lines that join the parts.\n\n" + std::to_string(ws.stats.movements) + " movements, about " +
                        formatDuration(ws.estimatedSeconds) + ".");
                int saved = previewMode_;
                previewMode_ = 2;
                updatePreview();
                previewMode_ = saved;
                previewImg_ = grayImage(c, &preview_, &previewDsc_, 144, 8);
            } else {
                setText("Generate a demonstration drawing from the sample artwork to see how conversion and path planning work. Nothing moves.");
                button(c, "Generate test drawing", 10, 90, 300, 40, [this] {
                    const auto& arts = app_.library().artworks();
                    if (arts.empty()) {
                        toast("The library has no artwork to demonstrate with", kWarn);
                        return;
                    }
                    Status st = app_.selectArtwork(arts.back().id);
                    if (st.ok()) st = app_.applyProfile("Line Art");
                    if (st.ok()) startProcessing(true);
                    else report(st);
                    rebuild();
                }, 1);
            }
            break;
        }
        default:
            label(c, LV_SYMBOL_OK " Setup complete", 10, 6, 300, &lv_font_montserrat_20, kOk);
            lv_obj_set_pos(text, 10, 40);
            setText("To draw: choose artwork, prepare the drawing, erase the screen by shaking it, jog the stylus to the start, set the origin and start.\n\nIf power is lost during a drawing it is not resumed: you set a new origin and start again.");
            break;
    }
    if (step > 0) button(c, LV_SYMBOL_LEFT " Back", 10, 172, 110, 38, [this] {
        wizardStep_--;
        rebuild();
    });
    button(c, step == 7 ? "Finish" : (step == 3 ? "Next / Skip" : "Next " LV_SYMBOL_RIGHT), 200, 172, 110, 38, [this, step] {
        if (step == 7) {
            Settings s = app_.settings();
            s.system.firstRunDone = true;
            report(app_.updateSettings(s));
            wizardStep_ = 0;
            go(app_.settings().system.kiosk ? kioskHome() : Screen::Main);   // the simple mode follows the wizard
        } else {
            wizardStep_++;
            rebuild();
        }
    }, 1);
}

}  // namespace sot

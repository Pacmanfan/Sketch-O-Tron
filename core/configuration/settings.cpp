#include "configuration/settings.h"

#include <algorithm>
#include <cmath>

#include "common/util.h"

namespace sot {

namespace {
const char* kSettingsPath = "/cfg/settings";
const char* kProfilesPath = "/cfg/profiles";
const size_t kMaxUserProfiles = 24;

Status bad(const std::string& what) { return makeError(ErrorCode::InvalidArgument, what); }

// Typed readers: a present key must have the right type.
bool readNum(const Json& j, const char* key, double& v, Status& st) {
    if (!j.has(key)) return true;
    if (!j.get(key).isNumber()) { st = bad(std::string("Setting '") + key + "' must be a number"); return false; }
    v = j.get(key).asDouble();
    return true;
}
bool readInt(const Json& j, const char* key, int& v, Status& st) {
    double d = v;
    if (!readNum(j, key, d, st)) return false;
    if (d < -2e9 || d > 2e9) { st = bad(std::string("Setting '") + key + "' is out of range"); return false; }
    v = static_cast<int>(d);
    return true;
}
bool readBool(const Json& j, const char* key, bool& v, Status& st) {
    if (!j.has(key)) return true;
    if (!j.get(key).isBool()) { st = bad(std::string("Setting '") + key + "' must be true or false"); return false; }
    v = j.get(key).asBool();
    return true;
}
bool readStr(const Json& j, const char* key, std::string& v, Status& st) {
    if (!j.has(key)) return true;
    if (!j.get(key).isString()) { st = bad(std::string("Setting '") + key + "' must be text"); return false; }
    v = j.get(key).asString();
    return true;
}
}  // namespace

Status MachineProfile::validate() const {
    if (!isValidName(name)) return bad("Machine profile name is invalid");
    if (driver != "none" && driver != "simulated" && driver != kMcpDriver) return bad("Unknown motor driver '" + driver + "'");
    if (drawWidth < 50 || drawWidth > 20000 || drawHeight < 50 || drawHeight > 20000) return bad("Drawing size must be 50..20000 units");
    if (margin < 0 || 2 * margin > std::min(drawWidth, drawHeight) - 50)
        return bad("Margin must be 0.." + std::to_string(std::max((std::min(drawWidth, drawHeight) - 50) / 2, 0)) + " units");
    if (travelMinX > 0 || travelMinY > 0) return bad("Travel limits must include the origin");
    if (travelMaxX <= travelMinX || travelMaxY <= travelMinY) return bad("Travel limits are empty");
    if (travelMinX < -20000 || travelMinY < -20000 || travelMaxX > 20000 || travelMaxY > 20000) return bad("Travel limits must be within +-20000 units");
    if (!(stepsPerUnitX >= 0.05 && stepsPerUnitX <= 1000) || !(stepsPerUnitY >= 0.05 && stepsPerUnitY <= 1000)) return bad("Steps per unit must be 0.05..1000");
    if (!(mmPerUnit >= 0.01 && mmPerUnit <= 10)) return bad("Millimetres per unit must be 0.01..10");
    return Status::Ok();
}

void MachineProfile::unitsToSteps(double dx, double dy, int32_t& motorX, int32_t& motorY) const {
    const int32_t sx = static_cast<int32_t>(std::lround((invertX ? -dx : dx) * stepsPerUnitX));
    const int32_t sy = static_cast<int32_t>(std::lround((invertY ? -dy : dy) * stepsPerUnitY));
    motorX = swapXY ? sy : sx;
    motorY = swapXY ? sx : sy;
}

void MachineProfile::stepsToUnits(int32_t motorX, int32_t motorY, double& dx, double& dy) const {
    const double sx = swapXY ? motorY : motorX, sy = swapXY ? motorX : motorY;
    dx = sx / stepsPerUnitX;
    dy = sy / stepsPerUnitY;
    if (invertX) dx = -dx;
    if (invertY) dy = -dy;
}

Status MotionSettings::validate() const {
    if (!(maxSpeed >= 5 && maxSpeed <= 2000)) return bad("Maximum speed must be 5..2000 units/s");
    if (!(defaultSpeed >= 5 && defaultSpeed <= maxSpeed)) return bad("Default speed must be 5..maximum speed");
    if (!(acceleration >= 10 && acceleration <= 20000)) return bad("Acceleration must be 10..20000 units/s2");
    if (!(deceleration >= 10 && deceleration <= 20000)) return bad("Deceleration must be 10..20000 units/s2");
    if (smoothing < 0 || smoothing > 100) return bad("Movement smoothing must be 0..100");
    return Status::Ok();
}

Kinematics MotionSettings::kinematics(double speedFactor) const {
    Kinematics k;
    k.maxSpeed = clampT(defaultSpeed * speedFactor, 5.0, maxSpeed);
    k.accel = acceleration;
    k.decel = deceleration;
    k.minSpeed = std::min(k.maxSpeed, std::max(4.0, k.maxSpeed * 0.08));
    k.junctionDeviation = 0.05 + smoothing / 100.0 * 1.5;
    return k;
}

Json Settings::toJson() const {
    Json j = Json::object();
    j.set("version", version);
    j.set("system", Json::object().set("first_run_done", system.firstRunDone).set("kiosk", system.kiosk));
    Json m = Json::object();
    m.set("name", machine.name).set("driver", machine.driver);
    m.set("draw_width", machine.drawWidth).set("draw_height", machine.drawHeight).set("margin", machine.margin);
    m.set("travel_min_x", machine.travelMinX).set("travel_max_x", machine.travelMaxX);
    m.set("travel_min_y", machine.travelMinY).set("travel_max_y", machine.travelMaxY);
    m.set("invert_x", machine.invertX).set("invert_y", machine.invertY);
    m.set("steps_per_unit_x", machine.stepsPerUnitX).set("steps_per_unit_y", machine.stepsPerUnitY);
    m.set("swap_xy", machine.swapXY);
    m.set("calibrated", machine.calibrated);
    m.set("mm_per_unit", machine.mmPerUnit);
    j.set("machine", m);
    Json mo = Json::object();
    mo.set("max_speed", motion.maxSpeed).set("default_speed", motion.defaultSpeed);
    mo.set("acceleration", motion.acceleration).set("deceleration", motion.deceleration);
    mo.set("smoothing", motion.smoothing).set("hold_motors_when_idle", motion.holdMotorsWhenIdle);
    j.set("motion", mo);
    j.set("drawing", Json::object().set("profile", drawing.profile).set("quality", drawing.quality));
    j.set("display", Json::object().set("brightness", display.brightness).set("timeout_seconds", display.timeoutSeconds).set("theme", display.theme)
                           .set("touch_calibrated", display.touch.valid).set("touch_x_min", display.touch.xMin).set("touch_x_max", display.touch.xMax)
                           .set("touch_y_min", display.touch.yMin).set("touch_y_max", display.touch.yMax).set("touch_swap_xy", display.touch.swapXY)
                           .set("touch_invert_x", display.touch.invertX).set("touch_invert_y", display.touch.invertY));
    j.set("network", Json::object().set("ap_enabled", network.apEnabled).set("ssid", network.ssid));
    return j;
}

Status Settings::fromJson(const Json& j, Settings& out) {
    if (!j.isObject()) return bad("Settings must be an object");
    Settings s = out;   // unknown/missing keys keep the caller's values
    Status st;
    int version = kSettingsVersion;
    if (!readInt(j, "version", version, st)) return st;
    if (version < 1 || version > kSettingsVersion) return makeError(ErrorCode::Unsupported, "Unsupported settings version " + std::to_string(version));
    s.version = kSettingsVersion;
    const Json& sys = j.get("system");
    const Json& m = j.get("machine");
    const Json& mo = j.get("motion");
    const Json& dr = j.get("drawing");
    const Json& di = j.get("display");
    const Json& ne = j.get("network");
    for (const Json* sec : {&sys, &m, &mo, &dr, &di, &ne})
        if (!sec->isNull() && !sec->isObject()) return bad("Settings sections must be objects");
    bool ok = readBool(sys, "first_run_done", s.system.firstRunDone, st) && readBool(sys, "kiosk", s.system.kiosk, st) &&
              readStr(m, "name", s.machine.name, st) && readStr(m, "driver", s.machine.driver, st) &&
              readInt(m, "draw_width", s.machine.drawWidth, st) && readInt(m, "draw_height", s.machine.drawHeight, st) &&
              readInt(m, "margin", s.machine.margin, st) &&     // absent in files written before it: 0
              readInt(m, "travel_min_x", s.machine.travelMinX, st) && readInt(m, "travel_max_x", s.machine.travelMaxX, st) &&
              readInt(m, "travel_min_y", s.machine.travelMinY, st) && readInt(m, "travel_max_y", s.machine.travelMaxY, st) &&
              readBool(m, "invert_x", s.machine.invertX, st) && readBool(m, "invert_y", s.machine.invertY, st) &&
              readNum(m, "steps_per_unit_x", s.machine.stepsPerUnitX, st) && readNum(m, "steps_per_unit_y", s.machine.stepsPerUnitY, st) &&
              readBool(m, "swap_xy", s.machine.swapXY, st) &&   // absent in files written before it: false
              readBool(m, "calibrated", s.machine.calibrated, st) &&
              readNum(m, "mm_per_unit", s.machine.mmPerUnit, st) &&   // absent in files written before it: 0.25
              readNum(mo, "max_speed", s.motion.maxSpeed, st) && readNum(mo, "default_speed", s.motion.defaultSpeed, st) &&
              readNum(mo, "acceleration", s.motion.acceleration, st) && readNum(mo, "deceleration", s.motion.deceleration, st) &&
              readInt(mo, "smoothing", s.motion.smoothing, st) && readBool(mo, "hold_motors_when_idle", s.motion.holdMotorsWhenIdle, st) &&
              readStr(dr, "profile", s.drawing.profile, st) && readInt(dr, "quality", s.drawing.quality, st) &&
              readInt(di, "brightness", s.display.brightness, st) && readInt(di, "timeout_seconds", s.display.timeoutSeconds, st) &&
              readInt(di, "theme", s.display.theme, st) &&
              readBool(di, "touch_calibrated", s.display.touch.valid, st) && readInt(di, "touch_x_min", s.display.touch.xMin, st) &&
              readInt(di, "touch_x_max", s.display.touch.xMax, st) && readInt(di, "touch_y_min", s.display.touch.yMin, st) &&
              readInt(di, "touch_y_max", s.display.touch.yMax, st) && readBool(di, "touch_swap_xy", s.display.touch.swapXY, st) &&
              readBool(di, "touch_invert_x", s.display.touch.invertX, st) && readBool(di, "touch_invert_y", s.display.touch.invertY, st) &&
              readBool(ne, "ap_enabled", s.network.apEnabled, st) && readStr(ne, "ssid", s.network.ssid, st);
    if (!ok) return st;
    st = s.validate();
    if (!st.ok()) return st;
    out = s;
    return Status::Ok();
}

Status Settings::validate() const {
    Status st = machine.validate();
    if (!st.ok()) return st;
    st = motion.validate();
    if (!st.ok()) return st;
    if (!isValidName(drawing.profile)) return bad("Default conversion profile name is invalid");
    if (drawing.quality < 0 || drawing.quality > 2) return bad("Default quality must be 0..2");
    if (display.brightness < 5 || display.brightness > 100) return bad("Brightness must be 5..100");
    if (display.timeoutSeconds != 0 && (display.timeoutSeconds < 15 || display.timeoutSeconds > 3600)) return bad("Screen timeout must be 0 or 15..3600 seconds");
    if (display.theme != 0) return bad("Unknown theme");
    if (!display.touch.validate().ok()) return bad("Touch calibration range is not plausible");
    if (!isValidSsid(network.ssid)) return bad("Access point name must be 1..32 printable ASCII characters");
    return Status::Ok();
}

const std::vector<MachineProfile>& builtinMachineProfiles() {
    static const std::vector<MachineProfile> profiles = [] {
        std::vector<MachineProfile> v(3);
        v[0].name = "Demonstration (simulated motors)";
        v[0].driver = "simulated";
        v[1].name = "Hardware (not configured)";
        v[1].driver = "none";
        v[2].name = "V3 hardware (A4988 via MCP23017)";
        v[2].driver = kMcpDriver;
        return v;
    }();
    return profiles;
}

bool isValidSsid(const std::string& ssid) {
    if (ssid.empty() || ssid.size() > 32) return false;
    for (unsigned char c : ssid)
        if (c < 0x20 || c > 0x7E) return false;
    return true;
}

std::string wifiJoinText(const std::string& ssid) {
    std::string text = "WIFI:T:nopass;S:";
    text.reserve(text.size() + 2 * ssid.size() + 2);
    for (char c : ssid) {
        if (c == '\\' || c == ';' || c == ',' || c == ':' || c == '"') text += '\\';
        text += c;
    }
    text += ";;";
    return text;
}

Status SettingsStore::load() {
    problem_.clear();
    current_ = defaults_;
    if (!fs_.exists(kSettingsPath)) return Status::Ok();
    std::string payload;
    Status st = readSealed(fs_, kSettingsPath, payload);
    Json j;
    std::string perr;
    if (st.ok() && !Json::parse(payload, j, &perr)) st = makeError(ErrorCode::Corrupt, "Settings are not valid JSON: " + perr);
    Settings s = defaults_;
    if (st.ok()) st = Settings::fromJson(j, s);
    // Version 1 to 2: the line drawing became the default (ADR-000215). The
    // old default is replaced; a profile the owner chose is kept.
    if (st.ok() && j.get("version").asInt(kSettingsVersion) < 2 && s.drawing.profile == kDefaultProfileV1) s.drawing.profile = defaults_.drawing.profile;
    if (!st.ok()) {
        // Keep the unreadable file for inspection, fall back to safe defaults.
        fs_.rename(kSettingsPath, "/cfg/settings.bad");
        problem_ = "Stored settings could not be used (" + st.message + "). Defaults are active; the old file was kept as settings.bad.";
        return makeError(st.code, problem_);
    }
    current_ = s;
    return Status::Ok();
}

Status SettingsStore::save() {
    Status st = current_.validate();
    if (!st.ok()) return st;
    fs_.makeDir("/cfg");
    return writeSealed(fs_, kSettingsPath, current_.toJson().dump(true));
}

Status SettingsStore::update(const Settings& s) {
    Status st = s.validate();
    if (!st.ok()) return st;
    Settings previous = current_;
    current_ = s;
    current_.version = kSettingsVersion;
    st = save();
    if (!st.ok()) current_ = previous;
    return st;
}

Status SettingsStore::factoryReset() {
    current_ = defaults_;
    profiles_.clear();
    problem_.clear();
    if (fs_.exists(kProfilesPath)) fs_.remove(kProfilesPath);
    if (fs_.exists("/cfg/settings.bad")) fs_.remove("/cfg/settings.bad");
    return save();
}

Status SettingsStore::loadProfiles() {
    profiles_.clear();
    if (!fs_.exists(kProfilesPath)) return Status::Ok();
    std::string payload;
    Status st = readSealed(fs_, kProfilesPath, payload);
    if (!st.ok()) return st;
    Json j;
    if (!Json::parse(payload, j) || !j.isArray()) return makeError(ErrorCode::Corrupt, "Stored conversion profiles are damaged");
    for (const Json& item : j.items()) {
        ConversionSettings p;
        if (ConversionSettings::fromJson(item, p).ok() && !findBuiltinProfile(p.name)) profiles_.push_back(p);
    }
    return Status::Ok();
}

Status SettingsStore::saveProfile(const ConversionSettings& p) {
    if (!isValidName(p.name)) return bad("Invalid profile name");
    if (findBuiltinProfile(p.name)) return makeError(ErrorCode::Forbidden, "'" + p.name + "' is a built-in preset; save under a new name");
    if (!isCompatible(p.algorithm(), p.style())) return bad("The style cannot draw the selected algorithm");
    ConversionSettings copy = p;
    copy.builtin = false;
    std::vector<ConversionSettings> next = profiles_;
    bool replaced = false;
    for (auto& e : next)
        if (e.name == copy.name) { e = copy; replaced = true; }
    if (!replaced) {
        if (next.size() >= kMaxUserProfiles) return makeError(ErrorCode::StorageFull, "The profile list is full (" + std::to_string(kMaxUserProfiles) + ")");
        next.push_back(copy);
    }
    Json arr = Json::array();
    for (const auto& e : next) arr.push(e.toJson());
    fs_.makeDir("/cfg");
    Status st = writeSealed(fs_, kProfilesPath, arr.dump());
    if (st.ok()) profiles_.swap(next);
    return st;
}

Status SettingsStore::deleteProfile(const std::string& name) {
    if (findBuiltinProfile(name)) return makeError(ErrorCode::Forbidden, "Built-in presets cannot be deleted");
    std::vector<ConversionSettings> next;
    for (const auto& e : profiles_)
        if (e.name != name) next.push_back(e);
    if (next.size() == profiles_.size()) return makeError(ErrorCode::NotFound, "No such profile");
    Json arr = Json::array();
    for (const auto& e : next) arr.push(e.toJson());
    Status st = writeSealed(fs_, kProfilesPath, arr.dump());
    if (st.ok()) profiles_.swap(next);
    return st;
}

std::vector<ConversionSettings> SettingsStore::allProfiles() const {
    std::vector<ConversionSettings> all = builtinProfiles();
    all.insert(all.end(), profiles_.begin(), profiles_.end());
    return all;
}

bool SettingsStore::findProfile(const std::string& name, ConversionSettings& out) const {
    if (const ConversionSettings* b = findBuiltinProfile(name)) { out = *b; return true; }
    for (const auto& e : profiles_)
        if (e.name == name) { out = e; return true; }
    return false;
}

}  // namespace sot

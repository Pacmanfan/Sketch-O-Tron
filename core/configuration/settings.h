// Sketch-O-Tron — persistent configuration (section 16).
//
// One versioned, sealed JSON document with separate sections for system,
// machine profile, motion, drawing defaults, network and display. Loading
// validates every value; a corrupt or invalid file is kept aside as
// "settings.bad", safe defaults are used and the problem is reported —
// configuration is never silently discarded.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "common/json.h"
#include "common/status.h"
#include "hal/hal.h"
#include "image/settings.h"
#include "motion/profile.h"
#include "storage/filesystem.h"

namespace sot {

// Version 2 (ADR-000215): the algorithm line_drawing (8) may appear in the
// conversion settings, and the default conversion profile is "Lines". A
// version 1 file loads: a stored default profile that is still version 1's
// default, "Photograph", becomes "Lines" (SettingsStore::load); any other
// choice is kept. The next save writes version 2.
constexpr int kSettingsVersion = 2;
constexpr const char* kDefaultProfileV1 = "Photograph";

// Which stepper driver a machine profile uses.
//   "none"      no motor hardware configured: motion is unavailable.
//   "simulated" virtual motors (desktop simulator, on-device demonstration).
//   "mcp23017"  V3 hardware: two A4988 drivers whose STEP, DIR and ENABLE
//               come from an MCP23017 on the CYD's I2C bus, half step wired
//               at the drivers (ADR-000209, ADR-000210); available where the
//               platform provides it.
constexpr const char* kMcpDriver = "mcp23017";
struct MachineProfile {
    std::string name = "Demonstration (simulated motors)";
    std::string driver = "simulated";
    int drawWidth = 560;            // drawing area, drawing units
    int drawHeight = 400;
    // Drawing units kept clear at each edge of the drawing area: a safe zone
    // the stylus does not enter while drawing, so it never scrapes the
    // screen's edges. Converted pictures and the machine tests are laid out
    // inside it, and a job that enters it is refused (validateJobStream);
    // only the line from the origin (the area's top-left corner) into the
    // drawing and a last return to the origin cross it. 0 = none.
    int margin = 0;
    // Software travel limits in drawing units relative to the logical origin.
    int travelMinX = 0, travelMaxX = 560;
    int travelMinY = 0, travelMaxY = 400;
    // Scale and direction are per drawing axis (X right, Y down), whichever motor drives it.
    bool invertX = false, invertY = false;
    double stepsPerUnitX = 4.0, stepsPerUnitY = 4.0;
    // The motors are mounted the other way round: motor X turns the knob of the
    // drawing's Y axis and motor Y that of its X axis. Part of the machine's
    // assembly, set once through the settings API; not a touchscreen control.
    bool swapXY = false;
    bool calibrated = false;        // false until a physical calibration was stored
    // Millimetres on the paper per drawing unit: only for sizes the user
    // gives in millimetres (the shapes of the Manual screen, SOT-UI-005);
    // nothing else uses it and it does not change the frame. 0.25 (4 units per
    // mm) until set from a measured drawing; files without it load with 0.25.
    double mmPerUnit = 0.25;

    bool simulated() const { return driver == "simulated"; }
    bool hasMotors() const { return driver != "none"; }
    // Motor steps (motor X, motor Y) for a movement of (dx, dy) drawing units:
    // scale, direction and axis swap. Each axis is rounded to whole steps.
    void unitsToSteps(double dx, double dy, int32_t& motorX, int32_t& motorY) const;
    // The inverse: drawing units for (motorX, motorY) steps.
    void stepsToUnits(int32_t motorX, int32_t motorY, double& dx, double& dy) const;
    // Do two profiles map drawing units to motor steps differently?
    bool sameFrame(const MachineProfile& o) const {
        return stepsPerUnitX == o.stepsPerUnitX && stepsPerUnitY == o.stepsPerUnitY && invertX == o.invertX &&
               invertY == o.invertY && swapXY == o.swapXY && driver == o.driver;
    }
    // Range and consistency checks; an invalid profile never authorizes movement.
    Status validate() const;
};

struct MotionSettings {
    double maxSpeed = 120;          // drawing units per second
    double defaultSpeed = 90;
    double acceleration = 400;      // units/s^2
    double deceleration = 400;
    int smoothing = 40;             // 0..100: cornering tolerance
    bool holdMotorsWhenIdle = false;   // motor enable behaviour
    Status validate() const;
    // Kinematic limits in drawing units for a speed factor (quality profile).
    Kinematics kinematics(double speedFactor) const;
};

struct DrawingDefaults {
    std::string profile = "Lines";        // default conversion profile (version 1: "Photograph")
    int quality = 1;                       // Quality enum
};

struct DisplaySettings {
    int brightness = 80;            // percent
    int timeoutSeconds = 120;       // 0 = never dim
    int theme = 0;                  // 0 = graphite/amber (only theme in V1)
    TouchCalibration touch;         // made on the device (Settings, Display); invalid = built-in values
};

struct NetworkSettings {
    bool apEnabled = false;
    std::string ssid = "Sketch-O-Tron";
};

struct SystemSettings {
    bool firstRunDone = false;
    // Simple (kiosk) mode at power-on (SOT-UI-010). A file without the key
    // keeps this default, so stored settings of older firmware stay valid.
    bool kiosk = true;
};

struct Settings {
    int version = kSettingsVersion;
    SystemSettings system;
    MachineProfile machine;
    MotionSettings motion;
    DrawingDefaults drawing;
    DisplaySettings display;
    NetworkSettings network;

    Json toJson() const;
    // Strict: any invalid value fails the whole document.
    static Status fromJson(const Json& j, Settings& out);
    Status validate() const;
};

// The built-in machine profiles offered by the setup wizard and settings.
const std::vector<MachineProfile>& builtinMachineProfiles();

// Valid access point name: 1..32 printable ASCII characters.
bool isValidSsid(const std::string& ssid);

// The text of a QR code that joins a phone to the access point of that name
// (SOT-UI-011, REQ-CHAT-20261206-005): the common "WIFI:" form phone cameras
// read, `WIFI:T:nopass;S:<name>;;`, the name's `\ ; , : "` each preceded by a
// backslash. The access point is open (INetworkLink::start, SOT-SEC-001), so
// the type is "nopass" and there is no password field; the name is the one
// the network link reports. At most 82 characters for a valid name.
std::string wifiJoinText(const std::string& ssid);

class SettingsStore {
public:
    SettingsStore(IFileSystem& fs, const Settings& defaults) : fs_(fs), defaults_(defaults), current_(defaults) {}

    // Loads the stored settings. On a missing file the defaults are used (not
    // an error). On a corrupt/invalid file the defaults are used, the file is
    // preserved as settings.bad and the returned status describes the problem.
    Status load();
    Status save();
    // Validates and stores a full replacement.
    Status update(const Settings& s);
    // Restores defaults (keeps nothing). The caller confirms with the user.
    Status factoryReset();

    const Settings& get() const { return current_; }
    const Settings& defaults() const { return defaults_; }
    const std::string& loadProblem() const { return problem_; }

    // User conversion profiles (the built-in presets are not stored here and
    // cannot be overwritten).
    Status loadProfiles();
    const std::vector<ConversionSettings>& userProfiles() const { return profiles_; }
    Status saveProfile(const ConversionSettings& p);      // adds or replaces by name
    Status deleteProfile(const std::string& name);
    // Built-in first, then user profiles.
    std::vector<ConversionSettings> allProfiles() const;
    bool findProfile(const std::string& name, ConversionSettings& out) const;

private:
    IFileSystem& fs_;
    Settings defaults_;
    Settings current_;
    std::string problem_;
    std::vector<ConversionSettings> profiles_;
};

}  // namespace sot

// Sketch-O-Tron — Application Manager (section 4.1 A).
//
// Owns and coordinates every core subsystem and is the single entry point
// for both user interfaces: the touchscreen UI calls it directly, the
// browser API (core/network/api.h) translates requests into the same calls.
// Neither interface can reach the motion engine except through the
// validated operations below, so the UI and the browser always share one
// application state and one job model.
#pragma once
#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "common/status.h"
#include "configuration/settings.h"
#include "diagnostics/logger.h"
#include "drawing/planner.h"
#include "hal/hal.h"
#include "image/convert.h"
#include "jobs/job.h"
#include "jobs/job_state.h"
#include "jobs/path_store.h"
#include "motion/motion_engine.h"
#include "motion/sim_stepper.h"
#include "position/position_manager.h"
#include "storage/library.h"

namespace sot {

struct Platform {
    IFileSystem* fs = nullptr;         // required: the internal store (settings always live here)
    // Optional removable store (a memory card found at start-up). When set,
    // the artwork library, the jobs and the job history live on it instead
    // of the internal store; nothing is moved or deleted on either store.
    // Settings and the scratch files of a conversion are always on `fs`.
    // None: everything is on `fs`.
    IFileSystem* content = nullptr;
    IFileSystem* contentFs() const { return content ? content : fs; }
    bool contentOnCard() const { return content && content != fs; }
    IClock* clock = nullptr;           // required
    ISystem* system = nullptr;         // required
    IPowerMonitor* power = nullptr;    // optional (none: power status unavailable)
    INetworkLink* network = nullptr;   // optional (none: no Wi-Fi on this platform)
    ITaskRunner* tasks = nullptr;      // optional (none: processing runs inline)
    IDisplay* display = nullptr;       // optional
    ResourceLimits limits = ResourceLimits::desktop();
    Settings defaults;                 // platform defaults (e.g. machine profile)
    size_t simHistory = 200000;        // simulated-motor path history capacity
};

// Identity of whoever issues a motion command.
constexpr const char* kTouchController = "touch";

struct JobProgress {
    uint32_t done = 0;         // movements completed
    uint32_t total = 0;
    int percent = 0;
    double elapsedSeconds = 0;
    double remainingSeconds = 0;
    double speed = 0;          // drawing units per second
};

struct Notice {
    uint32_t seq = 0;          // changes with every new notice
    LogLevel level = LogLevel::Info;
    std::string text;
};

// The conversion being worked on: what the previews show.
struct Workspace {
    std::string artworkId;
    ConversionSettings settings;
    bool hasConversion = false;     // converted is valid
    bool hasPath = false;           // path, stats and estimate are valid
    Converted converted;            // tone = "before" (framed, adjusted), preview() = "after"
    PathStore path;                 // the actual connected path, drawing units (in memory or in a scratch file)
    PathStats stats;
    double estimatedSeconds = 0;
    int drawWidth = 0, drawHeight = 0;
    std::string savedJobId;         // set once this path is stored as a job
    std::string note;               // anything the device changed on its own (e.g. reduced detail)
    uint32_t revision = 0;          // bumps whenever the previews change
    double convertMs = 0, pathMs = 0;   // measured processing time
};

class Application {
public:
    explicit Application(const Platform& platform);
    ~Application();

    // Start-up sequence: storage, settings, interruption detection, motion
    // initialization with outputs disabled, optional access point.
    Status start();
    bool started() const { return started_; }
    // Cooperative main-loop work: finishes background processing, feeds the
    // motion queue of a running job, tracks job completion. Never blocks.
    void tick();
    // Motion context: produces due steps. Called from a task/timer on the
    // device and from the main loop in the simulator.
    void motionTick(uint32_t elapsedMicros);

    // ---- subsystems (read access for the UIs) -------------------------------------
    Logger& log() { return log_; }
    Library& library() { return library_; }
    SettingsStore& settingsStore() { return settings_; }
    const Settings& settings() const { return settings_.get(); }
    PositionManager& position() { return position_; }
    MotionEngine& motion() { return motion_; }
    SimStepperDriver& simDriver() { return sim_; }
    const Platform& platform() const { return p_; }
    const ResourceLimits& limits() const { return p_.limits; }

    // ---- artwork and conversion ------------------------------------------------------
    Status importArtwork(const uint8_t* data, size_t len, const std::string& name, ArtworkMeta& out);
    Status deleteArtwork(const std::string& id);
    // Makes an artwork the current one and loads its saved conversion settings.
    Status selectArtwork(const std::string& id);
    const Workspace& workspace() const { return ws_; }
    Status setWorkingSettings(const ConversionSettings& s);
    Status applyProfile(const std::string& profileName);
    // Starts conversion in the background; with `withPath` the drawing path,
    // statistics and time estimate are generated too. Completion is picked
    // up by tick(); see processing() / processingStatus().
    Status startProcessing(bool withPath);
    bool processing() const { return processing_.load(); }
    int processingPercent() const { return progress_.percent.load(); }
    void cancelProcessing();
    const Status& processingStatus() const { return processingStatus_; }
    // Stores the current conversion settings with the artwork.
    Status saveConversion();

    // ---- jobs -----------------------------------------------------------------------
    JobState jobState() const { return job_.state(); }
    const JobHeader& currentJob() const { return jobHeader_; }
    bool hasCurrentJob() const { return !jobHeader_.id.empty(); }
    // Saves the prepared path as a job (and the conversion with the artwork).
    Status saveJob(const std::string& name, std::string* jobIdOut = nullptr);
    // Loads a stored job as the current job (state Prepared).
    Status loadJob(const std::string& id);
    Status deleteJob(const std::string& id);
    Status clearJob();
    // Everything needed to start: stored and valid job, valid machine
    // settings, initialized motion, valid position, stylus at the origin,
    // drawing inside the travel limits. Ok moves the job to Ready.
    Status makeReady();
    // Why the job cannot start right now (ok when it can).
    Status startBlocker() const;
    Status startDrawing(const std::string& controller);
    Status pauseDrawing(const std::string& controller);
    Status resumeDrawing(const std::string& controller);
    // Stop is always accepted, from any controller.
    Status stopDrawing();
    JobProgress progress() const;
    bool drawingActive() const { return job_.active(); }

    // ---- manual control ----------------------------------------------------------------
    // Relative move in drawing units at speedPercent (5..100) of the maximum.
    Status jog(double dxUnits, double dyUnits, int speedPercent, const std::string& controller);
    Status goToOrigin(const std::string& controller);
    Status setOrigin(const std::string& controller);
    Status clearOrigin(const std::string& controller);
    bool atOrigin() const;

    // ---- control authority (section 15.2) -------------------------------------------------
    // One controller at a time may issue motion commands. The touchscreen can
    // always take control (back); a browser session must acquire it and is
    // refused while another controller was active within the hold time,
    // unless it explicitly forces the takeover. Control does not expire by
    // itself: an idle owner keeps it until someone else acquires it.
    Status acquireControl(const std::string& controller, bool force);
    void releaseControl(const std::string& controller);
    const std::string& controlOwner() const { return controlOwner_; }
    Status checkControl(const std::string& controller);

    // ---- settings / system ---------------------------------------------------------------
    // Validates and applies. Machine and motion changes are refused while drawing.
    Status updateSettings(const Settings& s);
    Status factoryReset();
    Status setNetworkEnabled(bool enabled);
    NetworkLinkStatus networkStatus() const;
    PowerStatus powerStatus() const;
    MemoryInfo memoryInfo() const;
    std::string hardwareProfile() const;
    const char* version() const;
    void requestRestart();
    // False while a drawing is active (section 18).
    bool sleepAllowed() const { return !drawingActive() && !motion_.moving(); }
    Status clearMotionFault();

    const Notice& notice() const { return notice_; }
    void notify(LogLevel level, const std::string& text);
    // Increments whenever something observable changed (UIs poll this).
    uint32_t revision() const { return revision_; }
    void touchRevision() { revision_++; }
    bool interruptedAtStartup() const { return interruptedAtStartup_; }
    uint64_t nowMs() const { return p_.clock->nowMs(); }

private:
    struct ProcessResult;
    static void processEntry(void* ctx);
    void runProcessing();
    void finishProcessing();
    void applyMachine();
    Kinematics stepKinematics(double speedFactor) const;
    void endRun(JobState finalState, const char* result);
    void feedMotion();
    Status requireIdleMotion() const;

    Platform p_;
    Logger log_;
    Library library_;
    SettingsStore settings_;
    PositionManager position_;
    MotionEngine motion_;
    SimStepperDriver sim_;
    NullStepperDriver nullDriver_;
    NullPowerMonitor nullPower_;
    InlineTaskRunner inlineRunner_;
    bool started_ = false;
    bool interruptedAtStartup_ = false;

    Workspace ws_;
    JobStateMachine job_;
    JobHeader jobHeader_;

    // background processing
    std::atomic<bool> processing_{false};
    std::atomic<bool> processingDone_{false};
    Progress progress_;
    std::unique_ptr<ProcessResult> pending_;
    Status processingStatus_;
    JobState stateBeforeProcessing_ = JobState::Empty;

    // execution
    std::unique_ptr<IReadStream> runStream_;
    JobPathReader runReader_;
    bool runFeedDone_ = false;
    uint32_t runTotal_ = 0;
    uint64_t runStartMs_ = 0, runPausedMs_ = 0, pauseStartMs_ = 0;
    double runCruiseSteps_ = 0;
    double runEstimate_ = 0;

    std::string controlOwner_;
    uint64_t controlActivityMs_ = 0;
    Notice notice_;
    uint32_t revision_ = 1;
    MotionState lastMotionState_ = MotionState::Uninitialized;
};

// Deterministic procedural sample artwork, so a device without Wi-Fi has
// something to draw (and the first-run wizard a test drawing).
struct SampleArtwork {
    const char* name;
    void (*render)(GrayImage& out);   // 240x172
};
const std::vector<SampleArtwork>& sampleArtworks();

}  // namespace sot

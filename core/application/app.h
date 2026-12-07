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

#include "common/arena.h"
#include "common/status.h"
#include "configuration/settings.h"
#include "diagnostics/logger.h"
#include "drawing/planner.h"
#include "drawing/shapes.h"
#include "drawing/test_patterns.h"
#include "hal/hal.h"
#include "image/convert.h"
#include "jobs/job.h"
#include "jobs/job_state.h"
#include "jobs/path_store.h"
#include "motion/motion_engine.h"
#include "motion/sim_stepper.h"
#include "position/position_manager.h"
#include "position/position_record.h"
#include "storage/gallery.h"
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
    // Optional: the platform's real motor driver, used by the "mcp23017"
    // machine profile (V3: A4988 drivers through the MCP23017, ADR-000209).
    // None: that profile reports the motor hardware as unavailable.
    IStepperDriver* hardwareStepper = nullptr;
};

// Identity of whoever issues a motion command.
constexpr const char* kTouchController = "touch";

// Who saves a job (Application::saveJob).
enum class JobSave { Normal = 0, Kiosk };
// Kiosk-managed jobs kept at most (ADR-000207); older eligible ones are removed.
constexpr size_t kKioskJobCap = 24;

// The outcome of the latest import (touchscreen upload screen: SOT-UI-011).
struct ImportEvent {
    uint32_t seq = 0;          // changes with every import attempt
    bool ok = true;
    std::string artworkId;     // the new artwork when ok
    std::string message;       // the reason when not ok
};

struct JobProgress {
    uint32_t done = 0;         // movements completed
    uint32_t total = 0;
    int percent = 0;
    double elapsedSeconds = 0;
    double remainingSeconds = 0;
    double speed = 0;          // drawing units per second
};

// A shape drawn around the stylus (SOT-UI-005, ADR-000223): the one being
// drawn, else the last one since start-up.
struct ShapeStatus {
    bool active = false;
    const char* result = "";       // "" none yet, "drawing", "completed", "stopped", "fault"
    ShapeKind kind = ShapeKind::Circle;
    double sizeMm = 0;
    double sizeUnits = 0;
    uint32_t done = 0;             // movements completed
    uint32_t total = 0;
    int percent = 0;
    double radiusLineUnits = 0;    // the radius line: the blank paper crossed (out once; drawn over again on the way back)
    double lengthUnits = 0;        // the whole path, the radius line both ways included
    double estimatedSeconds = 0;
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
    // The built-in gallery on the memory card (read-only; ADR-000212).
    const Gallery& gallery() const { return gallery_; }
    SettingsStore& settingsStore() { return settings_; }
    const Settings& settings() const { return settings_.get(); }
    PositionManager& position() { return position_; }
    MotionEngine& motion() { return motion_; }
    SimStepperDriver& simDriver() { return sim_; }
    const Platform& platform() const { return p_; }
    const ResourceLimits& limits() const { return p_.limits; }

    // ---- artwork and conversion ------------------------------------------------------
    Status importArtwork(const uint8_t* data, size_t len, const std::string& name, ArtworkMeta& out);
    const ImportEvent& lastImport() const { return lastImport_; }
    Status deleteArtwork(const std::string& id);
    // Makes an artwork the current one and loads its saved conversion settings.
    Status selectArtwork(const std::string& id);
    const Workspace& workspace() const { return ws_; }
    // The scratch arena (common/arena.h): when the limits ask for one
    // (ResourceLimits::scratchArenaBytes, the device), each conversion takes
    // it from the heap as one block once its task runs, places its images and
    // the line route's arrays in it, and gives it back when it ends, after
    // writing the images to the internal store: between conversions nothing
    // large is held, so the heap's largest block stays whole for the memory
    // card's mount (22.8 KB in one block) and the next conversion.
    ScratchArena& scratch() { return scratch_; }
    // Gives the arena's block back to the heap if it is still held, moving
    // any workspace image in it to the heap. False while a conversion runs.
    bool releaseScratch();
    // The conversion's "before" image (the framed, adjusted picture) or its
    // converted image (the mask, else the tone), read back from the
    // internal store when the conversion wrote it there.
    Status convertedImage(bool before, GrayImage& out) const;
    // Uses a gallery picture (SOT-GAL-003): its copy in the library (made by
    // the normal import the first time, linked as "gallery:<id>", with the
    // picture's recommended look saved as its conversion) becomes the current
    // artwork. The bundle itself is only read.
    Status useGalleryPicture(const std::string& galleryId, ArtworkMeta* out = nullptr);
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
    // JobSave::Kiosk (the simple mode, SOT-UI-013, ADR-000207) marks the job as
    // kiosk-managed and applies the retention rule: the picture's previous
    // kiosk job is replaced, at most kKioskJobCap kiosk jobs are kept, and when
    // storage is full the oldest eligible kiosk jobs make room. Protected jobs
    // (not kiosk-managed, or belonging to a favourite picture) are never
    // removed; when nothing eligible is left the save fails with the reason.
    // JobSave::Normal (full interface, browser) removes nothing.
    Status saveJob(const std::string& name, std::string* jobIdOut = nullptr, JobSave mode = JobSave::Normal);
    // True when the retention rule may remove this job.
    bool jobRemovableByKiosk(const std::string& id) const;
    // Loads a stored job as the current job (state Prepared).
    Status loadJob(const std::string& id);
    // Machine tests (SOT-MOT-009): stores the test pattern for the current
    // drawing area (within the travel limits) as the job "test-<name>", for
    // speed "test-speed-<slot+1>", replacing an earlier one, and returns its
    // id. It draws at the Fastest quality, so the default speed is its cruise.
    Status createTestJob(TestPattern pattern, const TestPatternOptions& options, std::string* idOut);
    Status deleteJob(const std::string& id);
    Status clearJob();
    // Everything needed to start: stored and valid job, valid machine
    // settings, initialized motion, valid position, stylus at the origin,
    // drawing inside the travel limits. Ok moves the job to Ready.
    Status makeReady();
    // Why the job cannot start right now (ok when it can). allowUnsavedPath
    // (the simple mode's Start button, which saves the path as it starts):
    // a generated but unsaved workspace path counts as the job and is checked
    // with its own size; every other check is the same.
    Status startBlocker(bool allowUnsavedPath = false) const;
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
    // Move while a button is held: one move in direction (dirX, dirY), each -1..1,
    // to the travel limit (with an origin) or the largest jog distance (without
    // one), at speedPercent. OutOfRange when already at the limit that way.
    // stopManual() on release decelerates it, so no step is lost.
    Status jogToward(int dirX, int dirY, int speedPercent, const std::string& controller);
    // Ends a manual movement with the configured deceleration. Never affects a drawing.
    void stopManual();
    Status goToOrigin(const std::string& controller);
    Status setOrigin(const std::string& controller);
    Status clearOrigin(const std::string& controller);
    bool atOrigin() const;

    // ---- shapes around the stylus (SOT-UI-005, ADR-000223) ----------------------------------
    // Draws a shape centred on the stylus as one continuous movement through
    // the motion queue, fed from tick() like a job's points but computed from
    // the shape's description (drawing/shapes.h) instead of read from a file:
    // out along the radius line, once around the outline, back along the same
    // line, so the stylus ends at the centre. The size is the shape's width in
    // millimetres (the machine's mm_per_unit) and it is drawn at the default
    // drawing quality's speed. Needs control, motors, a valid position, idle
    // motion and no drawing. Refused (OutOfRange, naming the largest size that
    // fits there) when any point would enter the edge safe zone or leave the
    // travel limits: a shape is never clipped. stopDrawing() and stopManual()
    // end it for good: a stopped or interrupted shape is never continued
    // (SOT-PROD-004); a restart during one leaves the position invalid (its
    // saved position is marked moving first, SOT-POS-003). No job, history or
    // run record is written.
    Status drawShape(ShapeKind kind, double sizeMm, const std::string& controller);
    // The size and place checks of drawShape (ok: it fits around the stylus now). Nothing moves.
    Status shapeFits(ShapeKind kind, double sizeMm) const;
    // The largest size in whole millimetres that fits around the stylus now;
    // 0 when none does or the position is not valid.
    int largestShapeMm(ShapeKind kind) const;
    bool shapeActive() const { return shapeActive_; }
    ShapeStatus shapeStatus() const;

    // The saved position (SOT-POS-003, ADR-000217): what /cfg/position on the
    // internal store holds now, and how many times it was written (or removed)
    // since start-up. A start restores it when it is a clean rest record of
    // the current machine profile; position().originSource() then says
    // "restored" until the origin is set again.
    const PositionRecord& savedPosition() const { return savedPosition_; }
    uint32_t positionWrites() const { return positionWrites_; }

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
    // The bytes of pixels a picture that is shown or served may take at this
    // moment (ADR-000229): the largest free block less 1 KB, and not more
    // than the free heap less what the main loop keeps for everything else
    // (8 KB, and the network's 8 KB while the Wi-Fi is on). Unlimited where
    // the platform reports no heap figures. pictureRoomOf: the same as a
    // PictureRoom whose context is the application.
    size_t pictureRoom() const;
    static size_t pictureRoomOf(void* application);
    // What the person can do when a picture has no room: one sentence that
    // names the cause they can change (a picture being prepared, the Wi-Fi,
    // else a restart). atDevice: the person stands at the touchscreen and
    // can switch the Wi-Fi off; the page's user (false) cannot, the page
    // lives on it, and is told to try again and then to restart.
    std::string memoryAdvice(bool atDevice = true) const;
    std::string hardwareProfile() const;
    const char* version() const;
    void requestRestart();
    // False while a drawing is active (section 18).
    bool sleepAllowed() const { return !drawingActive() && !shapeActive_ && !motion_.moving(); }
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
    // The workspace emptied (another picture, a job loaded, a reset) and its
    // converted images dropped, keeping the notes' buffers: they are reserved
    // once, at start-up, and filled in place, so that no conversion leaves a
    // string of its own on the heap (with the access point on, one landed in
    // the Picture screen's buffer's place and kept it from being made there
    // again, tmp/memtest/apcycle-e694f8e.log; REQ-CHAT-20261205-017).
    void resetWorkspace();
    void clearConverted();
    std::string reserveScratchFor(ProcessResult& job);
    std::atomic<size_t> wifiKeep_{0};   // heap the running conversion leaves to the network (kWifiHeapKeep while it is on)
    size_t canvasBytesFor(const ProcessResult& job, int width) const;
    Status prepareWorkingSource(std::string& path);
    // The picture behind an SVG's lines (the "before" view), read by the
    // conversion's task from the working copy into what is free then.
    Status readViewPicture(ProcessResult& job, GrayImage& picture, int& maxWorkingWidth);
    std::string lowerWorkingWidth(ProcessResult& job, const MemoryInfo& mem, bool checkMemory);
    void parkConverted(Converted& c);
    void removeParked();
    void applyMachine();
    Kinematics stepKinematics(double speedFactor) const;
    void endRun(JobState finalState, const char* result);
    void feedMotion();
    Status requireIdleMotion() const;
    // Shapes: the place and size checks (filling `path`), the feed from tick(), the end.
    Status prepareShape(ShapeKind kind, double sizeMm, ShapePath& path) const;
    bool shapeInside(const ShapePath& path) const;
    void feedShape();
    void endShape(const char* result);
    // The saved position (SOT-POS-003): restore at start-up, the "moving" mark
    // before a movement starts, the rest record from tick(), the write itself.
    void restorePosition();
    Status markMoving();
    void trackPosition();
    Status storePosition(const PositionRecord& r);
    ConversionSettings defaultConversion() const;
    // The "lines" look: the picture's own SVG lines (hasSvg) or the on-device
    // line drawing; every new picture's conversion (ADR-000215).
    ConversionSettings linesConversion(bool hasSvg) const;
    Status galleryCopy(const std::string& galleryId, ArtworkMeta& out);
    void linkSeededGalleryPictures();
    void refreshGalleryLineDrawings();
    bool sameStoredPicture(const std::string& artworkId, const std::string& galleryId);
    void seedArtwork();

    Platform p_;
    Logger log_;
    Library library_;
    Gallery gallery_;
    SettingsStore settings_;
    PositionManager position_;
    MotionEngine motion_;
    SimStepperDriver sim_;
    NullStepperDriver nullDriver_;
    NullPowerMonitor nullPower_;
    InlineTaskRunner inlineRunner_;
    // Before everything that may hold memory from it (the workspace, a
    // pending conversion), so it goes last.
    ScratchArena scratch_;
    std::string workSourceId_;   // the artwork whose picture is in the working copy (kWorkSource)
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

    // the shape being drawn (no point array: computed as the queue drains)
    ShapePath shape_;
    bool shapeActive_ = false;
    uint32_t shapeNext_ = 0;              // next point to queue
    int32_t shapeX0_ = 0, shapeY0_ = 0;   // the centre in motor steps
    double shapeCruise_ = 0;
    ShapeStatus shapeLast_;

    std::string controlOwner_;
    uint64_t controlActivityMs_ = 0;
    Notice notice_;
    ImportEvent lastImport_;
    uint32_t revision_ = 1;
    MotionState lastMotionState_ = MotionState::Uninitialized;
    // The saved position (SOT-POS-003): what the internal store holds.
    PositionRecord savedPosition_;
    bool savedPositionReadable_ = true;   // false: a damaged or unknown record, to be replaced
    bool restingSeen_ = false;            // at rest since restingSinceMs_
    uint64_t restingSinceMs_ = 0;
    uint64_t positionRetryMs_ = 0;        // after a failed write: not before this time
    uint32_t positionWrites_ = 0;
};

// Deterministic procedural sample artwork, so a device without Wi-Fi has
// something to draw (and the first-run wizard a test drawing).
struct SampleArtwork {
    const char* name;
    void (*render)(GrayImage& out);   // 240x172
};
const std::vector<SampleArtwork>& sampleArtworks();

}  // namespace sot

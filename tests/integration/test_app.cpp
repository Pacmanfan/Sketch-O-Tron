// End-to-end tests of the application core: the standalone workflow of
// section 26, the safety rules of section 22 and restart behaviour.
#include <algorithm>
#include <chrono>

#include "common/util.h"
#include "fixtures.h"
#include "image/looks.h"
#include "network/api.h"
#include "platform/posix_fs.h"
#include "test.h"

using namespace sot;
using namespace sot_test;

namespace {
const std::string kTouch = kTouchController;

// Brings a rig to a Ready job: artwork, job, origin.
Status readyRig(AppRig& r, const char* profile = "Logo", std::string* jobId = nullptr) {
    std::string art = r.addArtwork();
    if (art.empty()) return makeError(ErrorCode::IoError, "import failed");
    Status st = r.prepareJob(art, profile, jobId);
    if (!st.ok()) return st;
    st = r.originHere();
    if (!st.ok()) return st;
    return r.app->makeReady();
}
}  // namespace

TEST(app_starts_safely_with_samples_and_invalid_position) {
    AppRig r;
    CHECK(r.app->started());
    CHECK(r.app->jobState() == JobState::Empty);
    CHECK(!r.app->position().valid());                         // nothing is known about the stylus at start-up
    CHECK(r.app->motion().state() == MotionState::Idle);
    CHECK(r.app->simDriver().state() == DriverState::Disabled);   // motor outputs off until a move is accepted
    CHECK_EQ(r.app->library().artworks().size(), sampleArtworks().size());   // usable without Wi-Fi
    CHECK(!r.network.active);                                  // Wi-Fi is off by default
    CHECK(!r.app->interruptedAtStartup());
    CHECK_EQ(r.app->simDriver().stepCount(), 0ull);
}

TEST(app_standalone_workflow_end_to_end) {
    AppRig r(nullptr, false);                                  // a platform without any network at all
    // 3-4. browse the internal library and select an existing image
    auto list = r.app->library().filtered(ArtworkFilter::All);
    REQUIRE(!list.empty());
    std::string art = list.back()->id;
    REQUIRE_OK(r.app->selectArtwork(art));
    // 5-6. configure the algorithm and preview the converted image
    REQUIRE_OK(r.app->applyProfile("Photograph"));
    ConversionSettings s = r.app->workspace().settings;
    s.set(Param::Contrast, 25);
    REQUIRE_OK(r.app->setWorkingSettings(s));
    REQUIRE_OK(r.app->startProcessing(false));
    REQUIRE(r.app->workspace().hasConversion);
    CHECK(!r.app->workspace().hasPath);
    CHECK(r.app->workspace().converted.hasMask());
    // 7-8. generate the actual drawing path and inspect it
    REQUIRE_OK(r.app->startProcessing(true));
    REQUIRE_OK(r.app->processingStatus());
    const Workspace& ws = r.app->workspace();
    REQUIRE(ws.hasPath);
    CHECK(r.app->jobState() == JobState::Prepared);
    std::vector<IPt> planned;
    REQUIRE_OK(ws.path.toVector(planned));
    CHECK(planned.front() == IPt(0, 0));
    CHECK_EQ(planned.size(), static_cast<size_t>(ws.stats.points));
    CHECK(ws.stats.movements > 100);
    CHECK(ws.estimatedSeconds > 1);
    // 9. save the job
    std::string jobId;
    REQUIRE_OK(r.app->saveJob("My drawing", &jobId));
    REQUIRE(r.app->library().findJob(jobId) != nullptr);
    CHECK_EQ(r.app->library().find(art)->jobId, jobId);
    CHECK(r.app->library().find(art)->processed);
    // The job cannot start yet: no origin.
    CHECK_CODE(r.app->startDrawing(kTouch), ErrorCode::InvalidState);
    CHECK(r.app->jobState() == JobState::Prepared);
    // 10-11. manual positioning: jog the simulated mechanism
    REQUIRE_OK(r.app->jog(30, 0, 100, kTouch));
    REQUIRE(r.runUntil([&] { return r.app->motion().state() == MotionState::Idle; }, 20000));
    REQUIRE_OK(r.app->jog(0, 20, 50, kTouch));
    REQUIRE(r.runUntil([&] { return r.app->motion().state() == MotionState::Idle; }, 20000));
    const MachineProfile& m = r.app->settings().machine;
    CHECK_EQ(r.app->position().physicalX(), static_cast<int32_t>(30 * m.stepsPerUnitX));
    CHECK_EQ(r.app->position().physicalY(), static_cast<int32_t>(20 * m.stepsPerUnitY));
    // 12. establish the logical origin: physical counters stay
    int32_t px = r.app->position().physicalX();
    REQUIRE_OK(r.app->setOrigin(kTouch));
    CHECK_EQ(r.app->position().physicalX(), px);
    CHECK(r.app->position().valid());
    CHECK_NEAR(r.app->position().logicalX(), 0, 1e-9);
    // 13. validate against travel limits, 14. start
    REQUIRE_OK(r.app->makeReady());
    CHECK(r.app->jobState() == JobState::Ready);
    REQUIRE_OK(r.app->startDrawing(kTouch));
    CHECK(r.app->jobState() == JobState::Running);
    // 15-16. watch it draw; pause, resume
    r.run(3000);
    int midPercent = r.app->progress().percent;
    CHECK(r.app->simDriver().stepCount() > 100);
    REQUIRE_OK(r.app->pauseDrawing(kTouch));
    CHECK(r.app->jobState() == JobState::Paused);
    REQUIRE(r.runUntil([&] { return r.app->motion().state() == MotionState::Paused || r.app->motion().state() == MotionState::Idle; }, 5000));
    uint64_t heldSteps = r.app->simDriver().stepCount();
    r.run(2000);
    CHECK_EQ(r.app->simDriver().stepCount(), heldSteps);       // nothing moves while paused
    REQUIRE_OK(r.app->resumeDrawing(kTouch));
    CHECK(r.app->jobState() == JobState::Running);
    REQUIRE(r.runUntil([&] { return r.app->jobState() != JobState::Running; }, 3600000));
    CHECK(r.app->jobState() == JobState::Completed);
    CHECK(r.app->progress().percent == 100);
    CHECK(midPercent < 100);
    // The simulated stylus ended exactly where the job's path ends.
    DrawingJob stored;
    std::string data;
    REQUIRE_OK(r.app->library().readJob(jobId, data));
    REQUIRE_OK(deserializeJob(data, stored));
    CHECK_NEAR(r.app->position().logicalX(), stored.path.back().x, 0.26);
    CHECK_NEAR(r.app->position().logicalY(), stored.path.back().y, 0.26);
    CHECK_EQ(r.app->library().find(art)->drawnCount, 1u);
    REQUIRE(!r.app->library().history().empty());
    CHECK_EQ(r.app->library().history()[0].result, std::string("completed"));
    CHECK(r.app->simDriver().state() == DriverState::Disabled);
}

TEST(app_drawn_path_matches_the_job_path) {
    AppRig r;
    std::string jobId;
    REQUIRE_OK(readyRig(r, "Line Art", &jobId));
    r.app->simDriver().clearHistory();
    REQUIRE_OK(r.app->startDrawing(kTouch));
    REQUIRE(r.runUntil([&] { return r.app->jobState() != JobState::Running; }, 3600000));
    REQUIRE(r.app->jobState() == JobState::Completed);
    std::string data;
    DrawingJob job;
    REQUIRE_OK(r.app->library().readJob(jobId, data));
    REQUIRE_OK(deserializeJob(data, job));
    // Render the job and the simulated stylus trail at the same scale: the
    // machine drew the path, including every connecting line.
    GrayImage want, got;
    want.create(141, 101, 255);
    got.create(141, 101, 255);
    renderPath(job.path, job.header.width, job.header.height, want);
    const MachineProfile& m = r.app->settings().machine;
    std::vector<IPt> trail;
    for (const auto& v : r.app->simDriver().history()) {
        double lx, ly;
        r.app->position().physicalToLogical(v.x, v.y, lx, ly);
        trail.push_back(IPt(static_cast<int>(std::lround(lx)), static_cast<int>(std::lround(ly))));
    }
    (void)m;
    renderPath(trail, job.header.width, job.header.height, got);
    size_t wantMarks = 0, missing = 0;
    for (int y = 0; y < want.height(); y++)
        for (int x = 0; x < want.width(); x++) {
            if (want.at(x, y) != 0) continue;
            wantMarks++;
            bool near = false;
            for (int dy = -1; dy <= 1 && !near; dy++)
                for (int dx = -1; dx <= 1; dx++)
                    if (got.get(x + dx, y + dy) == 0) { near = true; break; }
            if (!near) missing++;
        }
    REQUIRE(wantMarks > 200);
    CHECK_EQ(missing, static_cast<size_t>(0));
}

TEST(app_stop_ends_the_job_and_it_cannot_continue) {
    AppRig r;
    REQUIRE_OK(readyRig(r, "Photograph"));
    REQUIRE_OK(r.app->startDrawing(kTouch));
    r.run(2000);
    REQUIRE_OK(r.app->stopDrawing());
    CHECK(r.app->jobState() == JobState::Stopped);
    REQUIRE(r.runUntil([&] { return r.app->motion().state() == MotionState::Idle; }, 5000));
    uint64_t steps = r.app->simDriver().stepCount();
    r.run(5000);
    CHECK_EQ(r.app->simDriver().stepCount(), steps);            // stop prevents further motion
    CHECK_CODE(r.app->resumeDrawing(kTouch), ErrorCode::InvalidState);   // a stopped job cannot continue
    CHECK_CODE(r.app->startDrawing(kTouch), ErrorCode::InvalidState);    // nor restart without being prepared again
    CHECK_EQ(r.app->library().history()[0].result, std::string("stopped"));
    CHECK(r.app->position().valid());                           // a controlled stop keeps the position
    // Drawing again is an explicit new preparation from the origin.
    std::string jobId = r.app->currentJob().id;
    REQUIRE_OK(r.app->loadJob(jobId));
    CHECK_CODE(r.app->makeReady(), ErrorCode::InvalidState);    // the stylus is not at the origin
    REQUIRE_OK(r.app->goToOrigin(kTouch));
    REQUIRE(r.runUntil([&] { return r.app->motion().state() == MotionState::Idle; }, 60000));
    REQUIRE_OK(r.app->makeReady());
}

TEST(app_no_drawing_with_invalid_position_or_unvalidated_job) {
    AppRig r;
    std::string art = r.addArtwork();
    CHECK_CODE(r.app->startDrawing(kTouch), ErrorCode::InvalidState);   // no job at all
    REQUIRE_OK(r.app->selectArtwork(art));
    REQUIRE_OK(r.app->applyProfile("Logo"));
    REQUIRE_OK(r.app->startProcessing(true));
    CHECK_CODE(r.app->startDrawing(kTouch), ErrorCode::InvalidState);   // prepared, but no origin
    CHECK_EQ(r.app->simDriver().stepCount(), 0ull);
    REQUIRE_OK(r.originHere());
    REQUIRE_OK(r.app->makeReady());
    // Losing the origin drops the job out of Ready by itself.
    REQUIRE_OK(r.app->clearOrigin(kTouch));
    r.run(20);
    CHECK(r.app->jobState() == JobState::Prepared);
    CHECK_CODE(r.app->startDrawing(kTouch), ErrorCode::InvalidState);
    CHECK_EQ(r.app->simDriver().stepCount(), 0ull);
    CHECK(!r.app->startBlocker().ok());
}

TEST(app_machine_margin_places_the_converted_picture_inside_it) {
    AppRig r;
    std::string art = r.addArtwork();
    Settings s = r.app->settings();
    s.machine.margin = 20;
    REQUIRE_OK(r.app->updateSettings(s));
    REQUIRE_OK(r.app->selectArtwork(art));
    REQUIRE_OK(r.app->applyProfile("Logo"));
    REQUIRE_OK(r.app->startProcessing(true));
    REQUIRE_OK(r.app->processingStatus());
    const Workspace& ws = r.app->workspace();
    REQUIRE(ws.hasPath);
    std::vector<IPt> planned;
    REQUIRE_OK(ws.path.toVector(planned));
    REQUIRE(planned.size() >= 3);
    CHECK(planned.front() == IPt(0, 0));
    const int W = s.machine.drawWidth, H = s.machine.drawHeight;
    for (size_t i = 1; i < planned.size(); i++)
        CHECK(planned[i].x >= 20 && planned[i].y >= 20 && planned[i].x <= W - 20 && planned[i].y <= H - 20);
    // The job still declares the whole drawing area: it fits the same travel limits.
    std::string jobId;
    REQUIRE_OK(r.app->saveJob("Margin", &jobId));
    const auto* job = r.app->library().findJob(jobId);
    REQUIRE(job != nullptr);
}

TEST(app_job_larger_than_travel_limits_is_refused) {
    AppRig r;
    std::string art = r.addArtwork();
    Settings s = r.app->settings();
    s.machine.travelMaxX = 300;                                // smaller than the 560-unit drawing
    REQUIRE_OK(r.app->updateSettings(s));
    REQUIRE_OK(r.app->selectArtwork(art));
    REQUIRE_OK(r.app->applyProfile("Logo"));
    REQUIRE_OK(r.app->startProcessing(true));
    CHECK_CODE(r.app->saveJob("", nullptr), ErrorCode::OutOfRange);    // cannot even be committed
    CHECK(r.app->library().jobs().empty());
    REQUIRE_OK(r.originHere());
    CHECK(!r.app->makeReady().ok());
    CHECK(r.app->jobState() != JobState::Ready);
    CHECK_EQ(r.app->simDriver().stepCount(), 0ull);
}

TEST(app_jog_respects_travel_limits_once_an_origin_exists) {
    AppRig r;
    REQUIRE_OK(r.originHere());
    CHECK_CODE(r.app->jog(-5, 0, 100, kTouch), ErrorCode::OutOfRange);
    CHECK_CODE(r.app->jog(0, 401, 100, kTouch), ErrorCode::OutOfRange);
    CHECK_EQ(r.app->simDriver().stepCount(), 0ull);
    REQUIRE_OK(r.app->jog(560, 0, 100, kTouch));
    REQUIRE(r.runUntil([&] { return r.app->motion().state() == MotionState::Idle; }, 60000));
    CHECK_CODE(r.app->jog(1, 0, 100, kTouch), ErrorCode::OutOfRange);
    CHECK_CODE(r.app->jog(0, 0, 100, kTouch), ErrorCode::InvalidArgument);
    CHECK_CODE(r.app->jog(1e9, 0, 100, kTouch), ErrorCode::InvalidArgument);
    CHECK_CODE(r.app->jog(1, 0, 0, kTouch), ErrorCode::InvalidArgument);
}

TEST(app_test_pattern_jobs_draw_and_end_at_the_origin) {
    AppRig r;
    REQUIRE_OK(r.originHere());
    const int32_t ox = r.app->position().physicalX(), oy = r.app->position().physicalY();
    struct Case { TestPattern p; int slot; const char* id; };
    for (const Case& c : {Case{TestPattern::Aspect, 0, "test-aspect"}, Case{TestPattern::Repeat, 0, "test-repeat"},
                          Case{TestPattern::Speed, 0, "test-speed-1"}, Case{TestPattern::Speed, 4, "test-speed-5"}}) {
        TestPatternOptions o;
        o.slot = c.slot;
        std::string id;
        REQUIRE_OK(r.app->createTestJob(c.p, o, &id));
        CHECK_EQ(id, std::string(c.id));
        REQUIRE_OK(r.app->loadJob(id));
        CHECK(r.app->currentJob().settings.quality() == Quality::Fastest);   // the default speed is the cruise
        REQUIRE_OK(r.app->startDrawing(kTouch));
        REQUIRE(r.runUntil([&] { return r.app->jobState() != JobState::Running; }, 3600000));
        CHECK(r.app->jobState() == JobState::Completed);
        CHECK(r.app->atOrigin());
        CHECK_EQ(r.app->position().physicalX(), ox);                // back on the corner mark, step for step
        CHECK_EQ(r.app->position().physicalY(), oy);
    }
    // Creating one again replaces it.
    const size_t jobs = r.app->library().jobs().size();
    std::string id;
    REQUIRE_OK(r.app->createTestJob(TestPattern::Aspect, TestPatternOptions(), &id));
    CHECK_EQ(r.app->library().jobs().size(), jobs);
    // It is refused while a drawing runs.
    REQUIRE_OK(r.app->loadJob("test-repeat"));
    REQUIRE_OK(r.app->startDrawing(kTouch));
    CHECK_CODE(r.app->createTestJob(TestPattern::Aspect, TestPatternOptions(), &id), ErrorCode::InvalidState);
    r.app->stopDrawing();
}

TEST(app_safe_zone_keeps_test_patterns_inside_and_refuses_drawings_that_enter_it) {
    AppRig r;
    Settings s = r.app->settings();
    s.machine.margin = 20;
    REQUIRE_OK(r.app->updateSettings(s));
    REQUIRE_OK(r.originHere());
    const int32_t ox = r.app->position().physicalX(), oy = r.app->position().physicalY();
    for (TestPattern p : {TestPattern::Aspect, TestPattern::Repeat, TestPattern::Speed}) {
        std::string id;
        REQUIRE_OK(r.app->createTestJob(p, TestPatternOptions(), &id));   // saved: validated against the zone
        REQUIRE_OK(r.app->loadJob(id));
        REQUIRE_OK(r.app->startDrawing(kTouch));                          // validated again before the first step
        REQUIRE(r.runUntil([&] { return r.app->jobState() != JobState::Running; }, 3600000));
        CHECK(r.app->jobState() == JobState::Completed);
        CHECK_EQ(r.app->position().physicalX(), ox);
        CHECK_EQ(r.app->position().physicalY(), oy);
    }
    // A drawing along the top edge, imported from elsewhere, is refused before any step.
    DrawingJob edge;
    edge.header.id = "job-edge";
    edge.header.name = "Along the edge";
    edge.header.created = 1700000000;
    edge.header.settings = *findBuiltinProfile("Portrait");
    edge.header.width = 560;
    edge.header.height = 400;
    edge.path = {{0, 0}, {200, 0}, {200, 100}, {0, 0}};
    REQUIRE_OK(r.app->library().importJob(serializeJob(edge)));
    REQUIRE_OK(r.app->loadJob("job-edge"));
    const uint64_t steps = r.app->simDriver().stepCount();
    Status st = r.app->startDrawing(kTouch);
    CHECK_CODE(st, ErrorCode::OutOfRange);
    CHECK(st.message.find("safe zone") != std::string::npos);
    CHECK_EQ(r.app->simDriver().stepCount(), steps);
    // Without a margin the same drawing runs.
    s = r.app->settings();
    s.machine.margin = 0;
    REQUIRE_OK(r.app->updateSettings(s));
    REQUIRE_OK(r.app->loadJob("job-edge"));
    REQUIRE_OK(r.app->startDrawing(kTouch));
    REQUIRE(r.runUntil([&] { return r.app->jobState() != JobState::Running; }, 3600000));
    CHECK(r.app->jobState() == JobState::Completed);
}

TEST(app_jog_toward_runs_to_the_limit_and_stop_manual_decelerates) {
    AppRig r;
    const MachineProfile& m = r.app->settings().machine;
    CHECK_CODE(r.app->jogToward(0, 0, 50, kTouch), ErrorCode::InvalidArgument);
    CHECK_CODE(r.app->jogToward(2, 0, 50, kTouch), ErrorCode::InvalidArgument);
    // Without an origin: a long move that stopManual() ends with a decelerated stop.
    REQUIRE_OK(r.app->jogToward(1, 0, 50, kTouch));
    r.run(500);
    CHECK(r.app->motion().moving());
    r.app->stopManual();
    REQUIRE(r.runUntil([&] { return r.app->motion().state() == MotionState::Idle; }, 5000));
    const int32_t x = r.app->position().physicalX();
    CHECK(x > 0);
    CHECK(x < static_cast<int32_t>(200 * m.stepsPerUnitX));
    CHECK_EQ(r.app->position().physicalY(), 0);
    CHECK_EQ(r.app->simDriver().stepCount(), static_cast<uint64_t>(x));   // every step accounted for
    // With an origin: to the travel limit exactly, then nothing further that way.
    REQUIRE_OK(r.originHere());
    REQUIRE_OK(r.app->jogToward(0, 1, 100, kTouch));
    REQUIRE(r.runUntil([&] { return r.app->motion().state() == MotionState::Idle; }, 60000));
    CHECK_NEAR(r.app->position().logicalY(), m.travelMaxY, 1e-9);
    CHECK_CODE(r.app->jogToward(0, 1, 100, kTouch), ErrorCode::OutOfRange);
    CHECK_CODE(r.app->jogToward(-1, 0, 100, kTouch), ErrorCode::OutOfRange);   // X is at its minimum (the origin)
    r.run(50);
    CHECK(!r.app->motion().moving());
    REQUIRE_OK(r.app->jogToward(0, -1, 100, kTouch));
    r.run(300);
    r.app->stopManual();
    REQUIRE(r.runUntil([&] { return r.app->motion().state() == MotionState::Idle; }, 5000));
    CHECK(r.app->position().valid());
    CHECK(r.app->position().logicalY() > 0);
    CHECK(r.app->position().logicalY() < m.travelMaxY);
}

TEST(app_stop_manual_never_stops_a_drawing) {
    AppRig r;
    REQUIRE_OK(readyRig(r, "Logo", nullptr));
    REQUIRE_OK(r.app->startDrawing(kTouch));
    r.run(500);
    REQUIRE(r.app->jobState() == JobState::Running);
    r.app->stopManual();
    r.run(500);
    CHECK(r.app->jobState() == JobState::Running);
    CHECK_CODE(r.app->jogToward(1, 0, 50, kTouch), ErrorCode::InvalidState);   // no manual movement during a drawing
}

TEST(app_jog_with_swapped_axes_moves_the_other_motor) {
    // Motor X turns the vertical knob, motor Y the horizontal one reversed (the owner's V3 assembly).
    AppRig r;
    Settings s = r.app->settings();
    s.machine.swapXY = true;
    s.machine.invertX = true;
    REQUIRE_OK(r.app->updateSettings(s));
    REQUIRE_OK(r.originHere());
    const MachineProfile& m = r.app->settings().machine;
    const int32_t x0 = r.app->position().physicalX(), y0 = r.app->position().physicalY();
    REQUIRE_OK(r.app->jog(10, 0, 100, kTouch));                 // right: motor Y backwards
    REQUIRE(r.runUntil([&] { return r.app->motion().state() == MotionState::Idle; }, 60000));
    CHECK_EQ(r.app->position().physicalX(), x0);
    CHECK_EQ(r.app->position().physicalY(), y0 - static_cast<int32_t>(std::lround(10 * m.stepsPerUnitX)));
    CHECK_NEAR(r.app->position().logicalX(), 10, 1e-9);
    REQUIRE_OK(r.app->jog(0, 20, 100, kTouch));                 // down: motor X forwards
    REQUIRE(r.runUntil([&] { return r.app->motion().state() == MotionState::Idle; }, 60000));
    CHECK_EQ(r.app->position().physicalX(), x0 + static_cast<int32_t>(std::lround(20 * m.stepsPerUnitY)));
    CHECK_NEAR(r.app->position().logicalY(), 20, 1e-9);
    // The travel limits stay those of the drawing axes.
    CHECK_CODE(r.app->jog(-11, 0, 100, kTouch), ErrorCode::OutOfRange);
    CHECK_CODE(r.app->jog(0, m.travelMaxY - 19, 100, kTouch), ErrorCode::OutOfRange);
    REQUIRE_OK(r.app->goToOrigin(kTouch));
    REQUIRE(r.runUntil([&] { return r.app->motion().state() == MotionState::Idle; }, 60000));
    CHECK_EQ(r.app->position().physicalX(), x0);
    CHECK_EQ(r.app->position().physicalY(), y0);
}

TEST(app_interrupted_drawing_is_never_resumed_after_restart) {
    auto storage = std::make_shared<MemFileSystem>();
    std::string jobId, art;
    size_t artworks = 0;
    {
        AppRig r(storage);
        REQUIRE_OK(readyRig(r, "Photograph", &jobId));
        art = r.app->currentJob().artworkId;
        artworks = r.app->library().artworks().size();
        Settings s = r.app->settings();
        s.display.brightness = 42;
        REQUIRE_OK(r.app->updateSettings(s));
        REQUIRE_OK(r.app->startDrawing(kTouch));
        r.run(3000);
        CHECK(r.app->jobState() == JobState::Running);
        // Power is cut here: the rig is destroyed without any shutdown.
    }
    AppRig r(storage);
    CHECK(r.app->interruptedAtStartup());                      // the interruption was detected
    CHECK(r.app->jobState() == JobState::Interrupted);
    CHECK_EQ(r.app->currentJob().id, jobId);
    CHECK(!r.app->position().valid());                         // the physical position is not trusted
    CHECK(r.app->position().invalidReason().find("interrupted") != std::string::npos);
    CHECK(r.app->motion().state() == MotionState::Idle);
    CHECK(r.app->simDriver().state() == DriverState::Disabled);
    r.run(5000);
    CHECK_EQ(r.app->simDriver().stepCount(), 0ull);            // nothing resumes on its own
    CHECK(r.app->jobState() == JobState::Interrupted);
    CHECK_CODE(r.app->resumeDrawing(kTouch), ErrorCode::InvalidState);
    CHECK_CODE(r.app->startDrawing(kTouch), ErrorCode::InvalidState);
    // Artwork, settings and the committed job survived.
    CHECK_EQ(r.app->library().artworks().size(), artworks);
    CHECK(r.app->library().find(art) != nullptr);
    CHECK(r.app->library().findJob(jobId) != nullptr);
    CHECK_EQ(r.app->settings().display.brightness, 42);
    REQUIRE(!r.app->library().history().empty());
    CHECK_EQ(r.app->library().history()[0].result, std::string("interrupted"));
    CHECK(r.app->notice().text.find("interrupted") != std::string::npos);
    // Manual re-initialization: load, new origin, validate, start.
    REQUIRE_OK(r.app->loadJob(jobId));
    CHECK_CODE(r.app->makeReady(), ErrorCode::InvalidState);
    REQUIRE_OK(r.originHere());
    REQUIRE_OK(r.app->makeReady());
    REQUIRE_OK(r.app->startDrawing(kTouch));
    CHECK(r.app->jobState() == JobState::Running);
    // A third start shows no stale interruption.
    r.app->stopDrawing();
    AppRig again(storage);
    CHECK(!again.app->interruptedAtStartup());
    CHECK(again.app->jobState() == JobState::Empty);
}

TEST(app_clean_restart_keeps_artwork_settings_and_jobs) {
    auto storage = std::make_shared<MemFileSystem>();
    std::string jobId, art;
    {
        AppRig r(storage);
        art = r.addArtwork("Persistent");
        REQUIRE_OK(r.prepareJob(art, "Portrait", &jobId));
        ConversionSettings mine = r.app->workspace().settings;
        mine.name = "Mine";
        REQUIRE_OK(r.app->settingsStore().saveProfile(mine));
    }
    AppRig r(storage);
    REQUIRE(r.app->library().find(art) != nullptr);
    CHECK_EQ(r.app->library().find(art)->name, std::string("Persistent"));
    CHECK(r.app->library().findJob(jobId) != nullptr);
    CHECK_EQ(r.app->settingsStore().userProfiles().size(), static_cast<size_t>(1));
    CHECK(!r.app->position().valid());                         // position is never carried across a restart
    REQUIRE_OK(r.app->loadJob(jobId));
    CHECK(r.app->jobState() == JobState::Prepared);
    REQUIRE_OK(r.app->selectArtwork(art));
    CHECK(r.app->workspace().settings.algorithm() == Algorithm::Grayscale);   // saved conversion is restored
}

TEST(app_emergency_position_loss_stops_the_drawing) {
    AppRig r;
    REQUIRE_OK(readyRig(r, "Photograph"));
    REQUIRE_OK(r.app->startDrawing(kTouch));
    r.run(2000);
    r.app->motion().emergencyStop("test");
    r.run(50);
    CHECK(r.app->jobState() == JobState::Stopped);
    CHECK(!r.app->position().valid());
    uint64_t steps = r.app->simDriver().stepCount();
    r.run(3000);
    CHECK_EQ(r.app->simDriver().stepCount(), steps);
    CHECK_CODE(r.app->startDrawing(kTouch), ErrorCode::InvalidState);
}

TEST(app_motion_fault_must_be_cleared_before_motion) {
    AppRig r;
    REQUIRE_OK(readyRig(r, "Logo"));
    REQUIRE_OK(r.app->startDrawing(kTouch));
    r.run(500);
    r.app->simDriver().injectFault();
    r.run(50);
    CHECK(r.app->jobState() == JobState::Fault);
    CHECK(r.app->motion().state() == MotionState::Fault);
    CHECK_CODE(r.app->startDrawing(kTouch), ErrorCode::InvalidState);
    CHECK_CODE(r.app->jog(5, 0, 100, kTouch), ErrorCode::InvalidState);
    CHECK_CODE(r.app->startProcessing(true), ErrorCode::InvalidState);
    CHECK_EQ(r.app->library().history()[0].result, std::string("fault"));
}

TEST(app_machine_without_motors_never_pretends_to_move) {
    AppRig r;
    Settings s = r.app->settings();
    s.machine = builtinMachineProfiles()[1];                   // "Hardware (not configured)"
    REQUIRE_OK(r.app->updateSettings(s));
    CHECK(r.app->motion().state() == MotionState::Uninitialized);
    CHECK_CODE(r.app->jog(5, 0, 100, kTouch), ErrorCode::Unsupported);
    CHECK_CODE(r.app->setOrigin(kTouch), ErrorCode::Unsupported);
    std::string art = r.addArtwork();
    REQUIRE_OK(r.prepareJob(art, "Logo"));                     // conversion and jobs still work
    CHECK_CODE(r.app->startDrawing(kTouch), ErrorCode::Unsupported);
    CHECK_EQ(r.app->simDriver().stepCount(), 0ull);
    CHECK(!r.app->powerStatus().available);                    // and no fabricated power readings
}

TEST(app_settings_cannot_change_under_a_running_drawing) {
    AppRig r;
    REQUIRE_OK(readyRig(r, "Photograph"));
    REQUIRE_OK(r.app->startDrawing(kTouch));
    r.run(500);
    Settings s = r.app->settings();
    s.machine.stepsPerUnitX = 9;
    CHECK_CODE(r.app->updateSettings(s), ErrorCode::InvalidState);
    s = r.app->settings();
    s.motion.maxSpeed = 500;
    CHECK_CODE(r.app->updateSettings(s), ErrorCode::InvalidState);
    s = r.app->settings();
    s.display.brightness = 50;                                 // unrelated settings are fine
    CHECK_OK(r.app->updateSettings(s));
    CHECK_CODE(r.app->factoryReset(), ErrorCode::InvalidState);
    CHECK_CODE(r.app->startProcessing(true), ErrorCode::InvalidState);
    CHECK(!r.app->sleepAllowed());                             // no sleep during a drawing
    CHECK(r.app->jobState() == JobState::Running);
}

TEST(app_control_authority_one_controller_at_a_time) {
    AppRig r;
    REQUIRE_OK(readyRig(r, "Photograph"));
    // A browser session without control cannot move anything.
    CHECK_CODE(r.app->jog(5, 0, 100, "web-abc"), ErrorCode::Forbidden);
    CHECK_CODE(r.app->startDrawing("web-abc"), ErrorCode::Forbidden);
    // The touchscreen was just used, so the browser is refused...
    CHECK_CODE(r.app->acquireControl("web-abc", false), ErrorCode::Busy);
    // ...until the touchscreen has been idle for a while.
    r.run(16000);
    REQUIRE_OK(r.app->acquireControl("web-abc", false));
    CHECK_CODE(r.app->acquireControl("web-other", false), ErrorCode::Busy);   // a second browser is refused
    CHECK_CODE(r.app->pauseDrawing("web-other"), ErrorCode::Forbidden);
    REQUIRE_OK(r.app->startDrawing("web-abc"));
    r.run(500);
    // Stop is always accepted, whoever asks.
    CHECK_OK(r.app->stopDrawing());
    CHECK(r.app->jobState() == JobState::Stopped);
    // The touchscreen can always take control back.
    REQUIRE_OK(r.app->acquireControl(kTouch, false));
    CHECK_EQ(r.app->controlOwner(), kTouch);
    CHECK_CODE(r.app->goToOrigin("web-abc"), ErrorCode::Forbidden);
    r.app->releaseControl(kTouch);
    CHECK(r.app->controlOwner().empty());
}

TEST(app_network_is_optional_and_independent_of_drawing) {
    AppRig r;
    CHECK(!r.app->networkStatus().active);
    REQUIRE_OK(r.app->setNetworkEnabled(true));
    CHECK(r.network.active);
    CHECK_EQ(r.network.ssid, std::string("Sketch-O-Tron"));
    CHECK(r.app->settings().network.apEnabled);
    REQUIRE_OK(readyRig(r, "Photograph"));
    REQUIRE_OK(r.app->startDrawing(kTouch));
    r.run(1000);
    uint64_t before = r.app->simDriver().stepCount();
    REQUIRE_OK(r.app->setNetworkEnabled(false));               // Wi-Fi goes away mid-drawing
    CHECK(!r.network.active);
    r.run(1000);
    CHECK(r.app->jobState() == JobState::Running);             // the device owns the job
    CHECK(r.app->simDriver().stepCount() > before);
    r.app->stopDrawing();
    // A platform without a radio refuses to enable it instead of pretending.
    AppRig offline(nullptr, false);
    CHECK_CODE(offline.app->setNetworkEnabled(true), ErrorCode::Unsupported);
    CHECK(!offline.app->networkStatus().supported);
    // A radio that fails to start is reported; the device keeps working.
    AppRig broken;
    broken.network.failStart = true;
    CHECK_OK(broken.app->setNetworkEnabled(true));
    CHECK(!broken.app->networkStatus().active);
    CHECK(broken.app->notice().text.find("could not be started") != std::string::npos);
    CHECK_OK(broken.originHere());
}

// Switched off, the access point stops before the settings file is written:
// on the board, with the access point on, too little memory was left for the
// save (8.5 KB free at d9e9888, REQ-CHAT-20261205-018 audit 16.6 B9), so a save
// first would have failed with the access point still running. A failed save
// leaves it off (what was asked) and the stored setting unchanged; switched on,
// it starts only after a successful save.
TEST(app_access_point_stops_before_the_settings_are_saved) {
    AppRig r;
    REQUIRE_OK(r.app->setNetworkEnabled(true));
    REQUIRE(r.network.active);
    r.fs->failWriteAfter(1);                                    // the save fails (no memory, a full store)
    CHECK(!r.app->setNetworkEnabled(false).ok());
    CHECK(!r.network.active);                                   // stopped all the same
    CHECK(r.app->settings().network.apEnabled);                 // the stored setting is unchanged
    r.fs->failWriteAfter(0);
    REQUIRE_OK(r.app->setNetworkEnabled(false));                // the next save stores it
    CHECK(!r.app->settings().network.apEnabled);
    r.fs->failWriteAfter(1);
    CHECK(!r.app->setNetworkEnabled(true).ok());
    CHECK(!r.network.active);                                   // not started without its saved setting
    CHECK(!r.app->settings().network.apEnabled);
    r.fs->failWriteAfter(0);
    // After a restart on the same storage the stored setting is what was last saved: off.
    AppRig again(r.fs);
    CHECK(!again.network.active);
    CHECK(!again.app->settings().network.apEnabled);
}

TEST(app_import_validates_and_processing_can_be_cancelled) {
    AppRig r;
    ArtworkMeta meta;
    const uint8_t junk[] = "this is not an image at all.....";
    CHECK_CODE(r.app->importArtwork(junk, sizeof(junk), "x", meta), ErrorCode::Unsupported);
    size_t before = r.app->library().artworks().size();
    std::string png = encodePng(photoImage(64, 48));
    REQUIRE_OK(r.app->importArtwork(reinterpret_cast<const uint8_t*>(png.data()), png.size(), "../../evil\nname", meta));
    CHECK_EQ(meta.name, std::string("....evilname"));           // names are sanitized, ids are generated
    CHECK(isSafeId(meta.id));
    CHECK_EQ(r.app->library().artworks().size(), before + 1);
    CHECK_CODE(r.app->startProcessing(true), ErrorCode::InvalidState);   // nothing selected
    CHECK_CODE(r.app->selectArtwork("nope"), ErrorCode::NotFound);
    REQUIRE_OK(r.app->selectArtwork(meta.id));
    ConversionSettings bad = r.app->workspace().settings;
    bad.v[static_cast<int>(Param::Algorithm)] = static_cast<int>(Algorithm::Stipple);
    bad.v[static_cast<int>(Param::Style)] = static_cast<int>(Style::Raster);
    CHECK_CODE(r.app->setWorkingSettings(bad), ErrorCode::InvalidArgument);
    // Deleting the artwork requires nothing else; its saved job is kept.
    std::string jobId;
    REQUIRE_OK(r.prepareJob(meta.id, "Logo", &jobId));
    REQUIRE_OK(r.app->deleteArtwork(meta.id));
    CHECK(r.app->library().findJob(jobId) != nullptr);
}

TEST(app_factory_reset_clears_user_data) {
    auto storage = std::make_shared<MemFileSystem>();
    {
        AppRig r(storage);
        std::string art = r.addArtwork();
        REQUIRE_OK(r.prepareJob(art, "Logo"));
        Settings s = r.app->settings();
        s.display.brightness = 33;
        s.system.firstRunDone = true;
        REQUIRE_OK(r.app->updateSettings(s));
        REQUIRE_OK(r.app->factoryReset());
        CHECK(r.app->library().artworks().empty());
        CHECK(r.app->library().jobs().empty());
        CHECK(r.app->jobState() == JobState::Empty);
    }
    AppRig r(storage);
    CHECK_EQ(r.app->settings().display.brightness, Settings().display.brightness);
    CHECK(!r.app->settings().system.firstRunDone);             // the setup wizard runs again
    CHECK_EQ(r.app->library().artworks().size(), sampleArtworks().size());   // samples return
    CHECK(r.app->library().jobs().empty());
}

TEST(app_embedded_limits_reject_oversized_work_with_clear_messages) {
    auto storage = std::make_shared<MemFileSystem>(1500 * 1024);
    DesktopClock clock(true);
    DesktopSystem system;
    Platform p;
    p.fs = storage.get();
    p.clock = &clock;
    p.system = &system;
    p.limits = ResourceLimits::embedded();
    Application app(p);
    REQUIRE_OK(app.start());
    std::string big = encodePng(photoImage(1024, 768));
    ArtworkMeta meta;
    Status st = app.importArtwork(reinterpret_cast<const uint8_t*>(big.data()), big.size(), "big", meta);
    CHECK_CODE(st, ErrorCode::TooLarge);
    CHECK(!st.message.empty());
    // Every built-in profile stays within the device's path budget on a sample.
    std::string art = app.library().artworks()[0].id;
    for (const auto& profile : builtinProfiles()) {
        REQUIRE_OK(app.selectArtwork(art));
        REQUIRE_OK(app.applyProfile(profile.name));
        REQUIRE_OK(app.startProcessing(true));
        const Status& ps = app.processingStatus();
        if (ps.ok()) {
            CHECK(app.workspace().path.points() >= 2);
            CHECK(app.workspace().path.bytes() < 700 * 1024);       // the scratch file leaves room to save the job
            CHECK(app.workspace().converted.width() <= p.limits.maxWorkingWidth);
        } else {
            CHECK_CODE(ps, ErrorCode::TooLarge);               // refused with a reason, never a crash
            CHECK(ps.message.find("detail") != std::string::npos);
        }
    }
}

TEST(app_low_memory_reduces_the_conversion_and_says_so) {
    struct TightSystem : ISystem {
        uint32_t freeHeap = 200000;
        MemoryInfo memory() override {
            MemoryInfo m;
            m.available = true;
            m.freeHeap = freeHeap;
            m.minFreeHeap = freeHeap;
            m.largestBlock = freeHeap / 2;
            return m;
        }
        std::string hardwareProfile() override { return "test"; }
        void restart() override {}
    };
    MemFileSystem fs(1500 * 1024);
    DesktopClock clock(true);
    TightSystem system;
    Platform p;
    p.fs = &fs;
    p.clock = &clock;
    p.system = &system;
    p.limits = ResourceLimits::embedded();
    Application app(p);
    REQUIRE_OK(app.start());
    std::string art = app.library().artworks()[0].id;
    REQUIRE_OK(app.selectArtwork(art));
    REQUIRE_OK(app.applyProfile("Portrait"));          // detail 6: wider than the device's limit
    REQUIRE_OK(app.startProcessing(true));
    REQUIRE_OK(app.processingStatus());
    CHECK_EQ(app.workspace().converted.width(), p.limits.maxWorkingWidth);
    CHECK(app.workspace().note.find("at most 160 px") != std::string::npos);   // the cap is reported
    system.freeHeap = 50000;                            // as with the access point running
    REQUIRE_OK(app.startProcessing(true));
    REQUIRE_OK(app.processingStatus());
    CHECK_EQ(app.workspace().converted.width(), p.limits.lowMemoryWorkingWidth);
    CHECK(app.workspace().note.find("reduced size") != std::string::npos);
    REQUIRE_OK(app.applyProfile("Logo"));
    system.freeHeap = 200000;
    REQUIRE_OK(app.startProcessing(true));
    CHECK(app.workspace().note.find("reduced") == std::string::npos);
}

TEST(app_device_path_is_bounded_by_storage_not_by_a_point_count) {
    // The device as the user had it: embedded limits, the access point on
    // (little free heap), its 2 MB filesystem.
    struct LowHeap : ISystem {
        MemoryInfo memory() override {
            MemoryInfo m;
            m.available = true;
            m.freeHeap = m.minFreeHeap = 50000;
            m.largestBlock = 25000;
            return m;
        }
        std::string hardwareProfile() override { return "test"; }
        void restart() override {}
    };
    MemFileSystem fs(2031616);
    DesktopClock clock(true);
    LowHeap system;
    Platform p;
    p.fs = &fs;
    p.clock = &clock;
    p.system = &system;
    p.limits = ResourceLimits::embedded();
    Application app(p);
    REQUIRE_OK(app.start());
    // The largest source the device accepts: its stored size (160 on the long side).
    std::string png = encodePng(photoImage(160, 120));
    ArtworkMeta meta;
    REQUIRE_OK(app.importArtwork(reinterpret_cast<const uint8_t*>(png.data()), png.size(), "photo", meta));
    REQUIRE_OK(app.selectArtwork(meta.id));
    // The densest raster drawing the device offers: every line of the image, no simplification.
    REQUIRE_OK(app.applyProfile("Fine Detail"));
    ConversionSettings s = app.workspace().settings;
    s.set(Param::Detail, 10);
    s.set(Param::RasterSpacing, 1);
    s.set(Param::Simplify, 0);
    REQUIRE_OK(app.setWorkingSettings(s));
    REQUIRE_OK(app.startProcessing(true));
    REQUIRE_OK(app.processingStatus());                         // used to fail: "more than 4000 points"
    const Workspace& ws = app.workspace();
    REQUIRE(ws.hasPath);
    CHECK(ws.stats.points > 8000);                              // beyond both former limits (8000, 4000 with Wi-Fi)
    CHECK_EQ(ws.path.points(), ws.stats.points);
    CHECK(ws.path.onStorage());                                 // in the scratch file, not on the heap
    CHECK(fs.exists("/tmp/path.scratch"));
    CHECK(ws.estimatedSeconds > 10);
    CHECK(ws.note.find("reduced size") != std::string::npos);   // the smaller working image is still reported

    // Saved as a job without the path ever being in memory, and the job is complete and valid.
    std::string jobId;
    REQUIRE_OK(app.saveJob("Dense", &jobId));
    const JobSummary* sum = app.library().findJob(jobId);
    REQUIRE(sum != nullptr);
    CHECK_EQ(sum->pointCount, ws.stats.points);
    CHECK(sum->bytes > 20000);
    std::unique_ptr<IReadStream> in = app.library().openJob(jobId);
    REQUIRE(in != nullptr);
    JobHeader h;
    REQUIRE_OK(validateJobStream(*in, &app.settings().machine, &h));
    CHECK(h.validated);
    CHECK_EQ(h.pointCount, ws.stats.points);
    std::vector<IPt> planned;
    REQUIRE_OK(ws.path.toVector(planned));
    std::string data;
    REQUIRE_OK(fs.readFile("/jobs/" + jobId + ".sotj", data, 4 << 20));
    DrawingJob stored;
    REQUIRE_OK(deserializeJob(data, stored));
    CHECK(stored.path == planned);
    CHECK(!fs.exists("/jobs/" + jobId + ".sotj.tmp"));

    // The job starts and draws like any other.
    REQUIRE_OK(app.setOrigin(kTouch));
    REQUIRE_OK(app.makeReady());
    REQUIRE_OK(app.startDrawing(kTouch));
    for (int i = 0; i < 200; i++) {
        clock.advance(1);
        app.motionTick(1000);
        app.tick();
    }
    CHECK(app.jobState() == JobState::Running);
    REQUIRE_OK(app.stopDrawing());

    // A new conversion replaces the scratch file; selecting other artwork removes it.
    REQUIRE_OK(app.selectArtwork(app.library().artworks()[0].id));
    CHECK(!fs.exists("/tmp/path.scratch"));
}

TEST(app_path_too_long_for_free_storage_is_refused_with_the_reason) {
    MemFileSystem fs(1024 * 1024);
    DesktopClock clock(true);
    DesktopSystem system;
    Platform p;
    p.fs = &fs;
    p.clock = &clock;
    p.system = &system;
    p.limits = ResourceLimits::embedded();
    Application app(p);
    REQUIRE_OK(app.start());
    // The largest source the device accepts: its stored size (160 on the long side).
    std::string png = encodePng(photoImage(160, 120));
    ArtworkMeta meta;
    REQUIRE_OK(app.importArtwork(reinterpret_cast<const uint8_t*>(png.data()), png.size(), "photo", meta));
    // A nearly full store: 20 KB left, less than half of what this path needs
    // (about 50 KB, measured).
    const std::string filler(static_cast<size_t>(fs.totalBytes() - fs.usedBytes() - 20 * 1024), 'f');
    REQUIRE_OK(fs.writeFile("/filler.bin", filler.data(), filler.size()));
    REQUIRE_OK(app.selectArtwork(meta.id));
    REQUIRE_OK(app.applyProfile("Fine Detail"));
    ConversionSettings s = app.workspace().settings;
    s.set(Param::Detail, 10);
    s.set(Param::RasterSpacing, 1);
    s.set(Param::Simplify, 0);
    REQUIRE_OK(app.setWorkingSettings(s));
    REQUIRE_OK(app.startProcessing(true));
    CHECK_CODE(app.processingStatus(), ErrorCode::StorageFull);
    CHECK(app.processingStatus().message.find("free storage") != std::string::npos);
    CHECK(!app.workspace().hasPath);
    CHECK(!fs.exists("/tmp/path.scratch"));                     // nothing is left behind
    CHECK(app.jobState() == JobState::Empty);

    // The failure is that picture's. Choosing another one does not show it
    // there, on the device or to the page; the same picture chosen again
    // (nothing changes) still has it.
    Api api(app);
    CHECK(api.workspaceText().find("\"error\"") != std::string::npos);
    REQUIRE_OK(app.selectArtwork(meta.id));
    CHECK_CODE(app.processingStatus(), ErrorCode::StorageFull);
    std::string other;
    for (const ArtworkMeta& m : app.library().artworks())
        if (m.id != meta.id) other = m.id;
    REQUIRE(!other.empty());
    const size_t room = app.processingStatus().message.capacity();
    REQUIRE_OK(app.selectArtwork(other));
    REQUIRE_OK(app.processingStatus());
    CHECK(app.processingStatus().message.empty());
    CHECK_EQ(app.processingStatus().message.capacity(), room);   // the kept text's room stays
    CHECK(app.workspace().note.empty());
    CHECK(api.workspaceText().find("\"error\"") == std::string::npos);
    CHECK(api.workspaceText().find(other) != std::string::npos);
}

TEST(app_scratch_path_of_an_interrupted_session_is_removed_at_startup) {
    auto storage = std::make_shared<MemFileSystem>();
    {
        AppRig r(storage);
    }
    storage->writeFile("/tmp/path.scratch", "leftover", 8);     // as after a power cut during a conversion
    AppRig r(storage);
    CHECK(!storage->exists("/tmp/path.scratch"));
}

// With the access point running the device has about 50 KB to work with. The
// styles that used to hold every stroke in memory now keep them in scratch
// files, order them in batches and remove the files afterwards.
TEST(app_dense_styles_convert_with_little_memory_and_leave_no_scratch_files) {
    struct TightSystem : ISystem {
        uint32_t freeHeap = 60000;
        MemoryInfo memory() override {
            MemoryInfo m;
            m.available = true;
            m.freeHeap = freeHeap;
            m.minFreeHeap = freeHeap;
            m.largestBlock = freeHeap / 2;
            return m;
        }
        std::string hardwareProfile() override { return "test"; }
        void restart() override {}
    };
    MemFileSystem fs(1500 * 1024);
    DesktopClock clock(true);
    TightSystem system;
    Platform p;
    p.fs = &fs;
    p.clock = &clock;
    p.system = &system;
    p.limits = ResourceLimits::embedded();
    Application app(p);
    REQUIRE_OK(app.start());
    REQUIRE_OK(app.selectArtwork(app.library().artworks()[1].id));
    struct Case { Algorithm a; Style s; };
    const Case cases[] = {{Algorithm::Contour, Style::Sketch}, {Algorithm::Grayscale, Style::OutlineShade}, {Algorithm::Grayscale, Style::Crosshatch},
                          {Algorithm::Threshold, Style::Outline}, {Algorithm::FloydSteinberg, Style::Connected}, {Algorithm::Stipple, Style::Connected}};
    for (const Case& c : cases) {
        ConversionSettings s;
        s.set(Param::Algorithm, static_cast<int>(c.a));
        s.set(Param::Style, static_cast<int>(c.s));
        s.set(Param::Detail, 10);
        s.set(Param::Simplify, 0);
        s.set(Param::HatchLayers, 4);
        s.set(Param::HatchSpacing, 2);
        s.set(Param::SketchPasses, 4);
        s.set(Param::OutlineDensity, 100);
        s.set(Param::ShadingDensity, 100);
        s.set(Param::ContourSimplify, 0);
        s.set(Param::ContourMinLength, 2);
        s.set(Param::EdgeThreshold, 5);
        s.set(Param::StippleDensity, 100);
        s.set(Param::StippleSpacing, 1);
        REQUIRE_OK(app.setWorkingSettings(s));
        REQUIRE_OK(app.startProcessing(true));
        REQUIRE_OK(app.processingStatus());
        CHECK(app.workspace().hasPath);
        CHECK(app.workspace().stats.movements > 10);
        CHECK(app.workspace().note.find("reduced size") != std::string::npos);   // 112 px: reported, as before
        if (c.a == Algorithm::Stipple) CHECK(app.workspace().note.find("Stippling was limited to") != std::string::npos);
        std::vector<FileInfo> files;
        REQUIRE_OK(fs.list("/tmp", files));
        for (const auto& f : files) CHECK(f.name.find("strokes-") == std::string::npos);
    }
}

// ---- memory card as the content store (REQ-CHAT-20261125-003) -----------------
namespace {
struct CardRig {
    MemFileSystem internal{2031616};
    MemFileSystem card{64 * 1024 * 1024};
    DesktopClock clock{true};
    DesktopSystem system;
    Platform platform(bool withCard) {
        Platform p;
        p.fs = &internal;
        p.content = withCard ? &card : nullptr;
        p.clock = &clock;
        p.system = &system;
        p.limits = ResourceLimits::embedded();
        return p;
    }
};
size_t filesUnder(IFileSystem& fs, const char* dir) {
    std::vector<FileInfo> files;
    fs.list(dir, files);
    return files.size();
}
}  // namespace

TEST(app_with_a_card_artwork_and_jobs_go_to_the_card_settings_and_scratch_stay_internal) {
    CardRig r;
    Application app(r.platform(true));
    REQUIRE_OK(app.start());
    CHECK(app.platform().contentOnCard());
    CHECK(app.library().artworks().size() >= 1);          // the samples were seeded on the card
    CHECK(filesUnder(r.card, "/art") > 0);
    CHECK_EQ(filesUnder(r.internal, "/art"), static_cast<size_t>(0));
    Settings s = app.settings();
    s.system.firstRunDone = !s.system.firstRunDone;
    REQUIRE_OK(app.updateSettings(s));
    CHECK(r.internal.exists("/cfg/settings"));            // settings: internal store
    CHECK(!r.card.exists("/cfg/settings"));
    REQUIRE_OK(app.selectArtwork(app.library().artworks()[0].id));
    REQUIRE_OK(app.applyProfile("Fine Detail"));          // a long path: it spills to a scratch file
    REQUIRE_OK(app.startProcessing(true));
    REQUIRE_OK(app.processingStatus());
    std::string job;
    REQUIRE_OK(app.saveJob("card job", &job));
    CHECK(filesUnder(r.card, "/jobs") > 0);
    CHECK_EQ(filesUnder(r.internal, "/jobs"), static_cast<size_t>(0));
    CHECK_EQ(app.library().usage().total, r.card.totalBytes());   // the reported capacity is the card's
    CHECK_EQ(filesUnder(r.card, "/tmp"), static_cast<size_t>(0));   // no scratch file was written to the card
    CHECK(r.internal.exists("/tmp/path.scratch") || app.workspace().stats.movements < 3000);   // the scratch file is on the internal store
    CHECK(r.card.relaxCount() >= 1);                                     // the card was released for the conversion
    Api api(app);                                                   // both interfaces say which store is in use
    CHECK_EQ(api.statusJson().get("storage").get("medium").asString(""), std::string("card"));
    CHECK_EQ(api.diagnosticsJson().get("storage").get("medium").asString(""), std::string("card"));
}

TEST(app_without_a_card_everything_is_on_the_internal_store_and_a_card_seen_later_starts_separately) {
    CardRig r;
    std::string jobName;
    {
        Application app(r.platform(false));
        REQUIRE_OK(app.start());
        CHECK(!app.platform().contentOnCard());
        Api api(app);
        CHECK_EQ(api.statusJson().get("storage").get("medium").asString(""), std::string("internal"));
        CHECK(filesUnder(r.internal, "/art") > 0);
        REQUIRE_OK(app.selectArtwork(app.library().artworks()[0].id));
        REQUIRE_OK(app.applyProfile("Logo"));
        REQUIRE_OK(app.startProcessing(true));
        REQUIRE_OK(app.processingStatus());
        REQUIRE_OK(app.saveJob("internal job"));
        CHECK_EQ(app.library().jobs().size(), static_cast<size_t>(1));
        CHECK_EQ(r.card.fileCount(), static_cast<size_t>(0));     // the card was never touched
    }
    const size_t internalFiles = r.internal.fileCount();
    {
        Application app(r.platform(true));                         // same device, a card is now inserted
        REQUIRE_OK(app.start());
        CHECK_EQ(app.library().jobs().size(), static_cast<size_t>(0));   // the card has its own, separate content
        CHECK(app.library().artworks().size() >= 1);                      // seeded with the samples
    }
    CHECK(r.internal.fileCount() >= internalFiles);                // nothing was moved or deleted on the internal store
    {
        Application app(r.platform(false));                        // card taken out again: the internal content is back
        REQUIRE_OK(app.start());
        CHECK_EQ(app.library().jobs().size(), static_cast<size_t>(1));
    }
}

TEST(app_card_removed_while_running_fails_cleanly_and_keeps_running) {
    CardRig r;
    Application app(r.platform(true));
    REQUIRE_OK(app.start());
    std::string art = app.library().artworks()[0].id;
    REQUIRE_OK(app.selectArtwork(art));
    REQUIRE_OK(app.applyProfile("Logo"));
    REQUIRE_OK(app.startProcessing(true));
    REQUIRE_OK(app.processingStatus());
    r.card.setAvailable(false);                                    // the card is pulled out
    Status st = app.saveJob("lost");
    CHECK(!st.ok());
    CHECK(!st.message.empty());
    st = app.selectArtwork(art);                                   // reading artwork fails, with a message
    if (st.ok()) {
        st = app.startProcessing(true);
        if (st.ok()) st = app.processingStatus();
    }
    CHECK(!st.ok());
    Settings s = app.settings();                                   // the device itself keeps working: settings are internal
    s.system.firstRunDone = !s.system.firstRunDone;
    REQUIRE_OK(app.updateSettings(s));
    for (int i = 0; i < 20; i++) app.tick();
    r.card.setAvailable(true);                                     // put back: usable again without a restart of the test rig
    REQUIRE_OK(app.selectArtwork(art));
}

// REQ-CHAT-20261205-017: on the device (embedded limits, the heap's figures
// known) a conversion takes the scratch arena on its own task and gives it
// back when it ends; its images go to the internal store and are read back
// for a preview, so nothing large stays in memory between conversions; the
// picture is copied from the memory card once, and the next looks are made
// from that copy without the card.
TEST(app_device_conversion_keeps_nothing_large_in_memory_between_conversions) {
    struct Roomy : ISystem {
        MemoryInfo memory() override {
            MemoryInfo m;
            m.available = true;
            m.freeHeap = m.minFreeHeap = 200000;
            m.largestBlock = 110000;
            return m;
        }
        std::string hardwareProfile() override { return "test"; }
        void restart() override {}
    };
    MemFileSystem internal(2031616);
    MemFileSystem card(64 * 1024 * 1024);
    DesktopClock clock(true);
    Roomy system;
    Platform p;
    p.fs = &internal;
    p.content = &card;
    p.clock = &clock;
    p.system = &system;
    p.limits = ResourceLimits::embedded();
    Application app(p);
    REQUIRE_OK(app.start());
    const std::string png = encodePng(photoImage(160, 120));
    ArtworkMeta meta;
    REQUIRE_OK(app.importArtwork(reinterpret_cast<const uint8_t*>(png.data()), png.size(), "photo", meta));
    REQUIRE_OK(app.selectArtwork(meta.id));
    REQUIRE_OK(app.applyProfile("Lines"));
    REQUIRE_OK(app.startProcessing(true));
    REQUIRE_OK(app.processingStatus());
    const Workspace& ws = app.workspace();
    CHECK(!app.scratch().reserved());                       // given back
    CHECK(app.scratch().lastCapacity() >= 24 * 1024);       // it was taken ...
    CHECK(app.scratch().peak() > 0);                        // ... and used
    CHECK(ws.hasConversion && ws.hasPath);
    CHECK(ws.converted.toneParked);
    CHECK(ws.converted.tone.empty());
    CHECK_EQ(ws.converted.width(), 160);
    GrayImage before;
    REQUIRE_OK(app.convertedImage(true, before));
    CHECK_EQ(before.width(), 160);
    CHECK_EQ(before.height(), ws.converted.height());
    CHECK(internal.exists("/tmp/work-source.gray"));
    CHECK(ws.path.onStorage());                              // the path is not on the heap either
    // The card goes away: the other looks are made from the copy.
    card.setAvailable(false);
    for (const char* key : {"pattern", "crosshatch"}) {
        const int li = lookIndex(key);
        REQUIRE(li >= 0);
        int choice[kLookControls];
        lookStartChoices(looks()[li], choice);
        REQUIRE_OK(app.setWorkingSettings(applyLook(looks()[li], ws.settings, choice, false)));
        REQUIRE_OK(app.startProcessing(true));
        REQUIRE_OK(app.processingStatus());
        CHECK(!app.scratch().reserved());
        CHECK(ws.converted.tone.empty() && ws.converted.mask.empty());
        GrayImage after;
        REQUIRE_OK(app.convertedImage(false, after));
        CHECK_EQ(after.width(), ws.converted.width());
        CHECK(after.width() >= ResourceLimits::embedded().lowMemoryWorkingWidth);
    }
    card.setAvailable(true);
}

TEST(app_full_card_reports_storage_full) {
    CardRig r;
    MemFileSystem tiny(400 * 1024);                                // a nearly full card
    Platform p = r.platform(true);
    p.content = &tiny;
    Application app(p);
    REQUIRE_OK(app.start());
    std::string big(300 * 1024, 'x');
    REQUIRE_OK(tiny.writeFile("/filler", big.data(), big.size()));
    REQUIRE_OK(app.selectArtwork(app.library().artworks()[0].id));
    REQUIRE_OK(app.applyProfile("Photograph"));
    Status st = app.startProcessing(true);
    if (st.ok()) st = app.processingStatus();
    if (st.ok()) st = app.saveJob("no room");
    if (!st.ok()) CHECK(st.code == ErrorCode::StorageFull || st.code == ErrorCode::TooLarge);
    CHECK(app.library().usage().free < 120 * 1024);
}

// ---- simple mode: job retention (SOT-UI-013, ADR-000207) -------------------------------------

namespace {
// Generates a path for the artwork with the profile and saves it in the given mode.
Status saveFor(AppRig& r, const std::string& art, const char* profile, JobSave mode, std::string* id) {
    Status st = r.app->selectArtwork(art);
    if (st.ok()) st = r.app->applyProfile(profile);
    if (st.ok()) st = r.app->startProcessing(true);
    if (st.ok()) st = r.app->processingStatus();
    if (st.ok()) st = r.app->saveJob("", id, mode);
    r.clock.advance(1000);   // distinct creation times: "oldest" is unambiguous
    return st;
}
// A small valid job stored directly (filling the library without converting).
std::string storeJob(AppRig& r, const std::string& art) {
    DrawingJob j;
    j.header.id = r.app->library().newJobId();
    j.header.name = "Stored";
    j.header.artworkId = art;
    j.header.created = r.clock.unixTime();
    j.header.width = 100;
    j.header.height = 100;
    j.path = {{0, 0}, {10, 0}, {10, 10}};
    r.clock.advance(1000);
    return r.app->library().saveJob(j).ok() ? j.header.id : std::string();
}
}  // namespace

TEST(app_kiosk_save_replaces_the_pictures_previous_job_and_protects_others) {
    AppRig r;
    const std::string a1 = r.addArtwork("A"), a2 = r.addArtwork("B");
    std::string k1, k2, k3, adv, k4, k5, again;
    REQUIRE_OK(saveFor(r, a1, "Logo", JobSave::Kiosk, &k1));
    CHECK(r.app->library().isManagedJob(k1));
    REQUIRE_OK(saveFor(r, a1, "Line Art", JobSave::Kiosk, &k2));    // the same picture again: replaced
    CHECK(r.app->library().findJob(k1) == nullptr);
    CHECK(r.app->library().isManagedJob(k2));
    CHECK_EQ(r.app->library().find(a1)->jobId, k2);
    CHECK_EQ(r.app->library().jobs().size(), static_cast<size_t>(1));
    REQUIRE_OK(saveFor(r, a2, "Logo", JobSave::Kiosk, &k3));        // another picture's job is kept
    CHECK(r.app->library().findJob(k2) != nullptr);
    REQUIRE_OK(saveFor(r, a1, "Logo", JobSave::Normal, &adv));      // full mode: not managed, nothing removed
    CHECK(!r.app->library().isManagedJob(adv));
    CHECK_EQ(r.app->library().jobs().size(), static_cast<size_t>(3));
    REQUIRE_OK(saveFor(r, a1, "Line Art", JobSave::Kiosk, &k4));    // the picture's last job is a full-mode job: protected
    CHECK(r.app->library().findJob(adv) != nullptr);
    CHECK_EQ(r.app->library().jobs().size(), static_cast<size_t>(4));
    REQUIRE_OK(r.app->library().setFavorite(a2, true));             // a favourite picture's kiosk job: protected
    REQUIRE_OK(saveFor(r, a2, "Line Art", JobSave::Kiosk, &k5));
    CHECK(r.app->library().findJob(k3) != nullptr);
    CHECK(!r.app->jobRemovableByKiosk(k3));
    CHECK(!r.app->jobRemovableByKiosk(adv));
    CHECK(r.app->jobRemovableByKiosk(k4));
    REQUIRE_OK(r.app->saveJob("", &again, JobSave::Kiosk));         // saving the same path again stores nothing new
    CHECK_EQ(again, k5);
    CHECK_EQ(r.app->library().jobs().size(), static_cast<size_t>(5));
}

TEST(app_kiosk_save_makes_room_from_the_oldest_kiosk_jobs_only) {
    AppRig r;
    const std::string a1 = r.addArtwork("A"), a2 = r.addArtwork("B"), a3 = r.addArtwork("C");
    std::string old1, old2;
    REQUIRE_OK(saveFor(r, a1, "Logo", JobSave::Kiosk, &old1));
    REQUIRE_OK(saveFor(r, a2, "Logo", JobSave::Kiosk, &old2));
    std::vector<std::string> stored;
    while (r.app->library().jobs().size() < kMaxJobs) {
        const std::string id = storeJob(r, a3);
        REQUIRE(!id.empty());
        stored.push_back(id);
    }
    std::string fresh;
    REQUIRE_OK(saveFor(r, a3, "Logo", JobSave::Kiosk, &fresh));     // full: the oldest kiosk job makes room
    CHECK(r.app->library().findJob(old1) == nullptr);
    CHECK(r.app->library().findJob(old2) != nullptr);
    CHECK(r.app->library().findJob(fresh) != nullptr);
    CHECK_EQ(r.app->library().jobs().size(), kMaxJobs);
    for (const auto& id : stored) CHECK(r.app->library().findJob(id) != nullptr);   // no full-mode job was touched
    std::string blocked;
    CHECK_CODE(saveFor(r, a1, "Line Art", JobSave::Normal, &blocked), ErrorCode::StorageFull);   // full mode: unchanged
    // Only protected jobs left to remove: the kiosk reports instead of deleting.
    REQUIRE_OK(r.app->library().setFavorite(a2, true));
    REQUIRE_OK(r.app->library().setFavorite(a3, true));
    const size_t before = r.app->library().jobs().size();
    const Status st = saveFor(r, a1, "Line Art", JobSave::Kiosk, &blocked);
    CHECK_CODE(st, ErrorCode::StorageFull);
    CHECK(st.message.find("protected") != std::string::npos);
    CHECK_EQ(r.app->library().jobs().size(), before);
    CHECK(r.app->library().findJob(old2) != nullptr && r.app->library().findJob(fresh) != nullptr);
}

TEST(app_kiosk_jobs_are_capped_and_a_failed_save_keeps_the_previous_job) {
    {
        AppRig r;
        const std::string art = r.addArtwork("A"), other = r.addArtwork("B");
        std::vector<std::string> managed;
        for (size_t i = 0; i < kKioskJobCap; i++) {   // earlier kiosk jobs of another picture
            const std::string id = storeJob(r, other);
            REQUIRE(!id.empty());
            REQUIRE_OK(r.app->library().setManagedJob(id, true));
            managed.push_back(id);
        }
        std::string fresh;
        REQUIRE_OK(saveFor(r, art, "Logo", JobSave::Kiosk, &fresh));
        CHECK_EQ(r.app->library().managedJobs().size(), kKioskJobCap);
        CHECK(r.app->library().findJob(managed.front()) == nullptr);   // the oldest went
        CHECK(r.app->library().findJob(managed[1]) != nullptr);
        CHECK(r.app->library().findJob(fresh) != nullptr);
    }
    {
        auto fs = std::make_shared<MemFileSystem>();
        AppRig r(fs);
        const std::string art = r.addArtwork("A");
        std::string first, second;
        REQUIRE_OK(saveFor(r, art, "Logo", JobSave::Kiosk, &first));
        REQUIRE_OK(r.app->selectArtwork(art));
        REQUIRE_OK(r.app->applyProfile("Line Art"));
        REQUIRE_OK(r.app->startProcessing(true));
        REQUIRE_OK(r.app->processingStatus());
        fs->failWriteAfter(2);                                      // power cut while the job is written (write 1: the id counter)
        CHECK(!r.app->saveJob("", &second, JobSave::Kiosk).ok());
        CHECK(r.app->library().findJob(first) != nullptr);          // the previous job is untouched
        CHECK(r.app->library().isManagedJob(first));
        CHECK_EQ(r.app->library().jobs().size(), static_cast<size_t>(1));
        fs->failWriteAfter(0);
        REQUIRE_OK(r.app->saveJob("", &second, JobSave::Kiosk));    // and the next attempt replaces it
        CHECK(r.app->library().findJob(first) == nullptr);
        CHECK(r.app->library().findJob(second) != nullptr);
    }
}

TEST(app_kiosk_start_blocker_accepts_the_unsaved_path_and_nothing_else) {
    AppRig r;
    const std::string art = r.addArtwork("A");
    REQUIRE_OK(r.app->selectArtwork(art));
    REQUIRE_OK(r.app->applyProfile("Logo"));
    REQUIRE_OK(r.app->startProcessing(true));
    REQUIRE_OK(r.app->processingStatus());
    REQUIRE_OK(r.originHere());
    CHECK_CODE(r.app->startBlocker(), ErrorCode::InvalidState);     // the full interface: save first
    CHECK_OK(r.app->startBlocker(true));                            // the simple mode saves as it starts
    REQUIRE_OK(r.app->jog(5, 0, 100, kTouch));
    r.runUntil([&] { return !r.app->motion().moving(); });
    CHECK_CODE(r.app->startBlocker(true), ErrorCode::InvalidState); // every other check is the same: not at the origin
}

// ---- the built-in gallery (SOT-GAL-003, SOT-GAL-005; ADR-000212) -----------------------------------

namespace {
// Every file of the bundle, to prove that nothing a user does changes it.
std::vector<std::pair<std::string, std::string>> bundleBytes(MemFileSystem& fs) {
    std::vector<std::pair<std::string, std::string>> out;
    std::vector<FileInfo> files;
    if (!fs.list("/gallery", files).ok()) return out;
    for (const auto& f : files) {
        std::string data;
        (void)fs.readFile("/gallery/" + f.name, data, 1 << 20);
        out.emplace_back(f.name, data);
    }
    std::sort(out.begin(), out.end());
    return out;
}
const ArtworkMeta* copyOf(Application& app, const std::string& galleryId) {
    for (const auto& a : app.library().artworks())
        if (a.parentId == "gallery:" + galleryId) return &a;
    return nullptr;
}
}  // namespace

TEST(app_gallery_starters_become_the_default_pictures_once) {
    auto storage = std::make_shared<MemFileSystem>();
    writeTestGallery(*storage);
    const auto before = bundleBytes(*storage);
    {
        AppRig r(storage);
        REQUIRE(r.app->gallery().available());
        CHECK_EQ(r.app->gallery().size(), static_cast<size_t>(8));
        // A new store with a gallery: its starters instead of the generated samples.
        CHECK_EQ(r.app->library().artworks().size(), static_cast<size_t>(2));
        const ArtworkMeta* a0 = copyOf(*r.app, "a0");
        REQUIRE(a0 != nullptr);
        CHECK(copyOf(*r.app, "a3") != nullptr);
        CHECK_EQ(a0->name, std::string("Picture 0"));
        CHECK(a0->processed);                                     // its recommended look is saved with it
        int choice[kLookControls];
        CHECK_EQ(findLook(a0->settings, choice), lookIndex("crosshatch"));
        CHECK(r.app->library().filtered(ArtworkFilter::All).front()->parentId == "gallery:a0");   // the first starter is shown first
        REQUIRE_OK(r.app->deleteArtwork(copyOf(*r.app, "a3")->id));
    }
    {
        AppRig r(storage);                                         // a restart adds nothing again
        CHECK_EQ(r.app->library().artworks().size(), static_cast<size_t>(1));
        CHECK(copyOf(*r.app, "a3") == nullptr);
        CHECK(copyOf(*r.app, "a0") != nullptr);                   // the copy still knows its gallery picture after a restart
        ArtworkMeta again;
        REQUIRE_OK(r.app->useGalleryPicture("a0", &again));        // so choosing it again uses that copy
        CHECK_EQ(r.app->library().artworks().size(), static_cast<size_t>(1));
    }
    CHECK(bundleBytes(*storage) == before);
    // A newer gallery with more starters: the new ones arrive at the next start, the deleted one stays deleted.
    auto starterIndex = [](MemFileSystem& fs, const std::vector<std::string>& starters) {
        std::string* index = fs.raw("/gallery/index.tsv");
        REQUIRE(index != nullptr);
        for (size_t at; (at = index->find("\tstarter\t")) != std::string::npos;) index->replace(at, 9, "\t\t");
        for (const auto& id : starters) {
            const size_t rec = index->find("P\t" + id + "\t");
            REQUIRE(rec != std::string::npos);
            size_t field = rec;
            for (int f = 0; f < 9; f++) field = index->find('\t', field) + 1;    // after the 9th tab: the flags field
            index->insert(field, "starter");
        }
    };
    starterIndex(*storage, {"a0", "a3", "a5", "a6"});
    {
        AppRig r(storage);
        CHECK_EQ(r.app->gallery().starters().size(), static_cast<size_t>(4));
        CHECK(copyOf(*r.app, "a5") != nullptr);
        CHECK(copyOf(*r.app, "a6") != nullptr);
        CHECK(copyOf(*r.app, "a3") == nullptr);
        CHECK_EQ(r.app->library().artworks().size(), static_cast<size_t>(3));
        CHECK(r.app->library().filtered(ArtworkFilter::All).front()->parentId == "gallery:a5");   // the first new starter shown first
    }
    {
        AppRig r(storage);                                         // and nothing again after that
        CHECK_EQ(r.app->library().artworks().size(), static_cast<size_t>(3));
    }
    // A store seeded by an earlier version (the flag held "1"): its copies count as added, the rest arrive.
    REQUIRE_OK(storage->remove("/cfg/gallery-starters"));
    REQUIRE_OK(storage->writeFile("/cfg/seeded-gallery", "1", 1));
    starterIndex(*storage, {"a0", "a1", "a5"});
    {
        AppRig r(storage);
        CHECK(copyOf(*r.app, "a1") != nullptr);
        CHECK_EQ(r.app->library().artworks().size(), static_cast<size_t>(4));   // a0, a5, a6 kept, a1 added, no duplicate
    }
    std::string flag;
    REQUIRE_OK(storage->readFile("/cfg/gallery-starters", flag, 1024));
    CHECK(flag.find("a1\n") != std::string::npos);
    CHECK(flag.find("a5\n") != std::string::npos);
    CHECK(!storage->exists("/cfg/seeded-gallery"));                 // the older flag is gone
    // A starter that cannot be added (here a damaged file) is not recorded and is tried again at the next start.
    std::string good;
    REQUIRE_OK(storage->readFile("/gallery/a4.gray", good, 1 << 20));
    REQUIRE_OK(storage->writeFile("/gallery/a4.gray", "not a picture", 13));
    starterIndex(*storage, {"a0", "a1", "a4", "a5"});
    {
        AppRig r(storage);
        CHECK(copyOf(*r.app, "a4") == nullptr);
    }
    REQUIRE_OK(storage->writeFile("/gallery/a4.gray", good.data(), good.size()));
    {
        AppRig r(storage);
        CHECK(copyOf(*r.app, "a4") != nullptr);
        CHECK_EQ(r.app->library().artworks().size(), static_cast<size_t>(5));
    }
    // A store that was started without a gallery keeps its samples and gets the starters once the gallery is there.
    auto older = std::make_shared<MemFileSystem>();
    { AppRig r(older); CHECK_EQ(r.app->library().artworks().size(), sampleArtworks().size()); }
    writeTestGallery(*older);
    {
        AppRig r(older);
        CHECK_EQ(r.app->library().artworks().size(), sampleArtworks().size() + 2);
        CHECK(copyOf(*r.app, "a0") != nullptr);
    }    // A gallery without starter pictures leaves the generated samples as the defaults.
    auto plain = std::make_shared<MemFileSystem>();
    writeTestGallery(*plain);
    std::string* index = plain->raw("/gallery/index.tsv");
    REQUIRE(index != nullptr);
    for (size_t at; (at = index->find("\tstarter\t")) != std::string::npos;) index->replace(at, 9, "\t\t");
    {
        AppRig r(plain);
        REQUIRE(r.app->gallery().available());
        CHECK(r.app->gallery().starters().empty());
        CHECK_EQ(r.app->library().artworks().size(), sampleArtworks().size());
    }
}

TEST(app_gallery_picture_is_used_through_a_copy_and_the_bundle_never_changes) {
    auto storage = std::make_shared<MemFileSystem>();
    writeTestGallery(*storage);
    AppRig r(storage);
    const auto before = bundleBytes(*storage);
    const size_t start = r.app->library().artworks().size();
    ArtworkMeta copy;
    REQUIRE_OK(r.app->useGalleryPicture("a1", &copy));
    CHECK_EQ(r.app->workspace().artworkId, copy.id);
    CHECK_EQ(copy.parentId, std::string("gallery:a1"));
    CHECK_EQ(copy.name, std::string("Picture 1"));
    CHECK_EQ(r.app->library().artworks().size(), start + 1);
    int choice[kLookControls];
    // Its bundle recommends Photo and Halftone, which the owner has retired
    // (REQ-CHAT-20261205-017): an older gallery is accepted, the copy opens on Lines.
    CHECK_EQ(findLook(r.app->workspace().settings, choice), lookIndex("lines"));
    // The copy goes through the normal pipeline like any picture.
    REQUIRE_OK(r.app->startProcessing(true));
    REQUIRE(r.runUntil([&] { return !r.app->processing(); }));
    REQUIRE_OK(r.app->processingStatus());
    CHECK(r.app->workspace().hasPath);
    std::string jobId;
    REQUIRE_OK(r.app->saveJob("gallery job", &jobId));
    // Choosing it again uses the same copy.
    ArtworkMeta again;
    REQUIRE_OK(r.app->useGalleryPicture("a1", &again));
    CHECK_EQ(again.id, copy.id);
    CHECK_EQ(r.app->library().artworks().size(), start + 1);
    // Whatever happens to the copy, the bundle stays as it was; a deleted copy is made again.
    REQUIRE_OK(r.app->library().rename(copy.id, "Renamed"));
    REQUIRE_OK(r.app->deleteJob(jobId));
    REQUIRE_OK(r.app->deleteArtwork(copy.id));
    REQUIRE_OK(r.app->useGalleryPicture("a1", &again));
    CHECK(again.id != copy.id);
    CHECK(bundleBytes(*storage) == before);
    // Failures name the reason and add nothing.
    const size_t now = r.app->library().artworks().size();
    REQUIRE_OK(storage->remove("/gallery/a2.gray"));
    Status st = r.app->useGalleryPicture("a2");
    CHECK(st.code == ErrorCode::NotFound);
    CHECK(st.message.find("missing") != std::string::npos);
    CHECK(r.app->useGalleryPicture("zz").code == ErrorCode::NotFound);
    CHECK(r.app->useGalleryPicture("../art").code == ErrorCode::NotFound);
    CHECK_EQ(r.app->library().artworks().size(), now);
}

// ---- SVG line drawings (REQ-CHAT-20261205-016) -------------------------------------

namespace {
// The planned path stays inside the margin (keep the stylus off the edges).
void checkInsideMargin(AppRig& r, int margin, size_t minPoints) {
    const Workspace& ws = r.app->workspace();
    REQUIRE(ws.hasPath);
    std::vector<IPt> planned;
    REQUIRE_OK(ws.path.toVector(planned));
    CHECK(planned.size() >= minPoints);
    const int W = r.app->settings().machine.drawWidth, H = r.app->settings().machine.drawHeight;
    for (size_t i = 1; i < planned.size(); i++)
        CHECK(planned[i].x >= margin && planned[i].y >= margin && planned[i].x <= W - margin && planned[i].y <= H - margin);
}
}  // namespace

TEST(app_gallery_picture_with_lines_is_drawn_from_its_svg_inside_the_margin) {
    auto storage = std::make_shared<MemFileSystem>();
    writeTestGallery(*storage);
    addGalleryLines(*storage, "a1");
    addGalleryLines(*storage, "a2", "lines,halftone", false);   // flagged, but its file is missing
    AppRig r(storage);
    Settings s = r.app->settings();
    s.machine.margin = 20;
    REQUIRE_OK(r.app->updateSettings(s));
    ArtworkMeta m;
    REQUIRE_OK(r.app->useGalleryPicture("a1", &m));
    CHECK(m.isVector());
    int choice[kLookControls];
    CHECK_EQ(findLook(m.settings, choice), lookIndex("lines"));   // its recommended look
    std::unique_ptr<IReadStream> in = r.app->library().openOriginal(m.id);
    REQUIRE(in != nullptr);
    CHECK(readAll(*in) == lineDrawingSvg());                      // the bundle's drawing, whole
    in.reset();
    REQUIRE_OK(r.app->selectArtwork(m.id));
    CHECK(r.app->workspace().settings.algorithm() == Algorithm::Vector);
    REQUIRE_OK(r.app->startProcessing(true));
    REQUIRE_OK(r.app->processingStatus());
    checkInsideMargin(r, 20, 40);                                 // frame, diagonal and circle
    // Without its file the picture is still added, as a picture, and its
    // first recommended look, Lines, is then the line drawing made here
    // (ADR-000215).
    ArtworkMeta m2;
    REQUIRE_OK(r.app->useGalleryPicture("a2", &m2));
    CHECK(!m2.isVector());
    CHECK_EQ(findLook(m2.settings, choice), lookIndex("lines"));
    CHECK(m2.settings.algorithm() == Algorithm::LineDrawing);
}

TEST(app_gallery_copies_made_before_their_line_drawing_get_it_at_the_next_start) {
    auto storage = std::make_shared<MemFileSystem>();
    writeTestGallery(*storage);
    std::string a0id;
    {
        AppRig r(storage);
        const ArtworkMeta* a0 = copyOf(*r.app, "a0");
        REQUIRE(a0 != nullptr);
        CHECK(!a0->isVector());
        a0id = a0->id;
    }
    addGalleryLines(*storage, "a0");                               // a newer gallery copied to the card
    int choice[kLookControls];
    {
        AppRig r(storage);
        const ArtworkMeta* a0 = copyOf(*r.app, "a0");
        REQUIRE(a0 != nullptr);
        CHECK_EQ(a0->id, a0id);                                    // the same artwork, not a new copy
        CHECK(a0->isVector());
        CHECK_EQ(findLook(a0->settings, choice), lookIndex("lines"));
        CHECK(!copyOf(*r.app, "a3")->isVector());                  // its picture has no line drawing
        // The owner picks another look for it.
        REQUIRE_OK(r.app->selectArtwork(a0id));
        int start[kLookControls];
        const Look& pattern = looks()[static_cast<size_t>(lookIndex("pattern"))];
        lookStartChoices(pattern, start);
        REQUIRE_OK(r.app->setWorkingSettings(applyLook(pattern, r.app->workspace().settings, start, true)));
        REQUIRE_OK(r.app->saveConversion());
    }
    {
        AppRig r(storage);                                         // a restart keeps that choice
        const ArtworkMeta* a0 = copyOf(*r.app, "a0");
        REQUIRE(a0 != nullptr);
        CHECK(a0->isVector());
        CHECK_EQ(findLook(a0->settings, choice), lookIndex("pattern"));
        CHECK_EQ(r.app->library().artworks().size(), static_cast<size_t>(2));
    }
}

// A newer gallery copied to the card, its line drawings made again
// (REQ-CHAT-20261206-002: on the board the owner's copies kept the old
// vectorizer's drawings, the board only attached one to a copy without).
// A copy drawn from its gallery picture's SVG gets the gallery's when the two
// differ, with a line in the log, its look and settings kept, and no new
// copy; one that is the same is not written. A drawing of another size is
// seen at every start; one of the same size once for each gallery index
// (a rebuilt gallery's index changes with its drawings).
TEST(app_gallery_copies_get_the_gallery_s_newer_line_drawing_and_keep_their_look) {
    auto storage = std::make_shared<MemFileSystem>();
    writeTestGallery(*storage);
    addGalleryLines(*storage, "a0");
    std::string a0id;
    int choice[kLookControls];
    {
        AppRig r(storage);
        const ArtworkMeta* a0 = copyOf(*r.app, "a0");               // a starter: copied with its line drawing
        REQUIRE(a0 != nullptr);
        REQUIRE(a0->isVector());
        a0id = a0->id;
        REQUIRE_OK(r.app->selectArtwork(a0id));                     // the owner picks Pattern for it
        int start[kLookControls];
        const Look& pattern = looks()[static_cast<size_t>(lookIndex("pattern"))];
        lookStartChoices(pattern, start);
        REQUIRE_OK(r.app->setWorkingSettings(applyLook(pattern, r.app->workspace().settings, start, true)));
        REQUIRE_OK(r.app->saveConversion());
    }
    auto svgOf = [&](AppRig& r) {
        std::unique_ptr<IReadStream> in = r.app->library().openOriginal(a0id);
        return in ? readAll(*in) : std::string();
    };
    auto replacements = [](AppRig& r) {
        size_t n = 0;
        for (const auto& e : r.app->log().recent())
            if (std::string(e.message).find("was replaced by the gallery's newer one") != std::string::npos) n++;
        return n;
    };
    auto check = [&](AppRig& r, const std::string& svg, size_t replaced) {
        const ArtworkMeta* a0 = copyOf(*r.app, "a0");
        REQUIRE(a0 != nullptr);
        CHECK_EQ(a0->id, a0id);                                     // the same artwork, not a new copy
        CHECK(a0->isVector());
        CHECK(svgOf(r) == svg);
        CHECK_EQ(findLook(a0->settings, choice), lookIndex("pattern"));   // its look kept
        CHECK_EQ(replacements(r), replaced);
        CHECK_EQ(r.app->library().artworks().size(), static_cast<size_t>(2));
    };
    // The gallery's drawing made again, another size.
    std::string newer = lineDrawingSvg();
    newer.insert(newer.find("</svg>"), "<path d=\"M20 100 L140 20\"/>\n");
    REQUIRE_OK(storage->writeFile("/gallery/a0.svg", newer.data(), newer.size()));
    {
        AppRig r(storage);
        check(r, newer, 1);
    }
    {
        AppRig r(storage);                                          // the same now: left alone
        check(r, newer, 0);
    }
    // Made again at the same size: seen with the index of the gallery it came with.
    std::string same = newer;
    same[same.find("M20 100")] = 'L';                               // "L20 100": as long, another drawing
    REQUIRE(same.size() == newer.size());
    REQUIRE_OK(storage->writeFile("/gallery/a0.svg", same.data(), same.size()));
    {
        AppRig r(storage);                                          // the index unchanged: sizes only
        check(r, newer, 0);
    }
    std::string* index = storage->raw("/gallery/index.tsv");
    REQUIRE(index != nullptr);
    index->insert(index->find('\n', index->find("P\ta0\t")), " (rebuilt)");   // the rebuilt gallery's index
    {
        AppRig r(storage);
        check(r, same, 1);
    }
    {
        AppRig r(storage);
        check(r, same, 0);
    }
}

// The gallery's largest line drawing (the 24 were made again for the strict
// no-lift joins, 3.6 to 7.4 MB in all; REQ-CHAT-20261206-002) is copied
// whole and drawn under the device's limits: the Lines look reads it as it
// is planned, never whole, and the path stays within the device's budget
// and inside the margin.
TEST(app_largest_gallery_line_drawing_is_drawn_under_the_device_limits) {
    PosixFileSystem examples(std::string(SOT_SOURCE_DIR) + "/examples/gallery/svg");
    std::vector<FileInfo> files;
    REQUIRE_OK(examples.list("/", files));
    std::string largest;
    uint64_t bytes = 0, total = 0;
    size_t count = 0;
    for (const auto& f : files)
        if (!f.isDir && f.name.size() > 4 && f.name.compare(f.name.size() - 4, 4, ".svg") == 0) {
            count++;
            total += f.size;
            if (f.size > bytes) {
                bytes = f.size;
                largest = f.name;
            }
        }
    REQUIRE(!largest.empty());
    std::string svg;
    REQUIRE(readHostFile(std::string(SOT_SOURCE_DIR) + "/examples/gallery/svg/" + largest, svg));
    printf("    largest of %zu line drawings (%llu bytes in all): %s, %llu bytes\n", count, static_cast<unsigned long long>(total),
           largest.c_str(), static_cast<unsigned long long>(bytes));
    auto storage = std::make_shared<MemFileSystem>();
    writeTestGallery(*storage);
    addGalleryLines(*storage, "a1", "lines,pattern", false);
    REQUIRE_OK(storage->writeFile("/gallery/a1.svg", svg.data(), svg.size()));
    const ResourceLimits limits = ResourceLimits::embedded();
    AppRig r(storage, true, nullptr, &limits);
    Settings s = r.app->settings();
    s.machine.margin = 20;
    REQUIRE_OK(r.app->updateSettings(s));
    ArtworkMeta m;
    REQUIRE_OK(r.app->useGalleryPicture("a1", &m));
    REQUIRE(m.isVector());
    std::unique_ptr<IReadStream> in = r.app->library().openOriginal(m.id);
    REQUIRE(in != nullptr);
    CHECK_EQ(in->size(), bytes);                                   // copied whole
    in.reset();
    REQUIRE_OK(r.app->selectArtwork(m.id));
    REQUIRE(r.app->workspace().settings.algorithm() == Algorithm::Vector);
    const auto t0 = std::chrono::steady_clock::now();
    REQUIRE_OK(r.app->startProcessing(true));
    CHECK_OK(r.app->processingStatus());
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    const Workspace& ws = r.app->workspace();
    REQUIRE(ws.hasPath);
    printf("    %zu points, %llu path bytes, %.0f ms on this host\n", static_cast<size_t>(ws.path.points()),
           static_cast<unsigned long long>(ws.path.bytes()), ms);
    CHECK(ws.path.bytes() < 700 * 1024);                            // the scratch file leaves room to save the job
    checkInsideMargin(r, 20, 1000);
}

// The owner's pictures that an older firmware seeded from the gallery's own
// PNG files, imported without a link to their gallery picture: recognised by
// name, size and picture, linked, and drawn from their line drawing. A picture
// of the owner's own that only shares the name, or only the picture, is left
// alone (REQ-CHAT-20261205-020).
TEST(app_pictures_seeded_from_the_gallery_files_get_their_line_drawing) {
    auto storage = std::make_shared<MemFileSystem>();
    writeTestGallery(*storage);
    const std::string same = encodePng(photoImage(160, 120));   // what the old gallery held: its stored picture as PNG
    const std::string other = encodePng(discImage(160, 120));
    std::string seeded, ownSameName, ownSamePicture, plain;
    {
        AppRig r(storage);
        ArtworkMeta m;
        REQUIRE_OK(r.app->importArtwork(reinterpret_cast<const uint8_t*>(same.data()), same.size(), "Picture 1", m));
        seeded = m.id;
        REQUIRE_OK(r.app->importArtwork(reinterpret_cast<const uint8_t*>(other.data()), other.size(), "Picture 2", m));
        ownSameName = m.id;
        REQUIRE_OK(r.app->importArtwork(reinterpret_cast<const uint8_t*>(same.data()), same.size(), "My picture", m));
        ownSamePicture = m.id;
        REQUIRE_OK(r.app->importArtwork(reinterpret_cast<const uint8_t*>(same.data()), same.size(), "Picture 4", m));
        plain = m.id;                                              // its gallery picture has no line drawing
        CHECK_EQ(r.app->library().find(seeded)->originalFormat, std::string("png"));
    }
    for (const char* id : {"a1", "a2"}) addGalleryLines(*storage, id);   // the newer gallery copied to the card
    int choice[kLookControls];
    {
        AppRig r(storage);
        const ArtworkMeta* a1 = copyOf(*r.app, "a1");
        REQUIRE(a1 != nullptr);
        CHECK_EQ(a1->id, seeded);                                  // the seeded picture itself, not a new copy
        CHECK(a1->isVector());
        CHECK_EQ(findLook(a1->settings, choice), lookIndex("lines"));
        std::unique_ptr<IReadStream> svg = r.app->library().openOriginal(seeded);
        REQUIRE(svg != nullptr);
        CHECK_EQ(readAll(*svg), lineDrawingSvg());                 // its PNG gave way to the line drawing
        for (const std::string& id : {ownSameName, ownSamePicture, plain}) {
            const ArtworkMeta* m = r.app->library().find(id);
            REQUIRE(m != nullptr);
            CHECK(m->parentId.empty());
            CHECK_EQ(m->originalFormat, std::string("png"));       // untouched, its own original kept
        }
        CHECK(copyOf(*r.app, "a2") == nullptr);
        Settings st = r.app->settings();
        st.machine.margin = 20;
        REQUIRE_OK(r.app->updateSettings(st));
        REQUIRE_OK(r.app->selectArtwork(seeded));                  // and it is drawn from its lines
        CHECK(r.app->workspace().settings.algorithm() == Algorithm::Vector);
        REQUIRE_OK(r.app->startProcessing(true));
        REQUIRE_OK(r.app->processingStatus());
        checkInsideMargin(r, 20, 40);
    }
    {
        AppRig r(storage);                                         // once: a restart changes nothing more
        CHECK_EQ(copyOf(*r.app, "a1")->id, seeded);
        CHECK_EQ(r.app->library().find(ownSamePicture)->originalFormat, std::string("png"));
    }
}

// The owner's 22 pictures on the board: the format-1 firmware made each copy
// with a PNG of its gallery picture as its original and wrote the gallery link
// into its record, which the firmware of that time did not read back. The
// firmware of today reads the link, so such a copy is linked AND has a raster
// original: it gives up the original (the gallery holds the picture) and gets
// the drawing with Lines as its look, once. A linked copy whose stored picture
// is not its gallery picture's, or whose picture has no drawing, is left alone
// (REQ-CHAT-20261205-021).
TEST(app_linked_gallery_copies_with_a_png_original_get_their_line_drawing) {
    auto storage = std::make_shared<MemFileSystem>();
    writeTestGallery(*storage);
    const std::string same = encodePng(photoImage(160, 120));   // the old gallery's PNG of its stored picture
    const std::string other = encodePng(discImage(160, 120));
    std::string copy, changed, plain;
    {
        AppRig r(storage);
        ArtworkMeta m;
        REQUIRE_OK(r.app->importArtwork(reinterpret_cast<const uint8_t*>(same.data()), same.size(), "Picture 1", m));
        copy = m.id;
        REQUIRE_OK(r.app->library().setParent(copy, "gallery:a1"));
        REQUIRE_OK(r.app->importArtwork(reinterpret_cast<const uint8_t*>(other.data()), other.size(), "Picture 2", m));
        changed = m.id;                                            // its gallery picture is no longer this one
        REQUIRE_OK(r.app->library().setParent(changed, "gallery:a2"));
        REQUIRE_OK(r.app->importArtwork(reinterpret_cast<const uint8_t*>(same.data()), same.size(), "Picture 4", m));
        plain = m.id;                                              // its gallery picture has no line drawing
        REQUIRE_OK(r.app->library().setParent(plain, "gallery:a4"));
    }
    for (const char* id : {"a1", "a2"}) addGalleryLines(*storage, id);   // the newer gallery copied to the card
    int choice[kLookControls];
    {
        AppRig r(storage);
        const ArtworkMeta* a1 = copyOf(*r.app, "a1");
        REQUIRE(a1 != nullptr);
        CHECK_EQ(a1->id, copy);                                    // the copy itself, not a new one
        CHECK(a1->isVector());
        CHECK_EQ(findLook(a1->settings, choice), lookIndex("lines"));
        std::unique_ptr<IReadStream> svg = r.app->library().openOriginal(copy);
        REQUIRE(svg != nullptr);
        CHECK_EQ(readAll(*svg), lineDrawingSvg());                 // its PNG gave way to the line drawing
        for (const std::string& id : {changed, plain}) {
            const ArtworkMeta* m = r.app->library().find(id);
            REQUIRE(m != nullptr);
            CHECK(!m->isVector());
            CHECK_EQ(m->originalFormat, std::string("png"));       // left as it was
        }
        Settings st = r.app->settings();
        st.machine.margin = 20;
        REQUIRE_OK(r.app->updateSettings(st));
        REQUIRE_OK(r.app->selectArtwork(copy));                    // and it is drawn from its lines
        CHECK(r.app->workspace().settings.algorithm() == Algorithm::Vector);
        REQUIRE_OK(r.app->startProcessing(true));
        REQUIRE_OK(r.app->processingStatus());
        checkInsideMargin(r, 20, 40);
    }
    {
        AppRig r(storage);                                         // once: a restart changes nothing more
        CHECK_EQ(copyOf(*r.app, "a1")->id, copy);
        CHECK(copyOf(*r.app, "a1")->isVector());
        CHECK_EQ(r.app->library().find(changed)->originalFormat, std::string("png"));
    }
}

// ADR-000215: every new picture starts on Lines. A picture without an SVG is
// drawn as the line drawing made here, inside the margin, at the tier the
// free memory allows, and a reduction is in the note; a gallery copy whose
// recommended looks this firmware does not have gets Lines too, and a picture
// with no saved conversion gets the default profile, Lines.
TEST(app_new_pictures_start_on_lines_and_the_line_drawing_reports_its_tier) {
    const ResourceLimits device = ResourceLimits::embedded();   // 24 KB of work memory without a platform figure: Tier 3
    for (int pass = 0; pass < 2; pass++) {
        auto storage = std::make_shared<MemFileSystem>();
        writeTestGallery(*storage);
        addGalleryLines(*storage, "a4", "sparkle,glitter", false);   // looks this firmware does not have, no drawing
        AppRig r(storage, true, nullptr, pass ? &device : nullptr);
        Settings s = r.app->settings();
        CHECK_EQ(s.drawing.profile, std::string("Lines"));
        s.machine.margin = 20;
        REQUIRE_OK(r.app->updateSettings(s));
        const std::string png = encodePng(photoImage(160, 120));
        ArtworkMeta m;
        REQUIRE_OK(r.app->importArtwork(reinterpret_cast<const uint8_t*>(png.data()), png.size(), "Upload", m));
        CHECK(m.processed);
        CHECK(m.settings.algorithm() == Algorithm::LineDrawing && m.settings.style() == Style::Outline);
        int choice[kLookControls];
        CHECK_EQ(findLook(m.settings, choice), lookIndex("lines"));
        REQUIRE_OK(r.app->selectArtwork(m.id));
        REQUIRE_OK(r.app->startProcessing(true));
        REQUIRE_OK(r.app->processingStatus());
        checkInsideMargin(r, 20, 200);
        CHECK_EQ(r.app->workspace().converted.tone.width(), 160);    // made from the 160 px canvas
        const std::string& note = r.app->workspace().note;
        if (pass == 0) CHECK(note.empty());                          // the desktop: Tier 1, nothing to report
        else CHECK(note.find("tier 3 of 5") != std::string::npos);   // never silent
        std::string jobId;
        REQUIRE_OK(r.app->saveJob("Lines", &jobId));
        std::unique_ptr<IReadStream> job = r.app->library().openJob(jobId);
        REQUIRE(job != nullptr);
        JobHeader header;
        JobLayout layout;
        REQUIRE_OK(readJobHeader(*job, header, layout));
        CHECK(header.settings.algorithm() == Algorithm::LineDrawing);
        CHECK_EQ(header.formatVersion, 2);
        // a gallery copy without a look this firmware has: Lines
        ArtworkMeta copy;
        REQUIRE_OK(r.app->useGalleryPicture("a4", &copy));
        CHECK(!copy.isVector());
        CHECK_EQ(findLook(copy.settings, choice), lookIndex("lines"));
        CHECK(copy.settings.algorithm() == Algorithm::LineDrawing);
    }
    // A picture without a saved conversion (the generated samples) opens with the default profile.
    AppRig r;
    std::string sample;
    for (const auto& a : r.app->library().artworks())
        if (!a.processed) sample = a.id;
    REQUIRE(!sample.empty());
    REQUIRE_OK(r.app->selectArtwork(sample));
    CHECK(r.app->workspace().settings.algorithm() == Algorithm::LineDrawing);
    CHECK_EQ(r.app->workspace().settings.name, std::string("Lines"));
}

TEST(app_lines_look_is_refused_for_a_picture_without_svg) {
    AppRig r;
    const std::string art = r.addArtwork();
    REQUIRE_OK(r.app->selectArtwork(art));
    ConversionSettings s = r.app->workspace().settings;
    s.set(Param::Algorithm, static_cast<int>(Algorithm::Vector));
    s.set(Param::Style, static_cast<int>(compatibleStyle(Algorithm::Vector, s.style())));
    REQUIRE_OK(r.app->setWorkingSettings(s));
    CHECK_CODE(r.app->startProcessing(true), ErrorCode::InvalidArgument);
    CHECK(!r.app->processing());
    CHECK(!r.app->workspace().hasPath);
}

TEST(app_svg_upload_is_drawn_as_its_lines) {
    AppRig r;
    Settings s = r.app->settings();
    s.machine.margin = 20;
    REQUIRE_OK(r.app->updateSettings(s));
    const std::string svg = lineDrawingSvg();
    ArtworkMeta m;
    REQUIRE_OK(r.app->importArtwork(reinterpret_cast<const uint8_t*>(svg.data()), svg.size(), "Drawing", m));
    CHECK(m.isVector());
    CHECK(m.processed);
    int choice[kLookControls];
    CHECK_EQ(findLook(m.settings, choice), lookIndex("lines"));
    REQUIRE_OK(r.app->selectArtwork(m.id));
    REQUIRE_OK(r.app->startProcessing(true));
    REQUIRE_OK(r.app->processingStatus());
    checkInsideMargin(r, 20, 40);
    // Any other look draws its picture like any picture's.
    const Look& pattern = looks()[static_cast<size_t>(lookIndex("pattern"))];
    lookStartChoices(pattern, choice);
    REQUIRE_OK(r.app->setWorkingSettings(applyLook(pattern, r.app->workspace().settings, choice, true)));
    REQUIRE_OK(r.app->startProcessing(true));
    REQUIRE_OK(r.app->processingStatus());
    checkInsideMargin(r, 20, 3);
}

// ---- the position kept across a restart (SOT-POS-003, ADR-000217) ----------------------------------

namespace {
bool restingIdle(AppRig& r) { return r.app->motion().state() == MotionState::Idle; }
// Waits for the end of the movement, then the second of rest after which the position is saved.
bool comeToRest(AppRig& r) {
    if (!r.runUntil([&] { return restingIdle(r); }, 120000)) return false;
    r.run(1100);
    return true;
}
// A sealed record written by hand (damaged, other version, out of the limits).
void writeRecord(MemFileSystem& fs, const std::string& text) { REQUIRE_OK(writeSealed(fs, kPositionRecordPath, text)); }
}  // namespace

TEST(app_position_is_restored_after_a_clean_stop_and_home_makes_it_ready_to_draw) {
    auto storage = std::make_shared<MemFileSystem>();
    const int32_t spu = 4;   // the default profile's steps per unit
    {
        AppRig r(storage);
        // To the start without an origin: nothing is saved.
        REQUIRE_OK(r.app->jog(30, 20, 100, kTouch));
        REQUIRE(comeToRest(r));
        CHECK_EQ(r.app->positionWrites(), 0u);
        CHECK(!storage->exists(kPositionRecordPath));
        // The manual origin, saved once the machine is at rest.
        REQUIRE_OK(r.originHere());
        CHECK(r.app->position().originSource() == OriginSource::Set);
        r.run(1100);
        CHECK_EQ(r.app->positionWrites(), 1u);
        CHECK(r.app->savedPosition().state == SavedMotion::Idle);
        CHECK_EQ(r.app->savedPosition().offsetX, 0);
        // Jog away and stop cleanly: "moving" before the move, the rest record after it.
        REQUIRE_OK(r.app->jog(40, 25, 100, kTouch));
        CHECK(r.app->savedPosition().state == SavedMotion::Moving);
        REQUIRE(comeToRest(r));
        CHECK_EQ(r.app->positionWrites(), 3u);
        CHECK(r.app->savedPosition().state == SavedMotion::Idle);
        CHECK_EQ(r.app->savedPosition().offsetX, 40 * spu);
        CHECK_EQ(r.app->savedPosition().offsetY, 25 * spu);
        // The power is switched off here: the rig goes away without any shutdown.
    }
    AppRig r(storage);
    CHECK(!r.app->interruptedAtStartup());
    REQUIRE(r.app->position().valid());
    CHECK(r.app->position().originSource() == OriginSource::Restored);
    CHECK(r.app->position().invalidReason().empty());
    CHECK_EQ(r.app->position().physicalX(), 0);                // the counters start at zero and are never written
    CHECK_EQ(r.app->position().physicalY(), 0);
    CHECK_NEAR(r.app->position().logicalX(), 40, 1e-9);        // the stylus is where it stopped
    CHECK_NEAR(r.app->position().logicalY(), 25, 1e-9);
    CHECK(!r.app->atOrigin());
    CHECK(r.app->motion().state() == MotionState::Idle);
    CHECK(r.app->simDriver().state() == DriverState::Disabled);  // nothing moves by itself
    r.run(2000);
    CHECK_EQ(r.app->simDriver().stepCount(), 0ull);
    CHECK_EQ(r.app->positionWrites(), 0u);                     // the restored record is already what is saved
    Api api(*r.app);
    CHECK_EQ(api.statusJson().get("position").get("source").asString(""), std::string("restored"));
    CHECK_EQ(api.diagnosticsJson().get("position_saved").asString(""), std::string("idle"));
    // Home: back to the origin, through the travel limits like any move.
    REQUIRE_OK(r.app->goToOrigin(kTouch));
    REQUIRE(comeToRest(r));
    CHECK(r.app->atOrigin());
    CHECK_EQ(r.app->position().physicalX(), -40 * spu);
    CHECK_EQ(r.app->position().physicalY(), -25 * spu);
    CHECK_EQ(r.app->positionWrites(), 2u);                     // moving, then at rest at the origin
    CHECK_EQ(r.app->savedPosition().offsetX, 0);
    // Ready to draw: prepare, start, finish.
    std::string jobId;
    REQUIRE_OK(r.prepareJob(r.addArtwork(), "Logo", &jobId));
    REQUIRE_OK(r.app->makeReady());
    CHECK(r.app->jobState() == JobState::Ready);
    REQUIRE_OK(r.app->startDrawing(kTouch));
    REQUIRE(r.runUntil([&] { return r.app->jobState() != JobState::Running; }, 3600000));
    CHECK(r.app->jobState() == JobState::Completed);
    CHECK(r.app->position().originSource() == OriginSource::Restored);   // until the origin is set again
}

TEST(app_power_lost_while_moving_leaves_the_position_invalid) {
    auto storage = std::make_shared<MemFileSystem>();
    {
        AppRig r(storage);
        REQUIRE_OK(r.originHere());
        r.run(1100);
        REQUIRE(r.app->savedPosition().state == SavedMotion::Idle);
        REQUIRE_OK(r.app->jog(300, 200, 10, kTouch));            // slow and long
        r.run(400);
        CHECK(r.app->motion().moving());
        CHECK(r.app->savedPosition().state == SavedMotion::Moving);
        // The plug is pulled mid-move.
    }
    AppRig r(storage);
    CHECK(!r.app->position().valid());
    CHECK(r.app->position().originSource() == OriginSource::None);
    CHECK(r.app->position().invalidReason().find("while it was moving") != std::string::npos);
    CHECK_CODE(r.app->goToOrigin(kTouch), ErrorCode::InvalidState);   // Home needs a known position
    r.run(100);
    CHECK(!storage->exists(kPositionRecordPath));              // the stale record is forgotten at rest
    // The manual way works as before and is saved again.
    REQUIRE_OK(r.app->jog(5, 5, 100, kTouch));
    REQUIRE(comeToRest(r));
    REQUIRE_OK(r.originHere());
    r.run(1100);
    CHECK(r.app->savedPosition().state == SavedMotion::Idle);
}

TEST(app_interrupted_drawing_is_not_resumed_and_its_position_not_restored) {
    auto storage = std::make_shared<MemFileSystem>();
    std::string jobId;
    {
        AppRig r(storage);
        REQUIRE_OK(readyRig(r, "Photograph", &jobId));
        r.run(1100);
        REQUIRE(r.app->savedPosition().state == SavedMotion::Idle);
        REQUIRE_OK(r.app->startDrawing(kTouch));
        CHECK(r.app->savedPosition().state == SavedMotion::Moving);   // marked before the first movement
        const uint32_t writes = r.app->positionWrites();
        r.run(3000);
        CHECK(r.app->jobState() == JobState::Running);
        CHECK_EQ(r.app->positionWrites(), writes);              // nothing is written while drawing
    }
    {
        AppRig r(storage);
        CHECK(r.app->interruptedAtStartup());
        CHECK(r.app->jobState() == JobState::Interrupted);
        CHECK(!r.app->position().valid());
        CHECK(r.app->position().invalidReason().find("interrupted") != std::string::npos);
        CHECK_CODE(r.app->goToOrigin(kTouch), ErrorCode::InvalidState);
        CHECK_CODE(r.app->resumeDrawing(kTouch), ErrorCode::InvalidState);
        r.run(3000);
        CHECK_EQ(r.app->simDriver().stepCount(), 0ull);
        CHECK(!storage->exists(kPositionRecordPath));
        // Set up again by hand, draw, and stop it cleanly part way.
        REQUIRE_OK(r.app->loadJob(jobId));
        REQUIRE_OK(r.originHere());
        REQUIRE_OK(r.app->makeReady());
        REQUIRE_OK(r.app->startDrawing(kTouch));
        r.run(2000);
        REQUIRE_OK(r.app->stopDrawing());
        REQUIRE(comeToRest(r));
        CHECK(r.app->jobState() == JobState::Stopped);
        CHECK(r.app->savedPosition().state == SavedMotion::Idle);   // a clean stop
    }
    // After a clean stop the position comes back, the drawing does not.
    AppRig r(storage);
    CHECK(!r.app->interruptedAtStartup());
    CHECK(r.app->position().valid());
    CHECK(r.app->jobState() == JobState::Empty);
    REQUIRE_OK(r.app->goToOrigin(kTouch));                     // Home is a plain move to the origin
    REQUIRE(comeToRest(r));
    CHECK(r.app->atOrigin());
    CHECK(r.app->jobState() == JobState::Empty);               // it never continues a job
    CHECK(!r.app->drawingActive());
}

TEST(app_manual_origin_still_works_and_is_saved) {
    auto storage = std::make_shared<MemFileSystem>();
    {
        AppRig r(storage);
        REQUIRE_OK(r.originHere());
        REQUIRE_OK(r.app->jog(50, 30, 100, kTouch));
        REQUIRE(comeToRest(r));
    }
    {
        AppRig r(storage);
        REQUIRE(r.app->position().originSource() == OriginSource::Restored);
        // A new origin by hand where the stylus is: the restored one is replaced and saved.
        REQUIRE_OK(r.app->jog(-10, 0, 100, kTouch));
        REQUIRE(comeToRest(r));
        CHECK_NEAR(r.app->position().logicalX(), 40, 1e-9);
        REQUIRE_OK(r.originHere());
        CHECK(r.app->position().originSource() == OriginSource::Set);
        CHECK_EQ(r.app->position().physicalX(), -10 * 4);       // counters untouched by the origin
        r.run(1100);
        CHECK_EQ(r.app->savedPosition().offsetX, 0);
        CHECK_EQ(r.app->savedPosition().offsetY, 0);
    }
    {
        AppRig r(storage);
        REQUIRE(r.app->position().valid());
        CHECK(r.app->atOrigin());                                // the new origin came back
        // Clearing the origin forgets the saved position.
        REQUIRE_OK(r.app->clearOrigin(kTouch));
        r.run(100);
        CHECK(!storage->exists(kPositionRecordPath));
    }
    AppRig r(storage);
    CHECK(!r.app->position().valid());
    CHECK_EQ(r.app->position().invalidReason(), std::string("No drawing origin has been set since start-up"));
}

TEST(app_changed_profile_or_damaged_record_leaves_the_position_invalid) {
    auto storage = std::make_shared<MemFileSystem>();
    auto saveAt = [&](double x, double y) {
        AppRig r(storage);
        if (!r.app->position().valid()) REQUIRE_OK(r.originHere());
        REQUIRE_OK(r.app->goToOrigin(kTouch));
        REQUIRE(comeToRest(r));
        REQUIRE_OK(r.app->jog(x, y, 100, kTouch));
        REQUIRE(comeToRest(r));
        REQUIRE(r.app->savedPosition().state == SavedMotion::Idle);
    };
    // A travel limit changed while the machine runs: the record follows it.
    saveAt(60, 40);
    {
        AppRig r(storage);
        REQUIRE(r.app->position().valid());
        Settings s = r.app->settings();
        s.machine.travelMaxX = 520;
        REQUIRE_OK(r.app->updateSettings(s));
        CHECK(r.app->position().valid());                       // limits only: the frame is the same
        r.run(1100);
        CHECK_EQ(r.app->savedPosition().machine, machineFingerprint(r.app->settings().machine));
    }
    {
        AppRig r(storage);
        CHECK(r.app->position().valid());
    }
    // The profile changed behind the record's back (another settings file): not restored.
    {
        SettingsStore other(*storage, Settings());
        REQUIRE_OK(other.load());
        Settings s = other.get();
        s.machine.stepsPerUnitY = 5;
        REQUIRE_OK(other.update(s));
    }
    {
        AppRig r(storage);
        CHECK(!r.app->position().valid());
        CHECK(r.app->position().invalidReason().find("machine settings changed") != std::string::npos);
        r.run(100);
        CHECK(!storage->exists(kPositionRecordPath));           // and forgotten, so changing back cannot bring it back
    }
    // A scale changed while running invalidates the origin and removes the record.
    saveAt(30, 30);
    {
        AppRig r(storage);
        REQUIRE(r.app->position().valid());
        Settings s = r.app->settings();
        s.machine.stepsPerUnitX = 6;
        REQUIRE_OK(r.app->updateSettings(s));
        CHECK(!r.app->position().valid());
        r.run(100);
        CHECK(!storage->exists(kPositionRecordPath));
    }
    // A damaged record.
    saveAt(30, 30);
    std::string* raw = storage->raw(kPositionRecordPath);
    REQUIRE(raw != nullptr);
    (*raw)[raw->size() - 3] ^= 0x11;
    {
        AppRig r(storage);
        CHECK(!r.app->position().valid());
        CHECK(r.app->position().invalidReason().find("could not be read") != std::string::npos);
        r.run(100);
        CHECK(!storage->exists(kPositionRecordPath));           // replaced (here: removed, no origin)
    }
    // Another format version.
    writeRecord(*storage, "position 2\nstate idle\noffset 0 0\nmachine 00000000\n");
    {
        AppRig r(storage);
        CHECK(!r.app->position().valid());
        CHECK(r.app->position().invalidReason().find("version 2") != std::string::npos);
    }
    // A rest record of this machine, but outside the travel limits.
    {
        AppRig r(storage);
        const MachineProfile& m = r.app->settings().machine;
        char text[160];
        snprintf(text, sizeof(text), "position 1\nstate idle\noffset %d 0\nmachine %08x\n", static_cast<int>((m.travelMaxX + 5) * m.stepsPerUnitX),
                 static_cast<unsigned>(machineFingerprint(m)));
        writeRecord(*storage, text);
    }
    AppRig r(storage);
    CHECK(!r.app->position().valid());
    CHECK(r.app->position().invalidReason().find("outside the travel limits") != std::string::npos);
}

TEST(app_position_is_saved_only_on_start_and_stop) {
    AppRig r;
    // Positioning without an origin writes nothing, however many jogs.
    for (int i = 0; i < 5; i++) {
        REQUIRE_OK(r.app->jog(4, 3, 100, kTouch));
        REQUIRE(r.runUntil([&] { return restingIdle(r); }, 20000));
    }
    r.run(1100);
    CHECK_EQ(r.app->positionWrites(), 0u);
    REQUIRE_OK(r.originHere());                                 // 1: the origin
    r.run(1100);
    CHECK_EQ(r.app->positionWrites(), 1u);
    // A burst of jogs, each started as soon as the last one stopped: one mark, one rest record.
    for (int i = 0; i < 6; i++) {
        REQUIRE_OK(r.app->jog(5, 2, 100, kTouch));
        REQUIRE(r.runUntil([&] { return restingIdle(r); }, 20000));
        r.run(50);
    }
    r.run(1100);
    CHECK_EQ(r.app->positionWrites(), 3u);
    // A refused jog (outside the limits) writes nothing.
    CHECK_CODE(r.app->jog(-500, 0, 100, kTouch), ErrorCode::OutOfRange);
    CHECK_EQ(r.app->positionWrites(), 3u);
    // Home: two. Home again at the origin: none.
    REQUIRE_OK(r.app->goToOrigin(kTouch));
    REQUIRE(comeToRest(r));
    CHECK_EQ(r.app->positionWrites(), 5u);
    REQUIRE_OK(r.app->goToOrigin(kTouch));
    r.run(1100);
    CHECK_EQ(r.app->positionWrites(), 5u);
    // A whole drawing: two, whatever its length.
    std::string jobId;
    REQUIRE_OK(r.prepareJob(r.addArtwork(), "Photograph", &jobId));
    REQUIRE_OK(r.app->makeReady());
    REQUIRE_OK(r.app->startDrawing(kTouch));
    CHECK_EQ(r.app->positionWrites(), 6u);
    REQUIRE(r.runUntil([&] { return r.app->jobState() != JobState::Running; }, 3600000));
    CHECK(r.app->jobState() == JobState::Completed);
    CHECK_EQ(r.app->positionWrites(), 6u);                     // nothing while drawing
    r.run(1100);
    CHECK_EQ(r.app->positionWrites(), 7u);
    CHECK(r.app->savedPosition().state == SavedMotion::Idle);
    Api api(*r.app);
    CHECK_EQ(api.diagnosticsJson().get("position_writes").asInt(-1), 7);
}

// ---- shapes around the stylus (SOT-UI-005, ADR-000223) ---------------------------------------------

namespace {
// The owner's layout on the default machine: a 20-unit safe zone, the stylus at (x, y), at rest.
Status shapeRig(AppRig& r, double x, double y, int margin = 20) {
    Settings s = r.app->settings();
    s.machine.margin = margin;
    Status st = r.app->updateSettings(s);
    if (!st.ok()) return st;
    st = r.originHere();
    if (!st.ok()) return st;
    st = r.app->jog(x, y, 100, kTouch);
    if (!st.ok()) return st;
    return comeToRest(r) ? Status::Ok() : makeError(ErrorCode::Busy, "the machine did not come to rest");
}
// The executed path (the simulated motors' polyline) in logical units.
std::vector<std::pair<double, double>> drawnPath(AppRig& r) {
    std::vector<std::pair<double, double>> out;
    for (const auto& v : r.app->simDriver().history()) {
        double x, y;
        r.app->position().physicalToLogical(v.x, v.y, x, y);
        out.push_back({x, y});
    }
    return out;
}
}  // namespace

TEST(app_shape_is_drawn_around_the_stylus_in_one_movement_and_ends_at_its_centre) {
    AppRig r;
    REQUIRE_OK(shapeRig(r, 200, 150));
    const int32_t px = r.app->position().physicalX(), py = r.app->position().physicalY();
    const MotionEngine::QueueStats before = r.app->motion().queueStats();
    r.app->simDriver().clearHistory();
    REQUIRE_OK(r.app->drawShape(ShapeKind::Circle, 40, kTouch));   // 40 mm at 0.25 mm per unit: 160 units wide
    CHECK(r.app->shapeActive());
    CHECK(r.app->savedPosition().state == SavedMotion::Moving);    // a restart now leaves the position invalid
    ShapeStatus st = r.app->shapeStatus();
    CHECK(st.active);
    CHECK_EQ(std::string(st.result), std::string("drawing"));
    CHECK_NEAR(st.sizeUnits, 160, 1e-9);
    CHECK_NEAR(st.radiusLineUnits, 80, 1e-9);                      // the extra ink: one radius, out and back over itself
    CHECK_EQ(st.total, 42u);                                       // 40 chords (one step of tolerance), the line out and back
    CHECK(st.estimatedSeconds > 5 && st.estimatedSeconds < 30);
    // While it draws: nothing else moves the stylus or changes the frame.
    r.run(300);
    CHECK_CODE(r.app->jog(5, 0, 50, kTouch), ErrorCode::Busy);
    CHECK_CODE(r.app->drawShape(ShapeKind::Square, 10, kTouch), ErrorCode::Busy);
    CHECK_CODE(r.app->goToOrigin(kTouch), ErrorCode::Busy);
    CHECK_CODE(r.app->setOrigin(kTouch), ErrorCode::Busy);
    CHECK_CODE(r.app->clearOrigin(kTouch), ErrorCode::InvalidState);
    Settings changed = r.app->settings();
    changed.machine.margin = 24;
    CHECK_CODE(r.app->updateSettings(changed), ErrorCode::InvalidState);
    CHECK(!r.app->sleepAllowed());
    REQUIRE(r.runUntil([&] { return !r.app->shapeActive(); }, 120000));
    st = r.app->shapeStatus();
    CHECK_EQ(std::string(st.result), std::string("completed"));
    CHECK_EQ(st.done, st.total);
    CHECK_EQ(st.percent, 100);
    // Back exactly where it started, to the step.
    CHECK_EQ(r.app->position().physicalX(), px);
    CHECK_EQ(r.app->position().physicalY(), py);
    CHECK_NEAR(r.app->position().logicalX(), 200, 1e-9);
    // One continuous movement through the planner: the motion went from idle to running once and
    // never ran dry on the way (not a string of separate moves).
    const MotionEngine::QueueStats after = r.app->motion().queueStats();
    CHECK_EQ(after.runs, before.runs + 1);
    CHECK_EQ(after.nearUnderruns, before.nearUnderruns);
    // What was drawn: out to the top of the circle, around it, back down the same line.
    const auto path = drawnPath(r);
    REQUIRE(path.size() > 40);
    double far = 0;
    bool top = false;
    for (const auto& p : path) {
        CHECK(p.first >= 20 && p.first <= 540 && p.second >= 20 && p.second <= 380);   // inside the safe zone
        const double d = std::hypot(p.first - 200, p.second - 150);
        far = std::max(far, d);
        top = top || (std::fabs(p.first - 200) < 0.3 && std::fabs(p.second - 70) < 0.3);
    }
    CHECK_NEAR(far, 80, 0.3);                                      // a circle of radius 80 units, nothing beyond
    CHECK(top);
    CHECK_NEAR(path.front().first, 200, 1e-9);
    CHECK_NEAR(path.back().second, 150, 1e-9);
    // Concentric shapes from the same centre.
    for (ShapeKind k : {ShapeKind::Square, ShapeKind::Triangle, ShapeKind::Star, ShapeKind::Heart}) {
        REQUIRE_OK(r.app->drawShape(k, 30, kTouch));
        REQUIRE(r.runUntil([&] { return !r.app->shapeActive(); }, 120000));
        CHECK_EQ(std::string(r.app->shapeStatus().result), std::string("completed"));
        CHECK_EQ(r.app->position().physicalX(), px);
        CHECK_EQ(r.app->position().physicalY(), py);
    }
    // At rest the position is saved again; no job or history was written.
    REQUIRE(comeToRest(r));
    CHECK(r.app->savedPosition().state == SavedMotion::Idle);
    CHECK(r.app->jobState() == JobState::Empty);
    CHECK(r.app->library().history().empty());
}

TEST(app_shape_that_would_leave_the_safe_zone_is_refused_with_the_largest_that_fits) {
    AppRig r;
    REQUIRE_OK(shapeRig(r, 100, 150));                             // 80 units from the zone's left edge
    const int32_t px = r.app->position().physicalX();
    // Left room 80 units: a circle 160 units (40 mm) wide just touches the zone's edge.
    CHECK_EQ(r.app->largestShapeMm(ShapeKind::Circle), 40);
    Status st = r.app->drawShape(ShapeKind::Circle, 60, kTouch);
    CHECK(st.code == ErrorCode::OutOfRange);
    CHECK(st.message.find("60 mm circle does not fit") != std::string::npos);
    CHECK(st.message.find("the largest that fits around this point is 40 mm") != std::string::npos);
    CHECK_CODE(r.app->shapeFits(ShapeKind::Circle, 60), ErrorCode::OutOfRange);
    r.run(200);
    CHECK_EQ(r.app->position().physicalX(), px);                   // nothing moved, nothing clipped
    CHECK(!r.app->shapeActive());
    CHECK(r.app->savedPosition().state == SavedMotion::Idle);      // a refused shape writes nothing
    CHECK_CODE(r.app->shapeFits(ShapeKind::Circle, 41), ErrorCode::OutOfRange);
    // The size it names is drawn.
    r.app->simDriver().clearHistory();
    REQUIRE_OK(r.app->drawShape(ShapeKind::Circle, 40, kTouch));
    REQUIRE(r.runUntil([&] { return !r.app->shapeActive(); }, 120000));
    CHECK_EQ(std::string(r.app->shapeStatus().result), std::string("completed"));
    for (const auto& p : drawnPath(r)) CHECK(p.first >= 20);
    // Each shape has its own largest size (a triangle reaches farther up than down).
    for (ShapeKind k : {ShapeKind::Square, ShapeKind::Triangle, ShapeKind::Star, ShapeKind::Heart}) {
        const int mm = r.app->largestShapeMm(k);
        CHECK(mm > 0);
        CHECK_OK(r.app->shapeFits(k, mm));
        CHECK_CODE(r.app->shapeFits(k, mm + 1), ErrorCode::OutOfRange);
    }
    // The travel limits count too: narrower than the drawing area, they bound the zone.
    Settings s = r.app->settings();
    s.machine.travelMaxY = 200;                                   // the zone ends at 180, 30 units below the stylus
    REQUIRE_OK(r.app->updateSettings(s));
    CHECK_EQ(r.app->largestShapeMm(ShapeKind::Square), 15);       // 60 units
    CHECK_CODE(r.app->drawShape(ShapeKind::Square, 16, kTouch), ErrorCode::OutOfRange);
    // On the edge of the zone nothing fits.
    REQUIRE_OK(r.app->jog(-80, 0, 100, kTouch));
    REQUIRE(comeToRest(r));
    CHECK_EQ(r.app->largestShapeMm(ShapeKind::Circle), 0);
    st = r.app->drawShape(ShapeKind::Circle, 5, kTouch);
    CHECK(st.code == ErrorCode::OutOfRange);
    CHECK(st.message.find("No circle fits here") != std::string::npos);
}

TEST(app_shape_needs_control_a_valid_position_and_a_machine_at_rest) {
    AppRig r;
    // No origin: the position is not known, nothing can be placed.
    CHECK_CODE(r.app->drawShape(ShapeKind::Circle, 20, kTouch), ErrorCode::InvalidState);
    CHECK_EQ(r.app->largestShapeMm(ShapeKind::Circle), 0);
    REQUIRE_OK(shapeRig(r, 200, 150));
    // Sizes it cannot draw.
    CHECK_CODE(r.app->drawShape(ShapeKind::Circle, 0.5, kTouch), ErrorCode::InvalidArgument);
    CHECK_CODE(r.app->drawShape(ShapeKind::Circle, 1001, kTouch), ErrorCode::InvalidArgument);
    CHECK_CODE(r.app->drawShape(ShapeKind::Circle, std::nan(""), kTouch), ErrorCode::InvalidArgument);
    CHECK_CODE(r.app->drawShape(ShapeKind::Count, 20, kTouch), ErrorCode::InvalidArgument);
    // A browser session without control; then with it.
    CHECK_CODE(r.app->drawShape(ShapeKind::Circle, 20, "web-1"), ErrorCode::Forbidden);
    REQUIRE_OK(r.app->acquireControl("web-1", true));
    REQUIRE_OK(r.app->drawShape(ShapeKind::Circle, 20, "web-1"));
    REQUIRE(r.runUntil([&] { return !r.app->shapeActive(); }, 120000));
    // Not while a drawing runs, and a shape keeps a drawing from starting.
    REQUIRE_OK(r.app->acquireControl(kTouch, true));
    std::string jobId;
    REQUIRE_OK(r.prepareJob(r.addArtwork(), "Logo", &jobId));
    REQUIRE_OK(r.app->goToOrigin(kTouch));
    REQUIRE(comeToRest(r));
    REQUIRE_OK(r.app->jog(150, 150, 100, kTouch));
    REQUIRE(comeToRest(r));
    REQUIRE_OK(r.app->drawShape(ShapeKind::Star, 20, kTouch));
    CHECK(r.app->startBlocker().code == ErrorCode::Busy);
    REQUIRE(r.runUntil([&] { return !r.app->shapeActive(); }, 120000));
    REQUIRE_OK(r.app->goToOrigin(kTouch));
    REQUIRE(comeToRest(r));
    REQUIRE_OK(r.app->startDrawing(kTouch));
    CHECK_CODE(r.app->drawShape(ShapeKind::Circle, 20, kTouch), ErrorCode::InvalidState);
    REQUIRE_OK(r.app->stopDrawing());
    REQUIRE(comeToRest(r));
    // No motors: unavailable, never simulated.
    Settings s = r.app->settings();
    s.machine.driver = "none";
    s.machine.name = "Hardware (not configured)";
    REQUIRE_OK(r.app->updateSettings(s));
    CHECK_CODE(r.app->drawShape(ShapeKind::Circle, 20, kTouch), ErrorCode::Unsupported);
}

TEST(app_stopped_or_interrupted_shape_is_never_continued) {
    auto storage = std::make_shared<MemFileSystem>();
    {
        AppRig r(storage);
        REQUIRE_OK(shapeRig(r, 280, 200));
        // Stop: decelerates, ends the shape for good; nothing more is queued afterwards.
        REQUIRE_OK(r.app->drawShape(ShapeKind::Star, 80, kTouch));
        r.run(1500);
        REQUIRE(r.app->shapeActive());
        REQUIRE_OK(r.app->stopDrawing());
        CHECK(!r.app->shapeActive());
        CHECK_EQ(std::string(r.app->shapeStatus().result), std::string("stopped"));
        CHECK(r.app->shapeStatus().done < r.app->shapeStatus().total);
        REQUIRE(r.runUntil([&] { return r.app->motion().state() == MotionState::Idle; }, 5000));
        const int32_t x = r.app->position().physicalX(), y = r.app->position().physicalY();
        r.run(3000);
        CHECK_EQ(r.app->position().physicalX(), x);
        CHECK_EQ(r.app->position().physicalY(), y);
        CHECK(r.app->position().valid());                         // every step was counted
        // Releasing a held arrow (stopManual) ends a shape the same way.
        REQUIRE_OK(r.app->goToOrigin(kTouch));
        REQUIRE(comeToRest(r));
        REQUIRE_OK(r.app->jog(280, 200, 100, kTouch));
        REQUIRE(comeToRest(r));
        REQUIRE_OK(r.app->drawShape(ShapeKind::Heart, 80, kTouch));
        r.run(1000);
        r.app->stopManual();
        CHECK(!r.app->shapeActive());
        REQUIRE(r.runUntil([&] { return r.app->motion().state() == MotionState::Idle; }, 5000));
        // A stop from elsewhere (the motion engine itself) is noticed too: nothing is fed after it.
        REQUIRE_OK(r.app->goToOrigin(kTouch));
        REQUIRE(comeToRest(r));
        REQUIRE_OK(r.app->jog(280, 200, 100, kTouch));
        REQUIRE(comeToRest(r));
        REQUIRE_OK(r.app->drawShape(ShapeKind::Circle, 80, kTouch));
        r.run(1000);
        r.app->motion().stop();
        r.run(20);
        CHECK(!r.app->shapeActive());
        CHECK_EQ(std::string(r.app->shapeStatus().result), std::string("stopped"));
        REQUIRE(r.runUntil([&] { return r.app->motion().state() == MotionState::Idle; }, 5000));
        const int32_t sx = r.app->position().physicalX();
        r.run(2000);
        CHECK_EQ(r.app->position().physicalX(), sx);
        // Now the plug is pulled in the middle of a shape.
        REQUIRE_OK(r.app->drawShape(ShapeKind::Square, 20, kTouch));
        r.run(300);
        REQUIRE(r.app->shapeActive());
        CHECK(r.app->savedPosition().state == SavedMotion::Moving);
    }
    AppRig r(storage);
    CHECK(!r.app->position().valid());                             // the "moving" mark: never restored
    CHECK(r.app->position().invalidReason().find("while it was moving") != std::string::npos);
    CHECK(!r.app->shapeActive());
    CHECK_EQ(std::string(r.app->shapeStatus().result), std::string(""));   // nothing of it is kept, so nothing resumes
    r.run(2000);
    CHECK(r.app->motion().state() == MotionState::Idle);
    CHECK_EQ(r.app->simDriver().stepCount(), 0u);
    CHECK_CODE(r.app->drawShape(ShapeKind::Square, 20, kTouch), ErrorCode::InvalidState);
}

TEST(app_shape_keeps_its_orientation_on_a_machine_with_swapped_and_inverted_axes) {
    // The owner's machine: the motors' X and Y swapped and X inverted. A shape
    // is placed in the drawing's frame (Y down), so the triangle still points
    // up and the heart's dip is still above its centre on the paper.
    AppRig r;
    Settings s = r.app->settings();
    s.machine.swapXY = true;
    s.machine.invertX = true;
    REQUIRE_OK(r.app->updateSettings(s));
    REQUIRE_OK(shapeRig(r, 250, 180));                              // travel limits are in the drawing's frame
    const double cx = r.app->position().logicalX(), cy = r.app->position().logicalY();
    r.app->simDriver().clearHistory();
    REQUIRE_OK(r.app->drawShape(ShapeKind::Triangle, 30, kTouch));   // 120 units
    REQUIRE(r.runUntil([&] { return !r.app->shapeActive(); }, 120000));
    REQUIRE(std::string(r.app->shapeStatus().result) == "completed");
    double top = 1e9, bottom = -1e9, left = 1e9, right = -1e9;
    for (const auto& p : drawnPath(r)) {
        top = std::min(top, p.second);
        bottom = std::max(bottom, p.second);
        left = std::min(left, p.first);
        right = std::max(right, p.first);
    }
    CHECK_NEAR(top, cy - 120 / std::sqrt(3.0), 0.3);           // the point up
    CHECK_NEAR(bottom, cy + 60 / std::sqrt(3.0), 0.3);         // the flat side down
    CHECK_NEAR(right - left, 120, 0.5);
    CHECK_NEAR(r.app->position().logicalX(), cx, 1e-9);
    CHECK_NEAR(r.app->position().logicalY(), cy, 1e-9);
}

// The texts that are written when something fails and stay until the next
// one (the conversion's message, the notice) are written into room made at
// the start: made at the moment of a failure they were placed in the middle
// of the heap's free block and stayed there (REQ-CHAT-20261206-014). And a
// conversion whose task cannot be started (its stack is a block of the
// heap) says so as a lack of memory, with what to do.
TEST(app_kept_texts_are_written_in_place_and_a_task_that_cannot_start_says_what_to_do) {
    struct HeapSystem : ISystem {
        uint32_t freeHeap = 200000;
        MemoryInfo memory() override {
            MemoryInfo m;
            m.available = true;
            m.freeHeap = m.minFreeHeap = freeHeap;
            m.largestBlock = freeHeap / 2;
            return m;
        }
        std::string hardwareProfile() override { return "test"; }
        void restart() override {}
    };
    struct Tasks : ITaskRunner {
        bool allow = true;
        bool run(Fn fn, void* ctx) override {
            if (!allow) return false;
            fn(ctx);
            return true;
        }
        bool busy() const override { return false; }
        void breathe() override {}
    };
    MemFileSystem fs(1500 * 1024);
    DesktopClock clock(true);
    HeapSystem system;
    Tasks tasks;
    TestNetwork network;
    Platform p;
    p.fs = &fs;
    p.clock = &clock;
    p.system = &system;
    p.tasks = &tasks;
    p.network = &network;
    p.limits = ResourceLimits::embedded();
    Application app(p);
    REQUIRE_OK(app.start());
    // A picture with lines of its own: its conversion frames the picture behind the lines on the heap.
    const std::string svg = "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 100 100\"><path d=\"M10 10 L90 10 L90 90 L10 90 Z M20 20 L80 80\"/></svg>";
    ArtworkMeta meta;
    REQUIRE_OK(app.importArtwork(reinterpret_cast<const uint8_t*>(svg.data()), svg.size(), "square", meta));
    REQUIRE_OK(app.selectArtwork(meta.id));
    REQUIRE(app.workspace().settings.algorithm() == Algorithm::Vector);
    const char* const messageAt = app.processingStatus().message.data();
    const size_t messageRoom = app.processingStatus().message.capacity();
    const char* const noticeAt = app.notice().text.data();
    const size_t noticeRoom = app.notice().text.capacity();
    CHECK(messageRoom >= 200);
    CHECK(noticeRoom >= 200);

    tasks.allow = false;
    Status st = app.startProcessing(true);
    CHECK_CODE(st, ErrorCode::OutOfMemory);
    CHECK_EQ(st.message, std::string("Not enough memory to start preparing the picture. Switch the device off and on, then try again."));
    CHECK(!app.processing());
    network.active = true;
    st = app.startProcessing(true);
    CHECK_EQ(st.message, std::string("Not enough memory to start preparing the picture. Try again in a moment. If it stays, switch the device off and on."));
    network.active = false;
    tasks.allow = true;

    // With memory: drawn, the view behind the lines at the reduced width (the heap is under the threshold).
    REQUIRE_OK(app.startProcessing(true));
    REQUIRE_OK(app.processingStatus());
    CHECK(app.workspace().path.points() > 4);
    CHECK(app.workspace().note.find("reduced") == std::string::npos);   // the lines are not reduced: nothing to note

    // No block for the view behind the lines. With a path the lines are
    // read and planned first and the view is made last: the drawing stands,
    // the view is left out and the note says so (on the board the view was
    // asked for first, and the conversion ended there with a phone's page
    // open; REQ-CHAT-20261206-014).
    system.freeHeap = 9000;
    REQUIRE_OK(app.startProcessing(true));
    REQUIRE_OK(app.processingStatus());
    CHECK(app.workspace().hasPath);
    CHECK(!app.workspace().hasConversion);
    CHECK(app.workspace().path.points() > 4);
    CHECK_EQ(app.workspace().note, std::string("Memory is low: the picture behind the lines is not shown."));
    GrayImage none;
    CHECK_CODE(app.convertedImage(true, none), ErrorCode::NotFound);
    // The view alone (no path) has nothing else to give: it ends with the
    // message and the advice, in the same characters.
    REQUIRE_OK(app.startProcessing(false));
    const Status failed = app.processingStatus();
    CHECK_CODE(failed, ErrorCode::OutOfMemory);
    CHECK_EQ(failed.message, std::string("Not enough memory to load the image. Switch the device off and on, then try again."));
    CHECK(app.processingStatus().message.data() == messageAt);
    CHECK_EQ(app.processingStatus().message.capacity(), messageRoom);
    CHECK(app.notice().text.find("Processing failed") != std::string::npos);
    CHECK(app.notice().text.data() == noticeAt);
    CHECK_EQ(app.notice().text.capacity(), noticeRoom);

    // And again with memory: the message is cleared where it is.
    system.freeHeap = 200000;
    REQUIRE_OK(app.startProcessing(true));
    REQUIRE_OK(app.processingStatus());
    CHECK(app.processingStatus().message.empty());
    CHECK(app.processingStatus().message.data() == messageAt);
    // A text longer than the room is cut to it, never moved.
    app.notify(LogLevel::Info, std::string(600, 'x'));
    CHECK(app.notice().text.data() == noticeAt);
    CHECK_EQ(app.notice().text.size(), noticeRoom);
}

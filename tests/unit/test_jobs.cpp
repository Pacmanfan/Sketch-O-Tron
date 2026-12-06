#include "common/util.h"
#include "jobs/job.h"
#include "jobs/job_state.h"
#include "jobs/path_store.h"
#include "storage/filesystem.h"
#include "test.h"

using namespace sot;

namespace {
DrawingJob sampleJob() {
    DrawingJob j;
    j.header.id = "job-0001";
    j.header.name = "Sample";
    j.header.created = 1700000000;
    j.header.artworkId = "art-0001";
    j.header.settings = *findBuiltinProfile("Portrait");
    j.header.width = 560;
    j.header.height = 400;
    j.header.pathLength = 1234.5;
    j.header.estimatedSeconds = 42;
    j.path = {{0, 0}, {100, 0}, {100, 50}, {560, 400}, {0, 400}, {3, 399}};
    return j;
}
void fixCrc(std::string& data) {
    uint32_t c = crc32(data.data(), data.size() - 4);
    for (int i = 0; i < 4; i++) data[data.size() - 4 + static_cast<size_t>(i)] = static_cast<char>((c >> (8 * i)) & 0xFF);
}
}  // namespace

TEST(job_creation_and_serialization_roundtrip) {
    DrawingJob job = sampleJob();
    std::string data = serializeJob(job);
    CHECK(data.compare(0, 4, "SOTJ") == 0);
    CHECK_EQ(static_cast<int>(data[4]), static_cast<int>(kJobFormatVersion));
    DrawingJob back;
    REQUIRE_OK(deserializeJob(data, back));
    CHECK(back.path == job.path);
    CHECK_EQ(back.header.id, job.header.id);
    CHECK_EQ(back.header.name, job.header.name);
    CHECK_EQ(back.header.artworkId, job.header.artworkId);
    CHECK_EQ(back.header.width, 560);
    CHECK_EQ(back.header.pointCount, 6u);
    CHECK_EQ(back.header.movements, 5u);
    CHECK_NEAR(back.header.pathLength, 1234.5, 1e-6);
    CHECK_EQ(back.header.coordinates, std::string(kJobCoordinateSystem));
    CHECK(back.header.settings.algorithm() == Algorithm::Grayscale);     // conversion settings travel with the job
    CHECK(back.header.settings.style() == Style::Crosshatch);
    CHECK_EQ(serializeJob(back), data);                                  // stable encoding
}

TEST(job_storage_is_compact) {
    DrawingJob job = sampleJob();
    job.path.clear();
    job.path.push_back(IPt(0, 0));
    for (int i = 1; i <= 5000; i++) job.path.push_back(IPt(i % 500, (i / 500) * 3 + (i % 2)));
    std::string data = serializeJob(job);
    CHECK(data.size() < 5001u * 3u + 2500u);                             // about 2-3 bytes per point, not 4+
    DrawingJob back;
    REQUIRE_OK(deserializeJob(data, back));
    CHECK(back.path == job.path);
}

TEST(job_streaming_reader_matches_in_memory_path) {
    DrawingJob job = sampleJob();
    StringReadStream in(serializeJob(job));
    JobHeader h;
    JobLayout layout;
    REQUIRE_OK(readJobHeader(in, h, layout));
    JobPathReader reader;
    REQUIRE_OK(reader.open(in, layout));
    IPt p;
    size_t i = 0;
    while (reader.next(p)) {
        REQUIRE(i < job.path.size());
        CHECK(p == job.path[i]);
        i++;
    }
    CHECK_EQ(i, job.path.size());
    CHECK(!reader.failed());
    CHECK(!reader.next(p));                                              // stays at the end
}

TEST(job_validation_rejects_corrupted_data) {
    std::string good = serializeJob(sampleJob());
    DrawingJob out;
    for (size_t pos : {size_t(20), good.size() / 2, good.size() - 6}) {
        std::string bad = good;
        bad[pos] = static_cast<char>(bad[pos] ^ 0x21);
        CHECK(!deserializeJob(bad, out).ok());                           // any flipped bit is caught
    }
    CHECK_CODE(deserializeJob(good.substr(0, good.size() - 9), out), ErrorCode::Corrupt);   // truncated
    CHECK_CODE(deserializeJob("", out), ErrorCode::Corrupt);
    std::string notJob = good;
    notJob[0] = 'X';
    CHECK_CODE(deserializeJob(notJob, out), ErrorCode::Corrupt);
    CHECK_CODE(deserializeJob(good + "extra", out), ErrorCode::Corrupt);
}

TEST(job_version_compatibility_unknown_version_is_unsupported) {
    std::string data = serializeJob(sampleJob());
    data[4] = 9;                                                         // a future format
    fixCrc(data);
    DrawingJob out;
    Status st = deserializeJob(data, out);
    CHECK_CODE(st, ErrorCode::Unsupported);
    CHECK(st.message.find("9") != std::string::npos);
    // The current version is identified and accepted.
    REQUIRE_OK(deserializeJob(serializeJob(sampleJob()), out));
    CHECK_EQ(out.header.formatVersion, static_cast<int>(kJobFormatVersion));
}

// Version 2 (ADR-000215): a job may name the line drawing; version 1 files
// (the same layout) are still read, and every job is written as version 2.
TEST(job_format_version_2_names_the_line_drawing_and_version_1_files_still_load) {
    CHECK_EQ(static_cast<int>(kJobFormatVersion), 2);
    DrawingJob job = sampleJob();
    job.header.settings = *findBuiltinProfile("Lines");
    std::string data = serializeJob(job);
    CHECK_EQ(static_cast<int>(data[4]), 2);
    CHECK(data.find("\"algorithm\":\"line_drawing\"") != std::string::npos);
    CHECK(data.find("\"format_version\":2") != std::string::npos);
    DrawingJob back;
    REQUIRE_OK(deserializeJob(data, back));
    CHECK(back.header.settings.algorithm() == Algorithm::LineDrawing);
    CHECK_EQ(back.header.formatVersion, 2);
    // A job saved by version 1 firmware: version byte and header say 1.
    std::string v1 = serializeJob(sampleJob());
    const size_t at = v1.find("\"format_version\":2");
    REQUIRE(at != std::string::npos);
    v1[4] = 1;
    v1[at + 17] = '1';
    fixCrc(v1);
    REQUIRE_OK(deserializeJob(v1, back));
    CHECK_EQ(back.header.formatVersion, 1);
    CHECK(back.path == sampleJob().path);
    CHECK(back.header.settings.algorithm() == Algorithm::Grayscale);
    // written again, it is a version 2 job
    const std::string again = serializeJob(back);
    CHECK_EQ(static_cast<int>(again[4]), 2);
    CHECK(again.find("\"format_version\":2") != std::string::npos);
    // neither 0 nor a later version is read
    for (char v : {static_cast<char>(0), static_cast<char>(3)}) {
        std::string other = data;
        other[4] = v;
        fixCrc(other);
        CHECK_CODE(deserializeJob(other, back), ErrorCode::Unsupported);
    }
}

TEST(job_validation_rejects_invalid_coordinates_and_sequences) {
    MachineProfile m;
    DrawingJob job = sampleJob();
    CHECK_OK(validateJob(job, &m));
    DrawingJob outside = sampleJob();
    outside.path[2] = IPt(561, 50);
    CHECK_CODE(validateJob(outside, &m), ErrorCode::OutOfRange);         // out-of-bounds movement
    DrawingJob negative = sampleJob();
    negative.path[2] = IPt(-1, 50);
    CHECK_CODE(validateJob(negative, &m), ErrorCode::OutOfRange);
    DrawingJob notAtOrigin = sampleJob();
    notAtOrigin.path[0] = IPt(5, 5);
    CHECK_CODE(validateJob(notAtOrigin, &m), ErrorCode::Corrupt);        // invalid command sequence
    DrawingJob repeated = sampleJob();
    repeated.path[2] = repeated.path[1];
    CHECK_CODE(validateJob(repeated, &m), ErrorCode::Corrupt);           // zero-length movement
    DrawingJob tooShort = sampleJob();
    tooShort.path.resize(1);
    CHECK(!validateJob(tooShort, &m).ok());
    DrawingJob badId = sampleJob();
    badId.header.id = "../x";
    CHECK(!validateJob(badId, &m).ok());
    DrawingJob badSize = sampleJob();
    badSize.header.width = 0;
    CHECK(!validateJob(badSize, &m).ok());
}

TEST(job_validation_checks_travel_limits_of_the_machine) {
    DrawingJob job = sampleJob();
    MachineProfile small;
    small.travelMaxX = 400;
    CHECK_CODE(validateJob(job, &small), ErrorCode::OutOfRange);         // the drawing does not fit this machine
    CHECK_OK(validateJob(job, nullptr));                                 // content alone is valid
    MachineProfile invalid;
    invalid.stepsPerUnitX = 0;
    CHECK_CODE(validateJob(job, &invalid), ErrorCode::InvalidState);     // invalid machine settings never authorize a job
}

TEST(job_validation_keeps_out_of_the_machine_safe_zone) {
    MachineProfile m;                                                    // 560 x 400
    m.margin = 20;
    CHECK_CODE(validateJob(sampleJob(), &m), ErrorCode::OutOfRange);    // runs along the top edge
    CHECK_OK(validateJob(sampleJob(), nullptr));                        // content alone is valid
    DrawingJob inside = sampleJob();
    inside.path = {{0, 0}, {20, 20}, {540, 20}, {540, 380}, {20, 380}, {20, 20}, {0, 0}};
    CHECK_OK(validateJob(inside, &m));                                  // the zone's own border and a return to the origin
    DrawingJob right = inside;
    right.path[2] = IPt(541, 20);
    Status st = validateJob(right, &m);
    CHECK_CODE(st, ErrorCode::OutOfRange);
    CHECK(st.message.find("movement 2 enters the safe zone") != std::string::npos);
    DrawingJob midway = inside;
    midway.path = {{0, 0}, {20, 20}, {0, 0}, {30, 30}};                  // only the last point may return to the origin
    CHECK_CODE(validateJob(midway, &m), ErrorCode::OutOfRange);
    DrawingJob small = inside;                                           // a smaller drawing: the zone is the machine's
    small.header.width = 300;
    small.header.height = 200;
    small.path = {{0, 0}, {20, 20}, {300, 20}, {300, 200}, {0, 0}};
    CHECK_OK(validateJob(small, &m));
    m.margin = 0;
    CHECK_OK(validateJob(sampleJob(), &m));                             // no margin, no zone
    MachineProfile invalid;
    invalid.margin = 20;
    invalid.stepsPerUnitX = 0;
    CHECK_CODE(validateJob(sampleJob(), &invalid), ErrorCode::InvalidState);   // invalid settings are reported as such
}

TEST(job_state_machine_valid_transitions) {
    JobStateMachine sm;
    CHECK(sm.state() == JobState::Empty);
    for (JobState s : {JobState::Importing, JobState::Processing, JobState::Prepared, JobState::Ready, JobState::Running,
                       JobState::Paused, JobState::Running, JobState::Completed, JobState::Prepared, JobState::Ready,
                       JobState::Running, JobState::Stopped, JobState::Empty})
        CHECK_OK(sm.transition(s));
    CHECK(!sm.active());
}

TEST(job_state_machine_refuses_invalid_transitions) {
    using S = JobState;
    CHECK(!canTransition(S::Prepared, S::Running));      // cannot start before validation
    CHECK(!canTransition(S::Empty, S::Running));
    CHECK(!canTransition(S::Processing, S::Running));
    CHECK(!canTransition(S::Stopped, S::Running));       // a stopped job cannot silently continue
    CHECK(!canTransition(S::Stopped, S::Paused));
    CHECK(!canTransition(S::Stopped, S::Ready));
    CHECK(!canTransition(S::Interrupted, S::Running));   // never resume after an interruption
    CHECK(!canTransition(S::Interrupted, S::Paused));
    CHECK(!canTransition(S::Interrupted, S::Ready));
    CHECK(!canTransition(S::Fault, S::Running));         // a fault must be resolved first
    CHECK(!canTransition(S::Fault, S::Ready));
    CHECK(!canTransition(S::Completed, S::Running));
    CHECK(!canTransition(S::Paused, S::Completed));
    CHECK(!canTransition(S::Ready, S::Paused));
    CHECK(!canTransition(S::Running, S::Running));
    JobStateMachine sm;
    CHECK_CODE(sm.transition(S::Running), ErrorCode::InvalidState);
    CHECK(sm.state() == S::Empty);                       // a refused transition changes nothing
    int allowed = 0;
    for (int a = 0; a < static_cast<int>(S::Count); a++)
        for (int b = 0; b < static_cast<int>(S::Count); b++) allowed += canTransition(static_cast<S>(a), static_cast<S>(b));
    CHECK(allowed > 20 && allowed < 60);
    CHECK_EQ(std::string(jobStateName(S::Interrupted)), std::string("interrupted"));
}

TEST(job_render_stream_draws_the_path) {
    StringReadStream in(serializeJob(sampleJob()));
    GrayImage img;
    img.create(57, 41, 255);
    REQUIRE_OK(renderJobStream(in, img));
    CHECK_EQ(static_cast<int>(img.at(5, 0)), 0);         // first movement along the top edge
    CHECK_EQ(static_cast<int>(img.at(28, 40)), 0);       // bottom edge
}

TEST(job_validation_rejects_foreign_files_and_trailing_path_data) {
    DrawingJob out;
    std::string foreign(200, 'x');
    Status st = deserializeJob(foreign, out);
    CHECK_CODE(st, ErrorCode::Corrupt);
    CHECK(st.message.find("Not a Sketch-O-Tron job") != std::string::npos);     // named for what it is
    // Extra bytes inside the path section (with a consistent length field and checksum) are refused.
    std::string data = serializeJob(sampleJob());
    size_t crcPos = data.size() - 4;
    data.insert(crcPos, std::string(2, '\0'));
    size_t hlen = static_cast<uint8_t>(data[8]) | (static_cast<uint8_t>(data[9]) << 8);
    size_t lenPos = 12 + hlen + 4;
    uint32_t pathLen = static_cast<uint8_t>(data[lenPos]) | (static_cast<uint8_t>(data[lenPos + 1]) << 8);
    pathLen += 2;
    data[lenPos] = static_cast<char>(pathLen & 0xFF);
    data[lenPos + 1] = static_cast<char>((pathLen >> 8) & 0xFF);
    fixCrc(data);
    CHECK_CODE(deserializeJob(data, out), ErrorCode::Corrupt);
}

// The path's scratch file name is kept in the store itself, not on the heap
// (the workspace's path lives from one conversion to the next, and a name
// made while a conversion ran stayed where the heap had room then,
// REQ-CHAT-20261205-017): a name of up to kScratchNameMax characters is
// used as given, a longer one is refused rather than cut.
TEST(pathstore_keeps_its_scratch_name_in_the_store) {
    MemFileSystem fs(512 * 1024);
    fs.makeDir("/tmp");
    const std::string longest = "/tmp/" + std::string(PathStore::kScratchNameMax - 5, 'n');
    PathStore store;
    store.begin(&fs, longest, 64, 64 * 1024);
    for (int i = 0; i < 200; i++) REQUIRE(store.add(IPt(i, i % 7)));
    REQUIRE_OK(store.finish());
    CHECK(store.onStorage());
    CHECK(fs.exists(longest));
    PathStore moved(std::move(store));   // the file and its name go with the move
    store.clear();
    CHECK(fs.exists(longest));
    moved.clear();
    CHECK(!fs.exists(longest));

    PathStore tooLong;
    tooLong.begin(&fs, longest + "x", 64, 64 * 1024);
    CHECK(tooLong.failure().code == ErrorCode::InvalidArgument);
    CHECK(!tooLong.add(IPt(1, 1)));
    tooLong.begin(&fs, "/tmp/path.scratch", 64, 64 * 1024);   // begin() again starts afresh
    CHECK_OK(tooLong.failure());
    CHECK(tooLong.add(IPt(1, 1)));
}

// The job header names its coordinate system with the constant itself: no
// copy of it is made per header (a job read back has it too,
// job_creation_and_serialization_roundtrip), and it is what a job file records.
TEST(job_header_coordinate_system_is_the_constant) {
    JobHeader h;
    CHECK(h.coordinates == kJobCoordinateSystem);
    CHECK_EQ(h.toJson().get("coordinates").asString(""), std::string(kJobCoordinateSystem));
}

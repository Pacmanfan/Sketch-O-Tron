#include "common/json.h"
#include "common/util.h"
#include "diagnostics/logger.h"
#include "alloc_track.h"
#include "test.h"

using namespace sot;

TEST(json_roundtrip_preserves_values_and_order) {
    Json j = Json::object();
    j.set("b", 2).set("a", "text \"quoted\"\n").set("f", 1.5).set("t", true).set("n", Json());
    j.set("arr", Json::array().push(1).push("x").push(Json::object().set("k", -7)));
    std::string text = j.dump();
    Json back;
    std::string err;
    REQUIRE(Json::parse(text, back, &err));
    CHECK_EQ(back.dump(), text);
    CHECK_EQ(back.members()[0].first, std::string("b"));
    CHECK_EQ(back.get("arr").at(2).get("k").asInt(), -7);
    CHECK(back.get("n").isNull());
    CHECK_EQ(back.get("a").asString(), std::string("text \"quoted\"\n"));
    CHECK(back.get("missing").isNull());
}

TEST(json_rejects_malformed_documents) {
    Json j;
    for (const char* bad : {"", "{", "[1,]", "{\"a\":}", "{\"a\":1}x", "nul", "\"unterminated", "{'a':1}", "[1 2]", "1e999", "{\"a\":1,}"})
        CHECK(!Json::parse(bad, j));
    std::string deep(64, '[');
    deep += std::string(64, ']');
    CHECK(!Json::parse(deep, j));                       // nesting limit
    CHECK(!Json::parse("[1,2,3]", j, nullptr, 3));      // size limit
    CHECK(Json::parse(" [1, 2 ,3 ] ", j));
    CHECK_EQ(j.size(), static_cast<size_t>(3));
}

// A request body handed over as a view of a transport's buffer
// (ApiRequest::setBodyView): no terminator, and bytes after it that are not
// part of the document (REQ-CHAT-20261205-018 step 2.4).
TEST(json_parses_a_byte_range_without_a_terminator) {
    const char doc[] = {'{', '"', 'a', '"', ':', '1', '}', 'x', ']'};
    Json j;
    CHECK(Json::parse(doc, 7, j));
    CHECK_EQ(j.get("a").asInt(), 1);
    CHECK(!Json::parse(doc, 8, j));                     // a trailing byte inside the range is refused
    CHECK(!Json::parse(doc, 5, j));                     // cut short
    CHECK(!Json::parse(doc, 7, j, nullptr, 6));         // size limit
    CHECK(!Json::parse(nullptr, 0, j));
    const char lit[] = {'t', 'r', 'u', 'e', 'x'};
    CHECK(Json::parse(lit, 4, j));                      // a literal ending exactly at the end of the range
    CHECK(j.asBool(false));
    CHECK(!Json::parse(lit, 3, j));                     // and never read past it
    const char num[] = {'4', '2', '7'};
    CHECK(Json::parse(num, 2, j));
    CHECK_EQ(j.asInt(), 42);
    std::string err;
    CHECK(!Json::parse(doc, 8, j, &err));
    CHECK(err.find("trailing") != std::string::npos);
}

TEST(crc32_matches_reference_vector) {
    CHECK_EQ(crc32("123456789", 9), 0xCBF43926u);
    uint32_t part = crc32("1234", 4);
    CHECK_EQ(crc32("56789", 5, part), 0xCBF43926u);     // incremental
}

TEST(rng_is_deterministic_per_seed) {
    Rng a(42), b(42), c(43);
    bool differs = false;
    for (int i = 0; i < 100; i++) {
        uint64_t va = a.next();
        CHECK_EQ(va, b.next());
        if (va != c.next()) differs = true;
    }
    CHECK(differs);
    Rng d(7);
    for (int i = 0; i < 1000; i++) {
        double u = d.uniform();
        CHECK(u >= 0.0 && u < 1.0);
    }
}

TEST(identifiers_and_names_are_validated) {
    CHECK(isSafeId("art-0001"));
    CHECK(!isSafeId(""));
    CHECK(!isSafeId("../etc"));
    CHECK(!isSafeId("a/b"));
    CHECK(!isSafeId("a.b"));
    CHECK(!isSafeId(std::string(49, 'a')));
    CHECK(isValidName("My Portrait 2"));
    CHECK(!isValidName("bad/name"));
    CHECK(!isValidName(" leading"));
    CHECK(!isValidName(std::string("ctl\x01")));
    CHECK_EQ(sanitizeName("  a/b\\c\n "), std::string("abc"));
    CHECK_EQ(sanitizeName("///"), std::string("Untitled"));
    CHECK_EQ(formatDuration(3725), std::string("1h 02m"));
    CHECK_EQ(formatDuration(75), std::string("1m 15s"));
}

TEST(logger_ring_keeps_newest_and_counts_errors) {
    Logger log(4);
    for (int i = 0; i < 6; i++) log.logf(i == 5 ? LogLevel::Error : LogLevel::Info, "t", "m%d", i);
    auto e = log.recent();
    REQUIRE(e.size() == 4);
    CHECK_EQ(e.front().message, std::string("m2"));
    CHECK_EQ(e.back().message, std::string("m5"));
    CHECK_EQ(log.errorCount(), 1u);
    CHECK_EQ(log.recent(2).size(), static_cast<size_t>(2));
    CHECK_EQ(e.back().seq, 6u);
}

// The ring's memory is taken when the logger is made: an entry allocates
// nothing, so a line logged during a conversion cannot stay behind in the
// heap block the conversion used (REQ-CHAT-20261205-017). Long entries take
// the room of older ones; what is kept is returned exactly.
TEST(logger_entries_allocate_nothing_and_long_ones_push_out_older_ones) {
    Logger log(4);   // 4 x 80 bytes of text
    const size_t before = sot_test::heapLive();
    for (int i = 0; i < 50; i++) log.logf(LogLevel::Info, "pipeline", "stage %d: heap free %u, largest block %u", i, 80000u + i, 57332u);
    log.log(LogLevel::Warn, "app", std::string(40, 'w'));
    CHECK_EQ(sot_test::heapLive(), before);
    auto e = log.recent();
    REQUIRE(!e.empty());
    CHECK_EQ(e.back().message, std::string(40, 'w'));
    CHECK_EQ(e.back().tag, std::string("app"));
    CHECK(e.back().level == LogLevel::Warn);
    CHECK_EQ(e.back().seq, 51u);
    CHECK_EQ(e.front().message, std::string("stage ") + std::to_string(e.front().seq - 1) + ": heap free " + std::to_string(80000 + e.front().seq - 1) + ", largest block 57332");
    // A message longer than the limit is cut, and the older entries keep
    // only the rest of the ring's text.
    log.log(LogLevel::Info, "t", std::string(300, 'x'));
    e = log.recent();
    CHECK_EQ(e.back().message, std::string(Logger::kMaxMessage, 'x'));
    size_t text = 0;
    for (const LogEntry& x : e) text += x.tag.size() + x.message.size();
    CHECK(text <= 4 * Logger::kTextPerEntry);
    for (int i = 0; i < 4; i++) log.logf(LogLevel::Info, "t", "m%d", i);
    e = log.recent();
    REQUIRE(e.size() == 4u);
    CHECK_EQ(e.front().message, std::string("m0"));
    CHECK_EQ(log.warningCount(), 1u);
    // A ring smaller than the limit cuts an entry to what it holds.
    Logger one(1);
    one.log(LogLevel::Info, "tag", std::string(300, 'y'));
    const std::vector<LogEntry> only = one.recent();
    REQUIRE(only.size() == 1u);
    CHECK_EQ(only[0].message, std::string(Logger::kTextPerEntry - 3, 'y'));
    CHECK_EQ(only[0].tag, std::string("tag"));
}

// ---- touch calibration ---------------------------------------------------------
#include "configuration/settings.h"
#include "configuration/touch_calibration.h"

namespace {
// Raw reading a panel with the given true calibration returns at a pixel.
RawTouch rawAt(const TouchCalibration& t, int x, int y) {
    auto raw = [](int p, int lo, int hi, int size, bool inv) { return inv ? hi - (hi - lo) * p / (size - 1) : lo + (hi - lo) * p / (size - 1); };
    const int a = raw(x, t.xMin, t.xMax, 320, t.invertX), b = raw(y, t.yMin, t.yMax, 240, t.invertY);
    RawTouch r;
    r.u = t.swapXY ? b : a;
    r.v = t.swapXY ? a : b;
    return r;
}
}  // namespace

TEST(touchcal_recovers_range_direction_and_axis_assignment) {
    // Every combination of swapped and reversed axes, with the ranges measured on the development board.
    for (int variant = 0; variant < 8; variant++) {
        TouchCalibration truth;
        truth.valid = true;
        truth.xMin = 150; truth.xMax = 3680; truth.yMin = 220; truth.yMax = 3800;
        truth.swapXY = variant & 1; truth.invertX = variant & 2; truth.invertY = variant & 4;
        RawTouch corners[4];
        for (int i = 0; i < 4; i++) {
            int x, y;
            touchCalTarget(i, 320, 240, x, y);
            corners[i] = rawAt(truth, x, y);
        }
        TouchCalibration cal;
        REQUIRE_OK(computeTouchCalibration(corners, 320, 240, cal));
        CHECK(cal.valid);
        CHECK_EQ(cal.swapXY, truth.swapXY);
        CHECK_EQ(cal.invertX, truth.invertX);
        CHECK_EQ(cal.invertY, truth.invertY);
        for (int px : {0, 37, 160, 319})
            for (int py : {0, 99, 239}) {
                RawTouch r = rawAt(truth, px, py);
                int x, y;
                mapTouch(cal, r.u, r.v, 320, 240, x, y);
                CHECK_NEAR(x, px, 2);
                CHECK_NEAR(y, py, 2);
            }
    }
}

TEST(touchcal_refuses_readings_that_are_not_a_rectangle) {
    TouchCalibration before;
    before.xMin = 11;
    TouchCalibration cal = before;
    RawTouch same[4] = {{2000, 2000}, {2010, 2005}, {1990, 2003}, {2001, 1998}};       // one spot pressed four times
    CHECK_CODE(computeTouchCalibration(same, 320, 240, cal), ErrorCode::InvalidArgument);
    RawTouch missed[4] = {{3600, 3700}, {250, 3700}, {250, 300}, {2000, 300}};          // fourth target missed
    CHECK_CODE(computeTouchCalibration(missed, 320, 240, cal), ErrorCode::InvalidArgument);
    CHECK(cal == before);                                                               // a failure changes nothing
}

TEST(touchcal_is_stored_in_settings_and_old_settings_still_load) {
    Settings s;
    s.display.touch.valid = true;
    s.display.touch.xMin = 150; s.display.touch.xMax = 3680; s.display.touch.yMin = 220; s.display.touch.yMax = 3800;
    s.display.touch.invertX = true;
    Settings back;
    REQUIRE_OK(Settings::fromJson(s.toJson(), back));
    CHECK(back.display.touch == s.display.touch);
    // Settings written before the calibration existed have no touch keys: built-in values.
    Json old = Settings().toJson();
    Json display = Json::object();
    display.set("brightness", 60);
    old.set("display", display);
    Settings loaded;
    REQUIRE_OK(Settings::fromJson(old, loaded));
    CHECK(!loaded.display.touch.valid);
    CHECK_EQ(loaded.display.brightness, 60);
    // An implausible stored range is rejected.
    s.display.touch.xMax = s.display.touch.xMin + 10;
    CHECK(!s.validate().ok());
}

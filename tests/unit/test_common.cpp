#include "common/json.h"
#include "common/util.h"
#include "diagnostics/logger.h"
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

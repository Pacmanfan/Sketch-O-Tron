// Stroke IR v1 (core/drawing/stroke_store.h, ADR-000216): integer 1/8-pixel
// coordinates, zig-zag varint deltas, a versioned header and a checksummed
// end record. The bytes are the same in memory and on storage.
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "common/util.h"
#include "drawing/stroke_store.h"
#include "fixtures.h"
#include "test.h"

using namespace sot;
using namespace sot_test;

namespace {
std::vector<Stroke> randomStrokes(uint32_t seed, int n) {
    Rng rng(seed);
    std::vector<Stroke> out;
    for (int i = 0; i < n; i++) {
        Stroke s;
        const int len = 1 + static_cast<int>(rng.range(0, 60));
        double x = rng.range(0, 700), y = rng.range(0, 1000);
        for (int k = 0; k < len; k++) {
            s.push_back(Pt(static_cast<float>(x), static_cast<float>(y)));
            // mostly small steps, sometimes a long jump (multi-byte deltas)
            const double r = rng.uniform() < 0.1 ? 1300.0 : 3.0;
            x += rng.range(-r, r);
            y += rng.range(-r, r);
        }
        out.push_back(s);
    }
    return out;
}

std::string storeBytes(const StrokeStore& store, MemFileSystem* fs, const std::string& path) {
    (void)store;
    std::string data;
    if (fs) (void)fs->readFile(path, data, 1 << 24);
    return data;
}
}  // namespace

TEST(stroke_ir_round_trip_rounds_to_an_eighth_pixel_in_memory_and_on_storage) {
    const std::vector<Stroke> strokes = randomStrokes(11, 400);
    std::string spilled;
    for (int onStorage = 0; onStorage < 2; onStorage++) {
        MemFileSystem fs(8 * 1024 * 1024);
        (void)fs.makeDir("/tmp");
        StrokeStore store;
        store.begin(onStorage ? &fs : nullptr, "/tmp/s.scratch", 300);
        store.describe(519, 348, true);
        for (const auto& s : strokes) REQUIRE(store.add(s));
        REQUIRE_OK(store.finish());
        CHECK_EQ(store.onStorage(), onStorage != 0);
        CHECK_EQ(store.count(), 400u);
        CHECK_OK(store.verify());
        CHECK_EQ(store.frameWidth(), 519);
        CHECK_EQ(store.frameHeight(), 348);
        CHECK(store.ordered());
        StrokeStore::Reader r;
        REQUIRE_OK(store.open(r));
        Stroke got;
        size_t i = 0;
        uint64_t points = 0;
        while (r.next(got)) {
            REQUIRE(i < strokes.size());
            REQUIRE(got.size() == strokes[i].size());
            for (size_t k = 0; k < got.size(); k++) {
                CHECK_EQ(got[k].x, strokeIrRound(strokes[i][k].x));
                CHECK_EQ(got[k].y, strokeIrRound(strokes[i][k].y));
                CHECK(std::fabs(got[k].x - strokes[i][k].x) <= 1.0f / 16.0f + 1e-4f);
            }
            points += got.size();
            i++;
        }
        CHECK(!r.failed());
        CHECK_EQ(i, strokes.size());
        CHECK_EQ(points, store.points());
        if (onStorage) spilled = storeBytes(store, &fs, "/tmp/s.scratch");
        if (onStorage) CHECK_EQ(static_cast<uint64_t>(spilled.size()), store.bytes());
    }
    // The format: header, then records, then the end record with the checksum.
    REQUIRE(spilled.size() > 21);
    CHECK(spilled.compare(0, 4, "SOTS") == 0);
    CHECK_EQ(static_cast<int>(spilled[4]), static_cast<int>(kStrokeIrVersion));
    CHECK_EQ(static_cast<int>(spilled[5]), 1);                    // ordered
    CHECK_EQ(static_cast<int>(spilled[6]), kStrokeIrShift);
    CHECK_EQ((static_cast<uint8_t>(spilled[8]) | (static_cast<uint8_t>(spilled[9]) << 8)), 519);
    const size_t end = spilled.size() - 5;
    CHECK_EQ(static_cast<int>(spilled[end]), 0);
    const uint32_t crc = crc32(spilled.data(), end + 1, 0);
    uint32_t stored = 0;
    for (int b = 0; b < 4; b++) stored |= static_cast<uint32_t>(static_cast<uint8_t>(spilled[end + 1 + static_cast<size_t>(b)])) << (8 * b);
    CHECK_EQ(stored, crc);
}

TEST(stroke_ir_is_smaller_than_float_records) {
    // A traced line: unit steps, as the centreline tracer and the hatching write them.
    std::vector<Stroke> strokes;
    for (int i = 0; i < 200; i++) {
        Stroke s;
        for (int k = 0; k < 50; k++) s.push_back(Pt(static_cast<float>(10 + k) + 0.5f * static_cast<float>(k % 2), static_cast<float>(i) + 0.25f * static_cast<float>(k % 3)));
        strokes.push_back(s);
    }
    StrokeStore store;
    store.begin(nullptr, "", 0);
    for (const auto& s : strokes) REQUIRE(store.add(s));
    REQUIRE_OK(store.finish());
    const uint64_t floats = 200ull * (4 + 16 + 50 * 8);   // the format before v1
    CHECK(store.bytes() * 3 < floats);                    // at least three times smaller
    CHECK(store.bytes() < 200ull * 112);                  // about two bytes a point
}

// A store on storage writes a stroke's record out as it is made: its buffer
// never grows beyond its allowance and the room for a typical record, however
// long the stroke (built whole in the buffer first, a stroke of 500 points
// doubled the buffer in one block, which the device could not get with a
// phone's page open; REQ-CHAT-20261206-014). The file is byte for byte what a
// store in memory holds.
TEST(stroke_ir_a_long_stroke_goes_to_storage_in_pieces_and_reads_back_the_same) {
    std::vector<Stroke> strokes;
    Stroke longOne;
    for (int i = 0; i < 1000; i++) longOne.push_back(Pt(static_cast<float>((i * 37) % 500) + 0.125f * static_cast<float>(i % 8), static_cast<float>((i * 91) % 300)));
    strokes.push_back(Stroke{Pt(1, 1), Pt(2, 2)});
    strokes.push_back(longOne);
    strokes.push_back(Stroke{Pt(5, 5)});
    strokes.push_back(longOne);
    strokes.push_back(Stroke{Pt(7, 7), Pt(8, 8), Pt(9, 9)});

    StrokeStore memory;
    memory.begin(nullptr, "", 0);
    for (const auto& s : strokes) REQUIRE(memory.add(s));
    REQUIRE_OK(memory.finish());

    MemFileSystem fs;
    StrokeStore spilled;
    const size_t allowance = 2048;
    spilled.begin(&fs, "/strokes.scratch", allowance);
    const size_t room = spilled.bufferCapacity();
    CHECK(room >= allowance && room <= allowance + 512);
    for (const auto& s : strokes) {
        REQUIRE(spilled.add(s));
        CHECK_EQ(spilled.bufferCapacity(), room);   // never grown
    }
    REQUIRE_OK(spilled.finish());
    REQUIRE_OK(spilled.verify());
    CHECK_EQ(spilled.bytes(), memory.bytes());
    CHECK_EQ(spilled.count(), memory.count());

    StrokeStore::Reader a, b, la, lb;
    REQUIRE_OK(memory.open(a));
    REQUIRE_OK(spilled.open(b));
    REQUIRE_OK(memory.open(la));
    REQUIRE_OK(spilled.open(lb));
    StrokeInfo ia, ib;
    Stroke sa, sb;
    size_t n = 0;
    while (a.nextInfo(ia)) {
        REQUIRE(b.nextInfo(ib));
        CHECK_EQ(ia.count, ib.count);
        REQUIRE(la.load(ia, sa));
        REQUIRE(lb.load(ib, sb));
        REQUIRE(sa.size() == sb.size());
        for (size_t i = 0; i < sa.size(); i++) CHECK(sa[i].x == sb[i].x && sa[i].y == sb[i].y);
        n++;
    }
    CHECK(!b.nextInfo(ib));
    CHECK_EQ(n, strokes.size());
    // The file itself is the memory store's bytes.
    std::string file;
    REQUIRE_OK(fs.readFile("/strokes.scratch", file, 1u << 20));
    CHECK_EQ(file.size(), static_cast<size_t>(memory.bytes()));
}

TEST(stroke_ir_single_points_heads_and_random_access) {
    StrokeStore store;
    store.begin(nullptr, "", 0);
    REQUIRE(store.add(Stroke{Pt(3.3f, -2.0f)}));
    REQUIRE(store.add(Stroke{Pt(1, 1), Pt(2, 2)}));
    REQUIRE(store.add(Stroke{Pt(0, 0), Pt(100000.0f, -100000.0f), Pt(0.125f, 0.0f)}));
    REQUIRE_OK(store.finish());
    StrokeStore::Reader r, loader;
    REQUIRE_OK(store.open(r));
    REQUIRE_OK(store.open(loader));
    std::vector<StrokeInfo> infos;
    StrokeInfo info;
    while (r.nextInfo(info)) infos.push_back(info);
    REQUIRE(infos.size() == 3u);
    CHECK_EQ(infos[0].count, 1u);
    CHECK_EQ(infos[0].first.x, 3.25f);                       // nearest eighth
    CHECK_EQ(infos[0].last.x, 3.25f);
    CHECK_EQ(infos[2].last.x, 0.125f);
    Stroke s;
    REQUIRE(loader.load(infos[2], s));
    REQUIRE(s.size() == 3u);
    CHECK_EQ(s[1].x, 100000.0f);
    CHECK_EQ(s[1].y, -100000.0f);
    REQUIRE(loader.load(infos[0], s));
    CHECK(s.size() == 1u);
    CHECK(!loader.failed());
}

TEST(stroke_ir_refuses_damage_and_unfinished_stores) {
    MemFileSystem fs(1024 * 1024);
    (void)fs.makeDir("/tmp");
    StrokeStore store;
    store.begin(&fs, "/tmp/d.scratch", 64);
    for (const auto& s : randomStrokes(5, 40)) REQUIRE(store.add(s));
    StrokeStore::Reader r;
    CHECK_CODE(store.open(r), ErrorCode::InvalidState);      // not finished
    REQUIRE_OK(store.finish());
    CHECK(!store.add(Stroke{Pt(1, 1)}));                     // finished: no more strokes
    CHECK(store.failure().code == ErrorCode::InvalidState);
    // A store whose failure is set refuses to open; a fresh one over a damaged file fails verify.
    StrokeStore good;
    good.begin(&fs, "/tmp/e.scratch", 64);
    for (const auto& s : randomStrokes(5, 40)) REQUIRE(good.add(s));
    REQUIRE_OK(good.finish());
    CHECK_OK(good.verify());
    std::string data;
    REQUIRE_OK(fs.readFile("/tmp/e.scratch", data, 1 << 20));
    data[data.size() / 2] = static_cast<char>(data[data.size() / 2] ^ 0x10);
    REQUIRE_OK(fs.writeFile("/tmp/e.scratch", data.data(), data.size()));
    CHECK(!good.verify().ok());
    // A truncated file: the reader stops with failed(), never runs past the end.
    REQUIRE_OK(fs.writeFile("/tmp/e.scratch", data.data(), data.size() / 3));
    StrokeStore::Reader t;
    REQUIRE_OK(good.open(t));
    Stroke s;
    size_t n = 0;
    while (t.next(s)) n++;
    CHECK(t.failed());
    CHECK(n < 40u);
}

TEST(stroke_ir_empty_store_is_valid) {
    MemFileSystem fs(64 * 1024);
    (void)fs.makeDir("/tmp");
    for (int onStorage = 0; onStorage < 2; onStorage++) {
        StrokeStore store;
        store.begin(onStorage ? &fs : nullptr, "/tmp/z.scratch", 0);
        REQUIRE_OK(store.finish());
        CHECK(store.empty());
        CHECK_OK(store.verify());
        StrokeStore::Reader r;
        REQUIRE_OK(store.open(r));
        Stroke s;
        CHECK(!r.next(s));
        CHECK(!r.failed());
        CHECK_EQ(store.bytes(), 21u);                        // header and end record
    }
}

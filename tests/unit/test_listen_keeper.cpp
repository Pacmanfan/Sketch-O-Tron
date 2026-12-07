// Sketch-O-Tron — the browser page's server kept listening (SOT-NET-006,
// REQ-CHAT-20261206-011, ADR-000228): ListenKeeper over a port that behaves
// as the device's did.
//
// The device's port (ESPAsyncWebServer over lwIP) starts without telling
// whether it worked. It did not, three times of three, when the access point
// was started again within two minutes of a status socket's close: lwIP
// refused to bind port 80 while that connection was in TIME-WAIT, and the
// firmware took the page for served. FakePort is that port: open() works
// only while nothing holds the port, and says nothing either way.
//
// What is checked here is the logic above the sockets. That lwIP refuses the
// bind, and that removing its TIME-WAIT connections frees the port, is the
// board's to show (docs/BUILD_AND_TEST.md, the console's `web`).
#include <cstdio>
#include <string>
#include <vector>

#include "alloc_track.h"
#include "diagnostics/logger.h"
#include "network/listen_keeper.h"
#include "test.h"

using namespace sot;

namespace {

struct FakePort : IListenPort {
    bool isOpen = false;
    int stale = 0;        // closed connections that still hold the port (TIME-WAIT): dropStale() removes them
    int held = 0;         // something else holds the port: dropStale() cannot remove it
    bool broken = false;  // open() fails whatever holds the port (no memory, say)
    int opens = 0, closes = 0, drops = 0, asked = 0;

    void open() override {
        opens++;
        if (isOpen) return;
        if (!broken && stale == 0 && held == 0) isOpen = true;
    }
    void close() override {
        closes++;
        isOpen = false;
    }
    bool listening() override {
        asked++;
        return isOpen;
    }
    int dropStale() override {
        drops++;
        const int n = stale;
        stale = 0;
        return n;
    }
    void describe(char* text, size_t size) override { snprintf(text, size, "port 80: time-wait %d, open %d", stale, held); }
};

std::vector<std::string> lines(const Logger& log, LogLevel level) {
    std::vector<std::string> out;
    for (const LogEntry& e : log.recent())
        if (e.level == level && e.tag == "web") out.push_back(e.message);
    return out;
}
bool has(const std::vector<std::string>& v, const std::string& part) {
    for (const std::string& s : v)
        if (s.find(part) != std::string::npos) return true;
    return false;
}

}  // namespace

// The ordinary start: one open, the port asked, ready, one line in the log.
TEST(listen_keeper_starts_the_port_when_the_link_comes_on) {
    FakePort port;
    Logger log(16);
    ListenKeeper keeper(port, &log);
    CHECK(!keeper.ready());
    keeper.poll(0);                       // the link is off: nothing is opened
    CHECK_EQ(port.opens, 0);
    keeper.want(true, 1000);
    CHECK(keeper.ready());
    CHECK_EQ(port.opens, 1);
    CHECK_EQ(port.drops, 0);              // nothing is removed from a port that opened
    keeper.want(true, 1001);              // the same again changes nothing
    for (uint64_t t = 1002; t < 9000; t += 7) keeper.poll(t);
    CHECK_EQ(port.opens, 1);
    CHECK(keeper.ready());
    const ListenKeeper::Counters& c = keeper.counters();
    CHECK_EQ(c.starts, 1u);
    CHECK_EQ(c.tries, 1u);
    CHECK_EQ(c.failedTries, 0u);
    CHECK_EQ(c.lost, 0u);
    CHECK(has(lines(log, LogLevel::Info), "page server listening"));
    CHECK(lines(log, LogLevel::Warn).empty());
    port.stale = 1;                       // the server closed a connection first: the IP stack keeps it
    keeper.want(false, 9000);
    CHECK(!keeper.ready());
    CHECK_EQ(port.closes, 1);
    CHECK(has(lines(log, LogLevel::Info), "page server closed (port 80: time-wait 1, open 0)"));   // what the session leaves on the port
    CHECK_EQ(port.drops, 0);              // and nothing is removed for it: only a refused start does that
    keeper.want(false, 9001);
    CHECK_EQ(port.closes, 1);
    CHECK(lines(log, LogLevel::Warn).empty());
}

// The board's failure (REQ-CHAT-20261206-011): a closed connection still
// holds the port when the access point comes on again. The start is refused
// without a word; the keeper asks, has the connection removed and starts
// again in the same call, so the page answers from the first moment the
// address is shown. The log says what was in the way.
TEST(listen_keeper_clears_a_port_held_by_closed_connections_and_starts_at_once) {
    FakePort port;
    Logger log(16);
    ListenKeeper keeper(port, &log);
    keeper.want(true, 0);
    keeper.want(false, 60000);
    port.stale = 2;                       // two status sockets closed by the server first: TIME-WAIT
    keeper.want(true, 61000);             // the access point again, inside the two minutes
    CHECK(keeper.ready());
    CHECK(port.isOpen);
    CHECK_EQ(port.stale, 0);
    CHECK_EQ(port.opens, 3);              // the first session's, the refused one, the one after the removal
    CHECK_EQ(port.drops, 1);
    const ListenKeeper::Counters& c = keeper.counters();
    CHECK_EQ(c.starts, 2u);
    CHECK_EQ(c.startsAfterDrop, 1u);
    CHECK_EQ(c.dropped, 2u);
    CHECK_EQ(c.failedTries, 0u);          // it is listening when the call returns: not a failed try
    const std::vector<std::string> warn = lines(log, LogLevel::Warn);
    REQUIRE(warn.size() == 1);
    CHECK(warn[0].find("start refused") != std::string::npos);
    CHECK(warn[0].find("time-wait 2") != std::string::npos);   // what held the port, as it was before the removal
    CHECK(warn[0].find("2 closed connection(s) dropped, listening") != std::string::npos);
}

// The old firmware's behaviour, as a check that this test can fail: a start
// that is taken for done without asking leaves the page dead.
TEST(listen_keeper_a_port_that_is_not_asked_stays_closed) {
    FakePort port;
    port.stale = 1;
    port.open();                          // "server.begin(); g_started = true;"
    CHECK(!port.isOpen);
    port.open();                          // and nothing ever opens it
    CHECK(!port.isOpen);
}

// A start that cannot be helped by removing anything is tried again: every
// second ten times, then every five seconds, for as long as the link is on.
// The first failure and every tenth are in the log, and the success is.
TEST(listen_keeper_tries_again_until_the_port_opens_and_says_so) {
    FakePort port;
    Logger log(32);
    ListenKeeper keeper(port, &log);
    port.held = 1;                        // not a closed connection: dropStale() finds nothing
    keeper.want(true, 10000);
    CHECK(!keeper.ready());
    CHECK_EQ(port.opens, 1);
    CHECK_EQ(port.drops, 1);
    CHECK_EQ(keeper.nextTryMs(), 10000u + ListenKeeper::kRetryMs);
    {
        const std::vector<std::string> warn = lines(log, LogLevel::Warn);
        REQUIRE(warn.size() == 1);
        CHECK(warn[0].find("NOT listening, try 1") != std::string::npos);
        CHECK(warn[0].find("open 1") != std::string::npos);     // what holds it
        CHECK(warn[0].find("next try in 1 s") != std::string::npos);
    }
    // The main loop passes every few milliseconds: no try before its time.
    for (uint64_t t = 10001; t < 10000 + ListenKeeper::kRetryMs; t += 9) keeper.poll(t);
    CHECK_EQ(port.opens, 1);
    keeper.poll(10000 + ListenKeeper::kRetryMs);
    CHECK_EQ(port.opens, 2);
    // Fifty seconds of it.
    for (uint64_t t = 11001; t <= 60000; t += 3) keeper.poll(t);
    CHECK(!keeper.ready());
    const ListenKeeper::Counters& c = keeper.counters();
    // Tries at 10, 11 .. 19 s (ten, a second apart), then every 5 s: 24, 29 .. 59.
    CHECK_EQ(c.tries, 10u + 8u);
    CHECK_EQ(c.failedTries, c.tries);
    CHECK_EQ(c.rowTries, c.tries);
    CHECK_EQ(c.starts, 0u);
    CHECK_EQ(static_cast<uint32_t>(port.opens), c.tries);
    {
        const std::vector<std::string> warn = lines(log, LogLevel::Warn);
        CHECK_EQ(warn.size(), static_cast<size_t>(2));          // try 1 and try 10: the log is not filled
        CHECK(has(warn, "NOT listening, try 10"));
        CHECK(has(warn, "next try in 5 s"));
    }
    // What held the port goes away: the next try opens it.
    port.held = 0;
    const uint64_t due = keeper.nextTryMs();
    keeper.poll(due - 1);
    CHECK(!keeper.ready());
    keeper.poll(due);
    CHECK(keeper.ready());
    CHECK_EQ(c.starts, 1u);
    CHECK_EQ(c.rowTries, 0u);
    CHECK(c.lastFailMs > 0);
    CHECK(has(lines(log, LogLevel::Info), "page server listening after 18 failed tries"));
    const int opens = port.opens;
    for (uint64_t t = due + 1; t < due + 30000; t += 11) keeper.poll(t);
    CHECK_EQ(port.opens, opens);          // open: nothing more is tried
}

// A try that removes closed connections and still cannot open is a failed
// try like any other; the log shows what is left.
TEST(listen_keeper_a_removal_that_does_not_help_is_followed_by_tries) {
    FakePort port;
    Logger log(16);
    ListenKeeper keeper(port, &log);
    port.stale = 1;
    port.held = 1;
    keeper.want(true, 0);
    CHECK(!keeper.ready());
    CHECK_EQ(port.stale, 0);
    CHECK_EQ(keeper.counters().dropped, 1u);
    CHECK_EQ(keeper.counters().startsAfterDrop, 0u);
    const std::vector<std::string> warn = lines(log, LogLevel::Warn);
    REQUIRE(warn.size() == 1);
    CHECK(warn[0].find("time-wait 0, open 1") != std::string::npos);
    port.held = 0;
    keeper.poll(ListenKeeper::kRetryMs);
    CHECK(keeper.ready());
}

// The link goes off while the start is still failing: nothing more is tried,
// and the next session starts with a fresh count.
TEST(listen_keeper_stops_trying_when_the_link_goes_off) {
    FakePort port;
    ListenKeeper keeper(port);            // no log: nothing to write to, nothing crashes
    port.broken = true;
    keeper.want(true, 0);
    for (uint64_t t = 1; t < 4000; t += 5) keeper.poll(t);
    CHECK(!keeper.ready());
    const int opens = port.opens;
    CHECK(opens >= 4);
    keeper.want(false, 4000);
    for (uint64_t t = 4001; t < 30000; t += 5) keeper.poll(t);
    CHECK_EQ(port.opens, opens);
    CHECK_EQ(keeper.counters().rowTries, 0u);
    port.broken = false;
    keeper.want(true, 30000);
    CHECK(keeper.ready());
    CHECK_EQ(keeper.counters().starts, 1u);
}

// A listener that goes away while the link is on is noticed on the next pass
// (the port is asked every time, the answer is never remembered) and started
// again; until it is back the page is not reported as answering.
TEST(listen_keeper_notices_a_listener_that_went_away) {
    FakePort port;
    Logger log(16);
    ListenKeeper keeper(port, &log);
    keeper.want(true, 0);
    REQUIRE(keeper.ready());
    port.isOpen = false;                  // gone, and not through the keeper
    port.broken = true;
    keeper.poll(500);
    CHECK(!keeper.ready());
    CHECK_EQ(keeper.counters().lost, 1u);
    CHECK(has(lines(log, LogLevel::Warn), "stopped listening while the access point is on"));
    port.broken = false;
    keeper.poll(500 + ListenKeeper::kRetryMs);
    CHECK(keeper.ready());
    CHECK_EQ(keeper.counters().starts, 2u);
    CHECK_EQ(keeper.counters().lost, 1u);
}

// The keeper asks for no memory: the heap with the access point on is the
// tightest the device has (SOT-STO-003). With a log, a line goes into the
// log's own ring, which was made at the start.
TEST(listen_keeper_allocates_nothing) {
    FakePort port;
    Logger log(16);
    ListenKeeper keeper(port, &log);
    port.stale = 1;
    const size_t before = sot_test::heapLive();
    sot_test::heapResetPeak();
    keeper.want(true, 0);                 // refused, cleared, started: one warning
    port.isOpen = false;
    port.held = 1;
    for (uint64_t t = 1; t < 30000; t += 4) keeper.poll(t);   // lost, and tries that fail
    port.held = 0;
    for (uint64_t t = 30000; t < 40000; t += 4) keeper.poll(t);
    keeper.want(false, 40000);
    CHECK(keeper.counters().failedTries > 10u);
    CHECK_EQ(sot_test::heapPeak(), before);
    CHECK_EQ(sot_test::heapLive(), before);
    CHECK(sizeof(ListenKeeper) <= 96);    // its counters: static memory on the device, nothing on the heap
}

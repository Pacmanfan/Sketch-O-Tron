// The live status written as text (Api::statusText, REQ-CHAT-20261205-018)
// is the same document, byte for byte, as the tree it replaced: the tree is
// built here, as Api::statusJson() built it before, and compared with the
// text in every state a browser sees.
#include <cstdio>

#include "alloc_track.h"
#include "fixtures.h"
#include "common/util.h"
#include "network/api.h"
#include "test.h"

using namespace sot;
using namespace sot_test;

namespace {
// The former Api::statusJson(), jobJson() and positionJson(), kept as the reference.
Json referenceJob(Application& app) {
    Json j = Json::object();
    j.set("state", jobStateName(app.jobState()));
    const JobHeader& h = app.currentJob();
    j.set("id", h.id).set("name", h.name).set("artwork_id", h.artworkId);
    if (!h.id.empty()) {
        j.set("width", h.width).set("height", h.height).set("movements", h.movements);
        j.set("estimated_seconds", h.estimatedSeconds);
        j.set("algorithm", algorithmKey(h.settings.algorithm())).set("style", styleKey(h.settings.style()));
        j.set("quality", static_cast<int>(h.settings.quality()));
    }
    JobProgress p = app.progress();
    Json pr = Json::object();
    pr.set("percent", p.percent).set("done", p.done).set("total", p.total);
    pr.set("elapsed_seconds", p.elapsedSeconds).set("remaining_seconds", p.remainingSeconds).set("speed", p.speed);
    j.set("progress", pr);
    Status blocker = app.startBlocker();
    j.set("can_start", blocker.ok());
    j.set("blocker", blocker.ok() ? std::string() : blocker.message);
    return j;
}

Json referencePosition(Application& app) {
    PositionManager& p = app.position();
    const MachineProfile& m = app.settings().machine;
    Json j = Json::object();
    j.set("valid", p.valid()).set("origin_set", p.originSet()).set("reason", p.invalidReason());
    j.set("source", originSourceName(p.originSource()));
    j.set("physical", Json::object().set("x", p.physicalX()).set("y", p.physicalY()));
    if (p.valid()) j.set("logical", Json::object().set("x", p.logicalX()).set("y", p.logicalY()));
    else j.set("logical", Json());
    j.set("at_origin", app.atOrigin());
    j.set("travel", Json::object().set("min_x", m.travelMinX).set("max_x", m.travelMaxX).set("min_y", m.travelMinY).set("max_y", m.travelMaxY));
    return j;
}

Json referenceStatus(Application& app, const std::string* controller = nullptr) {
    Json j = Json::object();
    j.set("revision", app.revision());
    j.set("device", Json::object().set("name", "Sketch-O-Tron").set("version", app.version()).set("hardware", app.hardwareProfile()));
    j.set("job", referenceJob(app));
    j.set("position", referencePosition(app));
    MotionEngine& me = app.motion();
    const MachineProfile& m = app.settings().machine;
    Json mo = Json::object();
    mo.set("state", motionStateName(me.state())).set("driver", me.driver() ? me.driver()->name() : "none");
    mo.set("simulated", m.simulated()).set("available", me.state() != MotionState::Uninitialized && me.state() != MotionState::Fault);
    mo.set("fault", me.faultMessage()).set("calibrated", m.calibrated);
    j.set("motion", mo);
    Json mach = Json::object();
    mach.set("name", m.name).set("draw_width", m.drawWidth).set("draw_height", m.drawHeight);
    j.set("machine", mach);
    const Workspace& ws = app.workspace();
    Json w = Json::object();
    w.set("artwork_id", ws.artworkId).set("has_conversion", ws.hasConversion).set("has_path", ws.hasPath).set("revision", ws.revision);
    w.set("processing", app.processing()).set("percent", app.processingPercent());
    j.set("workspace", w);
    NetworkLinkStatus n = app.networkStatus();
    j.set("network", Json::object().set("supported", n.supported).set("active", n.active).set("ssid", n.ssid).set("address", n.address).set("clients", n.clients).set("secured", false)
                         .set("page", n.active && n.pageReady));
    StorageUsage u = app.library().usage();
    j.set("storage", Json::object().set("total", static_cast<unsigned long long>(u.total)).set("used", static_cast<unsigned long long>(u.used))
                         .set("free", static_cast<unsigned long long>(u.free)).set("artworks", static_cast<unsigned long long>(u.artworkCount))
                         .set("jobs", static_cast<unsigned long long>(u.jobCount)).set("medium", app.platform().contentOnCard() ? "card" : "internal"));
    const std::string& owner = app.controlOwner();
    Json control = Json::object().set("owner", owner.empty() ? "none" : (owner == kTouchController ? "touch" : "browser"));
    if (controller) control.set("yours", !controller->empty() && owner == *controller);   // as GET /status added it
    j.set("control", control);
    PowerStatus pw = app.powerStatus();
    Json power = Json::object();
    power.set("available", pw.available);
    if (pw.available) {
        power.set("battery_present", pw.batteryPresent).set("charging", pw.charging).set("external_power", pw.externalPower).set("low_battery", pw.lowBattery);
        if (pw.batteryPercent >= 0) power.set("battery_percent", pw.batteryPercent);
    }
    j.set("power", power);
    const Notice& nt = app.notice();
    j.set("notice", Json::object().set("seq", nt.seq).set("level", logLevelName(nt.level)).set("text", nt.text));
    return j;
}

struct Rig {
    AppRig rig;
    Api api{*rig.app};
    ApiResponse call(const std::string& method, const std::string& path, const std::string& body = "", const std::string& session = "") {
        ApiRequest req;
        req.method = method;
        req.path = std::string(kApiPrefix) + path;
        req.body = body;
        req.session = session;
        ApiResponse r = api.handle(req);
        r.materialize();
        return r;
    }
    // The text, the tree and GET /status (with and without a session) agree.
    void same(const char* where) {
        const std::string text = api.statusText();
        const std::string ref = referenceStatus(*rig.app).dump();
        if (text != ref) std::fprintf(stderr, "  %s:\n    text %s\n    tree %s\n", where, text.c_str(), ref.c_str());
        CHECK(text == ref);
        CHECK(api.statusJson().dump() == ref);
        for (const std::string session : {std::string(), std::string("sess"), std::string("other")}) {
            const std::string body = call("GET", "/status", "", session).body;
            const std::string controller = isSafeId(session) ? "web-" + session : std::string();   // as Api::controller() names it
            const std::string withYours = referenceStatus(*rig.app, &controller).dump();
            if (body != withYours) std::fprintf(stderr, "  %s, GET /status (%s):\n    text %s\n    tree %s\n", where, session.c_str(), body.c_str(), withYours.c_str());
            CHECK(body == withYours);
        }
    }
};
}  // namespace

TEST(api_status_text_is_the_status_tree_byte_for_byte) {
    Rig r;
    r.same("at start");
    // A notice with characters that must be escaped.
    r.rig.app->notify(LogLevel::Warn, "Quote \" backslash \\ tab \t newline \n control \x01 done");
    r.same("notice with escapes");
    // A picture, a conversion with a path, a saved job.
    std::string id = r.rig.addArtwork("Status \"text\"");
    REQUIRE(!id.empty());
    REQUIRE(r.call("POST", "/workspace/select", "{\"artwork_id\":\"" + id + "\"}").status == 200);
    r.same("artwork selected");
    REQUIRE(r.call("POST", "/workspace/convert", "{\"path\":true}").status < 300);
    REQUIRE(r.rig.runUntil([&] { return !r.rig.app->processing() && r.rig.app->workspace().hasPath; }));
    r.same("path prepared");
    Json saved;
    REQUIRE(Json::parse(r.call("POST", "/jobs", "{}").body, saved));
    const std::string jobId = saved.get("id").asString("");
    REQUIRE(!jobId.empty());
    REQUIRE(r.call("POST", "/jobs/" + jobId + "/load").status < 300);
    r.same("job loaded, no origin");
    // A browser takes control, sets the origin and starts: progress with fractions.
    REQUIRE(r.call("POST", "/control/acquire", "{}", "sess").status == 200);
    r.same("browser in control");
    REQUIRE(r.call("POST", "/manual/origin", "", "sess").status == 200);
    r.same("origin set");
    REQUIRE(r.call("POST", "/job/start", "", "sess").status < 300);
    r.rig.run(700);
    r.same("drawing");
    REQUIRE(r.call("POST", "/job/pause", "", "sess").status < 300);
    r.rig.run(300);
    r.same("paused");
    REQUIRE(r.call("POST", "/job/stop", "").status < 300);
    r.rig.run(300);
    r.same("stopped");
    // The access point on, a client connected.
    REQUIRE_OK(r.rig.app->setNetworkEnabled(true));
    r.rig.network.clients = 2;
    r.same("access point on");
    // The access point on and the page not answering at its address (the web
    // server is not listening, SOT-NET-006): `page` says so, in the status and
    // in the diagnostics; off, there is no page either.
    CHECK(r.api.statusText().find("\"clients\":2,\"secured\":false,\"page\":true}") != std::string::npos);
    r.rig.network.pageReady = false;
    r.same("access point on, the page not answering");
    CHECK(r.api.statusText().find("\"active\":true,") != std::string::npos);
    CHECK(r.api.statusText().find("\"secured\":false,\"page\":false}") != std::string::npos);
    {
        Json d;
        REQUIRE(Json::parse(r.call("GET", "/diagnostics").body, d));
        CHECK(d.get("wifi").get("active").asBool(false));
        CHECK(!d.get("wifi").get("page").asBool(true));
    }
    r.rig.network.pageReady = true;
    {
        Json d;
        REQUIRE(Json::parse(r.call("GET", "/diagnostics").body, d));
        CHECK(d.get("wifi").get("page").asBool(false));
    }
    REQUIRE_OK(r.rig.app->setNetworkEnabled(false));
    r.same("access point off");
    CHECK(r.api.statusText().find("\"secured\":false,\"page\":false}") != std::string::npos);   // off: nothing answers
    REQUIRE_OK(r.rig.app->setNetworkEnabled(true));
    r.same("access point on again");

    // What one status costs the heap (host, 64-bit; counted as the device's
    // allocator would charge it, tests/support/alloc_track.h): the tree and
    // its text against the text alone.
    size_t treePeak = 0, textPeak = 0, textSize = 0;
    {
        sot_test::heapResetPeak();
        const size_t base = sot_test::heapLive();
        std::string t = referenceStatus(*r.rig.app).dump();
        treePeak = sot_test::heapPeak() - base;
    }
    {
        sot_test::heapResetPeak();
        const size_t base = sot_test::heapLive();
        std::string t = r.api.statusText();
        textPeak = sot_test::heapPeak() - base;
        textSize = t.size();
    }
    std::fprintf(stderr, "  status: %zu characters; heap at its peak: tree %zu bytes, text %zu bytes\n", textSize, treePeak, textPeak);
    CHECK(textPeak * 4 < treePeak);
    CHECK(textPeak < textSize + 1024);   // the text and a few small strings, nothing more
}

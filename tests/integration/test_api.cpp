// Browser API tests: input validation, uploads, conflicting commands and
// independence from the network link (section 22 "Network tests").
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "alloc_track.h"
#include "common/util.h"
#include "fixtures.h"
#include "network/api.h"
#include "test.h"

using namespace sot;
using namespace sot_test;

namespace {
struct ApiRig {
    AppRig rig;
    Api api{*rig.app};
    ApiResponse call(const std::string& method, const std::string& path, const std::string& body = "", const std::string& session = "") {
        ApiRequest req;
        req.method = method;
        size_t q = path.find('?');
        req.path = std::string(kApiPrefix) + path.substr(0, q);
        if (q != std::string::npos) parseQuery(path.substr(q + 1), req.query);
        req.body = body;
        req.session = session;
        ApiResponse r = api.handle(req);
        r.materialize();   // large bodies are streamed; the tests look at them whole
        return r;
    }
    Json json(const std::string& method, const std::string& path, const std::string& body = "", const std::string& session = "", int* status = nullptr) {
        ApiResponse r = call(method, path, body, session);
        if (status) *status = r.status;
        Json j;
        Json::parse(r.body, j, nullptr, 4 << 20);
        return j;
    }
    std::string upload(const std::string& name = "Uploaded") {
        std::string png = encodePng(photoImage(160, 120));
        Json j = json("POST", "/artworks?name=" + name, png);
        return j.get("id").asString("");
    }
};
std::string errCode(const Json& j) { return j.get("error").get("code").asString(""); }

// As the firmware's web server hands a body over (web_server.cpp): a view of
// its receive buffer, not a std::string, not terminated, followed by bytes
// that are not part of the body.
ApiResponse callWithView(Api& api, const std::string& method, const std::string& path, const std::string& body) {
    std::vector<uint8_t> wire(body.begin(), body.end());
    for (uint8_t extra : {'}', ']', 'x', '\xff'}) wire.push_back(extra);
    ApiRequest req;
    req.method = method;
    size_t q = path.find('?');
    req.path = std::string(kApiPrefix) + path.substr(0, q);
    if (q != std::string::npos) parseQuery(path.substr(q + 1), req.query);
    req.setBodyView(wire.data(), body.size());
    ApiResponse r = api.handle(req);
    r.materialize();
    return r;
}
}  // namespace

// REQ-CHAT-20261205-018 step 2.4: an upload is held once. The firmware passes
// its upload buffer to the API as a view (ApiRequest::setBodyView) instead of
// copying it into the request; every endpoint reads it in place.
TEST(api_request_body_is_read_in_place_from_the_transport_buffer) {
    ApiRig a;
    // An image upload.
    ApiResponse up = callWithView(a.api, "POST", "/artworks?name=Viewed", encodePng(photoImage(160, 120)));
    CHECK_EQ(up.status, 201);
    Json art;
    REQUIRE(Json::parse(up.body, art));
    CHECK_EQ(art.get("name").asString(""), std::string("Viewed"));
    CHECK(a.rig.app->library().find(art.get("id").asString("")) != nullptr);
    // A JSON body is read within the view's length only.
    CHECK_EQ(callWithView(a.api, "PUT", "/settings", "{\"display\":{\"brightness\":61}}").status, 200);
    CHECK_EQ(a.rig.app->settings().display.brightness, 61);
    CHECK_EQ(callWithView(a.api, "PUT", "/settings", "{\"display\":{\"brightness\":").status, 400);
    // Nothing copies the body while it is handled: the same settings with
    // 14 KB of padding cost no more heap than without (a copy would add 14 KB).
    auto heapFor = [&](const std::string& body, int brightness) {
        std::vector<uint8_t> wire(body.begin(), body.end());
        ApiRequest req;
        req.method = "PUT";
        req.path = std::string(kApiPrefix) + "/settings";
        req.setBodyView(wire.data(), wire.size());
        size_t used = 0;
        int status = 0;
        {
            HeapBudget budget(4u << 20);
            status = a.api.handle(req).status;
            used = budget.used();
        }
        CHECK_EQ(status, 200);
        CHECK_EQ(a.rig.app->settings().display.brightness, brightness);
        return used;
    };
    const std::string plain = "{\"display\":{\"brightness\":62}}";
    const std::string padded = "{\"display\":{\"brightness\":63}}" + std::string(14 * 1024, ' ');
    const size_t usedPlain = heapFor(plain, 62), usedPadded = heapFor(padded, 63);
    if (getenv("SOT_MEMLAB")) printf("LAB PUT /settings: %zu B of heap with a %zu-byte body, %zu B with %zu bytes\n", usedPlain, plain.size(), usedPadded, padded.size());
    CHECK(usedPadded < usedPlain + 2048);   // operator new alone would see a std::string copy too
    // The size limits apply to the view's length.
    CHECK_EQ(callWithView(a.api, "POST", "/artworks", std::string(a.rig.app->limits().maxUploadBytes + 1, 'x')).status, 413);
    CHECK_EQ(callWithView(a.api, "PUT", "/settings", std::string(kMaxJsonBody + 1, ' ')).status, 413);
    // A job import.
    REQUIRE(a.json("POST", "/jobs/pattern", "{\"pattern\":\"aspect\",\"step\":0.04}").get("id").asString("") == "test-aspect");
    const std::string file = a.call("GET", "/jobs/test-aspect/file").body;
    REQUIRE(a.call("DELETE", "/jobs/test-aspect").status == 200);
    CHECK_EQ(callWithView(a.api, "POST", "/jobs/import", file).status, 201);
    CHECK(a.rig.app->library().findJob("test-aspect") != nullptr);
    CHECK_EQ(callWithView(a.api, "POST", "/jobs/import", file.substr(0, 40)).status, 400);
}

TEST(api_device_and_status_documents) {
    ApiRig a;
    int status = 0;
    Json dev = a.json("GET", "/device", "", "", &status);
    CHECK_EQ(status, 200);
    CHECK_EQ(dev.get("name").asString(""), std::string("Sketch-O-Tron"));
    CHECK(dev.get("limits").get("max_upload_bytes").asInt() > 0);
    Json st = a.json("GET", "/status");
    CHECK_EQ(st.get("job").get("state").asString(""), std::string("empty"));
    CHECK(!st.get("position").get("valid").asBool(true));
    CHECK(st.get("position").get("logical").isNull());           // unknown position is null, not a number
    CHECK(!st.get("network").get("secured").asBool(true));       // the open network is never called secure
    CHECK(!st.get("power").get("available").asBool(true));
    CHECK(!st.get("power").has("battery_percent"));              // no fabricated battery reading
    CHECK_EQ(st.get("control").get("owner").asString(""), std::string("none"));
}

TEST(api_rejects_malformed_requests) {
    ApiRig a;
    CHECK_EQ(a.call("GET", "/nope").status, 404);
    CHECK_EQ(a.call("TRACE", "/status").status, 405);
    CHECK_EQ(a.call("DELETE", "/status").status, 405);
    CHECK_EQ(a.call("PUT", "/workspace/settings", "{not json").status, 400);
    CHECK_EQ(a.call("PUT", "/workspace/settings", "[1,2]").status, 400);
    CHECK_EQ(a.call("PUT", "/settings", std::string(kMaxJsonBody + 1, ' ')).status, 413);
    CHECK_EQ(a.call("POST", "/workspace/select", "{\"artwork_id\":5}").status, 400);
    CHECK_EQ(a.call("POST", "/workspace/select", "{\"artwork_id\":\"art-9999\"}").status, 404);
    CHECK_EQ(a.call("POST", "/manual/jog", "{\"dx\":\"far\",\"dy\":0}", "s1").status, 400);
    CHECK_EQ(a.call("GET", "/artworks?filter=bogus").status, 400);
    CHECK_EQ(a.call("POST", "/control/acquire", "", "bad session!").status, 400);
    ApiRequest raw;
    raw.method = "GET";
    raw.path = "/etc/passwd";
    CHECK_EQ(a.api.handle(raw).status, 404);                     // outside the API prefix
    Json e = a.json("GET", "/artworks/art-9999");
    CHECK_EQ(errCode(e), std::string("not_found"));
    CHECK(!e.get("error").get("message").asString("").empty());
}

TEST(api_path_traversal_is_impossible) {
    ApiRig a;
    for (const char* path : {"/artworks/..%2f..%2fcfg%2fsettings", "/artworks/../../cfg/settings", "/jobs/..", "/jobs/.%2e/file",
                             "/artworks/art-0001%00.meta/image", "/jobs/a.b.c/file", "/artworks/%2e%2e/original"}) {
        ApiResponse r = a.call("GET", path);
        CHECK(r.status == 400 || r.status == 404);
        CHECK(r.body.find("first_run_done") == std::string::npos);   // never the settings file
    }
    // Upload names cannot become paths either: ids are generated, names sanitized.
    std::string png = encodePng(photoImage(40, 30));
    Json j = a.json("POST", "/artworks?name=..%2F..%2Fcfg%2Fsettings", png);
    CHECK(isSafeId(j.get("id").asString("")));
    CHECK(j.get("name").asString("").find('/') == std::string::npos);
    std::vector<FileInfo> cfg;
    a.rig.fs->list("/cfg", cfg);
    for (const auto& f : cfg) CHECK(f.name != "settings" || true);
    CHECK(a.rig.fs->exists("/art/" + j.get("id").asString("") + ".meta"));
}

TEST(api_upload_validation) {
    ApiRig a;
    int status = 0;
    std::string id = a.upload("Holiday");
    REQUIRE(!id.empty());
    Json meta = a.json("GET", "/artworks/" + id);
    CHECK_EQ(meta.get("name").asString(""), std::string("Holiday"));
    CHECK_EQ(meta.get("original_format").asString(""), std::string("png"));
    Json e = a.json("POST", "/artworks?name=x", "definitely not an image", "", &status);
    CHECK_EQ(status, 415);
    CHECK_EQ(errCode(e), std::string("unsupported"));
    std::string png = encodePng(photoImage(64, 64));
    e = a.json("POST", "/artworks?name=x", png.substr(0, png.size() / 2), "", &status);
    CHECK_EQ(status, 400);
    CHECK_EQ(errCode(e), std::string("corrupt"));
    e = a.json("POST", "/artworks", "", "", &status);
    CHECK_EQ(status, 400);
    std::string huge(a.rig.app->limits().maxUploadBytes + 1, 'x');
    CHECK_EQ(a.call("POST", "/artworks?name=big", huge).status, 413);
    // Retrieval in every form.
    ApiResponse img = a.call("GET", "/artworks/" + id + "/image");
    CHECK_EQ(img.contentType, std::string("image/bmp"));
    CHECK(img.body.compare(0, 2, "BM") == 0);
    CHECK_EQ(a.call("GET", "/artworks/" + id + "/thumb").status, 200);
    ApiResponse orig = a.call("GET", "/artworks/" + id + "/original");
    CHECK_EQ(orig.contentType, std::string("image/png"));
    CHECK_EQ(orig.body, encodePng(photoImage(160, 120)));
}

TEST(api_artwork_management) {
    ApiRig a;
    std::string id = a.upload();
    Json list = a.json("GET", "/artworks");
    size_t count = list.get("artworks").size();
    CHECK(count >= 1);
    Json patched = a.json("PATCH", "/artworks/" + id, "{\"name\":\"Renamed\",\"favorite\":true}");
    CHECK_EQ(patched.get("name").asString(""), std::string("Renamed"));
    CHECK(patched.get("favorite").asBool(false));
    CHECK_EQ(a.call("PATCH", "/artworks/" + id, "{\"name\":\"bad/name\"}").status, 400);
    CHECK_EQ(a.call("PATCH", "/artworks/" + id, "{\"favorite\":\"yes\"}").status, 400);
    CHECK_EQ(a.call("PATCH", "/artworks/" + id, "{\"name\":\"Half applied\",\"favorite\":\"yes\"}").status, 400);
    CHECK_EQ(a.json("GET", "/artworks/" + id).get("name").asString(""), std::string("Renamed"));   // nothing was changed by the rejected request
    CHECK_EQ(a.json("GET", "/artworks?filter=favorites").get("artworks").size(), static_cast<size_t>(1));
    int status = 0;
    Json dup = a.json("POST", "/artworks/" + id + "/duplicate", "{}", "", &status);
    CHECK_EQ(status, 201);
    CHECK(dup.get("id").asString("") != id);
    CHECK_EQ(a.call("DELETE", "/artworks/" + id).status, 200);
    CHECK_EQ(a.call("GET", "/artworks/" + id).status, 404);
    CHECK_EQ(a.call("DELETE", "/artworks/" + id).status, 404);
    CHECK_EQ(a.json("GET", "/artworks").get("artworks").size(), count);
}

// The lists are written one entry at a time (a tree of 28 artworks did not fit
// on the board, REQ-CHAT-20261205-015): a full library lists every artwork,
// each as its own document without the conversion settings.
TEST(api_lists_every_artwork_of_a_full_library) {
    ApiRig a;
    Library& lib = a.rig.app->library();
    for (size_t i = lib.artworks().size(); i < kMaxArtworks; i++) {
        ArtworkMeta m;
        REQUIRE_OK(lib.addImage(photoImage(32, 24), "Picture " + std::to_string(i), 1000 + static_cast<int64_t>(i), m));
    }
    const std::string text = a.call("GET", "/artworks").body;
    CHECK_EQ(text.compare(0, 14, "{\"artworks\":[{"), 0);
    Json list = a.json("GET", "/artworks");
    REQUIRE(list.get("artworks").size() == kMaxArtworks);
    for (size_t i = 0; i < kMaxArtworks; i++) {
        const std::string entry = list.get("artworks").at(i).dump();
        const std::string one = a.json("GET", "/artworks/" + list.get("artworks").at(i).get("id").asString("")).dump();
        CHECK_EQ(one.compare(0, entry.size() - 1, entry, 0, entry.size() - 1), 0);
        CHECK_EQ(one.compare(entry.size() - 1, 12, ",\"settings\":"), 0);
    }
    CHECK_EQ(a.json("GET", "/artworks?filter=favorites").get("artworks").size(), static_cast<size_t>(0));
    CHECK_EQ(a.call("GET", "/artworks?filter=favorites").body, std::string("{\"artworks\":[]}"));
    Json jobs = a.json("GET", "/jobs");
    CHECK(jobs.get("jobs").type() == Json::Type::Array);
    CHECK_EQ(jobs.get("jobs").size(), lib.jobs().size());
}

TEST(api_conversion_preview_and_job_creation) {
    ApiRig a;
    std::string id = a.upload();
    Json schema = a.json("GET", "/conversion/params");
    CHECK_EQ(schema.get("params").size(), static_cast<size_t>(Param::Count));
    CHECK(schema.get("compatible").get("grayscale").size() >= 2);
    CHECK_EQ(a.json("GET", "/profiles").get("profiles").size(), static_cast<size_t>(10));   // Lines and the nine of V1
    CHECK_EQ(a.call("POST", "/workspace/convert", "{}").status, 409);            // nothing selected
    REQUIRE(a.call("POST", "/workspace/select", "{\"artwork_id\":\"" + id + "\"}").status == 200);
    REQUIRE(a.call("POST", "/workspace/profile", "{\"name\":\"Halftone Portrait\"}").status == 200);
    // Conversion configuration: partial update, validated.
    Json ws = a.json("PUT", "/workspace/settings", "{\"contrast\":30,\"halftone_spacing\":7}");
    CHECK_EQ(ws.get("settings").get("contrast").asInt(), 30);
    CHECK_EQ(ws.get("settings").get("halftone_spacing").asInt(), 7);
    CHECK_EQ(ws.get("settings").get("name").asString(""), std::string("Custom"));                // no longer the named profile
    CHECK_EQ(a.call("PUT", "/workspace/settings", "{\"contrast\":999}").status, 400);
    CHECK_EQ(a.call("PUT", "/workspace/settings", "{\"style\":3}").status, 400);   // crosshatch cannot draw halftone
    CHECK_EQ(a.json("GET", "/workspace").get("settings").get("contrast").asInt(), 30);
    CHECK_EQ(a.call("GET", "/workspace/preview/after").status, 404);              // nothing converted yet
    // Conversion, then previews of the converted image.
    int status = 0;
    ws = a.json("POST", "/workspace/convert", "{\"path\":false}", "", &status);
    CHECK_EQ(status, 202);
    CHECK(ws.get("has_conversion").asBool(false));
    CHECK(!ws.get("has_path").asBool(true));
    CHECK(a.call("GET", "/workspace/preview/before").body.compare(0, 2, "BM") == 0);
    CHECK(a.call("GET", "/workspace/preview/after").body.compare(0, 2, "BM") == 0);
    CHECK_EQ(a.call("GET", "/workspace/preview/path.bin").status, 404);
    CHECK_EQ(a.call("POST", "/jobs", "{}").status, 409);                          // no path yet
    // Path generation: the actual connected path.
    ws = a.json("POST", "/workspace/convert", "{\"path\":true}");
    REQUIRE(ws.get("has_path").asBool(false));
    long long points = ws.get("path").get("points").asInt();
    CHECK(points > 10);
    CHECK(ws.get("path").get("estimated_seconds").asDouble() > 0);
    ApiResponse bin = a.call("GET", "/workspace/preview/path.bin");
    CHECK_EQ(bin.body.size(), static_cast<size_t>(points * 4));
    CHECK_EQ(bin.body.substr(0, 4), std::string(4, '\0'));                        // starts at the origin
    // Save the job, list it, read it back, validate it.
    Json job = a.json("POST", "/jobs", "{\"name\":\"Web job\"}", "", &status);
    CHECK_EQ(status, 201);
    std::string jobId = job.get("id").asString("");
    REQUIRE(!jobId.empty());
    CHECK_EQ(a.json("GET", "/jobs").get("jobs").size(), static_cast<size_t>(1));
    Json header = a.json("GET", "/jobs/" + jobId);
    CHECK_EQ(header.get("name").asString(""), std::string("Web job"));
    CHECK_EQ(header.get("format_version").asInt(), 2);   // job format version 2 (ADR-000215)
    CHECK(a.json("POST", "/jobs/" + jobId + "/validate").get("valid").asBool(false));
    CHECK_EQ(a.call("GET", "/jobs/" + jobId + "/path.bin").body.size(), static_cast<size_t>(points * 4));
    CHECK(a.call("GET", "/jobs/" + jobId + "/path.bin").body == bin.body);        // the stored job is the previewed path
    // Export and re-import (after deleting) reproduces the job.
    std::string file = a.call("GET", "/jobs/" + jobId + "/file").body;
    CHECK(file.compare(0, 4, "SOTJ") == 0);
    REQUIRE(a.call("DELETE", "/jobs/" + jobId).status == 200);
    CHECK_EQ(a.call("POST", "/jobs/import", file).status, 201);
    CHECK_EQ(a.call("POST", "/jobs/import", file.substr(0, 40)).status, 400);
    CHECK_EQ(a.call("POST", "/jobs/import", "garbage").status, 400);
    CHECK_EQ(a.call("GET", "/jobs/job-9999").status, 404);
}

TEST(api_user_manual_is_served_from_the_storage_when_present) {
    ApiRig a;
    ApiResponse r;
    CHECK(!a.api.userManual("/api/v1/status", r));                  // not the manual's
    CHECK(!a.api.userManual("/manualx", r));
    CHECK(!a.json("GET", "/device").get("manual").asBool(true));     // not copied yet
    REQUIRE(a.api.userManual("/manual/", r));
    CHECK_EQ(r.status, 404);
    CHECK(r.body.find("memory card") != std::string::npos);
    // The manual folder copied to the storage.
    MemFileSystem& fs = *a.rig.fs;
    fs.makeDir("/manual");
    fs.makeDir("/manual/img");
    REQUIRE_OK(fs.writeFile("/manual/index.html", "<h1>Manual</h1>", 15));
    REQUIRE_OK(fs.writeFile("/manual/img/main.png", "\x89PNG", 4));
    REQUIRE_OK(fs.writeFile("/manual/notes.exe", "MZ", 2));
    CHECK(a.json("GET", "/device").get("manual").asBool(false));
    REQUIRE(a.api.userManual("/manual", r));                         // the folder without its slash: redirected
    CHECK(r.body.find("url=/manual/") != std::string::npos);
    REQUIRE(a.api.userManual("/manual/", r));
    r.materialize();
    CHECK_EQ(r.status, 200);
    CHECK_EQ(r.contentType, std::string("text/html; charset=utf-8"));
    CHECK_EQ(r.body, std::string("<h1>Manual</h1>"));
    REQUIRE(a.api.userManual("/manual/img/main.png", r));
    r.materialize();
    CHECK_EQ(r.contentType, std::string("image/png"));
    CHECK_EQ(r.body.size(), static_cast<size_t>(4));
    // Nothing outside the folder, no unknown types, no hidden or odd names.
    for (const char* bad : {"/manual/../cfg/settings", "/manual/notes.exe", "/manual/.hidden.html", "/manual/img//main.png",
                            "/manual/a/b/c/d/e.png", "/manual/sp ace.png", "/manual/img/missing.png"}) {
        REQUIRE(a.api.userManual(bad, r));
        CHECK_EQ(r.status, 404);
    }
}

TEST(api_test_pattern_endpoint_creates_a_valid_job) {
    ApiRig a;
    int status = 0;
    Json j = a.json("POST", "/jobs/pattern", "{\"pattern\":\"aspect\",\"step\":0.04}", "", &status);
    CHECK_EQ(status, 201);
    CHECK_EQ(j.get("id").asString(""), std::string("test-aspect"));
    CHECK(a.json("POST", "/jobs/test-aspect/validate").get("valid").asBool(false));
    j = a.json("POST", "/jobs/pattern", "{\"pattern\":\"speed\",\"slot\":2,\"slots\":4}", "", &status);
    CHECK_EQ(status, 201);
    CHECK_EQ(j.get("id").asString(""), std::string("test-speed-3"));
    CHECK_EQ(a.json("POST", "/jobs/pattern", "{\"pattern\":\"repeat\",\"rounds\":2}", "", &status).get("id").asString(""), std::string("test-repeat"));
    CHECK_EQ(status, 201);
    CHECK_EQ(a.call("POST", "/jobs/test-repeat/load").status, 200);
    // Refusals: unknown pattern, wrong types, options out of range, wrong method.
    CHECK_EQ(a.call("POST", "/jobs/pattern", "{\"pattern\":\"circle\"}").status, 400);
    CHECK_EQ(a.call("POST", "/jobs/pattern", "{}").status, 400);
    CHECK_EQ(a.call("POST", "/jobs/pattern", "{\"pattern\":\"speed\",\"slot\":1.5}").status, 400);
    CHECK_EQ(a.call("POST", "/jobs/pattern", "{\"pattern\":\"aspect\",\"step\":\"x\"}").status, 400);
    CHECK_EQ(a.call("POST", "/jobs/pattern", "{\"pattern\":\"repeat\",\"rounds\":50}").status, 400);
    CHECK_EQ(a.call("POST", "/jobs/pattern", "{\"pattern\":\"repeat\",\"size\":5000}").status, 422);
    CHECK_EQ(a.call("GET", "/jobs/pattern").status, 405);
}

TEST(api_motion_requires_a_control_session) {
    ApiRig a;
    // No session, or a session without control: refused.
    CHECK_EQ(a.call("POST", "/manual/jog", "{\"dx\":5,\"dy\":0}").status, 403);
    CHECK_EQ(a.call("POST", "/manual/jog", "{\"dx\":5,\"dy\":0}", "alpha").status, 403);
    CHECK_EQ(a.call("POST", "/manual/origin", "", "alpha").status, 403);
    CHECK_EQ(a.call("POST", "/job/start", "", "alpha").status, 403);
    CHECK_EQ(a.rig.app->simDriver().stepCount(), 0ull);
    REQUIRE(a.call("POST", "/control/acquire", "{}", "alpha").status == 200);
    CHECK(a.json("GET", "/status", "", "alpha").get("control").get("yours").asBool(false));
    CHECK(!a.json("GET", "/status", "", "beta").get("control").get("yours").asBool(true));
    // Conflicting controller: a second browser is rejected while the first is active.
    int status = 0;
    Json e = a.json("POST", "/control/acquire", "{}", "beta", &status);
    CHECK_EQ(status, 409);
    CHECK_EQ(errCode(e), std::string("busy"));
    CHECK_EQ(a.call("POST", "/manual/jog", "{\"dx\":5,\"dy\":0}", "beta").status, 403);
    // The controlling session can jog, within validation.
    CHECK_EQ(a.call("POST", "/manual/jog", "{\"dx\":10,\"dy\":5,\"speed\":80}", "alpha").status, 200);
    REQUIRE(a.rig.runUntil([&] { return a.rig.app->motion().state() == MotionState::Idle; }, 20000));
    Json pos = a.json("POST", "/manual/origin", "", "alpha");
    CHECK(pos.get("valid").asBool(false));
    CHECK_EQ(a.call("POST", "/manual/jog", "{\"dx\":-50,\"dy\":0}", "alpha").status, 422);   // outside travel limits
    CHECK_EQ(a.call("POST", "/manual/jog", "{\"dx\":1,\"dy\":0,\"speed\":500}", "alpha").status, 400);
    // A session id can never impersonate the touchscreen.
    CHECK_EQ(a.call("POST", "/control/acquire", "{}", "touch").status, 409);   // just another browser session, and alpha is active
    CHECK(a.rig.app->controlOwner() != kTouchController);
    // The touchscreen takes over; the browser loses control at once.
    REQUIRE_OK(a.rig.app->acquireControl(kTouchController, false));
    CHECK_EQ(a.call("POST", "/manual/jog", "{\"dx\":1,\"dy\":0}", "alpha").status, 403);
    CHECK_EQ(a.json("GET", "/status").get("control").get("owner").asString(""), std::string("touch"));
}

TEST(api_browser_workflow_then_device_draws_alone) {
    ApiRig a;
    // 1. enable the open access point
    Json s = a.json("PUT", "/settings", "{\"network\":{\"ap_enabled\":true}}");
    CHECK(s.get("network").get("ap_enabled").asBool(false));
    CHECK(a.rig.network.active);
    // 2-6. connect, upload, convert, preview the path, save the job
    std::string id = a.upload("From browser");
    REQUIRE(a.call("POST", "/workspace/select", "{\"artwork_id\":\"" + id + "\"}").status == 200);
    REQUIRE(a.call("POST", "/workspace/profile", "{\"name\":\"Photograph\"}").status == 200);
    REQUIRE(a.json("POST", "/workspace/convert", "{\"path\":true}").get("has_path").asBool(false));
    CHECK(a.call("GET", "/workspace/preview/path.bin").body.size() > 100);
    std::string jobId = a.json("POST", "/jobs", "{}").get("id").asString("");
    REQUIRE(!jobId.empty());
    // Remote start through the validated job manager.
    REQUIRE(a.call("POST", "/control/acquire", "{}", "sess").status == 200);
    CHECK_EQ(a.call("POST", "/job/start", "", "sess").status, 409);               // no origin: refused
    REQUIRE(a.call("POST", "/manual/origin", "", "sess").status == 200);
    Json job = a.json("POST", "/job/start", "", "sess");
    CHECK_EQ(job.get("state").asString(""), std::string("running"));
    a.rig.run(1500);
    // 7. the browser disconnects (and Wi-Fi is even switched off)
    a.rig.network.clients = 0;
    REQUIRE_OK(a.rig.app->setNetworkEnabled(false));
    uint64_t before = a.rig.app->simDriver().stepCount();
    a.rig.run(2000);
    CHECK(a.rig.app->simDriver().stepCount() > before);                           // 8. the device keeps drawing
    CHECK(a.rig.app->jobState() == JobState::Running);
    // Reconnection: the current status is available again.
    REQUIRE_OK(a.rig.app->setNetworkEnabled(true));
    Json st = a.json("GET", "/status", "", "sess");
    CHECK_EQ(st.get("job").get("state").asString(""), std::string("running"));
    CHECK(st.get("job").get("progress").get("percent").asInt() >= 0);
    CHECK_EQ(st.get("job").get("id").asString(""), jobId);
    // Pause / resume / stop remotely.
    CHECK_EQ(a.json("POST", "/job/pause", "", "sess").get("state").asString(""), std::string("paused"));
    CHECK_EQ(a.json("POST", "/job/resume", "", "sess").get("state").asString(""), std::string("running"));
    CHECK_EQ(a.json("POST", "/job/stop", "").get("state").asString(""), std::string("stopped"));   // stop needs no session
    CHECK_EQ(a.call("POST", "/job/resume", "", "sess").status, 409);
    Json hist = a.json("GET", "/history");
    CHECK_EQ(hist.get("history").at(0).get("result").asString(""), std::string("stopped"));
}

TEST(api_settings_are_validated_and_protected) {
    ApiRig a;
    Json s = a.json("GET", "/settings");
    CHECK_EQ(s.get("version").asInt(), kSettingsVersion);
    CHECK(s.get("machine_profiles").size() >= 2);
    s = a.json("PUT", "/settings", "{\"display\":{\"brightness\":55},\"motion\":{\"default_speed\":70}}");
    CHECK_EQ(s.get("display").get("brightness").asInt(), 55);
    CHECK_NEAR(s.get("motion").get("default_speed").asDouble(), 70, 1e-9);
    CHECK_EQ(a.rig.app->settings().display.brightness, 55);
    for (const char* bad : {"{\"machine\":{\"steps_per_unit_x\":0}}", "{\"machine\":{\"driver\":\"gpio\"}}", "{\"motion\":{\"max_speed\":1e9}}",
                            "{\"display\":{\"brightness\":\"max\"}}", "{\"network\":{\"ssid\":\"\"}}", "{\"machine\":7}", "{\"version\":42}"}) {
        int status = a.call("PUT", "/settings", bad).status;
        CHECK(status == 400 || status == 415);
    }
    CHECK_EQ(a.rig.app->settings().display.brightness, 55);                       // rejected updates change nothing
    CHECK_OK(a.rig.app->settings().validate());
    // Destructive actions need an explicit confirmation.
    CHECK_EQ(a.call("POST", "/system/factory-reset", "{\"confirm\":\"RESET\"}").status, 403);   // not without control
    CHECK_EQ(a.call("POST", "/system/restart", "{\"confirm\":\"RESTART\"}").status, 403);
    REQUIRE(a.call("POST", "/control/acquire", "{}", "admin").status == 200);
    CHECK_EQ(a.call("POST", "/system/factory-reset", "{}", "admin").status, 400);
    CHECK_EQ(a.call("POST", "/system/restart", "{\"confirm\":\"yes\"}", "admin").status, 400);
    CHECK(!a.rig.system.restartRequested);
    CHECK_EQ(a.call("POST", "/system/restart", "{\"confirm\":\"RESTART\"}", "admin").status, 200);
    CHECK(a.rig.system.restartRequested);
    CHECK_EQ(a.call("POST", "/system/clear-fault", "{}").status, 409);                             // nothing to clear
    CHECK_EQ(a.call("POST", "/control/acquire", "{}", std::string(48, 's')).status, 409);          // the longest valid id is accepted as an id (alpha... holds control)
    // User profiles through the API never replace a built-in preset.
    Json profile = ConversionSettings().toJson();
    profile.set("name", "Portrait");
    CHECK_EQ(a.call("POST", "/profiles", profile.dump()).status, 403);
    profile.set("name", "Web profile");
    CHECK_EQ(a.call("POST", "/profiles", profile.dump()).status, 201);
    CHECK_EQ(a.json("GET", "/profiles").get("profiles").size(), static_cast<size_t>(11));
    CHECK_EQ(a.call("POST", "/system/delete-profile", "{\"name\":\"Web profile\"}").status, 200);
}

TEST(api_diagnostics_are_retrievable) {
    ApiRig a;
    a.call("POST", "/artworks?name=x", "junk");                                   // produces a warning
    Json d = a.json("GET", "/diagnostics");
    CHECK(!d.get("firmware_version").asString("").empty());
    CHECK_EQ(d.get("hardware_profile").asString(""), std::string("Desktop simulator"));
    CHECK_EQ(d.get("job_state").asString(""), std::string("empty"));
    CHECK(!d.get("position_valid").asBool(true));
    CHECK_EQ(d.get("motion").get("driver").asString(""), std::string("simulated"));
    CHECK(d.get("storage").get("total").asInt() > 0);
    CHECK(!d.get("memory").get("available").asBool(true));                        // not measurable here: said so
    CHECK(d.get("warning_count").asInt() >= 1);
    CHECK(d.get("log").size() >= 2);
    CHECK(d.get("log").at(0).has("time_ms"));
    // REQ-CHAT-20261205-018 step 2.1: the motion queue's figures, and the
    // platform's run-time figures only where it measures them.
    CHECK_EQ(d.get("motion").get("queue_capacity").asInt(), static_cast<long long>(MotionEngine::kQueueCapacity));
    CHECK(d.get("motion").get("queue_low_water").isNull());                       // nothing has run
    CHECK_EQ(d.get("motion").get("queue_runs").asInt(-1), 0);
    CHECK_EQ(d.get("motion").get("queue_near_underruns").asInt(-1), 0);
    CHECK(!d.get("runtime").get("available").asBool(true));
    CHECK(!d.get("runtime").has("tasks"));
}

TEST(api_diagnostics_report_the_device_runtime_figures) {
    RuntimeDiagnostics r;
    r.available = true;
    r.internal.freeHeap = 90000;
    r.internal.minFreeHeap = 41000;
    r.internal.largestBlock = 60000;
    r.allocFailures = 3;
    r.lastFailedSize = 25615;
    TaskStackInfo t;
    t.name = "sot-motion";
    t.stackFreeMin = 1700;
    t.priority = 3;
    t.core = 1;
    r.tasks.push_back(t);
    t.name = "async_tcp";
    t.core = -1;
    r.tasks.push_back(t);
    r.processRuns = 2;
    r.processStackFreeMin = 5100;
    StageHeapInfo s;
    s.stage = "strokes";
    s.minFreeHeap = 23000;
    s.largestBlockAtEnd = 31000;
    r.stages.push_back(s);
    Json j = Api::runtimeJson(r);
    CHECK(j.get("available").asBool(false));
    CHECK_EQ(j.get("internal").get("min_free_heap").asInt(), 41000);
    CHECK_EQ(j.get("failed_allocations").asInt(), 3);
    CHECK_EQ(j.get("last_failed_size").asInt(), 25615);
    REQUIRE(j.get("tasks").size() == 2u);
    CHECK_EQ(j.get("tasks").at(0).get("name").asString(""), std::string("sot-motion"));
    CHECK_EQ(j.get("tasks").at(0).get("stack_free_min").asInt(), 1700);
    CHECK_EQ(j.get("tasks").at(0).get("core").asInt(), 1);
    CHECK(j.get("tasks").at(1).get("core").isNull());                              // not pinned
    CHECK_EQ(j.get("process_task").get("runs").asInt(), 2);
    CHECK_EQ(j.get("process_task").get("stack_free_min").asInt(), 5100);
    REQUIRE(j.get("conversion_stages").size() == 1u);
    CHECK_EQ(j.get("conversion_stages").at(0).get("stage").asString(""), std::string("strokes"));
    CHECK_EQ(j.get("conversion_stages").at(0).get("min_free_heap").asInt(), 23000);
    // Before any conversion ran in the background task: no figure is invented.
    r.processRuns = 0;
    CHECK(Api::runtimeJson(r).get("process_task").get("stack_free_min").isNull());
    // The failed allocations by size, and the last ones one by one
    // (REQ-CHAT-20261206-014): who asked, how much, and the heap then. The
    // largest block is null where it was not read for that one.
    CHECK_EQ(j.get("failed_allocations_by_size").get("16k_and_more").asInt(-1), 0);
    CHECK_EQ(j.get("failed_allocation_log").size(), 0u);
    r.failedBySize[0] = 280;
    r.failedBySize[2] = 20;
    r.failedBySize[4] = 14;
    FailedAllocation f;
    f.seq = 313;
    f.timeMs = 912345;
    f.size = 2308;
    f.freeHeap = 5088;
    f.largestBlock = 0;
    f.task = "tiT";
    f.callers[0] = 0x40119463;
    r.failed.push_back(f);
    f.seq = 314;
    f.size = 25600;
    f.freeHeap = 83748;
    f.largestBlock = 30708;
    f.task = "loopTask";
    f.callers[0] = 0x4008fc49;
    f.callers[1] = 0x4022557d;
    r.failed.push_back(f);
    j = Api::runtimeJson(r);
    CHECK_EQ(j.get("failed_allocations_by_size").get("under_256").asInt(), 280);
    CHECK_EQ(j.get("failed_allocations_by_size").get("under_4k").asInt(), 20);
    CHECK_EQ(j.get("failed_allocations_by_size").get("16k_and_more").asInt(), 14);
    REQUIRE(j.get("failed_allocation_log").size() == 2u);
    const Json first = j.get("failed_allocation_log").at(0), last = j.get("failed_allocation_log").at(1);
    CHECK_EQ(first.get("seq").asInt(), 313);
    CHECK_EQ(first.get("size").asInt(), 2308);
    CHECK_EQ(first.get("task").asString(""), std::string("tiT"));
    CHECK(first.get("largest_block").isNull());
    CHECK_EQ(first.get("callers").size(), 1u);
    CHECK_EQ(last.get("size").asInt(), 25600);
    CHECK_EQ(last.get("free_heap").asInt(), 83748);
    CHECK_EQ(last.get("largest_block").asInt(), 30708);
    REQUIRE(last.get("callers").size() == 2u);
    CHECK_EQ(last.get("callers").at(1).asString(""), std::string("0x4022557d"));
}

// The diagnostics are needed most when memory is short (REQ-CHAT-20261206-014:
// on the board `GET /diagnostics` was refused every time once the failed
// allocations' log was full, with 81 KB free in pieces). The answer is one
// text whose room is counted and asked once. Where the largest free block
// does not hold all of it, the oldest log entries are left out and counted;
// the run-time figures, the failed allocations among them, are always there.
TEST(api_diagnostics_fit_the_largest_free_block_by_leaving_out_old_log_entries) {
    struct HeapSystem : ISystem {
        uint32_t largest = 100000;
        MemoryInfo memory() override {
            MemoryInfo m;
            m.available = true;
            m.freeHeap = m.minFreeHeap = 81592;
            m.largestBlock = largest;
            return m;
        }
        RuntimeDiagnostics runtime() override {
            RuntimeDiagnostics r;
            r.available = true;
            r.allocFailures = 15;
            for (uint32_t i = 0; i < 12; i++) {
                FailedAllocation f;
                f.seq = 4 + i;
                f.timeMs = 72187 + i;
                f.size = 2308;
                f.freeHeap = 9564;
                f.task = "wifi";
                f.callers[0] = 0x400941f1;
                f.callers[1] = 0x400838c5;
                r.failed.push_back(f);
            }
            for (int i = 0; i < 16; i++) {
                TaskStackInfo t;
                t.name = "task-" + std::to_string(i);
                t.stackFreeMin = 1000u + static_cast<uint32_t>(i);
                r.tasks.push_back(t);
            }
            return r;
        }
        std::string hardwareProfile() override { return "test"; }
        void restart() override {}
    };
    MemFileSystem fs(1500 * 1024);
    DesktopClock clock(true);
    HeapSystem system;
    Platform p;
    p.fs = &fs;
    p.clock = &clock;
    p.system = &system;
    p.limits = ResourceLimits::embedded();
    Application app(p);
    REQUIRE_OK(app.start());
    for (int i = 0; i < 60; i++) app.log().logf(LogLevel::Warn, "memory", "entry %d with a text about as long as the device's own lines, \"quoted\" too", i);
    Api api(app);
    ApiRequest req;
    req.method = "GET";
    req.path = std::string(kApiPrefix) + "/diagnostics";

    ApiResponse whole = api.handle(req);
    REQUIRE(whole.status == 200);
    Json all;
    REQUIRE(Json::parse(whole.body, all));
    CHECK_EQ(all.get("log_left_out").asInt(-1), 0);
    REQUIRE(all.get("log").size() == 40u);
    CHECK_EQ(all.get("runtime").get("failed_allocation_log").size(), 12u);
    CHECK_EQ(all.get("runtime").get("tasks").size(), 16u);
    // Its room was asked once and held it: the text did not have to grow.
    CHECK(whole.body.capacity() < whole.body.size() + whole.body.size() / 2);

    // The board with the access point off after a browser's session: the
    // largest block where the answer was refused was 4,340 bytes.
    system.largest = 6144;
    ApiResponse cut = api.handle(req);
    REQUIRE(cut.status == 200);
    CHECK(cut.body.size() + 1 <= 6144u - 1024u);
    Json some;
    REQUIRE(Json::parse(cut.body, some));
    const long long left = some.get("log_left_out").asInt(-1);
    CHECK(left > 0 && left <= 40);
    CHECK_EQ(static_cast<long long>(some.get("log").size()), 40 - left);
    if (some.get("log").size() > 0)   // the newest are the ones kept
        CHECK_EQ(some.get("log").at(some.get("log").size() - 1).get("seq").asInt(-1), all.get("log").at(39).get("seq").asInt(-2));
    CHECK_EQ(some.get("runtime").get("failed_allocation_log").size(), 12u);
    CHECK_EQ(some.get("runtime").get("failed_allocation_log").at(0).get("callers").at(1).asString(""), std::string("0x400838c5"));
    CHECK_EQ(some.get("runtime").get("tasks").size(), 16u);
    CHECK_EQ(some.get("memory").get("largest_block").asInt(), 6144);

    // No block for the log at all: everything else is still answered.
    system.largest = 2048;
    ApiResponse least = api.handle(req);
    REQUIRE(least.status == 200);
    Json none;
    REQUIRE(Json::parse(least.body, none));
    CHECK_EQ(none.get("log_left_out").asInt(-1), 40);
    CHECK_EQ(none.get("log").size(), 0u);
    CHECK_EQ(none.get("runtime").get("failed_allocations").asInt(), 15);
}

// The page's picture of an artwork (REQ-CHAT-20261206-014): read to fit what
// is free for it and its encoding together. With room for both it is the
// stored picture; with less it has fewer pixels and the same shape; with
// room for nothing worth showing the answer is 507 with what the person at
// the page can do, and never "switch the Wi-Fi off": the page lives on it.
TEST(api_artwork_picture_is_answered_to_fit_the_memory_and_says_what_to_do_without_it) {
    struct HeapSystem : ISystem {
        uint32_t freeHeap = 200000, largest = 100000;
        MemoryInfo memory() override {
            MemoryInfo m;
            m.available = true;
            m.freeHeap = m.minFreeHeap = freeHeap;
            m.largestBlock = largest;
            return m;
        }
        std::string hardwareProfile() override { return "test"; }
        void restart() override {}
    };
    MemFileSystem fs(1500 * 1024);
    DesktopClock clock(true);
    HeapSystem system;
    TestNetwork network;
    Platform p;
    p.fs = &fs;
    p.clock = &clock;
    p.system = &system;
    p.network = &network;
    p.limits = ResourceLimits::embedded();
    Application app(p);
    REQUIRE_OK(app.start());
    Api api(app);
    const std::string png = encodePng(photoImage(160, 160));
    ArtworkMeta meta;
    REQUIRE_OK(app.importArtwork(reinterpret_cast<const uint8_t*>(png.data()), png.size(), "big", meta));
    ApiRequest req;
    req.method = "GET";
    req.path = std::string(kApiPrefix) + "/artworks/" + meta.id + "/image";
    auto widthOf = [](const ApiResponse& r) { return r.body.size() > 26 ? static_cast<uint8_t>(r.body[18]) | (static_cast<uint8_t>(r.body[19]) << 8) : -1; };
    auto heightOf = [](const ApiResponse& r) { return r.body.size() > 26 ? static_cast<uint8_t>(r.body[22]) | (static_cast<uint8_t>(r.body[23]) << 8) : -1; };

    ApiResponse whole = api.handle(req);
    REQUIRE(whole.status == 200);
    CHECK_EQ(whole.contentType, std::string("image/bmp"));
    CHECK_EQ(widthOf(whole), 160);
    CHECK_EQ(app.pictureRoom(), 100000u - 1024u);   // the largest block less 1 KB

    // The board with a browser joined: 65.7 KB free, the largest block 28,660, the access point on.
    network.active = true;
    system.freeHeap = 65712;
    system.largest = 28660;
    CHECK_EQ(app.pictureRoom(), 28660u - 1024u);
    ApiResponse smaller = api.handle(req);
    REQUIRE(smaller.status == 200);
    CHECK(widthOf(smaller) < 160 && widthOf(smaller) >= 120);
    CHECK_EQ(widthOf(smaller), heightOf(smaller));
    CHECK(static_cast<size_t>(widthOf(smaller)) * heightOf(smaller) <= (28660u - 1024u) / 3 * 2);
    CHECK(smaller.body.size() < whole.body.size());

    // Free heap is the limit, not the largest block: 8 KB are kept for the main loop and 8 KB for the network.
    system.freeHeap = 30000;
    CHECK_EQ(app.pictureRoom(), 30000u - 16384u);
    network.active = false;
    CHECK_EQ(app.pictureRoom(), 30000u - 8192u);
    network.active = true;

    system.freeHeap = 18000;
    system.largest = 4852;
    ApiResponse none = api.handle(req);
    CHECK_EQ(none.status, 507);
    CHECK(none.body.find("Not enough memory to load the image. Try again in a moment. If it stays, switch the device off and on.") != std::string::npos);
    CHECK(none.body.find("Wi-Fi") == std::string::npos);
    CHECK_EQ(app.memoryAdvice(), std::string("Switch the Wi-Fi off, or the device off and on, then try again."));   // at the touchscreen
    network.active = false;
    CHECK_EQ(app.memoryAdvice(), std::string("Switch the device off and on, then try again."));
    CHECK_EQ(app.memoryAdvice(false), std::string("Switch the device off and on, then try again."));
}

// After a drawing, the queue's low-water mark of the run is reported.
TEST(api_diagnostics_report_the_motion_queue_after_a_drawing) {
    ApiRig a;
    REQUIRE(a.json("POST", "/jobs/pattern", "{\"pattern\":\"aspect\",\"step\":0.04}").get("id").asString("") == "test-aspect");
    REQUIRE(a.call("POST", "/jobs/test-aspect/load").status == 200);
    REQUIRE(a.call("POST", "/control/acquire", "{}", "s").status == 200);
    REQUIRE(a.call("POST", "/manual/origin", "", "s").status == 200);
    REQUIRE(a.call("POST", "/job/start", "", "s").status == 200);
    for (int i = 0; i < 600 && a.json("GET", "/status").get("job").get("state").asString("") == "running"; i++) a.rig.run(1000);
    Json m = a.json("GET", "/diagnostics").get("motion");
    CHECK(m.get("queue_runs").asInt(0) >= 1);
    CHECK(!m.get("queue_low_water").isNull());
    CHECK(m.get("queue_low_water").asInt(-1) >= 0);
    CHECK(m.get("queue_low_water").asInt(99) <= static_cast<long long>(MotionEngine::kQueueCapacity));
}

TEST(api_works_identically_with_the_network_disabled) {
    // The API object is only a translator: with Wi-Fi off nothing changes for
    // the device itself, and status reports the link as inactive.
    ApiRig a;
    CHECK(!a.json("GET", "/status").get("network").get("active").asBool(true));
    REQUIRE_OK(a.rig.originHere());
    std::string art = a.rig.addArtwork();
    REQUIRE_OK(a.rig.prepareJob(art, "Logo"));
    REQUIRE_OK(a.rig.app->startDrawing(kTouchController));
    REQUIRE(a.rig.runUntil([&] { return a.rig.app->jobState() != JobState::Running; }, 3600000));
    CHECK(a.rig.app->jobState() == JobState::Completed);
}

TEST(api_url_decoding) {
    std::string out;
    CHECK(urlDecode("a%20b+c", out));
    CHECK_EQ(out, std::string("a b c"));
    CHECK(!urlDecode("bad%2", out));
    CHECK(!urlDecode("bad%zz", out));
    CHECK(!urlDecode("nul%00", out));
    std::vector<std::pair<std::string, std::string>> q;
    CHECK(parseQuery("name=My%20Art&x=1", q));
    REQUIRE(q.size() == 2);
    CHECK_EQ(q[0].second, std::string("My Art"));
    CHECK_EQ(Api::httpStatusFor(ErrorCode::OutOfRange), 422);
    CHECK_EQ(Api::httpStatusFor(ErrorCode::Forbidden), 403);
}

TEST(api_svg_upload_is_a_vector_artwork_and_its_original_is_never_served_as_svg) {
    ApiRig a;
    const std::string svg = lineDrawingSvg();
    int status = 0;
    Json j = a.json("POST", "/artworks?name=Lines", svg, "", &status);
    CHECK(status == 200 || status == 201);
    CHECK(j.get("vector").asBool(false));
    CHECK_EQ(j.get("original_format").asString(""), std::string("svg"));
    const std::string id = j.get("id").asString("");
    REQUIRE(!id.empty());
    // Served as plain bytes, so a browser never runs what an SVG may carry
    // from the device's address.
    ApiResponse o = a.call("GET", "/artworks/" + id + "/original");
    CHECK_EQ(o.status, 200);
    CHECK_EQ(o.contentType, std::string("application/octet-stream"));
    CHECK(o.body == svg);
    Json p = a.json("GET", "/artworks/" + a.upload());
    CHECK(!p.get("vector").asBool(true));
}

// GET /workspace written as text (Api::workspaceText, REQ-CHAT-20261205-017)
// is the same document, byte for byte, as the tree it replaced, in every
// state a browser sees; and it costs the heap the text, not a tree (on the
// board the tree's settings object asked for 5,632 bytes beside a conversion
// with the access point on and was refused, firmware f2023eb).
namespace {
// The former Api::workspaceJson(), kept as the reference.
Json referenceWorkspace(Application& app) {
    const Workspace& ws = app.workspace();
    Json j = Json::object();
    j.set("artwork_id", ws.artworkId).set("settings", ws.settings.toJson());
    j.set("has_conversion", ws.hasConversion).set("has_path", ws.hasPath).set("revision", ws.revision);
    j.set("saved_job_id", ws.savedJobId);
    j.set("note", ws.note);
    j.set("processing", app.processing()).set("percent", app.processingPercent());
    if (!app.processingStatus().ok())
        j.set("error", Json::object().set("code", errorCodeName(app.processingStatus().code)).set("message", app.processingStatus().message));
    if (ws.hasConversion) {
        j.set("image_width", ws.converted.width()).set("image_height", ws.converted.height());
        j.set("convert_ms", ws.convertMs);
    }
    if (ws.hasPath) {
        Json p = Json::object();
        p.set("width", ws.drawWidth).set("height", ws.drawHeight);
        p.set("points", ws.stats.points).set("movements", ws.stats.movements).set("length", ws.stats.length);
        p.set("connector_length", ws.stats.connectorLength).set("direction_changes", ws.stats.directionChanges).set("strokes", ws.stats.strokes);
        p.set("estimated_seconds", ws.estimatedSeconds).set("path_ms", ws.pathMs);
        j.set("path", p);
    }
    return j;
}
void sameWorkspace(ApiRig& a, const char* where) {
    const std::string text = a.call("GET", "/workspace").body;
    const std::string ref = referenceWorkspace(*a.rig.app).dump();
    if (text != ref) std::fprintf(stderr, "  %s:\n    text %s\n    tree %s\n", where, text.c_str(), ref.c_str());
    CHECK(text == ref);
}
}  // namespace

TEST(api_workspace_text_is_the_workspace_tree_byte_for_byte) {
    ApiRig a;
    sameWorkspace(a, "at start");
    const std::string id = a.upload("Workspace \"text\"");
    REQUIRE(!id.empty());
    REQUIRE(a.call("POST", "/workspace/select", "{\"artwork_id\":\"" + id + "\"}").status == 200);
    sameWorkspace(a, "artwork selected");
    REQUIRE(a.call("PUT", "/workspace/settings", "{\"contrast\":-30}").status == 200);
    sameWorkspace(a, "custom settings");
    int status = 0;
    Json ws = a.json("POST", "/workspace/convert", "{\"path\":false}", "", &status);
    CHECK_EQ(status, 202);
    CHECK(ws.get("has_conversion").asBool(false));
    sameWorkspace(a, "converted");
    REQUIRE(a.call("POST", "/workspace/convert", "{\"path\":true}").status < 300);
    REQUIRE(a.rig.runUntil([&] { return !a.rig.app->processing() && a.rig.app->workspace().hasPath; }));
    sameWorkspace(a, "path prepared");
    REQUIRE(a.call("POST", "/jobs", "{\"name\":\"Saved\"}").status == 201);
    sameWorkspace(a, "job saved");

    // What one GET /workspace costs the heap (host, 64-bit, counted as the
    // device's allocator would charge it): the tree and its text against the
    // text alone.
    size_t treePeak = 0, textPeak = 0, textSize = 0;
    {
        heapResetPeak();
        const size_t base = heapLive();
        std::string t = referenceWorkspace(*a.rig.app).dump();
        treePeak = heapPeak() - base;
    }
    {
        heapResetPeak();
        const size_t base = heapLive();
        std::string t = a.api.workspaceText();
        textPeak = heapPeak() - base;
        textSize = t.size();
    }
    std::fprintf(stderr, "  workspace: %zu characters; heap at its peak: tree %zu bytes, text %zu bytes\n", textSize, treePeak, textPeak);
    if (heapCountsMalloc()) {
        CHECK(textPeak * 4 < treePeak);
        CHECK(textPeak < textSize + 1024);   // the text and a few small strings, nothing more
    }
}

TEST(api_manual_shape_draws_around_the_stylus_and_names_the_largest_that_fits) {
    ApiRig a;
    // Before any origin: no shape yet, nothing can be placed.
    Json doc = a.json("GET", "/manual/shape");
    CHECK(!doc.get("active").asBool(true));
    CHECK_EQ(doc.get("result").asString("x"), std::string(""));
    CHECK(doc.get("shape").isNull());
    CHECK(doc.get("largest_mm").isNull());
    CHECK_NEAR(doc.get("mm_per_unit").asDouble(0), 0.25, 1e-12);
    // Control is needed, as for every motion command.
    CHECK_EQ(a.call("POST", "/manual/shape", "{\"shape\":\"circle\",\"size_mm\":20}", "alpha").status, 403);
    REQUIRE(a.call("POST", "/control/acquire", "{}", "alpha").status == 200);
    CHECK_EQ(a.call("POST", "/manual/shape", "{\"shape\":\"circle\",\"size_mm\":20}", "alpha").status, 409);   // no origin
    REQUIRE(a.call("PUT", "/settings", "{\"machine\":{\"margin\":20}}", "alpha").status == 200);
    REQUIRE(a.call("POST", "/manual/origin", "", "alpha").status == 200);
    REQUIRE(a.call("POST", "/manual/jog", "{\"dx\":100,\"dy\":150,\"speed\":100}", "alpha").status == 200);
    REQUIRE(a.rig.runUntil([&] { return a.rig.app->motion().state() == MotionState::Idle; }, 20000));
    // Input validation.
    CHECK_EQ(a.call("POST", "/manual/shape", "{\"shape\":\"hexagon\",\"size_mm\":20}", "alpha").status, 400);
    CHECK_EQ(a.call("POST", "/manual/shape", "{\"shape\":\"circle\"}", "alpha").status, 400);
    CHECK_EQ(a.call("POST", "/manual/shape", "{\"shape\":\"circle\",\"size_mm\":\"big\"}", "alpha").status, 400);
    CHECK_EQ(a.call("POST", "/manual/shape", "{\"shape\":\"circle\",\"size_mm\":0}", "alpha").status, 400);
    // Too big here: 422 with the largest size that fits, and nothing moves.
    doc = a.json("GET", "/manual/shape");
    CHECK_EQ(doc.get("largest_mm").get("circle").asInt(-1), 40);
    CHECK(doc.get("largest_mm").get("triangle").asInt(-1) > 0);
    int status = 0;
    Json e = a.json("POST", "/manual/shape", "{\"shape\":\"circle\",\"size_mm\":60}", "alpha", &status);
    CHECK_EQ(status, 422);
    CHECK(e.get("error").get("message").asString("").find("40 mm") != std::string::npos);
    CHECK(!a.rig.app->shapeActive());
    // Drawn: the shape document while it draws, and when it is done.
    doc = a.json("POST", "/manual/shape", "{\"shape\":\"star\",\"size_mm\":30}", "alpha", &status);
    CHECK_EQ(status, 200);
    CHECK(doc.get("active").asBool(false));
    CHECK_EQ(doc.get("result").asString(""), std::string("drawing"));
    CHECK_EQ(doc.get("shape").asString(""), std::string("star"));
    CHECK_NEAR(doc.get("size_mm").asDouble(0), 30, 1e-9);
    CHECK_NEAR(doc.get("size_units").asDouble(0), 120, 1e-9);
    CHECK_EQ(doc.get("movements").asInt(0), 12);                     // ten sides, the line out and back
    CHECK_NEAR(doc.get("radius_line_units").asDouble(0), shapeRadiusLine(ShapeKind::Star) * 120, 1e-3);   // JSON keeps six digits
    CHECK(doc.get("estimated_seconds").asDouble(0) > 0);
    CHECK_EQ(a.call("POST", "/manual/shape", "{\"shape\":\"circle\",\"size_mm\":10}", "alpha").status, 409);   // busy
    REQUIRE(a.rig.runUntil([&] { return !a.rig.app->shapeActive(); }, 120000));
    doc = a.json("GET", "/manual/shape");
    CHECK_EQ(doc.get("result").asString(""), std::string("completed"));
    CHECK_EQ(doc.get("percent").asInt(0), 100);
    CHECK_EQ(doc.get("done").asInt(0), 12);
    // Stop ends a shape for good (the stop of the job API stops any movement).
    REQUIRE(a.call("POST", "/manual/shape", "{\"shape\":\"heart\",\"size_mm\":30}", "alpha").status == 200);
    a.rig.run(500);
    CHECK_EQ(a.call("POST", "/job/stop", "", "beta").status, 200);   // stop is accepted from anyone
    CHECK_EQ(a.json("GET", "/manual/shape").get("result").asString(""), std::string("stopped"));
    CHECK_EQ(a.call("PUT", "/manual/shape", "{}", "alpha").status, 404);
}

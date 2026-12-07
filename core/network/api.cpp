#include "network/api.h"

#include <cmath>
#include <cstring>

#include "common/guard.h"
#include "common/util.h"
#include "image/decode.h"

namespace sot {

namespace {
ApiResponse okJson(const Json& j, int status = 200) {
    ApiResponse r;
    r.status = status;
    r.body = j.dump();
    return r;
}
ApiResponse okEmpty() { return okJson(Json::object().set("ok", true)); }
// A JSON body already written as text (JsonWriter).
ApiResponse okText(std::string body, int status = 200) {
    ApiResponse r;
    r.status = status;
    r.body = std::move(body);
    return r;
}
// The room one string takes as JSON text at the most (its quotes, two
// characters for a quote or a backslash, six for a control character), for
// an answer whose room is asked before it is written.
size_t jsonRoom(const std::string& s) {
    size_t n = 2;
    for (const char c : s) n += static_cast<unsigned char>(c) < 0x20 ? 6 : (c == '"' || c == '\\') ? 2 : 1;
    return n;
}
// What is left of the largest free block beside a diagnostics answer.
constexpr size_t kDiagnosticsSlack = 1536;
// {"<key>":[...]} written as text, one entry's small tree at a time: a tree of
// the whole list does not fit in the board's memory (up to 64 artworks or
// jobs; the artworks list failed with 28, REQ-CHAT-20261205-015).
template <typename List, typename ToJson>
ApiResponse jsonList(const char* key, const List& list, ToJson toJson) {
    ApiResponse r;
    r.body.reserve(16 + list.size() * 320);
    r.body += "{\"";
    r.body += key;
    r.body += "\":[";
    bool first = true;
    for (const auto& item : list) {
        if (!first) r.body += ',';
        first = false;
        r.body += toJson(item).dump();
    }
    r.body += "]}";
    return r;
}
// The body is taken over, not copied: a picture's encoding (12.9 KB for a
// stored picture on the device) was in memory twice, beside the picture, and
// the copy was what the board refused (REQ-CHAT-20261206-014).
ApiResponse binary(std::string data, const char* type) {
    ApiResponse r;
    r.contentType = type;
    r.body = std::move(data);
    return r;
}
ApiResponse notFound() { return Api::error(ErrorCode::NotFound, "No such resource"); }
ApiResponse badMethod() {
    ApiResponse r = Api::error(ErrorCode::InvalidArgument, "Method not allowed for this resource");
    r.status = 405;
    return r;
}

// Parses a JSON object body; an empty body is an empty object.
bool parseBody(const ApiRequest& req, Json& out, ApiResponse& err) {
    if (req.bodySize() == 0) {
        out = Json::object();
        return true;
    }
    std::string perr;
    if (req.bodySize() > kMaxJsonBody ||
        !Json::parse(reinterpret_cast<const char*>(req.bodyData()), req.bodySize(), out, &perr, kMaxJsonBody) || !out.isObject()) {
        err = Api::error(ErrorCode::InvalidArgument, "The request body must be a JSON object" + (perr.empty() ? std::string() : " (" + perr + ")"));
        return false;
    }
    return true;
}

ApiResponse streamed(std::unique_ptr<IReadStream> in, const char* contentType) {
    ApiResponse r;
    r.contentType = contentType;
    r.stream = std::shared_ptr<IReadStream>(in.release());
    return r;
}

Json artworkJson(const ArtworkMeta& m) {
    Json j = Json::object();
    j.set("id", m.id).set("name", m.name).set("created", static_cast<long long>(m.created));
    j.set("favorite", m.favorite).set("has_original", !m.originalFormat.empty()).set("original_format", m.originalFormat);
    j.set("vector", m.isVector());
    j.set("width", m.width).set("height", m.height).set("processed", m.processed);
    j.set("algorithm", algorithmKey(m.settings.algorithm())).set("style", styleKey(m.settings.style()));
    j.set("profile", m.settings.name).set("job_id", m.jobId);
    j.set("drawn_count", m.drawnCount).set("last_drawn", static_cast<long long>(m.lastDrawn));
    return j;
}

Json jobSummaryJson(const JobSummary& s) {
    Json j = Json::object();
    j.set("id", s.id).set("name", s.name).set("artwork_id", s.artworkId).set("created", static_cast<long long>(s.created));
    j.set("width", s.width).set("height", s.height).set("point_count", s.pointCount).set("movements", s.pointCount ? s.pointCount - 1 : 0);
    j.set("path_length", s.pathLength).set("estimated_seconds", s.estimatedSeconds);
    j.set("algorithm", s.algorithm).set("style", s.style).set("bytes", static_cast<unsigned long long>(s.bytes));
    return j;
}

const char* mimeFor(const std::string& format) {
    if (format == "png") return "image/png";
    if (format == "jpeg") return "image/jpeg";
    if (format == "bmp") return "image/bmp";
    // An SVG ("svg") is a document that can carry scripts: served from the
    // device's own address as image/svg+xml, opening it would run them there.
    // As a download (octet-stream, never sniffed) it is only ever saved.
    return "application/octet-stream";
}
}  // namespace

std::string ApiRequest::queryValue(const std::string& key, const std::string& def) const {
    for (const auto& kv : query)
        if (kv.first == key) return kv.second;
    return def;
}

bool urlDecode(const std::string& in, std::string& out) {
    out.clear();
    for (size_t i = 0; i < in.size(); i++) {
        char c = in[i];
        if (c == '+') {
            out += ' ';
        } else if (c == '%') {
            if (i + 2 >= in.size()) return false;
            int v = 0;
            for (int k = 1; k <= 2; k++) {
                char h = in[i + static_cast<size_t>(k)];
                v <<= 4;
                if (h >= '0' && h <= '9') v |= h - '0';
                else if (h >= 'a' && h <= 'f') v |= h - 'a' + 10;
                else if (h >= 'A' && h <= 'F') v |= h - 'A' + 10;
                else return false;
            }
            if (v == 0) return false;   // no embedded NUL
            out += static_cast<char>(v);
            i += 2;
        } else {
            out += c;
        }
    }
    return true;
}

bool parseQuery(const std::string& query, std::vector<std::pair<std::string, std::string>>& out) {
    out.clear();
    size_t pos = 0;
    while (pos < query.size()) {
        size_t amp = query.find('&', pos);
        if (amp == std::string::npos) amp = query.size();
        std::string part = query.substr(pos, amp - pos);
        pos = amp + 1;
        if (part.empty()) continue;
        size_t eq = part.find('=');
        std::string k, v;
        if (!urlDecode(part.substr(0, eq), k)) return false;
        if (eq != std::string::npos && !urlDecode(part.substr(eq + 1), v)) return false;
        out.emplace_back(k, v);
        if (out.size() > 16) return false;
    }
    return true;
}

int Api::httpStatusFor(ErrorCode code) {
    switch (code) {
        case ErrorCode::Ok: return 200;
        case ErrorCode::InvalidArgument:
        case ErrorCode::Corrupt: return 400;
        case ErrorCode::Forbidden: return 403;
        case ErrorCode::NotFound: return 404;
        case ErrorCode::InvalidState:
        case ErrorCode::Busy:
        case ErrorCode::Cancelled: return 409;
        case ErrorCode::TooLarge: return 413;
        case ErrorCode::Unsupported: return 415;
        case ErrorCode::OutOfRange: return 422;
        case ErrorCode::StorageFull:
        case ErrorCode::OutOfMemory: return 507;
        default: return 500;
    }
}

ApiResponse Api::error(const Status& st) { return error(st.code, st.message); }

ApiResponse Api::error(ErrorCode code, const std::string& message) {
    ApiResponse r;
    r.status = httpStatusFor(code);
    r.body = Json::object().set("error", Json::object().set("code", errorCodeName(code)).set("message", message)).dump();
    return r;
}

size_t Api::maxBodyFor(const std::string& method, const std::string& path) const {
    if (method != "POST") return kMaxJsonBody;
    const std::string prefix = kApiPrefix;
    if (path == prefix + "/artworks") return app_.limits().maxUploadBytes;
    if (path == prefix + "/jobs/import") return app_.limits().maxJobBytes;
    return kMaxJsonBody;
}

std::string Api::controller(const ApiRequest& req) const {
    // Browser sessions live in their own namespace and can never be "touch".
    return isSafeId(req.session) ? "web-" + req.session : std::string();
}

ApiResponse Api::handle(const ApiRequest& req) {
    const std::string prefix = kApiPrefix;
    if (req.path.compare(0, prefix.size(), prefix) != 0 || (req.path.size() > prefix.size() && req.path[prefix.size()] != '/')) return notFound();
    if (req.method != "GET" && req.method != "POST" && req.method != "PUT" && req.method != "PATCH" && req.method != "DELETE") return badMethod();
    if (req.bodySize() > maxBodyFor(req.method, req.path)) return error(ErrorCode::TooLarge, "The request body is too large");
    if (req.path.size() > 160) return error(ErrorCode::InvalidArgument, "The request path is too long");
    // Path segments are restricted to safe identifiers (plus a dotted file
    // name such as "path.bin"), so no segment can be a path of its own.
    std::vector<std::string> seg;
    size_t pos = prefix.size();
    while (pos < req.path.size()) {
        size_t next = req.path.find('/', pos + 1);
        if (next == std::string::npos) next = req.path.size();
        std::string s = req.path.substr(pos + 1, next - pos - 1);
        pos = next;
        if (s.empty()) continue;
        std::string check = s;
        size_t dot = check.find('.');
        if (dot != std::string::npos && check.find('.', dot + 1) == std::string::npos && dot > 0 && dot + 1 < check.size()) check[dot] = '_';
        if (!isSafeId(check)) return error(ErrorCode::InvalidArgument, "Invalid path");
        seg.push_back(s);
        if (seg.size() > 5) return notFound();
    }
    if (seg.empty()) return notFound();
    SOT_GUARD_BEGIN
    return route(req, seg);
    SOT_GUARD_END(return error(ErrorCode::OutOfMemory, "Not enough memory to serve this request"))
}

namespace {
// Types of the files the user manual may contain; anything else is not served.
const char* manualMime(const std::string& name) {
    const size_t dot = name.rfind('.');
    if (dot == std::string::npos) return nullptr;
    std::string ext = name.substr(dot + 1);
    for (char& c : ext)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
    if (ext == "html" || ext == "htm") return "text/html; charset=utf-8";
    if (ext == "css") return "text/css; charset=utf-8";
    if (ext == "js") return "application/javascript; charset=utf-8";
    if (ext == "svg") return "image/svg+xml";
    if (ext == "png") return "image/png";
    if (ext == "jpg" || ext == "jpeg") return "image/jpeg";
    if (ext == "gif") return "image/gif";
    if (ext == "webp") return "image/webp";
    if (ext == "mp4") return "video/mp4";
    if (ext == "webm") return "video/webm";
    if (ext == "json") return "application/json";
    if (ext == "txt") return "text/plain; charset=utf-8";
    return nullptr;
}

ApiResponse textPage(int status, const char* type, const std::string& text) {
    ApiResponse r;
    r.status = status;
    r.contentType = type;
    r.body = text;
    return r;
}
}  // namespace

bool Api::userManualPresent() {
    IFileSystem* fs = app_.platform().contentFs();
    return fs && fs->exists("/manual/index.html");
}

bool Api::userManual(const std::string& urlPath, ApiResponse& out) {
    if (urlPath != "/manual" && urlPath.compare(0, 8, "/manual/") != 0) return false;
    if (urlPath == "/manual") {   // relative links in the manual need the trailing slash
        out = textPage(200, "text/html; charset=utf-8", "<!doctype html><meta http-equiv=\"refresh\" content=\"0; url=/manual/\"><a href=\"/manual/\">User manual</a>");
        return true;
    }
    std::string rel = urlPath.substr(8);
    if (rel.empty() || rel.back() == '/') rel += "index.html";
    bool ok = rel.size() <= 120;
    int parts = 0;
    size_t start = 0;
    while (ok && start <= rel.size()) {
        const size_t slash = rel.find('/', start);
        const std::string part = rel.substr(start, slash == std::string::npos ? std::string::npos : slash - start);
        ok = !part.empty() && part[0] != '.' && ++parts <= 4;
        for (char c : part)
            if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_')) ok = false;
        if (slash == std::string::npos) break;
        start = slash + 1;
    }
    const char* mime = ok ? manualMime(rel) : nullptr;
    IFileSystem* fs = app_.platform().contentFs();
    std::unique_ptr<IReadStream> in = mime && fs ? fs->openRead("/manual/" + rel) : nullptr;
    if (!in) {
        out = rel == "index.html" ? textPage(404, "text/html; charset=utf-8",
                                             "<!doctype html><title>User manual</title><p>The user manual is not on this device. "
                                             "Copy the <code>manual</code> folder to the root of the memory card.</p>")
                                  : textPage(404, "text/plain; charset=utf-8", "Not found");
        return true;
    }
    out = streamed(std::move(in), mime);
    return true;
}

ApiResponse Api::route(const ApiRequest& req, const std::vector<std::string>& seg) {
    const std::string& top = seg[0];
    const bool get = req.method == "GET";
    if (top == "device" && seg.size() == 1) {
        if (!get) return badMethod();
        Json j = Json::object();
        j.set("name", "Sketch-O-Tron").set("version", app_.version()).set("api", "v1").set("hardware", app_.hardwareProfile());
        const ResourceLimits& l = app_.limits();
        Json lim = Json::object();
        lim.set("max_upload_bytes", static_cast<unsigned long long>(l.maxUploadBytes)).set("max_source_dim", l.maxSourceDim);
        lim.set("max_source_pixels", static_cast<unsigned long long>(l.maxSourcePixels)).set("max_working_width", l.maxWorkingWidth);
        lim.set("max_normalized_dim", l.maxNormalizedDim);
        lim.set("max_path_points", static_cast<unsigned long long>(l.maxPathPoints)).set("max_mark_points", static_cast<unsigned long long>(l.maxMarkPoints));
        lim.set("max_job_bytes", static_cast<unsigned long long>(l.maxJobBytes));
        lim.set("max_artworks", static_cast<unsigned long long>(kMaxArtworks)).set("max_jobs", static_cast<unsigned long long>(kMaxJobs));
        j.set("limits", lim);
        j.set("formats", Json::array().push("png").push("jpeg").push("bmp"));
        j.set("manual", userManualPresent());
        return okJson(j);
    }
    if (top == "status" && seg.size() == 1) {
        if (!get) return badMethod();
        const std::string c = controller(req);
        ApiResponse r;
        r.body = statusText(&c);
        return r;
    }
    if (top == "artworks") return artworks(req, seg);
    if (top == "workspace") return workspace(req, seg);
    if (top == "jobs") return jobs(req, seg);
    if (top == "job") return currentJob(req, seg);
    if (top == "manual" || top == "position") return manual(req, seg);
    if (top == "settings" && seg.size() == 1) return settings(req);
    if (top == "profiles" || top == "conversion") return profiles(req, seg);
    if (top == "control" && seg.size() == 2 && req.method == "POST") {
        std::string c = controller(req);
        if (c.empty()) return error(ErrorCode::InvalidArgument, "A valid X-SOT-Session header is required");
        if (seg[1] == "acquire") {
            Json body;
            ApiResponse err;
            if (!parseBody(req, body, err)) return err;
            Status st = app_.acquireControl(c, body.get("force").asBool(false));
            return st.ok() ? okEmpty() : error(st);
        }
        if (seg[1] == "release") {
            app_.releaseControl(c);
            return okEmpty();
        }
        return notFound();
    }
    if (top == "diagnostics" && seg.size() == 1) return get ? okText(diagnosticsText()) : badMethod();
    if (top == "history" && seg.size() == 1) {
        if (!get) return badMethod();
        // As text, its room asked once: as a tree, and then a text grown
        // by doubling, it was what the board refused while a phone's page
        // opened (REQ-CHAT-20261206-014).
        const auto& history = app_.library().history();
        size_t room = 32;
        for (const auto& e : history) room += 112 + jsonRoom(e.jobId) + jsonRoom(e.jobName) + jsonRoom(e.result);
        std::string out;
        out.reserve(room);
        JsonWriter w(out);
        w.beginObject().key("history").beginArray();
        for (const auto& e : history) {
            w.beginObject().field("job_id", e.jobId).field("job_name", e.jobName).field("result", e.result);
            w.field("when", static_cast<long long>(e.when)).field("seconds", e.seconds).field("percent", e.percent).endObject();
        }
        w.endArray().endObject();
        return okText(std::move(out));
    }
    if (top == "system") return system(req, seg);
    return notFound();
}

// ---- artwork --------------------------------------------------------------------------

namespace {
// What the picture of a response may take: it and its encoding (half its
// size on the device, as large as it elsewhere, in a block of its own) share
// Application::pictureRoom().
size_t responsePictureRoom(void* application) {
    const Application* app = static_cast<const Application*>(application);
    const size_t room = app->pictureRoom();
    if (room == static_cast<size_t>(-1)) return room;
    return app->limits().compactPreviews ? room / 3 * 2 : room / 2;
}
}  // namespace

ApiResponse Api::artworks(const ApiRequest& req, const std::vector<std::string>& seg) {
    Library& lib = app_.library();
    if (seg.size() == 1) {
        if (req.method == "GET") {
            std::string f = req.queryValue("filter", "all");
            ArtworkFilter filter = f == "recent" ? ArtworkFilter::Recent : f == "favorites" ? ArtworkFilter::Favorites : f == "drawn" ? ArtworkFilter::Drawn : ArtworkFilter::All;
            if (f != "all" && filter == ArtworkFilter::All) return error(ErrorCode::InvalidArgument, "Unknown filter");
            return jsonList("artworks", lib.filtered(filter), [](const ArtworkMeta* m) { return artworkJson(*m); });
        }
        if (req.method == "POST") {   // upload: the body is the image file itself
            ArtworkMeta meta;
            Status st = app_.importArtwork(req.bodyData(), req.bodySize(), req.queryValue("name", "Upload"), meta);
            return st.ok() ? okJson(artworkJson(meta), 201) : error(st);
        }
        return badMethod();
    }
    const std::string& id = seg[1];
    const ArtworkMeta* m = lib.find(id);
    if (!m) return error(ErrorCode::NotFound, "No such artwork");
    if (seg.size() == 2) {
        if (req.method == "GET") {
            Json j = artworkJson(*m);
            j.set("settings", m->settings.toJson());
            return okJson(j);
        }
        if (req.method == "PATCH") {
            Json body;
            ApiResponse err;
            if (!parseBody(req, body, err)) return err;
            // Validate everything before changing anything.
            if (body.has("name") && (!body.get("name").isString() || !isValidName(body.get("name").asString())))
                return error(ErrorCode::InvalidArgument, "'name' must be 1-40 characters without slashes");
            if (body.has("favorite") && !body.get("favorite").isBool()) return error(ErrorCode::InvalidArgument, "'favorite' must be true or false");
            if (body.has("name")) {
                Status st = lib.rename(id, body.get("name").asString());
                if (!st.ok()) return error(st);
            }
            if (body.has("favorite")) {
                Status st = lib.setFavorite(id, body.get("favorite").asBool());
                if (!st.ok()) return error(st);
            }
            app_.touchRevision();
            return okJson(artworkJson(*lib.find(id)));
        }
        if (req.method == "DELETE") {
            Status st = app_.deleteArtwork(id);
            return st.ok() ? okEmpty() : error(st);
        }
        return badMethod();
    }
    if (seg.size() == 3 && req.method == "GET") {
        GrayImage img;
        if (seg[2] == "image") {
            // The picture and its encoding are held together for a moment:
            // the picture is read whole when both fit what is free, else
            // smaller (ADR-000229). On the board a whole picture, 25,600
            // bytes in one block, was refused with a phone joined.
            Status st = lib.loadImageFitting(id, responsePictureRoom, &app_, img);
            if (st.code == ErrorCode::OutOfMemory) st = makeError(st.code, st.message + ". " + app_.memoryAdvice(false));
            return st.ok() ? binary(encodePreviewBmp(img, app_.limits().compactPreviews), "image/bmp") : error(st);
        }
        if (seg[2] == "thumb") {
            Status st = lib.loadThumb(id, img);
            return st.ok() ? binary(encodePreviewBmp(img, app_.limits().compactPreviews), "image/bmp") : error(st);
        }
        if (seg[2] == "original") {
            // Streamed: an SVG drawing is larger than any body held in memory.
            if (m->originalFormat.empty()) return error(ErrorCode::NotFound, "The original image was not kept");
            std::unique_ptr<IReadStream> in = lib.openOriginal(id);
            if (!in) return error(ErrorCode::IoError, "The original could not be read");
            return streamed(std::move(in), mimeFor(m->originalFormat));
        }
    }
    if (seg.size() == 3 && req.method == "POST" && seg[2] == "duplicate") {
        Json body;
        ApiResponse err;
        if (!parseBody(req, body, err)) return err;
        std::string name = body.get("name").asString("");
        if (!name.empty() && !isValidName(name)) return error(ErrorCode::InvalidArgument, "Invalid name");
        ArtworkMeta copy;
        Status st = lib.duplicate(id, name, app_.platform().clock->unixTime(), nullptr, copy);
        if (st.ok()) app_.touchRevision();
        return st.ok() ? okJson(artworkJson(copy), 201) : error(st);
    }
    return notFound();
}

// ---- workspace: conversion and previews -----------------------------------------------------

// Written as text, without a tree: GET /workspace is polled while a
// conversion runs (the browser, devtool's wait), and on the board its tree's
// settings object asked for 5,632 bytes beside the conversion with the
// access point on and was refused (firmware f2023eb, REQ-CHAT-20261205-017).
// The same bytes as the tree's dump().
std::string Api::workspaceText() {
    const Workspace& ws = app_.workspace();
    std::string out;
    // Room for all of it at once (about 1.1 KB with a path): grown by
    // doubling, the old and the new block would be held together.
    out.reserve(1280 + ws.note.size() + app_.processingStatus().message.size());
    JsonWriter w(out);
    w.beginObject();
    w.field("artwork_id", ws.artworkId);
    ws.settings.appendJson(w.key("settings").valueText());
    w.field("has_conversion", ws.hasConversion).field("has_path", ws.hasPath).field("revision", ws.revision);
    w.field("saved_job_id", ws.savedJobId);
    w.field("note", ws.note);
    w.field("processing", app_.processing()).field("percent", app_.processingPercent());
    if (!app_.processingStatus().ok())
        w.key("error").beginObject().field("code", errorCodeName(app_.processingStatus().code)).field("message", app_.processingStatus().message).endObject();
    if (ws.hasConversion) {
        w.field("image_width", ws.converted.width()).field("image_height", ws.converted.height());
        w.field("convert_ms", ws.convertMs);
    }
    if (ws.hasPath) {
        w.key("path").beginObject();
        w.field("width", ws.drawWidth).field("height", ws.drawHeight);
        w.field("points", ws.stats.points).field("movements", ws.stats.movements).field("length", ws.stats.length);
        w.field("connector_length", ws.stats.connectorLength).field("direction_changes", ws.stats.directionChanges).field("strokes", ws.stats.strokes);
        w.field("estimated_seconds", ws.estimatedSeconds).field("path_ms", ws.pathMs);
        w.endObject();
    }
    w.endObject();
    return out;
}

ApiResponse Api::workspace(const ApiRequest& req, const std::vector<std::string>& seg) {
    if (seg.size() == 1) return req.method == "GET" ? okText(workspaceText()) : badMethod();
    const std::string& op = seg[1];
    if (op == "preview" && seg.size() == 3 && req.method == "GET") {
        const Workspace& ws = app_.workspace();
        if (app_.processing()) return error(ErrorCode::Busy, "Processing is in progress");
        if (seg[2] == "before" || seg[2] == "after") {
            if (!ws.hasConversion) return error(ErrorCode::NotFound, "No conversion preview; run the conversion first");
            // On the device the images wait on the internal store between
            // conversions (REQ-CHAT-20261205-017): read back for the preview.
            GrayImage img;
            Status st = app_.convertedImage(seg[2] == "before", img);
            if (!st.ok()) return error(st.code, st.message);
            return binary(encodePreviewBmp(img, app_.limits().compactPreviews), "image/bmp");
        }
        if (seg[2] == "path.bin") {
            if (!ws.hasPath) return error(ErrorCode::NotFound, "No drawing path; generate it first");
            std::unique_ptr<IReadStream> in = ws.path.openBytes();
            if (!in) return error(ErrorCode::IoError, "The drawing path could not be read");
            return streamed(std::unique_ptr<IReadStream>(new PathBinStream(std::move(in), ws.path.layout())), "application/octet-stream");
        }
        return notFound();
    }
    if (seg.size() != 2) return notFound();
    Json body;
    ApiResponse err;
    if (req.method == "GET") return badMethod();
    if (!parseBody(req, body, err)) return err;
    Status st;
    if (op == "select" && req.method == "POST") {
        if (!body.get("artwork_id").isString() || !isSafeId(body.get("artwork_id").asString())) return error(ErrorCode::InvalidArgument, "'artwork_id' is required");
        st = app_.selectArtwork(body.get("artwork_id").asString());
    } else if (op == "settings" && req.method == "PUT") {
        // Start from the current settings so a partial update is possible.
        Json merged = app_.workspace().settings.toJson();
        for (const auto& kv : body.members()) merged.set(kv.first, kv.second);
        // Changed values are no longer the named profile.
        if (!body.has("name") && !body.members().empty()) merged.set("name", "Custom");
        ConversionSettings s;
        st = ConversionSettings::fromJson(merged, s);
        if (st.ok()) st = app_.setWorkingSettings(s);
    } else if (op == "profile" && req.method == "POST") {
        if (!body.get("name").isString()) return error(ErrorCode::InvalidArgument, "'name' is required");
        st = app_.applyProfile(body.get("name").asString());
    } else if (op == "convert" && req.method == "POST") {
        if (body.has("path") && !body.get("path").isBool()) return error(ErrorCode::InvalidArgument, "'path' must be true or false");
        st = app_.startProcessing(body.get("path").asBool(false));
        if (st.ok()) return okText(workspaceText(), 202);
    } else if (op == "cancel" && req.method == "POST") {
        app_.cancelProcessing();
    } else if (op == "save" && req.method == "POST") {
        st = app_.saveConversion();
    } else {
        return notFound();
    }
    return st.ok() ? okText(workspaceText()) : error(st);
}

// ---- jobs ---------------------------------------------------------------------------------

Json Api::jobJson() {
    std::string text;
    JsonWriter w(text);
    writeJob(w);
    Json j;
    Json::parse(text, j);
    return j;
}

void Api::writeJob(JsonWriter& w) {
    w.beginObject();
    w.field("state", jobStateName(app_.jobState()));
    const JobHeader& h = app_.currentJob();
    w.field("id", h.id).field("name", h.name).field("artwork_id", h.artworkId);
    if (!h.id.empty()) {
        w.field("width", h.width).field("height", h.height).field("movements", h.movements);
        w.field("estimated_seconds", h.estimatedSeconds);
        w.field("algorithm", algorithmKey(h.settings.algorithm())).field("style", styleKey(h.settings.style()));
        w.field("quality", static_cast<int>(h.settings.quality()));
    }
    JobProgress p = app_.progress();
    w.key("progress").beginObject();
    w.field("percent", p.percent).field("done", p.done).field("total", p.total);
    w.field("elapsed_seconds", p.elapsedSeconds).field("remaining_seconds", p.remainingSeconds).field("speed", p.speed);
    w.endObject();
    Status blocker = app_.startBlocker();
    w.field("can_start", blocker.ok());
    w.field("blocker", blocker.ok() ? std::string() : blocker.message);
    w.endObject();
}

ApiResponse Api::jobs(const ApiRequest& req, const std::vector<std::string>& seg) {
    Library& lib = app_.library();
    if (seg.size() == 1) {
        if (req.method == "GET") {
            return jsonList("jobs", lib.jobs(), [](const JobSummary& s) { return jobSummaryJson(s); });
        }
        if (req.method == "POST") {   // save the prepared workspace path as a job
            Json body;
            ApiResponse err;
            if (!parseBody(req, body, err)) return err;
            std::string name = body.get("name").asString("");
            if (!name.empty() && !isValidName(name)) return error(ErrorCode::InvalidArgument, "Invalid job name");
            std::string id;
            Status st = app_.saveJob(name, &id);
            if (!st.ok()) return error(st);
            return okJson(jobSummaryJson(*lib.findJob(id)), 201);
        }
        return badMethod();
    }
    if (seg[1] == "import" && seg.size() == 2) {
        if (req.method != "POST") return badMethod();
        if (app_.drawingActive()) return error(ErrorCode::InvalidState, "Jobs cannot be imported while a drawing is in progress");
        JobSummary s;
        // Library::importJob takes a std::string: a body held as a view
        // (the firmware) is copied here, for job imports only (at most
        // maxJobBytes; the upload buffer was copied for every request before).
        Status st = req.hasBodyView() ? lib.importJob(std::string(reinterpret_cast<const char*>(req.bodyData()), req.bodySize()), &s)
                                      : lib.importJob(req.body, &s);
        if (st.ok()) app_.touchRevision();
        return st.ok() ? okJson(jobSummaryJson(s), 201) : error(st);
    }
    if (seg[1] == "pattern" && seg.size() == 2) {   // machine tests (SOT-MOT-009)
        if (req.method != "POST") return badMethod();
        Json body;
        ApiResponse err;
        if (!parseBody(req, body, err)) return err;
        TestPattern pattern;
        if (!body.get("pattern").isString() || !testPatternFromName(body.get("pattern").asString(""), pattern))
            return error(ErrorCode::InvalidArgument, "pattern must be \"aspect\", \"repeat\" or \"speed\"");
        TestPatternOptions o;
        if (body.has("step")) {
            if (!body.get("step").isNumber()) return error(ErrorCode::InvalidArgument, "step must be a number");
            o.step = body.get("step").asDouble();
        }
        struct IntField { const char* key; int* value; };
        for (const IntField& f : {IntField{"rounds", &o.rounds}, IntField{"slot", &o.slot}, IntField{"slots", &o.slots}, IntField{"size", &o.size}}) {
            if (!body.has(f.key)) continue;
            const Json& v = body.get(f.key);
            if (!v.isNumber() || v.asDouble() != std::floor(v.asDouble()) || std::fabs(v.asDouble()) > 1e6)
                return error(ErrorCode::InvalidArgument, std::string(f.key) + " must be a whole number");
            *f.value = static_cast<int>(v.asDouble());
        }
        std::string id;
        Status st = app_.createTestJob(pattern, o, &id);
        if (!st.ok()) return error(st);
        return okJson(jobSummaryJson(*lib.findJob(id)), 201);
    }
    const std::string& id = seg[1];
    const JobSummary* s = lib.findJob(id);
    if (!s) return error(ErrorCode::NotFound, "No such job");
    if (seg.size() == 2) {
        if (req.method == "GET") {
            std::unique_ptr<IReadStream> in = lib.openJob(id);
            JobHeader h;
            JobLayout layout;
            Status st = in ? readJobHeader(*in, h, layout) : makeError(ErrorCode::NotFound, "No such job");
            if (!st.ok()) return error(st);
            Json j = h.toJson();
            j.set("bytes", static_cast<unsigned long long>(s->bytes));
            return okJson(j);
        }
        if (req.method == "DELETE") {
            Status st = app_.deleteJob(id);
            return st.ok() ? okEmpty() : error(st);
        }
        return badMethod();
    }
    if (seg.size() != 3) return notFound();
    if (req.method == "GET" && seg[2] == "file") {
        std::unique_ptr<IReadStream> in = lib.openJob(id);
        if (!in) return error(ErrorCode::NotFound, "No such job");
        return streamed(std::move(in), "application/octet-stream");
    }
    if (req.method == "GET" && seg[2] == "path.bin") {
        std::unique_ptr<IReadStream> in = lib.openJob(id);
        if (!in) return error(ErrorCode::NotFound, "No such job");
        JobHeader h;
        JobLayout layout;
        Status st = readJobHeader(*in, h, layout);
        if (!st.ok()) return error(st);
        return streamed(std::unique_ptr<IReadStream>(new PathBinStream(std::move(in), layout)), "application/octet-stream");
    }
    if (req.method == "POST" && seg[2] == "validate") {
        std::unique_ptr<IReadStream> in = lib.openJob(id);
        Status st = in ? validateJobStream(*in, &app_.settings().machine, nullptr) : makeError(ErrorCode::NotFound, "No such job");
        Json j = Json::object();
        j.set("valid", st.ok());
        if (!st.ok()) j.set("code", errorCodeName(st.code)).set("message", st.message);
        return okJson(j);
    }
    if (req.method == "POST" && seg[2] == "load") {
        Status st = app_.loadJob(id);
        return st.ok() ? okJson(jobJson()) : error(st);
    }
    return notFound();
}

ApiResponse Api::currentJob(const ApiRequest& req, const std::vector<std::string>& seg) {
    if (seg.size() == 1) return req.method == "GET" ? okJson(jobJson()) : badMethod();
    if (seg.size() != 2 || req.method != "POST") return notFound();
    const std::string& op = seg[1];
    const std::string c = controller(req);
    Status st;
    if (op == "stop") {
        st = app_.stopDrawing();          // always accepted, from anyone
    } else if (op == "ready") {
        st = app_.makeReady();
    } else if (op == "clear") {
        st = app_.clearJob();
    } else if (op == "start") {
        st = app_.startDrawing(c);
    } else if (op == "pause") {
        st = app_.pauseDrawing(c);
    } else if (op == "resume") {
        st = app_.resumeDrawing(c);
    } else {
        return notFound();
    }
    return st.ok() ? okJson(jobJson()) : error(st);
}

// ---- manual control / position ------------------------------------------------------------

Json Api::positionJson() {
    std::string text;
    JsonWriter w(text);
    writePosition(w);
    Json j;
    Json::parse(text, j);
    return j;
}

void Api::writePosition(JsonWriter& w) {
    PositionManager& p = app_.position();
    const MachineProfile& m = app_.settings().machine;
    w.beginObject();
    w.field("valid", p.valid()).field("origin_set", p.originSet()).field("reason", p.invalidReason());
    w.field("source", originSourceName(p.originSource()));   // "restored": from the position saved at the last stop (SOT-POS-003)
    w.key("physical").beginObject().field("x", p.physicalX()).field("y", p.physicalY()).endObject();
    if (p.valid()) w.key("logical").beginObject().field("x", p.logicalX()).field("y", p.logicalY()).endObject();
    else w.key("logical").null();      // unknown: never a made-up number
    w.field("at_origin", app_.atOrigin());
    w.key("travel").beginObject().field("min_x", m.travelMinX).field("max_x", m.travelMaxX).field("min_y", m.travelMinY).field("max_y", m.travelMaxY).endObject();
    w.endObject();
}

// The shape being drawn around the stylus, or the last one (SOT-UI-005,
// ADR-000223), and the largest size of each shape that fits around the
// stylus now.
std::string Api::shapeText() {
    const ShapeStatus s = app_.shapeStatus();
    std::string text;
    text.reserve(420);
    JsonWriter w(text);
    w.beginObject();
    w.field("active", s.active).field("result", s.result);
    if (s.result[0]) {
        w.field("shape", shapeName(s.kind)).field("size_mm", s.sizeMm).field("size_units", s.sizeUnits);
        w.field("movements", s.total).field("done", s.done).field("percent", s.percent);
        w.field("radius_line_units", s.radiusLineUnits).field("length_units", s.lengthUnits).field("estimated_seconds", s.estimatedSeconds);
    } else {
        w.key("shape").null();
    }
    w.field("mm_per_unit", app_.settings().machine.mmPerUnit);
    if (app_.position().valid()) {
        w.key("largest_mm").beginObject();
        for (int k = 0; k < kShapeKinds; k++) w.field(shapeName(static_cast<ShapeKind>(k)), app_.largestShapeMm(static_cast<ShapeKind>(k)));
        w.endObject();
    } else {
        w.key("largest_mm").null();   // no valid position: nothing can be placed
    }
    w.endObject();
    return text;
}

ApiResponse Api::manual(const ApiRequest& req, const std::vector<std::string>& seg) {
    if (seg[0] == "position") return (seg.size() == 1 && req.method == "GET") ? okJson(positionJson()) : notFound();
    if (seg.size() != 2) return notFound();
    if (seg[1] == "shape" && req.method == "GET") return okText(shapeText());
    const std::string c = controller(req);
    Json body;
    ApiResponse err;
    if (!parseBody(req, body, err)) return err;
    Status st;
    if (seg[1] == "jog" && req.method == "POST") {
        if (!body.get("dx").isNumber() || !body.get("dy").isNumber()) return error(ErrorCode::InvalidArgument, "'dx' and 'dy' (drawing units) are required");
        if (body.has("speed") && !body.get("speed").isNumber()) return error(ErrorCode::InvalidArgument, "'speed' must be a number");
        st = app_.jog(body.get("dx").asDouble(), body.get("dy").asDouble(), static_cast<int>(body.get("speed").asInt(50)), c);
    } else if (seg[1] == "origin" && req.method == "POST") {
        st = app_.setOrigin(c);
    } else if (seg[1] == "origin" && req.method == "DELETE") {
        st = app_.clearOrigin(c);
    } else if (seg[1] == "goto-origin" && req.method == "POST") {
        st = app_.goToOrigin(c);
    } else if (seg[1] == "shape" && req.method == "POST") {
        ShapeKind kind;
        if (!body.get("shape").isString() || !shapeFromName(body.get("shape").asString(), kind))
            return error(ErrorCode::InvalidArgument, "'shape' must be one of circle, square, triangle, star, heart");
        if (!body.get("size_mm").isNumber()) return error(ErrorCode::InvalidArgument, "'size_mm' (the shape's width in millimetres) is required");
        st = app_.drawShape(kind, body.get("size_mm").asDouble(), c);
        if (st.ok()) return okText(shapeText());
    } else {
        return notFound();
    }
    return st.ok() ? okJson(positionJson()) : error(st);
}

// ---- settings, profiles, system -----------------------------------------------------------

ApiResponse Api::settings(const ApiRequest& req) {
    if (req.method == "GET") {
        Json j = app_.settings().toJson();
        Json machines = Json::array();
        for (const auto& m : builtinMachineProfiles()) machines.push(Json::object().set("name", m.name).set("driver", m.driver));
        j.set("machine_profiles", machines);
        return okJson(j);
    }
    if (req.method != "PUT") return badMethod();
    Json body;
    ApiResponse err;
    if (!parseBody(req, body, err)) return err;
    Settings s = app_.settings();   // partial updates: missing keys keep their values
    Status st = Settings::fromJson(body, s);
    if (st.ok()) st = app_.updateSettings(s);
    return st.ok() ? okJson(app_.settings().toJson()) : error(st);
}

ApiResponse Api::profiles(const ApiRequest& req, const std::vector<std::string>& seg) {
    if (seg[0] == "conversion") {
        if (seg.size() != 2 || seg[1] != "params" || req.method != "GET") return notFound();
        // Written as text: this is the largest document of the API.
        ApiResponse r;
        std::string& o = r.body;
        o.reserve(5200);
        o += "{\"params\":[";
        const ParamInfo* table = paramTable();
        for (int i = 0; i < static_cast<int>(Param::Count); i++) {
            const ParamInfo& p = table[i];
            if (i) o += ',';
            o += "{\"key\":";
            jsonAppendString(o, p.key);
            o += ",\"label\":";
            jsonAppendString(o, p.label);
            o += ",\"min\":" + std::to_string(p.min) + ",\"max\":" + std::to_string(p.max) + ",\"default\":" + std::to_string(p.def);
            o += ",\"group\":";
            jsonAppendString(o, p.group);
            o += ",\"unit\":";
            jsonAppendString(o, p.unit);
            if (p.choices) {
                o += ",\"choices\":[";
                std::string all = p.choices;
                size_t pos = 0;
                bool first = true;
                while (pos <= all.size()) {
                    size_t bar = all.find('|', pos);
                    if (bar == std::string::npos) bar = all.size();
                    if (!first) o += ',';
                    first = false;
                    jsonAppendString(o, all.substr(pos, bar - pos));
                    pos = bar + 1;
                }
                o += ']';
            }
            o += '}';
        }
        o += "],\"algorithms\":[";
        for (int a = 0; a < static_cast<int>(Algorithm::Count); a++) {
            if (a) o += ',';
            o += "{\"key\":";
            jsonAppendString(o, algorithmKey(static_cast<Algorithm>(a)));
            o += ",\"label\":";
            jsonAppendString(o, algorithmLabel(static_cast<Algorithm>(a)));
            o += '}';
        }
        o += "],\"styles\":[";
        for (int st = 0; st < static_cast<int>(Style::Count); st++) {
            if (st) o += ',';
            o += "{\"key\":";
            jsonAppendString(o, styleKey(static_cast<Style>(st)));
            o += ",\"label\":";
            jsonAppendString(o, styleLabel(static_cast<Style>(st)));
            o += '}';
        }
        o += "],\"compatible\":{";
        for (int a = 0; a < static_cast<int>(Algorithm::Count); a++) {
            if (a) o += ',';
            jsonAppendString(o, algorithmKey(static_cast<Algorithm>(a)));
            o += ":[";
            bool first = true;
            for (int st = 0; st < static_cast<int>(Style::Count); st++) {
                if (!isCompatible(static_cast<Algorithm>(a), static_cast<Style>(st))) continue;
                if (!first) o += ',';
                first = false;
                jsonAppendString(o, styleKey(static_cast<Style>(st)));
            }
            o += ']';
        }
        o += "}}";
        return r;
    }
    SettingsStore& store = app_.settingsStore();
    if (seg.size() == 1) {
        if (req.method == "GET") {
            ApiResponse r;
            r.body.reserve(9 * 1024);
            r.body += "{\"profiles\":[";
            bool first = true;
            for (const auto& p : builtinProfiles()) {
                if (!first) r.body += ',';
                first = false;
                p.appendJson(r.body);
            }
            for (const auto& p : store.userProfiles()) {
                r.body += ',';
                p.appendJson(r.body);
            }
            r.body += "]}";
            return r;
        }
        if (req.method == "POST") {
            Json body;
            ApiResponse err;
            if (!parseBody(req, body, err)) return err;
            ConversionSettings p;
            Status st = ConversionSettings::fromJson(body, p);
            if (st.ok()) st = store.saveProfile(p);
            if (st.ok()) app_.touchRevision();
            return st.ok() ? okJson(p.toJson(), 201) : error(st);
        }
        return badMethod();
    }
    return notFound();
}

ApiResponse Api::system(const ApiRequest& req, const std::vector<std::string>& seg) {
    if (seg.size() != 2 || req.method != "POST") return notFound();
    Json body;
    ApiResponse err;
    if (!parseBody(req, body, err)) return err;
    if (seg[1] == "clear-fault") {
        Status st = app_.clearMotionFault();
        return st.ok() ? okEmpty() : error(st);
    }
    if (seg[1] == "clear-temp") {
        return okJson(Json::object().set("removed", app_.library().clearTemp()));
    }
    if (seg[1] == "delete-profile") {
        if (!body.get("name").isString()) return error(ErrorCode::InvalidArgument, "'name' is required");
        Status st = app_.settingsStore().deleteProfile(body.get("name").asString());
        if (st.ok()) app_.touchRevision();
        return st.ok() ? okEmpty() : error(st);
    }
    // Destructive operations need the control session and an explicit confirmation word.
    if (seg[1] == "restart" || seg[1] == "factory-reset") {
        Status ctl = app_.checkControl(controller(req));
        if (!ctl.ok()) return error(ctl);
    }
    if (seg[1] == "restart") {
        if (body.get("confirm").asString("") != "RESTART") return error(ErrorCode::InvalidArgument, "Confirmation required: {\"confirm\":\"RESTART\"}");
        if (app_.drawingActive()) return error(ErrorCode::InvalidState, "A drawing is in progress; stop it first");
        app_.requestRestart();
        return okEmpty();
    }
    if (seg[1] == "factory-reset") {
        if (body.get("confirm").asString("") != "RESET") return error(ErrorCode::InvalidArgument, "Confirmation required: {\"confirm\":\"RESET\"}");
        Status st = app_.factoryReset();
        return st.ok() ? okEmpty() : error(st);
    }
    return notFound();
}

// ---- status and diagnostics -----------------------------------------------------------------

std::string Api::statusText(const std::string* controller) {
    std::string out;
    out.reserve(1600);
    JsonWriter w(out);
    w.beginObject();
    w.field("revision", app_.revision());
    w.key("device").beginObject().field("name", "Sketch-O-Tron").field("version", app_.version()).field("hardware", app_.hardwareProfile()).endObject();
    w.key("job");
    writeJob(w);
    w.key("position");
    writePosition(w);
    MotionEngine& me = app_.motion();
    const MachineProfile& m = app_.settings().machine;
    w.key("motion").beginObject();
    w.field("state", motionStateName(me.state())).field("driver", me.driver() ? me.driver()->name() : "none");
    w.field("simulated", m.simulated()).field("available", me.state() != MotionState::Uninitialized && me.state() != MotionState::Fault);
    w.field("fault", me.faultMessage()).field("calibrated", m.calibrated);
    w.endObject();
    w.key("machine").beginObject().field("name", m.name).field("draw_width", m.drawWidth).field("draw_height", m.drawHeight).endObject();
    const Workspace& ws = app_.workspace();
    w.key("workspace").beginObject();
    w.field("artwork_id", ws.artworkId).field("has_conversion", ws.hasConversion).field("has_path", ws.hasPath).field("revision", ws.revision);
    w.field("processing", app_.processing()).field("percent", app_.processingPercent());
    w.endObject();
    NetworkLinkStatus n = app_.networkStatus();
    w.key("network").beginObject().field("supported", n.supported).field("active", n.active).field("ssid", n.ssid).field("address", n.address).field("clients", n.clients).field("secured", false)
        .field("page", n.active && n.pageReady).endObject();   // the browser page answers at `address` (SOT-NET-006)
    StorageUsage u = app_.library().usage();
    w.key("storage").beginObject().field("total", static_cast<unsigned long long>(u.total)).field("used", static_cast<unsigned long long>(u.used))
        .field("free", static_cast<unsigned long long>(u.free)).field("artworks", static_cast<unsigned long long>(u.artworkCount))
        .field("jobs", static_cast<unsigned long long>(u.jobCount)).field("medium", app_.platform().contentOnCard() ? "card" : "internal").endObject();
    const std::string& owner = app_.controlOwner();
    w.key("control").beginObject().field("owner", owner.empty() ? "none" : (owner == kTouchController ? "touch" : "browser"));
    if (controller) w.field("yours", !controller->empty() && owner == *controller);
    w.endObject();
    PowerStatus pw = app_.powerStatus();
    w.key("power").beginObject().field("available", pw.available);
    if (pw.available) {
        w.field("battery_present", pw.batteryPresent).field("charging", pw.charging).field("external_power", pw.externalPower).field("low_battery", pw.lowBattery);
        if (pw.batteryPercent >= 0) w.field("battery_percent", pw.batteryPercent);
    }
    w.endObject();
    const Notice& nt = app_.notice();
    w.key("notice").beginObject().field("seq", nt.seq).field("level", logLevelName(nt.level)).field("text", nt.text).endObject();
    w.endObject();
    return out;
}

Json Api::statusJson() {
    Json j;
    Json::parse(statusText(), j);
    return j;
}

// The diagnostics are written as text and never held as a tree. As a tree
// they took about 45 KB of the device's heap in small blocks before the
// first character of the answer was made, and the answer then had to grow
// by doubling in what was left: once the failed-allocation log was full the
// console's `api GET /diagnostics` was refused every time, with the access
// point off and 81 KB free (REQ-CHAT-20261206-014, the board's run of
// 2026-12-07). Now the answer is one string, its room counted first and
// asked for once; and where the heap has no block for all of it, the oldest
// log entries are left out (`log_left_out`) rather than the whole answer:
// what the device reports about its memory is needed most when memory is
// short.
std::string Api::diagnosticsText() {
    const RuntimeDiagnostics rt = app_.platform().system ? app_.platform().system->runtime() : RuntimeDiagnostics();
    const std::vector<LogEntry> log = app_.log().recent(40);
    const NetworkLinkStatus n = app_.networkStatus();
    const StorageUsage u = app_.library().usage();
    const std::string version = app_.version(), profile = app_.hardwareProfile();
    MotionEngine& me = app_.motion();
    const MotionEngine::QueueStats qs = me.queueStats();
    const std::string fault = me.faultMessage();

    // The names and the punctuation of everything outside "runtime" and
    // "log", with numbers at their longest: 1,280 bytes hold them.
    size_t room = 1280 + jsonRoom(version) + jsonRoom(profile) + jsonRoom(n.ssid) + jsonRoom(n.address) + jsonRoom(app_.currentJob().id) +
                  jsonRoom(app_.position().invalidReason()) + jsonRoom(fault) + jsonRoom(app_.settingsStore().loadProblem()) + runtimeRoom(rt);
    for (const auto& p : app_.library().problems()) room += jsonRoom(p) + 1;
    auto entryRoom = [](const LogEntry& e) { return 74 + jsonRoom(e.tag) + jsonRoom(e.message); };   // 47 of names, two numbers, the level
    for (const LogEntry& e : log) room += entryRoom(e);
    // Asked last: what is free now, with the copies above made.
    const MemoryInfo mem = app_.memoryInfo();
    size_t leftOut = 0;
    if (mem.available) {
        const size_t block = mem.largestBlock > kDiagnosticsSlack ? mem.largestBlock - kDiagnosticsSlack : 0;
        while (leftOut < log.size() && room > block) room -= entryRoom(log[leftOut++]);
    }

    std::string out;
    out.reserve(room);
    JsonWriter w(out);
    w.beginObject();
    w.field("firmware_version", version).field("hardware_profile", profile);
    w.field("uptime_ms", static_cast<unsigned long long>(app_.nowMs()));
    w.key("memory").beginObject().field("available", mem.available);
    if (mem.available) w.field("free_heap", mem.freeHeap).field("min_free_heap", mem.minFreeHeap).field("largest_block", mem.largestBlock);
    w.endObject();
    w.key("storage").beginObject();
    w.field("total", static_cast<unsigned long long>(u.total)).field("used", static_cast<unsigned long long>(u.used));
    w.field("free", static_cast<unsigned long long>(u.free)).field("artworks", static_cast<unsigned long long>(u.artworkCount));
    w.field("jobs", static_cast<unsigned long long>(u.jobCount)).field("kind", app_.platform().contentFs()->kind());
    w.field("medium", app_.platform().contentOnCard() ? "card" : "internal").field("internal_kind", app_.platform().fs->kind());
    w.endObject();
    w.key("wifi").beginObject().field("supported", n.supported).field("active", n.active).field("ssid", n.ssid).field("address", n.address);
    w.field("clients", n.clients).field("page", n.active && n.pageReady).endObject();
    w.field("active_job", app_.currentJob().id).field("job_state", jobStateName(app_.jobState()));
    w.field("position_valid", app_.position().valid()).field("position_reason", app_.position().invalidReason());
    w.field("position_source", originSourceName(app_.position().originSource())).field("position_saved", savedMotionName(app_.savedPosition().state));
    w.field("position_writes", app_.positionWrites());
    w.key("motion").beginObject();
    w.field("state", motionStateName(me.state())).field("driver", me.driver() ? me.driver()->name() : "none");
    w.field("driver_state", me.driver() ? driverStateName(me.driver()->state()) : "not_present");
    w.field("steps_executed", static_cast<unsigned long long>(me.stepsExecuted())).field("queue_depth", static_cast<unsigned long long>(me.queueDepth()));
    w.field("queue_capacity", static_cast<unsigned long long>(MotionEngine::kQueueCapacity));
    w.key("queue_low_water");
    if (qs.lastRunLowWater >= 0)
        w.value(qs.lastRunLowWater);
    else
        w.null();
    w.field("queue_runs", qs.runs).field("queue_near_underruns", qs.nearUnderruns).field("fault", fault);
    w.endObject();
    w.key("runtime");
    runtimeText(w, rt);
    w.field("error_count", app_.log().errorCount()).field("warning_count", app_.log().warningCount());
    w.field("settings_problem", app_.settingsStore().loadProblem());
    w.key("storage_problems").beginArray();
    for (const auto& p : app_.library().problems()) w.value(p);
    w.endArray();
    w.field("log_left_out", static_cast<unsigned long long>(leftOut));
    w.key("log").beginArray();
    for (size_t i = leftOut; i < log.size(); i++) {
        const LogEntry& e = log[i];
        w.beginObject().field("seq", e.seq).field("time_ms", static_cast<unsigned long long>(e.timeMs)).field("level", logLevelName(e.level));
        w.field("tag", e.tag).field("message", e.message).endObject();
    }
    w.endArray();
    w.endObject();
    return out;
}

Json Api::diagnosticsJson() {
    Json j;
    Json::parse(diagnosticsText(), j);
    return j;
}

// The most the run-time figures take as text (runtimeText), for the room
// asked before they are written.
size_t Api::runtimeRoom(const RuntimeDiagnostics& d) {
    if (!d.available) return 32;
    // Names and punctuation counted, numbers at ten digits each.
    size_t room = 480 + d.failed.size() * 129 + d.tasks.size() * 64 + d.stages.size() * 72;
    for (const FailedAllocation& f : d.failed) {
        room += jsonRoom(f.task);
        for (uint32_t pc : f.callers) room += pc ? 13 : 0;   // "0x........",
    }
    for (const TaskStackInfo& t : d.tasks) room += jsonRoom(t.name);
    for (const StageHeapInfo& s : d.stages) room += s.stage ? strlen(s.stage) + 2 : 2;
    return room;
}

void Api::runtimeText(JsonWriter& w, const RuntimeDiagnostics& d) {
    w.beginObject();
    w.field("available", d.available);
    if (!d.available) {
        w.endObject();
        return;
    }
    w.key("internal").beginObject().field("free_heap", d.internal.freeHeap).field("min_free_heap", d.internal.minFreeHeap);
    w.field("largest_block", d.internal.largestBlock).endObject();
    w.field("failed_allocations", d.allocFailures).field("last_failed_size", d.lastFailedSize);
    static const char* const kSizes[RuntimeDiagnostics::kFailedSizes] = {"under_256", "under_1k", "under_4k", "under_16k", "16k_and_more"};
    w.key("failed_allocations_by_size").beginObject();
    for (int i = 0; i < RuntimeDiagnostics::kFailedSizes; i++) w.field(kSizes[i], d.failedBySize[i]);
    w.endObject();
    w.key("failed_allocation_log").beginArray();
    for (const FailedAllocation& f : d.failed) {
        w.beginObject().field("seq", f.seq).field("time_ms", f.timeMs).field("size", f.size).field("free_heap", f.freeHeap);
        w.key("largest_block");
        if (f.largestBlock)
            w.value(f.largestBlock);
        else
            w.null();
        w.field("task", f.task);
        w.key("callers").beginArray();
        for (uint32_t pc : f.callers) {
            if (!pc) break;
            char hex[12];
            snprintf(hex, sizeof hex, "0x%08x", static_cast<unsigned>(pc));
            w.value(hex);
        }
        w.endArray().endObject();
    }
    w.endArray();
    w.key("tasks").beginArray();
    for (const TaskStackInfo& t : d.tasks) {
        w.beginObject().field("name", t.name).field("priority", t.priority);
        w.key("core");
        if (t.core >= 0)
            w.value(t.core);
        else
            w.null();
        w.field("stack_free_min", t.stackFreeMin).endObject();
    }
    w.endArray();
    w.key("process_task").beginObject().field("runs", d.processRuns);
    w.key("stack_free_min");
    if (d.processRuns)
        w.value(d.processStackFreeMin);
    else
        w.null();
    w.endObject();
    w.key("conversion_stages").beginArray();
    for (const StageHeapInfo& s : d.stages)
        w.beginObject().field("stage", s.stage ? s.stage : "").field("min_free_heap", s.minFreeHeap).field("largest_block_at_end", s.largestBlockAtEnd).endObject();
    w.endArray();
    w.endObject();
}

Json Api::runtimeJson(const RuntimeDiagnostics& d) {
    std::string text;
    text.reserve(runtimeRoom(d));
    JsonWriter w(text);
    runtimeText(w, d);
    Json j;
    Json::parse(text, j);
    return j;
}

void ApiResponse::materialize() {
    if (!stream) return;
    body.clear();
    uint8_t buf[1024];
    for (size_t n; (n = stream->read(buf, sizeof(buf))) > 0;) body.append(reinterpret_cast<const char*>(buf), n);
    stream.reset();
}

}  // namespace sot

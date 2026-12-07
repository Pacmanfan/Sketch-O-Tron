// Sketch-O-Tron — local browser API (section 15.1, docs/API.md).
//
// A transport-independent request router: the ESP32 web server and the
// simulator's HTTP server both hand complete requests to Api::handle() and
// send back what it returns. Every request is validated here and turned into
// Application calls — the browser has no other way to reach storage, the job
// manager or motion, and never touches a motor or a file path directly.
#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "application/app.h"
#include "common/json.h"

namespace sot {

constexpr const char* kApiPrefix = "/api/v1";
constexpr size_t kMaxJsonBody = 16 * 1024;

struct ApiRequest {
    std::string method;        // GET, POST, PUT, PATCH, DELETE
    std::string path;          // without the query string
    std::vector<std::pair<std::string, std::string>> query;   // decoded
    std::string body;          // the body, when the request holds it (the simulator's server, tests)
    std::string session;       // X-SOT-Session header: the browser's control session id

    // A transport that already holds the body in one block hands over a view
    // of it instead of a copy, so an upload is in memory once (the firmware's
    // upload buffer, REQ-CHAT-20261205-018). The block must stay valid until
    // Api::handle() returns; `body` is then left empty. Api reads the body
    // only through bodyData()/bodySize(), which give whichever is set.
    void setBodyView(const uint8_t* data, size_t len) {
        view_ = data;
        viewLen_ = data ? len : 0;
    }
    const uint8_t* bodyData() const { return view_ ? view_ : reinterpret_cast<const uint8_t*>(body.data()); }
    size_t bodySize() const { return view_ ? viewLen_ : body.size(); }
    bool hasBodyView() const { return view_ != nullptr; }

    std::string queryValue(const std::string& key, const std::string& def = "") const;

private:
    const uint8_t* view_ = nullptr;
    size_t viewLen_ = 0;
};

struct ApiResponse {
    int status = 200;
    std::string contentType = "application/json";
    std::string body;
    // A large binary body (a job file, a drawing path) is handed over as a
    // stream instead: the transport sends stream->size() bytes read from it
    // in order and `body` is empty. The stream is self-contained; it may be
    // read after the request has been handled.
    std::shared_ptr<IReadStream> stream;
    // Reads the stream into `body` (transports and tests that want it whole).
    void materialize();
};

class Api {
public:
    explicit Api(Application& app) : app_(app) {}

    ApiResponse handle(const ApiRequest& req);

    // Largest request body the transport should accept for a path (uploads
    // are larger than JSON requests). Anything longer is answered with 413.
    size_t maxBodyFor(const std::string& method, const std::string& path) const;

    // The status document, also pushed over the WebSocket when it changes.
    // statusText() writes it as text without a tree (it is made four times a
    // second while a browser is connected; REQ-CHAT-20261205-018), with
    // control.yours when `controller` is given (GET /status); statusJson()
    // is the same document parsed.
    std::string statusText(const std::string* controller = nullptr);
    Json statusJson();
    // GET /workspace's body, written as text without a tree: it is polled
    // while a conversion runs (REQ-CHAT-20261205-017).
    std::string workspaceText();
    // GET /diagnostics' body, written as text without a tree, its room
    // asked once; where the heap has no block for all of it the oldest log
    // entries are left out and counted in `log_left_out`
    // (REQ-CHAT-20261206-014). diagnosticsJson() is the same document parsed.
    std::string diagnosticsText();
    Json diagnosticsJson();
    // The platform's run-time figures as the diagnostics report them under
    // "runtime" (REQ-CHAT-20261205-018 step 2.1): written by runtimeText(),
    // runtimeJson() is that text parsed, runtimeRoom() the most it takes.
    static void runtimeText(JsonWriter& w, const RuntimeDiagnostics& d);
    static size_t runtimeRoom(const RuntimeDiagnostics& d);
    static Json runtimeJson(const RuntimeDiagnostics& d);
    // The user manual (docs/manual), served when its folder has been copied to
    // "/manual/" on the content storage (the memory card's root, or the
    // internal store). True when `urlPath` is "/manual" or below it; `out` is
    // then the file (streamed) or a 404 page. Only GET; names of
    // [A-Za-z0-9._-] in at most three folders, no dot-dot.
    bool userManual(const std::string& urlPath, ApiResponse& out);
    // Is the manual there (its index.html)?
    bool userManualPresent();

    static int httpStatusFor(ErrorCode code);
    static ApiResponse error(const Status& st);
    static ApiResponse error(ErrorCode code, const std::string& message);

private:
    ApiResponse route(const ApiRequest& req, const std::vector<std::string>& seg);
    ApiResponse artworks(const ApiRequest& req, const std::vector<std::string>& seg);
    ApiResponse workspace(const ApiRequest& req, const std::vector<std::string>& seg);
    ApiResponse jobs(const ApiRequest& req, const std::vector<std::string>& seg);
    ApiResponse currentJob(const ApiRequest& req, const std::vector<std::string>& seg);
    ApiResponse manual(const ApiRequest& req, const std::vector<std::string>& seg);
    ApiResponse settings(const ApiRequest& req);
    ApiResponse profiles(const ApiRequest& req, const std::vector<std::string>& seg);
    ApiResponse system(const ApiRequest& req, const std::vector<std::string>& seg);
    Json jobJson();
    Json positionJson();
    void writeJob(JsonWriter& w);        // jobJson() as text
    void writePosition(JsonWriter& w);   // positionJson() as text
    std::string shapeText();             // the shape document (GET /manual/shape)
    std::string controller(const ApiRequest& req) const;

    Application& app_;
};

// Decodes "%41" and "+" in a URL component. Returns false on malformed input.
bool urlDecode(const std::string& in, std::string& out);
// Splits "a=1&b=2" into decoded pairs. Returns false on malformed input.
bool parseQuery(const std::string& query, std::vector<std::pair<std::string, std::string>>& out);

}  // namespace sot

// Sketch-O-Tron firmware — HTTP + WebSocket transport for the browser API.
// A thin adapter: complete requests are handed to the portable Api router
// under the application lock; nothing here touches motion or storage.
#include "web_server.h"

#include <ESPAsyncWebServer.h>

#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>

#include "web_assets.h"

namespace sot {

namespace {
AsyncWebServer server(80);
AsyncWebSocket socket("/ws");
Api* g_api = nullptr;
std::mutex* g_lock = nullptr;
std::string g_lastStatus;
uint32_t g_lastPushMs = 0;
bool g_started = false;
bool g_resend = false;   // a client was still busy with an earlier status: send the current one again
// At most this many browser connections keep a status socket; the oldest
// beyond it are closed. Each costs a TCP connection and its send buffers.
constexpr uint16_t kMaxSocketClients = 2;

const char* methodName(WebRequestMethodComposite m) {
    if (m == HTTP_GET) return "GET";
    if (m == HTTP_POST) return "POST";
    if (m == HTTP_PUT) return "PUT";
    if (m == HTTP_PATCH) return "PATCH";
    if (m == HTTP_DELETE) return "DELETE";
    return "OTHER";
}

// Per-request upload buffer, the only copy of the body: the API reads it in
// place (ApiRequest::setBodyView). _tempObject is released with free() by the
// server when the request ends (also when the client goes away mid-upload),
// so this is a plain malloc'ed block.
struct Body {
    size_t length;
    bool rejected;
    uint8_t data[1];
};

void onBody(AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {
    if (index == 0) {
        const size_t limit = g_api->maxBodyFor(methodName(request->method()), request->url().c_str());
        Body* b = static_cast<Body*>(malloc(sizeof(Body) + (total <= limit ? total : 0)));
        if (!b) return;   // answered with 507 by the handler
        b->length = total;
        b->rejected = total > limit;
        request->_tempObject = b;
    }
    Body* b = static_cast<Body*>(request->_tempObject);
    if (!b || b->rejected || index + len > b->length) return;
    memcpy(b->data + index, data, len);
}

void sendApi(AsyncWebServerRequest* request, ApiResponse& r) {
    if (r.stream) {
        // A large body (job file, drawing path) is read from storage while it
        // is sent; it is never in memory as a whole.
        std::shared_ptr<IReadStream> in = r.stream;
        const size_t total = static_cast<size_t>(in->size());
        AsyncWebServerResponse* out = request->beginResponse(r.contentType.c_str(), total, [in, total](uint8_t* buffer, size_t maxLen, size_t index) -> size_t {
            if (index >= total) return 0;
            size_t want = total - index;
            if (want > maxLen) want = maxLen;
            size_t got = in->read(buffer, want);
            if (got == 0) {   // the source went away (a new conversion replaced it): keep the announced length
                memset(buffer, 0, want);
                got = want;
            }
            return got;
        });
        out->setCode(r.status);
        out->addHeader("Cache-Control", "no-store");
        out->addHeader("X-Content-Type-Options", "nosniff");
        request->send(out);
        return;
    }
    // The body is moved into a shared buffer and sent in chunks from there:
    // no second copy of a large response is ever made.
    std::shared_ptr<std::string> body = std::make_shared<std::string>(std::move(r.body));
    AsyncWebServerResponse* out = request->beginResponse(r.contentType.c_str(), body->size(), [body](uint8_t* buffer, size_t maxLen, size_t index) -> size_t {
        if (index >= body->size()) return 0;
        size_t n = body->size() - index;
        if (n > maxLen) n = maxLen;
        memcpy(buffer, body->data() + index, n);
        return n;
    });
    out->setCode(r.status);
    out->addHeader("Cache-Control", "no-store");
    out->addHeader("X-Content-Type-Options", "nosniff");
    request->send(out);
}

void sendError(AsyncWebServerRequest* request, ErrorCode code, const char* message) {
    ApiResponse r = Api::error(code, message);
    sendApi(request, r);
}

void onRequest(AsyncWebServerRequest* request) {
    const String url = request->url();
    if (url.startsWith(kApiPrefix)) {
        Body* b = static_cast<Body*>(request->_tempObject);
        if (request->contentLength() > 0 && !b) {
            // The server parses form-encoded and multipart bodies itself and never hands them over.
            const String type = request->contentType();
            if (type.startsWith("application/x-www-form-urlencoded") || type.startsWith("multipart/"))
                sendError(request, ErrorCode::Unsupported, "Send the body as application/json or application/octet-stream, not as a form");
            else
                sendError(request, ErrorCode::OutOfMemory, "Not enough memory to receive this request");
            return;
        }
        if (b && b->rejected) {
            sendError(request, ErrorCode::TooLarge, "The request body is too large");
            return;
        }
        ApiRequest req;
        req.method = methodName(request->method());
        req.path = url.c_str();
        for (size_t i = 0; i < request->params(); i++) {
            const AsyncWebParameter* p = request->getParam(i);
            if (!p->isPost() && !p->isFile()) req.query.emplace_back(p->name().c_str(), p->value().c_str());
        }
        // The API reads the upload buffer itself (a view, not a copy), so an
        // upload is in memory once while it is decoded and stored
        // (REQ-CHAT-20261205-018 step 2.4; it was copied into the request
        // before, twice its size for a moment).
        if (b) req.setBodyView(b->data, b->length);
        if (request->hasHeader("X-SOT-Session")) req.session = request->header("X-SOT-Session").c_str();
        ApiResponse r;
        {
            std::lock_guard<std::mutex> lock(*g_lock);
            r = g_api->handle(req);
        }
        if (b) {   // released before the response is sent, not when the connection closes
            req.setBodyView(nullptr, 0);
            free(request->_tempObject);
            request->_tempObject = nullptr;
        }
        sendApi(request, r);
        return;
    }
    if (request->method() != HTTP_GET) {
        request->send(405, "text/plain", "Method not allowed");
        return;
    }
    // The user manual, when its folder is on the memory card (Api::userManual).
    if (url == "/manual" || url.startsWith("/manual/")) {
        ApiResponse r;
        {
            std::lock_guard<std::mutex> lock(*g_lock);
            g_api->userManual(url.c_str(), r);
        }
        sendApi(request, r);
        return;
    }
    // Static files come only from the fixed table compiled into the firmware.
    const String path = url == "/" ? String("/index.html") : url;
    for (const WebAsset& a : kWebAssets) {
        if (path == a.path) {
            AsyncWebServerResponse* resp = request->beginResponse(200, a.mime, a.data, a.size);
            resp->addHeader("Content-Encoding", "gzip");
            resp->addHeader("Cache-Control", "no-cache");
            request->send(resp);
            return;
        }
    }
    request->send(404, "text/plain", "Not found");
}

void onSocket(AsyncWebSocket*, AsyncWebSocketClient* client, AwsEventType type, void*, uint8_t*, size_t) {
    if (type == WS_EVT_CONNECT) {
        // A (re)connecting browser gets the current status at once.
        std::string status;
        {
            std::lock_guard<std::mutex> lock(*g_lock);
            status = g_api->statusText();
        }
        client->text(status.c_str(), status.size());
    }
}
}  // namespace

void webServerBegin(Api& api, std::mutex& appLock) {
    g_api = &api;
    g_lock = &appLock;
    socket.onEvent(onSocket);
    server.addHandler(&socket);
    server.onNotFound(onRequest);
    server.onRequestBody(onBody);
}

void webServerSetActive(bool active) {
    if (active == g_started) return;
    if (active) {
        server.begin();
    } else {
        socket.closeAll();
        server.end();
    }
    g_started = active;
}

// Called from the main loop with the application lock held.
// The status goes, as one shared buffer, only to the clients that have sent
// everything queued before. A browser that stops reading (a phone with its
// screen off, or routing over mobile data) would otherwise collect up to
// WS_MAX_QUEUED_MESSAGES statuses of about 1.6 KB each, four times a
// second, until the heap ran out (REQ-CHAT-20261205-005: the free heap fell
// to 1.3 KB). It gets the latest status once it has caught up.
void webServerPushStatus(uint32_t nowMs) {
    if (!g_started || nowMs - g_lastPushMs < 250) return;
    g_lastPushMs = nowMs;
    socket.cleanupClients(kMaxSocketClients);
    if (socket.count() == 0) return;
    // Written as text, never as a tree: it is made four times a second.
    std::string status = g_api->statusText();
    if (status == g_lastStatus && !g_resend) return;
    g_lastStatus.swap(status);
    AsyncWebSocketSharedBuffer buf = std::make_shared<std::vector<uint8_t>>(g_lastStatus.begin(), g_lastStatus.end());
    bool skipped = false;
    for (AsyncWebSocketClient& c : socket.getClients()) {
        if (c.status() != WS_CONNECTED) continue;
        if (c.queueLen() == 0)
            c.text(buf);
        else
            skipped = true;
    }
    g_resend = skipped;
}

int webServerClients() { return g_started ? static_cast<int>(socket.count()) : 0; }

}  // namespace sot

// Sketch-O-Tron firmware — HTTP + WebSocket transport for the browser API.
// A thin adapter: complete requests are handed to the portable Api router,
// which runs on the main loop's task under the application lock; nothing here
// touches motion or storage.
//
// Where a request runs (REQ-CHAT-20261205-018). The web server's task
// (async_tcp) receives a request, hands it to the main loop and waits until
// the loop has answered it; then it sends the answer. The work of a request
// (an upload's decode, a settings save) is therefore done on the loop's stack,
// which is there anyway, and the web server's task, which is created with the
// first access point and never ends, needs only a small stack of its own
// (CONFIG_ASYNC_TCP_STACK_SIZE in platformio.ini). It waited for the
// application lock before, so nothing runs more or less in parallel than then.
//
// Whether the page answers (SOT-NET-006, REQ-CHAT-20261206-011, ADR-000228).
// The server listens while the access point is on and is closed with it, so
// port 80 is bound again with every access point. lwIP refuses that bind
// while any connection with local port 80 is left in any of its lists, and
// one is, for two minutes (2 x TCP_MSL), whenever the server was the first
// to close: a status socket's closing handshake ends that way, and a
// connection the client leaves open after its answer. Such a connection is
// in TIME-WAIT; the interface going away ends the open ones, not these.
// AsyncServer::begin() then returns with no listener and no error. The
// board showed it as: access point on, phone joined, address on the screen,
// connection refused. So the listen is never assumed here: ListenKeeper
// (core/network/listen_keeper.h) asks the port after every start and on
// every pass of the loop, has the TIME-WAIT connections of port 80 removed
// when a start is refused, starts again, and says so in the log.
#include "web_server.h"

#include <ESPAsyncWebServer.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <atomic>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <memory>
#include <vector>

extern "C" {
#include "lwip/priv/tcp_priv.h"   // lwIP's own lists of TCP connections: read and cleared under its lock only
#include "lwip/tcp.h"
#include "lwip/tcpip.h"
}

#include "network/listen_keeper.h"
#include "web_assets.h"

namespace sot {

namespace {
constexpr uint16_t kPort = 80;
AsyncWebServer server(kPort);
AsyncWebSocket socket("/ws");
Api* g_api = nullptr;
std::string g_lastStatus;
uint32_t g_lastPushMs = 0;
bool g_resend = false;   // a client was still busy with an earlier status: send the current one again
std::atomic<bool> g_greet{false};   // a socket has connected: it gets the current status with the next push

// One call from the web server's task to the main loop at a time: the web
// server's task is a single task and waits for each one.
using LoopFn = void (*)(void*);
std::atomic<LoopFn> g_callFn{nullptr};
void* g_callCtx = nullptr;
SemaphoreHandle_t g_callDone = nullptr;

// On the web server's task: runs fn(ctx) on the main loop and returns when it is done.
void onLoop(LoopFn fn, void* ctx) {
    g_callCtx = ctx;
    g_callFn.store(fn, std::memory_order_release);
    xSemaphoreTake(g_callDone, portMAX_DELAY);
}

struct ApiCall {
    const ApiRequest* req;
    ApiResponse* resp;
};
void runApi(void* p) {
    ApiCall* c = static_cast<ApiCall*>(p);
    *c->resp = g_api->handle(*c->req);
}

struct ManualCall {
    const char* url;
    ApiResponse* resp;
};
void runManual(void* p) {
    ManualCall* c = static_cast<ManualCall*>(p);
    g_api->userManual(c->url, *c->resp);
}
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

// The web server's task runs the library's code and the handlers below. A
// failed C++ allocation there is an exception; the library catches none,
// and one that reaches its task's loop ends the firmware. The handlers
// therefore catch everything: a request that cannot be handled for want of
// memory is answered if that is still possible and its connection closed
// if not (the page asks again), and it is counted.
// Nothing is made for this task beforehand any more: its exception record
// was made at the page's first request (the first attempt of
// REQ-CHAT-20261206-014) and lay in the middle of the heap afterwards (the
// 28-byte block at 3fff9778 in tmp/phonemem/phoneflow-fix1-stock-b.log).
// Without an exception on this task there is no such record, and rand() has
// no state per task (task_state.cpp).
std::atomic<uint32_t> g_cutShort{0};

void onBody(AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {
    if (index == 0) {
        size_t limit = 0;
        try {
            limit = g_api->maxBodyFor(methodName(request->method()), request->url().c_str());
        } catch (...) {
            g_cutShort.fetch_add(1);
            return;   // no buffer: answered with 507 by the handler
        }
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

// The response gets its headers and is handed to the request, which owns
// it from then on; one that cannot be completed is deleted.
void sendOut(AsyncWebServerRequest* request, AsyncWebServerResponse* out, int status) {
    try {
        out->setCode(status);
        out->addHeader("Cache-Control", "no-store");
        out->addHeader("X-Content-Type-Options", "nosniff");
    } catch (...) {
        delete out;
        throw;
    }
    request->send(out);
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
        sendOut(request, out, r.status);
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
    sendOut(request, out, r.status);
}

void sendError(AsyncWebServerRequest* request, ErrorCode code, const char* message) {
    ApiResponse r = Api::error(code, message);
    sendApi(request, r);
}

void handleRequest(AsyncWebServerRequest* request);

void onRequest(AsyncWebServerRequest* request) {
    try {
        handleRequest(request);
        return;
    } catch (...) {
        g_cutShort.fetch_add(1);
    }
    // No memory to answer, not even with an error: the connection is closed.
    try {
        request->abort();
    } catch (...) {
    }
}

void handleRequest(AsyncWebServerRequest* request) {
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
        r.status = 500;   // kept only if the call ends in an exception other than a lack of memory
        ApiCall call{&req, &r};
        onLoop(runApi, &call);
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
        r.status = 500;
        ManualCall call{url.c_str(), &r};
        onLoop(runManual, &call);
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

void onSocket(AsyncWebSocket*, AsyncWebSocketClient*, AwsEventType type, void*, uint8_t*, size_t) {
    // A (re)connecting browser gets the current status with the next push,
    // within a quarter of a second. It is written on the main loop: this
    // handler runs on the web server's task, which must not wait here.
    if (type == WS_EVT_CONNECT) g_greet.store(true);
}

// ---- the listening port (SOT-NET-006) ---------------------------------------------------------
// lwIP runs from the first start of the access point on (esp_netif_init in
// WifiApLink::start); its lock does not exist before.
bool g_stackUp = false;

struct CoreLock {   // lwIP's lock, as its raw API asks for outside its own task (as AsyncTCP takes it)
    const bool taken;
    CoreLock() : taken(!sys_thread_tcpip(LWIP_CORE_LOCK_QUERY_HOLDER)) {
        if (taken) LOCK_TCPIP_CORE();
    }
    ~CoreLock() {
        if (taken) UNLOCK_TCPIP_CORE();
    }
    CoreLock(const CoreLock&) = delete;
    CoreLock& operator=(const CoreLock&) = delete;
};

// TCP's connections in lwIP's four lists: those with our local port, and all.
// tcp_bind() refuses a port that any of them has (lwip/src/core/tcp.c).
struct PortUse {
    uint16_t listen = 0, open = 0, timeWait = 0, bound = 0;   // local port kPort
    uint16_t allOpen = 0, allTimeWait = 0;                    // any port
    uint32_t oldestWaitS = 0;   // the oldest of ours in TIME-WAIT: seconds on its timer (lwIP drops it at 2 x TCP_MSL = 120)
};

PortUse portUse() {
    PortUse u;
    if (!g_stackUp) return u;
    CoreLock lock;
    for (const tcp_pcb_listen* p = tcp_listen_pcbs.listen_pcbs; p; p = p->next) u.listen += p->local_port == kPort;
    for (const tcp_pcb* p = tcp_bound_pcbs; p; p = p->next) u.bound += p->local_port == kPort;
    for (const tcp_pcb* p = tcp_active_pcbs; p; p = p->next) {
        u.allOpen++;
        u.open += p->local_port == kPort;
    }
    for (const tcp_pcb* p = tcp_tw_pcbs; p; p = p->next) {
        u.allTimeWait++;
        if (p->local_port != kPort) continue;
        u.timeWait++;
        const uint32_t s = static_cast<uint32_t>(tcp_ticks - p->tmr) * TCP_SLOW_INTERVAL / 1000;
        if (s > u.oldestWaitS) u.oldestWaitS = s;
    }
    return u;
}

class PagePort : public IListenPort {
public:
    void open() override {
        g_stackUp = true;
        server.begin();   // says nothing when it fails: listening() is asked
    }
    void close() override {
        socket.closeAll();
        server.end();
        // The last status sent (about 1.6 KB) was made while the access point
        // was on and moved with every status that changed: kept, it would sit
        // wherever the heap had room among the radio's buffers, which come
        // back around it (REQ-CHAT-20261205-017).
        std::string().swap(g_lastStatus);
        g_resend = false;
    }
    bool listening() override { return server.state() == LISTEN; }
    // Called while nothing listens on the port, so every connection that
    // still has it is over for this server: the ones in TIME-WAIT (both
    // sides have closed; lwIP keeps them two minutes to answer a late
    // packet, and their peers were on an access point that has since been
    // switched off) and one that was bound and never came to listen (a
    // listen that failed leaves it; nothing else binds this port). Removed
    // from lwIP's lists and freed by lwIP itself: no packet is sent for
    // either, and neither has a callback. Open connections are not touched.
    int dropStale() override {
        if (!g_stackUp) return 0;
        int n = 0;
        CoreLock lock;
        for (tcp_pcb* p = tcp_tw_pcbs; p;) {
            tcp_pcb* next = p->next;
            if (p->local_port == kPort) {
                tcp_abort(p);
                n++;
            }
            p = next;
        }
        for (tcp_pcb* p = tcp_bound_pcbs; p;) {
            tcp_pcb* next = p->next;
            if (p->local_port == kPort && p->state == CLOSED) {
                tcp_abort(p);
                n++;
            }
            p = next;
        }
        return n;
    }
    void describe(char* text, size_t size) override {
        const PortUse u = portUse();
        snprintf(text, size, "port %u: listen %u, open %u, time-wait %u (%u s), bound %u; heap %u/%u", static_cast<unsigned>(kPort),
                 static_cast<unsigned>(u.listen), static_cast<unsigned>(u.open), static_cast<unsigned>(u.timeWait), static_cast<unsigned>(u.oldestWaitS),
                 static_cast<unsigned>(u.bound), static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_8BIT)),
                 static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)));
    }
};
PagePort g_port;
ListenKeeper g_keeper(g_port);

uint64_t uptimeMs() { return static_cast<uint64_t>(esp_timer_get_time() / 1000); }
}  // namespace

void webServerBegin(Api& api, Logger* log) {
    g_api = &api;
    g_keeper.setLogger(log);
    if (!g_callDone) g_callDone = xSemaphoreCreateBinary();
    socket.onEvent(onSocket);
    server.addHandler(&socket);
    server.onNotFound(onRequest);
    server.onRequestBody(onBody);
}

void webServerService() {
    LoopFn fn = g_callFn.load(std::memory_order_acquire);
    if (!fn) return;
    try {
        fn(g_callCtx);
    } catch (...) {
        // Api::handle answers a lack of memory itself; anything else leaves the
        // response at 500. The web server's task must be released in any case.
    }
    g_callFn.store(nullptr, std::memory_order_relaxed);
    xSemaphoreGive(g_callDone);
}

void webServerSetActive(bool active) {
    const uint64_t now = uptimeMs();
    g_keeper.want(active, now);   // going on: a start now; going off: closed
    g_keeper.poll(now);           // a start that failed is tried again, a listener that went away comes back
}

bool webServerListening() { return g_keeper.ready(); }

void webServerReport(Print& out) {
    const ListenKeeper::Counters& c = g_keeper.counters();
    const PortUse u = portUse();
    const uint64_t now = uptimeMs();
    out.printf("web: page wanted %d, listening %d (asked now: %d) | starts %u, tries %u, failed %u, starts after dropping closed connections %u (dropped %u), listener lost %u\n",
               g_keeper.wanted() ? 1 : 0, g_keeper.ready() ? 1 : 0, server.state() == LISTEN ? 1 : 0, static_cast<unsigned>(c.starts), static_cast<unsigned>(c.tries),
               static_cast<unsigned>(c.failedTries), static_cast<unsigned>(c.startsAfterDrop), static_cast<unsigned>(c.dropped), static_cast<unsigned>(c.lost));
    if (c.lastFailMs)
        out.printf("web: last failed try %u s ago, %u in this row%s\n", static_cast<unsigned>((now - c.lastFailMs) / 1000), static_cast<unsigned>(c.rowTries),
                   c.rowTries ? " (still trying)" : "");
    else
        out.printf("web: no failed try since start\n");
    if (g_stackUp)
        out.printf("web: port %u in the IP stack: listen %u, open %u, time-wait %u (oldest %u s), bound %u | all ports: open %u, time-wait %u\n", static_cast<unsigned>(kPort),
                   static_cast<unsigned>(u.listen), static_cast<unsigned>(u.open), static_cast<unsigned>(u.timeWait), static_cast<unsigned>(u.oldestWaitS),
                   static_cast<unsigned>(u.bound), static_cast<unsigned>(u.allOpen), static_cast<unsigned>(u.allTimeWait));
    else
        out.printf("web: the IP stack has not been started (the access point has not been on since start)\n");
    out.printf("web: status sockets %u connected of %u, a request waiting for the main loop: %s\n", static_cast<unsigned>(socket.count()),
               static_cast<unsigned>(socket.getClients().size()), g_callFn.load(std::memory_order_acquire) ? "yes" : "no");
}

// Called from the main loop with the application lock held.
// The status goes, as one shared buffer, only to the clients that have sent
// everything queued before. A browser that stops reading (a phone with its
// screen off, or routing over mobile data) would otherwise collect up to
// WS_MAX_QUEUED_MESSAGES statuses of about 1.6 KB each, four times a
// second, until the heap ran out (REQ-CHAT-20261205-005: the free heap fell
// to 1.3 KB). It gets the latest status once it has caught up.
//
// A status takes its text, a copy of it for the socket and the frames that
// carry it: about 5 KB for a moment. While less than kStatusHeapFloor is
// free it is not made at all: the page shows the last one a little longer,
// and what else needs the memory at that moment (a conversion, a request)
// keeps it. Should an allocation fail here all the same, the status is
// left for the next round; the exception never leaves this function.
constexpr size_t kStatusHeapFloor = 10 * 1024;

void webServerPushStatus(uint32_t nowMs) {
    if (!g_keeper.wanted() || nowMs - g_lastPushMs < 250) return;
    g_lastPushMs = nowMs;
    try {
        socket.cleanupClients(kMaxSocketClients);
        if (socket.count() == 0) return;
        if (heap_caps_get_free_size(MALLOC_CAP_8BIT) < kStatusHeapFloor) {   // what malloc and new can use
            g_resend = true;
            return;
        }
        // Written as text, never as a tree: it is made four times a second.
        std::string status = g_api->statusText();
        const bool greet = g_greet.exchange(false);
        if (status == g_lastStatus && !g_resend && !greet) return;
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
    } catch (...) {
        g_cutShort.fetch_add(1);
        g_resend = true;
    }
}

uint32_t webServerCutShort() { return g_cutShort.load(); }

int webServerClients() { return g_keeper.wanted() ? static_cast<int>(socket.count()) : 0; }

}  // namespace sot

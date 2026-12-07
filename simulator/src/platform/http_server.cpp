#include "platform/http_server.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>
#include <cstring>

#include "platform/posix_fs.h"

namespace sot {

namespace {
uint64_t hostMs() {
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
}

void setNonBlocking(int fd) { fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK); }

const char* reason(int status) {
    switch (status) {
        case 200: return "OK";
        case 201: return "Created";
        case 202: return "Accepted";
        case 400: return "Bad Request";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 409: return "Conflict";
        case 413: return "Payload Too Large";
        case 415: return "Unsupported Media Type";
        case 422: return "Unprocessable Entity";
        case 431: return "Request Header Fields Too Large";
        case 503: return "Service Unavailable";
        case 507: return "Insufficient Storage";
        default: return "Error";
    }
}

const char* mimeOf(const std::string& name) {
    auto ends = [&](const char* s) { size_t n = strlen(s); return name.size() >= n && name.compare(name.size() - n, n, s) == 0; };
    if (ends(".html")) return "text/html; charset=utf-8";
    if (ends(".css")) return "text/css; charset=utf-8";
    if (ends(".js")) return "application/javascript; charset=utf-8";
    if (ends(".svg")) return "image/svg+xml";
    if (ends(".png")) return "image/png";
    if (ends(".ico")) return "image/x-icon";
    return "application/octet-stream";
}

std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
    return s;
}

// Value of a header (case-insensitive name) in a raw header block.
std::string headerValue(const std::string& headers, const char* name) {
    std::string lh = lower(headers), key = std::string("\r\n") + lower(name) + ":";
    size_t p = lh.find(key);
    if (p == std::string::npos) return "";
    p += key.size();
    size_t e = headers.find("\r\n", p);
    std::string v = headers.substr(p, e == std::string::npos ? std::string::npos : e - p);
    while (!v.empty() && (v.front() == ' ' || v.front() == '\t')) v.erase(v.begin());
    while (!v.empty() && (v.back() == ' ' || v.back() == '\t')) v.pop_back();
    return v;
}
}  // namespace

std::string sha1(const std::string& data) {
    uint32_t h[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
    std::string msg = data;
    uint64_t bits = static_cast<uint64_t>(data.size()) * 8;
    msg += static_cast<char>(0x80);
    while (msg.size() % 64 != 56) msg += '\0';
    for (int i = 7; i >= 0; i--) msg += static_cast<char>((bits >> (8 * i)) & 0xFF);
    auto rol = [](uint32_t v, int n) { return (v << n) | (v >> (32 - n)); };
    for (size_t off = 0; off < msg.size(); off += 64) {
        uint32_t w[80];
        for (int i = 0; i < 16; i++) {
            const uint8_t* p = reinterpret_cast<const uint8_t*>(msg.data()) + off + static_cast<size_t>(i) * 4;
            w[i] = (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) | (static_cast<uint32_t>(p[2]) << 8) | p[3];
        }
        for (int i = 16; i < 80; i++) w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; i++) {
            uint32_t f, k;
            if (i < 20) { f = (b & c) | (~b & d); k = 0x5A827999; }
            else if (i < 40) { f = b ^ c ^ d; k = 0x6ED9EBA1; }
            else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDC; }
            else { f = b ^ c ^ d; k = 0xCA62C1D6; }
            uint32_t t = rol(a, 5) + f + e + k + w[i];
            e = d; d = c; c = rol(b, 30); b = a; a = t;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
    }
    std::string out;
    for (uint32_t v : h)
        for (int i = 3; i >= 0; i--) out += static_cast<char>((v >> (8 * i)) & 0xFF);
    return out;
}

std::string base64Encode(const std::string& data) {
    static const char* tbl = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    size_t i = 0;
    const uint8_t* p = reinterpret_cast<const uint8_t*>(data.data());
    for (; i + 2 < data.size(); i += 3) {
        uint32_t v = (static_cast<uint32_t>(p[i]) << 16) | (static_cast<uint32_t>(p[i + 1]) << 8) | p[i + 2];
        out += tbl[(v >> 18) & 63]; out += tbl[(v >> 12) & 63]; out += tbl[(v >> 6) & 63]; out += tbl[v & 63];
    }
    if (i + 1 == data.size()) {
        uint32_t v = static_cast<uint32_t>(p[i]) << 16;
        out += tbl[(v >> 18) & 63]; out += tbl[(v >> 12) & 63]; out += "==";
    } else if (i + 2 == data.size()) {
        uint32_t v = (static_cast<uint32_t>(p[i]) << 16) | (static_cast<uint32_t>(p[i + 1]) << 8);
        out += tbl[(v >> 18) & 63]; out += tbl[(v >> 12) & 63]; out += tbl[(v >> 6) & 63]; out += '=';
    }
    return out;
}

std::string webSocketAccept(const std::string& key) { return base64Encode(sha1(key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11")); }

std::string webSocketTextFrame(const std::string& payload) {
    std::string f;
    f += static_cast<char>(0x81);
    if (payload.size() < 126) {
        f += static_cast<char>(payload.size());
    } else if (payload.size() < 65536) {
        f += static_cast<char>(126);
        f += static_cast<char>((payload.size() >> 8) & 0xFF);
        f += static_cast<char>(payload.size() & 0xFF);
    } else {
        f += static_cast<char>(127);
        for (int i = 7; i >= 0; i--) f += static_cast<char>((static_cast<uint64_t>(payload.size()) >> (8 * i)) & 0xFF);
    }
    return f + payload;
}

HttpServer::HttpServer(Api& api, const std::string& webRoot) : api_(api), webRoot_(webRoot) {}
HttpServer::~HttpServer() { close(); }

uint64_t HttpServer::now() const { return clock_ ? clock_->nowMs() : hostMs(); }

bool HttpServer::listen(int port) {
    stopListening();
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return false;
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(static_cast<uint16_t>(port));
    if (bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0 || ::listen(fd, 8) != 0) {
        ::close(fd);
        return false;
    }
    socklen_t len = sizeof(addr);
    getsockname(fd, reinterpret_cast<sockaddr*>(&addr), &len);
    port_ = ntohs(addr.sin_port);
    setNonBlocking(fd);
    listenFd_ = fd;
    return true;
}

void HttpServer::stopListening() {
    if (listenFd_ >= 0) ::close(listenFd_);
    listenFd_ = -1;
}

void HttpServer::close() {
    for (auto& c : conns_) ::close(c.fd);
    conns_.clear();
    stopListening();
}

void HttpServer::setEnabled(bool enabled) {
    if (enabled_ == enabled) return;
    enabled_ = enabled;
    if (!enabled) {   // the "radio" went away: every client is dropped
        for (auto& c : conns_) ::close(c.fd);
        conns_.clear();
    }
}

int HttpServer::webSocketClients() const {
    int n = 0;
    for (const auto& c : conns_) n += c.websocket;
    return n;
}

void HttpServer::accept() {
    for (;;) {
        int fd = ::accept(listenFd_, nullptr, nullptr);
        if (fd < 0) return;
        if (!enabled_ || conns_.size() >= 12) {
            ::close(fd);
            continue;
        }
        setNonBlocking(fd);
        int one = 1;
        setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
        Conn c;
        c.fd = fd;
        c.lastActivityMs = now();
        conns_.push_back(std::move(c));
    }
}

void HttpServer::respond(Conn& c, int status, const std::string& type, const std::string& body, const char* extraHeaders) {
    char head[320];
    snprintf(head, sizeof(head),
             "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nConnection: close\r\nCache-Control: no-store\r\n"
             "X-Content-Type-Options: nosniff\r\n%s\r\n",
             status, reason(status), type.c_str(), body.size(), extraHeaders);
    c.out += head;
    c.out += body;
    c.closeAfterWrite = true;
}

void HttpServer::serveFile(Conn& c, const std::string& path) {
    std::string name = path == "/" ? "index.html" : path.substr(1);
    // Only plain file names from the web root: no directories, no dot-dot.
    bool ok = !name.empty() && name.size() <= 64 && name[0] != '.';
    for (char ch : name)
        if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '.' || ch == '-' || ch == '_')) ok = false;
    if (name.find("..") != std::string::npos) ok = false;
    std::string data;
    if (!ok || !readHostFile(webRoot_ + "/" + name, data)) {
        respond(c, 404, "text/plain", "Not found");
        return;
    }
    respond(c, 200, mimeOf(name), data);
}

bool HttpServer::handleHttp(Conn& c) {
    size_t headEnd = c.in.find("\r\n\r\n");
    if (headEnd == std::string::npos) {
        if (c.in.size() > 8192) {
            respond(c, 431, "text/plain", "Headers too large");
            return true;
        }
        return true;   // wait for more
    }
    const std::string head = c.in.substr(0, headEnd + 2);
    size_t lineEnd = head.find("\r\n");
    std::string requestLine = head.substr(0, lineEnd);
    size_t sp1 = requestLine.find(' '), sp2 = requestLine.rfind(' ');
    if (sp1 == std::string::npos || sp2 == sp1) {
        respond(c, 400, "text/plain", "Bad request");
        return true;
    }
    ApiRequest req;
    req.method = requestLine.substr(0, sp1);
    std::string target = requestLine.substr(sp1 + 1, sp2 - sp1 - 1);
    size_t q = target.find('?');
    std::string rawPath = target.substr(0, q);
    if (!urlDecode(rawPath, req.path) || (q != std::string::npos && !parseQuery(target.substr(q + 1), req.query))) {
        respond(c, 400, "text/plain", "Bad request");
        return true;
    }
    const std::string headers = "\r\n" + head.substr(lineEnd + 2);
    size_t contentLength = 0;
    std::string cl = headerValue(headers, "Content-Length");
    if (!cl.empty()) {
        char* end = nullptr;
        unsigned long long v = strtoull(cl.c_str(), &end, 10);
        if (!end || *end != 0) {
            respond(c, 400, "text/plain", "Bad Content-Length");
            return true;
        }
        contentLength = v > (1ull << 40) ? static_cast<size_t>(1ull << 40) : static_cast<size_t>(v);
    }
    const bool isApi = req.path.compare(0, strlen(kApiPrefix), kApiPrefix) == 0;
    if (!isApi && req.path != "/ws" && req.method != "GET") {
        respond(c, 405, "text/plain", "Method not allowed");
        return true;
    }
    // Refuse oversized bodies before reading them.
    const size_t limit = isApi ? api_.maxBodyFor(req.method, req.path) : 0;
    if (contentLength > limit) {
        respond(c, 413, "application/json", Api::error(ErrorCode::TooLarge, "The request body is too large").body);
        return true;
    }
    if (c.in.size() < headEnd + 4 + contentLength) return true;   // wait for the body
    req.session = headerValue(headers, "X-SOT-Session");

    if (req.path == "/ws" && lower(headerValue(headers, "Upgrade")) == "websocket") {
        std::string key = headerValue(headers, "Sec-WebSocket-Key");
        if (key.empty()) {
            respond(c, 400, "text/plain", "Missing WebSocket key");
            return true;
        }
        c.out += "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: " + webSocketAccept(key) + "\r\n\r\n";
        c.websocket = true;
        c.in.erase(0, headEnd + 4 + contentLength);
        c.out += webSocketTextFrame(api_.statusText());   // current state right away (reconnects)
        return true;
    }
    // The body is handed to the API as a view of the received bytes, not as a
    // copy, exactly as the firmware does with its upload buffer
    // (ApiRequest::setBodyView), so the simulator and its tests go the
    // device's way. `received` outlives handle().
    const std::string received = std::move(c.in);
    c.in.clear();
    req.setBodyView(reinterpret_cast<const uint8_t*>(received.data()) + headEnd + 4, contentLength);
    if (isApi) {
        ApiResponse r = api_.handle(req);
        r.materialize();   // a desktop can afford a streamed body in memory
        respond(c, r.status, r.contentType, r.body);
    } else if (req.method == "GET") {
        ApiResponse r;
        if (api_.userManual(req.path, r)) {   // the manual folder in the data directory
            r.materialize();
            respond(c, r.status, r.contentType, r.body);
        } else {
            serveFile(c, req.path);
        }
    } else {
        respond(c, 405, "text/plain", "Method not allowed");
    }
    return true;
}

bool HttpServer::handleWebSocket(Conn& c) {
    // Client frames are masked. Commands travel over HTTP; here only
    // control frames matter.
    while (c.in.size() >= 2) {
        const uint8_t* p = reinterpret_cast<const uint8_t*>(c.in.data());
        uint8_t opcode = p[0] & 0x0F;
        bool masked = (p[1] & 0x80) != 0;
        uint64_t len = p[1] & 0x7F;
        size_t off = 2;
        if (len == 126) {
            if (c.in.size() < 4) return true;
            len = (static_cast<uint64_t>(p[2]) << 8) | p[3];
            off = 4;
        } else if (len == 127) {
            return false;   // nothing legitimate is that large
        }
        if (!masked || len > 4096) return false;
        if (c.in.size() < off + 4 + len) return true;
        std::string payload(c.in, off + 4, static_cast<size_t>(len));
        for (size_t i = 0; i < payload.size(); i++) payload[i] = static_cast<char>(payload[i] ^ c.in[off + (i % 4)]);
        c.in.erase(0, off + 4 + static_cast<size_t>(len));
        if (opcode == 0x8) return false;                       // close
        if (opcode == 0x9) {                                   // ping -> pong
            std::string pong;
            pong += static_cast<char>(0x8A);
            pong += static_cast<char>(payload.size() & 0x7F);
            c.out += pong + payload;
        }
    }
    return true;
}

bool HttpServer::service(Conn& c) {
    char buf[16384];
    for (;;) {
        ssize_t n = recv(c.fd, buf, sizeof(buf), 0);
        if (n > 0) {
            c.in.append(buf, static_cast<size_t>(n));
            c.lastActivityMs = now();
            if (c.in.size() > (70u << 20)) return false;
            continue;
        }
        if (n == 0) return false;                              // peer closed
        if (errno == EAGAIN || errno == EWOULDBLOCK) break;
        return false;
    }
    if (!c.in.empty() && !c.closeAfterWrite) {
        if (c.websocket ? !handleWebSocket(c) : !handleHttp(c)) return false;
    }
    while (!c.out.empty()) {
        ssize_t n = send(c.fd, c.out.data(), c.out.size(), MSG_NOSIGNAL);
        if (n > 0) {
            c.out.erase(0, static_cast<size_t>(n));
            continue;
        }
        if (errno == EAGAIN || errno == EWOULDBLOCK) break;
        return false;
    }
    if (c.out.empty() && c.closeAfterWrite) return false;
    if (!c.websocket && now() - c.lastActivityMs > 15000) return false;   // idle HTTP connection
    return true;
}

void HttpServer::pushStatus() {
    const uint64_t t = now();
    if (t - lastPushMs_ < 200) return;
    lastPushMs_ = t;
    bool any = false;
    for (const auto& c : conns_) any = any || c.websocket;
    if (!any) return;
    std::string status = api_.statusText();
    if (status == lastStatus_) return;
    lastStatus_ = status;
    std::string frame = webSocketTextFrame(status);
    for (auto& c : conns_)
        if (c.websocket && c.out.size() < (256u << 10)) c.out += frame;   // a stalled client never stalls the device
}

void HttpServer::poll() {
    if (listenFd_ < 0) return;
    accept();
    pushStatus();
    for (size_t i = 0; i < conns_.size();) {
        if (service(conns_[i])) {
            i++;
        } else {
            ::close(conns_[i].fd);
            conns_.erase(conns_.begin() + static_cast<long>(i));
        }
    }
}

}  // namespace sot

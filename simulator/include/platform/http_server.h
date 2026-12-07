// Sketch-O-Tron desktop — small HTTP/1.1 + WebSocket server that exposes the
// transport-independent Api and the browser UI files, standing in for the
// ESP32 web server so the browser interface can be developed and tested
// against the simulator. Single-threaded and non-blocking: poll() is called
// from the main loop.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "hal/hal.h"
#include "network/api.h"

namespace sot {

class HttpServer {
public:
    HttpServer(Api& api, const std::string& webRoot);
    ~HttpServer();

    // port 0 picks a free port. Listens on the loopback interface only.
    // Connections that are open stay.
    bool listen(int port);
    // Stops accepting connections and keeps the open ones: the page no
    // longer answers although a client is still there (SOT-NET-006: the
    // screens then show no address). listen() starts again.
    void stopListening();
    void close();
    bool listening() const { return listenFd_ >= 0; }
    int port() const { return port_; }
    // Serves pending I/O; pushes the status document to WebSocket clients
    // when it changed. Never blocks.
    void poll();
    int webSocketClients() const;
    int connections() const { return static_cast<int>(conns_.size()); }
    // When false, new connections are refused (Wi-Fi "off").
    void setEnabled(bool enabled);
    // Time source for throttling and idle time-outs (default: the host's monotonic clock).
    void setClock(IClock* clock) { clock_ = clock; }

private:
    struct Conn {
        int fd = -1;
        std::string in, out;
        bool websocket = false;
        bool closeAfterWrite = false;
        uint64_t lastActivityMs = 0;
    };
    void accept();
    bool service(Conn& c);                 // false: drop the connection
    bool handleHttp(Conn& c);
    bool handleWebSocket(Conn& c);
    void respond(Conn& c, int status, const std::string& type, const std::string& body, const char* extraHeaders = "");
    void serveFile(Conn& c, const std::string& path);
    void pushStatus();
    uint64_t now() const;

    Api& api_;
    IClock* clock_ = nullptr;
    std::string webRoot_;
    int listenFd_ = -1;
    int port_ = 0;
    bool enabled_ = true;
    std::vector<Conn> conns_;
    std::string lastStatus_;
    uint64_t lastPushMs_ = 0;
};

// Helpers shared with tests.
std::string sha1(const std::string& data);          // 20 raw bytes
std::string base64Encode(const std::string& data);
std::string webSocketAccept(const std::string& key);
// Encodes an unmasked server text frame.
std::string webSocketTextFrame(const std::string& payload);

}  // namespace sot

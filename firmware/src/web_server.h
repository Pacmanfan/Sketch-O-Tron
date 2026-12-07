// Sketch-O-Tron firmware — web server adapter.
#pragma once
#include <cstdint>

#include <Print.h>

#include "diagnostics/logger.h"
#include "network/api.h"

namespace sot {

// Registers the handlers. Requests are answered through `api` on the main
// loop's task (webServerService), never on the web server's own task.
// `log` gets the lines about the listening port (tag "web").
void webServerBegin(Api& api, Logger* log);
// Listens while `active` (follows the access point): call it with the
// access point's state on every pass of the main loop, and once before the
// radio is started. The first start also creates the web server's task,
// which then stays. The listen is checked, not assumed: a start that leaves
// port 80 closed is tried again from here and logged (SOT-NET-006).
void webServerSetActive(bool active);
// Whether the page answers: active, and port 80 was listening when the main
// loop last looked. May be read from any task.
bool webServerListening();
// The console's `web`: the server's state, its counters and lwIP's
// connections of port 80.
void webServerReport(Print& out);
// Runs the request the web server's task is waiting for, if there is one.
// Call from the main loop while holding the application lock.
void webServerService();
// Pushes the status document to WebSocket clients when it changed, and to a
// client that has just connected. Call from the main loop while holding the
// application lock.
void webServerPushStatus(uint32_t nowMs);
int webServerClients();

// How often a request or the status could not be handled for want of memory
// on the web server's own task and was dropped (the connection closed)
// rather than ending the firmware.
uint32_t webServerCutShort();

}  // namespace sot

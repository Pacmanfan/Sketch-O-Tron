// Sketch-O-Tron firmware — web server adapter.
#pragma once
#include <cstdint>

#include "network/api.h"

namespace sot {

// Registers the handlers. Requests are answered through `api` on the main
// loop's task (webServerService), never on the web server's own task.
void webServerBegin(Api& api);
// Starts/stops listening (follows the access point). The first start also
// creates the web server's task, which then stays.
void webServerSetActive(bool active);
// Runs the request the web server's task is waiting for, if there is one.
// Call from the main loop while holding the application lock.
void webServerService();
// Pushes the status document to WebSocket clients when it changed, and to a
// client that has just connected. Call from the main loop while holding the
// application lock.
void webServerPushStatus(uint32_t nowMs);
int webServerClients();

}  // namespace sot

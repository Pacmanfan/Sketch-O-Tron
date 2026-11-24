// Sketch-O-Tron firmware — web server adapter.
#pragma once
#include <cstdint>
#include <mutex>

#include "network/api.h"

namespace sot {

// Registers the handlers. Requests are answered through `api`, serialized
// with the main loop by `appLock`.
void webServerBegin(Api& api, std::mutex& appLock);
// Starts/stops listening (follows the access point).
void webServerSetActive(bool active);
// Pushes the status document to WebSocket clients when it changed. Call
// from the main loop while holding the application lock.
void webServerPushStatus(uint32_t nowMs);
int webServerClients();

}  // namespace sot

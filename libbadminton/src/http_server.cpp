#include "badminton/http_server.h"

#include <atomic>

namespace badminton {

static std::atomic<bool> g_httpRunning{false};

void startHttpServer() {
    g_httpRunning = true;
}

void stopHttpServer() {
    g_httpRunning = false;
}

bool isHttpServerRunning() {
    return g_httpRunning.load();
}

}  // namespace badminton

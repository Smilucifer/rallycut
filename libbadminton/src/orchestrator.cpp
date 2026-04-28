#include "runtime.h"

namespace badminton {

CoreRuntime& CoreRuntime::instance() {
    static CoreRuntime runtime;
    return runtime;
}

void CoreRuntime::initialize(const Config& config) {
    config_ = config;
    initialized_ = true;
}

void CoreRuntime::shutdown() {
    worker_.stop();
    {
        std::lock_guard<std::mutex> lock(*sessionMutex_);
        *session_ = SessionData{};
    }
    {
        std::lock_guard<std::mutex> lock(observerMutex_);
        observers_.clear();
        nextObserverHandle_ = 1;
    }
    initialized_ = false;
}

bool CoreRuntime::isInitialized() const {
    return initialized_;
}

const Config& CoreRuntime::config() const {
    return config_;
}

std::shared_ptr<std::mutex> CoreRuntime::sessionMutex() {
    return sessionMutex_;
}

std::shared_ptr<SessionData> CoreRuntime::session() {
    return session_;
}

int CoreRuntime::addObserver(SnapshotCallback callback) {
    std::lock_guard<std::mutex> lock(observerMutex_);
    const int handle = nextObserverHandle_++;
    observers_.emplace(handle, std::move(callback));
    return handle;
}

void CoreRuntime::removeObserver(int handle) {
    std::lock_guard<std::mutex> lock(observerMutex_);
    observers_.erase(handle);
}

void CoreRuntime::notifyObservers() const {
    SessionData copy;
    {
        std::lock_guard<std::mutex> lock(*sessionMutex_);
        copy = *session_;
    }

    std::lock_guard<std::mutex> lock(observerMutex_);
    for (const auto& [_, callback] : observers_) {
        if (callback) {
            callback(copy);
        }
    }
}

PythonWorkerRunner& CoreRuntime::worker() {
    return worker_;
}

}  // namespace badminton

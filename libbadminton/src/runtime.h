#pragma once

#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

#include "badminton/badminton.h"
#include "badminton/orchestrator.h"
#include "badminton/session.h"

namespace badminton {

class CoreRuntime {
public:
    static CoreRuntime& instance();

    void initialize(const Config& config);
    void shutdown();
    bool isInitialized() const;

    const Config& config() const;
    std::shared_ptr<std::mutex> sessionMutex();
    std::shared_ptr<SessionData> session();

    int addObserver(SnapshotCallback callback);
    void removeObserver(int handle);
    void notifyObservers() const;

    PythonWorkerRunner& worker();

private:
    CoreRuntime() = default;

    Config config_;
    bool initialized_ = false;
    std::shared_ptr<std::mutex> sessionMutex_ = std::make_shared<std::mutex>();
    std::shared_ptr<SessionData> session_ = std::make_shared<SessionData>();
    std::unordered_map<int, SnapshotCallback> observers_;
    int nextObserverHandle_ = 1;
    mutable std::mutex observerMutex_;
    PythonWorkerRunner worker_;
};

}  // namespace badminton

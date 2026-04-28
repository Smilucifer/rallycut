#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include <QProcess>

#include "badminton/session.h"
#include "badminton/badminton.h"
#include "badminton/ipc/messages.h"

namespace badminton {

class PythonWorkerRunner {
public:
    struct StartConfig {
        std::string pythonExecutable;
        std::string workingDirectory;
        std::string sessionId;
        std::string videoPath;
    };

    using UpdateCallback = std::function<void()>;

    PythonWorkerRunner();
    ~PythonWorkerRunner();

    PythonWorkerRunner(const PythonWorkerRunner&) = delete;
    PythonWorkerRunner& operator=(const PythonWorkerRunner&) = delete;

    void start(const StartConfig& config,
               std::shared_ptr<std::mutex> sessionMutex,
               std::shared_ptr<SessionData> session,
               UpdateCallback onUpdate);

    void stop();
    bool isRunning() const;
    std::optional<std::string> lastError() const;

private:
    void runLoop(StartConfig config,
                 std::shared_ptr<std::mutex> sessionMutex,
                 std::shared_ptr<SessionData> session,
                 UpdateCallback onUpdate);

    static void applyEvent(SessionData& session, const ipc::EventEnvelope& event);

    std::atomic<bool> running_ = false;
    std::atomic<bool> stopRequested_ = false;
    std::thread workerThread_;
    std::unique_ptr<QProcess> process_;
    mutable std::mutex errorMutex_;
    std::optional<std::string> lastError_;
};

}  // namespace badminton

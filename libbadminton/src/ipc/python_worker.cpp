#include "badminton/orchestrator.h"

#include <stdexcept>

#include <QProcessEnvironment>
#include <QDebug>

#include <nlohmann/json.hpp>

namespace badminton::ipc {

EventEnvelope parseEventLine(const std::string& line) {
    auto json = nlohmann::json::parse(line);
    EventEnvelope event;
    event.eventType = json.at("type").get<std::string>();
    event.sessionId = json.at("session_id").get<std::string>();
    event.payload = json.at("payload");

    if (event.eventType != "analysis_progress" &&
        event.eventType != "clip_discovered" &&
        event.eventType != "clip_refined" &&
        event.eventType != "analysis_completed" &&
        event.eventType != "analysis_benchmark" &&
        event.eventType != "analysis_failed") {
        throw std::runtime_error("Unknown event type: " + event.eventType);
    }

    return event;
}

}  // namespace badminton::ipc

namespace badminton {

PythonWorkerRunner::PythonWorkerRunner() = default;
PythonWorkerRunner::~PythonWorkerRunner() {
    stop();
}

void PythonWorkerRunner::start(const StartConfig& config,
                               std::shared_ptr<std::mutex> sessionMutex,
                               std::shared_ptr<SessionData> session,
                               UpdateCallback onUpdate) {
    stop();
    {
        std::lock_guard<std::mutex> lock(errorMutex_);
        lastError_ = std::nullopt;
    }
    running_ = true;
    stopRequested_ = false;
    workerThread_ = std::thread(&PythonWorkerRunner::runLoop, this, config, sessionMutex, session, std::move(onUpdate));
}

void PythonWorkerRunner::stop() {
    stopRequested_ = true;
    if (process_) {
        process_->kill();
        process_->waitForFinished(2000);
        process_.reset();
    }
    if (workerThread_.joinable()) {
        workerThread_.join();
    }
    running_ = false;
}

bool PythonWorkerRunner::isRunning() const {
    return running_.load();
}

std::optional<std::string> PythonWorkerRunner::lastError() const {
    std::lock_guard<std::mutex> lock(errorMutex_);
    return lastError_;
}

void PythonWorkerRunner::runLoop(StartConfig config,
                                 std::shared_ptr<std::mutex> sessionMutex,
                                 std::shared_ptr<SessionData> session,
                                 UpdateCallback onUpdate) {
    process_ = std::make_unique<QProcess>();
    const auto workerRoot = QString::fromStdString(config.workingDirectory);
    process_->setWorkingDirectory(workerRoot);
    process_->setProgram(QString::fromStdString(config.pythonExecutable));

    auto env = QProcessEnvironment::systemEnvironment();
    const auto existingPythonPath = env.value(QString::fromUtf8("PYTHONPATH"));
    if (existingPythonPath.isEmpty()) {
        env.insert(QString::fromUtf8("PYTHONPATH"), workerRoot);
    } else {
        env.insert(QString::fromUtf8("PYTHONPATH"), workerRoot + QString::fromUtf8(";") + existingPythonPath);
    }
    process_->setProcessEnvironment(env);

    process_->setArguments({
        QString::fromUtf8("-m"),
        QString::fromUtf8("engine.worker"),
        QString::fromUtf8("--session-id"),
        QString::fromStdString(config.sessionId),
        QString::fromUtf8("--video-path"),
        QString::fromStdString(config.videoPath),
    });
    process_->setProcessChannelMode(QProcess::MergedChannels);
    process_->start();

    if (!process_->waitForStarted(3000)) {
        {
            std::lock_guard<std::mutex> lock(errorMutex_);
            lastError_ = QString::fromUtf8("Failed to start Python worker: %1 | program=%2 | cwd=%3 | pyPath=%4")
                .arg(process_->errorString(), process_->program(), process_->workingDirectory(), process_->processEnvironment().value(QString::fromUtf8("PYTHONPATH")))
                .toStdString();
        }
        {
            std::lock_guard<std::mutex> lock(*sessionMutex);
            session->analysisStatus = AnalysisStatus::Failed;
            session->errorMessage = *lastError_;
            session->progress = std::nullopt;
        }
        if (onUpdate) onUpdate();
        running_ = false;
        return;
    }

    std::string buffered;
    while (!stopRequested_.load()) {
        if (!process_->waitForReadyRead(200) && process_->state() == QProcess::NotRunning) {
            const auto stderrText = process_->readAllStandardError().toStdString();
            const auto stdoutText = process_->readAllStandardOutput().toStdString();
            if (!stderrText.empty() || !stdoutText.empty()) {
                std::lock_guard<std::mutex> lock(errorMutex_);
                lastError_ = std::string("Python worker exited before emitting valid events. stdout=") + stdoutText + " stderr=" + stderrText;
            }
            break;
        }

        buffered += process_->readAllStandardOutput().toStdString();
        std::size_t newline = 0;
        while ((newline = buffered.find('\n')) != std::string::npos) {
            std::string line = buffered.substr(0, newline);
            buffered.erase(0, newline + 1);
            while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) {
                line.pop_back();
            }
            if (line.empty()) {
                continue;
            }

            try {
                auto event = ipc::parseEventLine(line);
                {
                    std::lock_guard<std::mutex> lock(*sessionMutex);
                    applyEvent(*session, event);
                }
                if (onUpdate) onUpdate();
            } catch (const std::exception& error) {
                {
                    std::lock_guard<std::mutex> lock(errorMutex_);
                    lastError_ = std::string("Worker emitted invalid event: ") + error.what() + " | line=" + line;
                }
                {
                    std::lock_guard<std::mutex> lock(*sessionMutex);
                    session->analysisStatus = AnalysisStatus::Failed;
                    session->errorMessage = *lastError_;
                    session->progress = std::nullopt;
                }
                if (onUpdate) onUpdate();
                process_->kill();
                process_->waitForFinished(2000);
                process_.reset();
                running_ = false;
                return;
            }
        }
    }

    const auto exitCode = process_->exitCode();
    const auto stderrText = process_->readAllStandardError().toStdString();
    const auto stdoutText = process_->readAllStandardOutput().toStdString();
    process_.reset();

    if (!stopRequested_.load() && exitCode != 0) {
        {
            std::lock_guard<std::mutex> lock(errorMutex_);
            lastError_ = std::string("Python worker exited with code ") + std::to_string(exitCode) +
                         " | stdout=" + stdoutText + " | stderr=" + stderrText;
        }
        {
            std::lock_guard<std::mutex> lock(*sessionMutex);
            session->analysisStatus = AnalysisStatus::Failed;
            session->errorMessage = *lastError_;
            session->progress = std::nullopt;
        }
        if (onUpdate) onUpdate();
    }

    running_ = false;
}

void PythonWorkerRunner::applyEvent(SessionData& session, const ipc::EventEnvelope& event) {
    using namespace ipc;

    if (event.eventType == "analysis_progress") {
        const auto payload = event.payload;
        AnalysisProgress progress;
        progress.stage = payload.value("stage", "");
        progress.message = payload.value("message", "");
        if (payload.contains("current") && !payload["current"].is_null()) progress.current = payload["current"].get<uint32_t>();
        if (payload.contains("total") && !payload["total"].is_null()) progress.total = payload["total"].get<uint32_t>();
        if (payload.contains("percent") && !payload["percent"].is_null()) progress.percent = payload["percent"].get<float>();
        session.progress = progress;
        session.analysisStatus = AnalysisStatus::Running;
        session.errorMessage = std::nullopt;
        return;
    }

    if (event.eventType == "clip_discovered") {
        ClipSnapshot clip;
        clip.clipId = event.payload.at("clip_id").get<std::string>();
        clip.sequenceIndex = event.payload.at("sequence_index").get<uint32_t>();
        clip.rawStartTime = event.payload.at("raw_start_time").get<double>();
        clip.rawEndTime = event.payload.at("raw_end_time").get<double>();
        clip.effectiveStartTime = event.payload.at("effective_start_time").get<double>();
        clip.effectiveEndTime = event.payload.at("effective_end_time").get<double>();
        clip.checkedForExport = false;
        clip.manuallyAdjusted = false;
        if (event.payload.contains("confidence") && !event.payload["confidence"].is_null()) clip.confidence = event.payload["confidence"].get<float>();
        if (event.payload.contains("label") && !event.payload["label"].is_null()) clip.label = event.payload["label"].get<std::string>();
        session.clips.push_back(clip);
        return;
    }

    if (event.eventType == "clip_refined") {
        const auto clipId = event.payload.at("clip_id").get<std::string>();
        const auto start = event.payload.at("effective_start_time").get<double>();
        const auto end = event.payload.at("effective_end_time").get<double>();
        for (auto& clip : session.clips) {
            if (clip.clipId == clipId && !clip.manuallyAdjusted) {
                clip.effectiveStartTime = start;
                clip.effectiveEndTime = end;
                break;
            }
        }
        return;
    }

    if (event.eventType == "analysis_completed") {
        session.analysisStatus = AnalysisStatus::Completed;
        session.progress = std::nullopt;
        return;
    }

    if (event.eventType == "analysis_benchmark") {
        const auto payload = event.payload;
        qInfo().noquote()
            << "[badminton] analysis benchmark"
            << "session=" << QString::fromStdString(event.sessionId)
            << "elapsed_ms=" << payload.value("elapsed_ms", 0)
            << "first_clip_elapsed_ms=" << (
                payload.contains("first_clip_elapsed_ms") && !payload["first_clip_elapsed_ms"].is_null()
                    ? QString::number(payload["first_clip_elapsed_ms"].get<int>())
                    : QString::fromUtf8("n/a")
            )
            << "clip_count=" << payload.value("clip_count", 0);
        return;
    }

    if (event.eventType == "analysis_failed") {
        session.analysisStatus = AnalysisStatus::Failed;
        session.errorMessage = event.payload.value("error", "Analysis failed");
        session.progress = std::nullopt;
    }
}

}  // namespace badminton

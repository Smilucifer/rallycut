#include "badminton/orchestrator.h"

#include <algorithm>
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

static AnalysisStageTelemetry buildStageTelemetry(const nlohmann::json& payload) {
    AnalysisStageTelemetry stage;
    stage.stageKey = payload.value("stage", "");
    stage.label = payload.value("label", payload.value("message", stage.stageKey));
    if (payload.contains("first_elapsed_ms") && !payload["first_elapsed_ms"].is_null()) stage.startedElapsedMs = payload["first_elapsed_ms"].get<int64_t>();
    if (payload.contains("last_elapsed_ms") && !payload["last_elapsed_ms"].is_null()) stage.lastUpdatedElapsedMs = payload["last_elapsed_ms"].get<int64_t>();
    if (payload.contains("duration_ms") && !payload["duration_ms"].is_null()) stage.durationMs = payload["duration_ms"].get<int64_t>();
    if (payload.contains("events") && !payload["events"].is_null()) stage.eventCount = payload["events"].get<uint32_t>();
    if (payload.contains("percent_start") && !payload["percent_start"].is_null()) stage.percentStart = payload["percent_start"].get<float>();
    if (payload.contains("percent_end") && !payload["percent_end"].is_null()) stage.percentEnd = payload["percent_end"].get<float>();
    return stage;
}

static void mergeRuntimeStage(
    AnalysisRuntimeTelemetry& telemetry,
    const std::string& stageKey,
    const std::string& label,
    int64_t elapsedMs,
    std::optional<float> percent
) {
    auto it = std::find_if(
        telemetry.stages.begin(),
        telemetry.stages.end(),
        [&](const AnalysisStageTelemetry& stage) { return stage.stageKey == stageKey; }
    );

    if (it == telemetry.stages.end()) {
        AnalysisStageTelemetry stage;
        stage.stageKey = stageKey;
        stage.label = label;
        stage.startedElapsedMs = elapsedMs;
        stage.lastUpdatedElapsedMs = elapsedMs;
        stage.durationMs = 0;
        stage.eventCount = 1;
        stage.percentStart = percent;
        stage.percentEnd = percent;
        telemetry.stages.push_back(std::move(stage));
        return;
    }

    it->label = label;
    it->lastUpdatedElapsedMs = elapsedMs;
    it->durationMs = std::max<int64_t>(0, it->lastUpdatedElapsedMs - it->startedElapsedMs);
    it->eventCount += 1;
    if (!it->percentStart.has_value()) it->percentStart = percent;
    if (percent.has_value()) it->percentEnd = percent;
}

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
    if (workerThread_.joinable()) {
        workerThread_.join();
    }
    process_.reset();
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

    if (stopRequested_.load() && process_ && process_->state() != QProcess::NotRunning) {
        process_->kill();
        process_->waitForFinished(2000);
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

        AnalysisRuntimeTelemetry telemetry;
        telemetry.elapsedMs = payload.value("elapsed_ms", static_cast<int64_t>(0));
        if (payload.contains("estimated_remaining_ms") && !payload["estimated_remaining_ms"].is_null()) telemetry.estimatedRemainingMs = payload["estimated_remaining_ms"].get<int64_t>();
        if (payload.contains("first_clip_elapsed_ms") && !payload["first_clip_elapsed_ms"].is_null()) telemetry.firstClipElapsedMs = payload["first_clip_elapsed_ms"].get<int64_t>();
        telemetry.discoveredClipCount = payload.value("discovered_clip_count", static_cast<uint32_t>(session.clips.size()));
        telemetry.currentStageKey = payload.value("stage", "");
        telemetry.currentStageLabel = payload.value("label", payload.value("message", telemetry.currentStageKey));
        telemetry.currentStageMessage = payload.value("message", "");
        if (payload.contains("percent") && !payload["percent"].is_null()) telemetry.overallPercent = payload["percent"].get<float>();
        if (session.analysisTelemetry.has_value()) {
            telemetry.stages = session.analysisTelemetry->stages;
        }
        mergeRuntimeStage(telemetry, telemetry.currentStageKey, telemetry.currentStageLabel, telemetry.elapsedMs, telemetry.overallPercent);
        session.analysisTelemetry = std::move(telemetry);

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
        if (session.analysisTelemetry.has_value()) {
            session.analysisTelemetry->discoveredClipCount = static_cast<uint32_t>(session.clips.size());
            if (!session.analysisTelemetry->firstClipElapsedMs.has_value()) {
                session.analysisTelemetry->firstClipElapsedMs = session.analysisTelemetry->elapsedMs;
            }
        }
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
        if (session.analysisTelemetry.has_value()) {
            session.analysisTelemetry->currentStageKey = "complete";
            session.analysisTelemetry->currentStageLabel = "Complete";
            session.analysisTelemetry->currentStageMessage = "Analysis completed";
            session.analysisTelemetry->estimatedRemainingMs = std::nullopt;
        }
        return;
    }

    if (event.eventType == "analysis_benchmark") {
        const auto payload = event.payload;
        AnalysisSummaryTelemetry summary;
        summary.totalElapsedMs = payload.value("elapsed_ms", static_cast<int64_t>(0));
        if (payload.contains("first_clip_elapsed_ms") && !payload["first_clip_elapsed_ms"].is_null()) summary.firstClipElapsedMs = payload["first_clip_elapsed_ms"].get<int64_t>();
        summary.finalClipCount = payload.value("clip_count", static_cast<uint32_t>(0));
        if (payload.contains("stages") && payload["stages"].is_array()) {
            for (const auto& stagePayload : payload["stages"]) {
                summary.stages.push_back(buildStageTelemetry(stagePayload));
            }
        }
        session.analysisSummary = summary;
        if (session.analysisTelemetry.has_value()) {
            session.analysisTelemetry->elapsedMs = summary.totalElapsedMs;
            session.analysisTelemetry->firstClipElapsedMs = summary.firstClipElapsedMs;
            session.analysisTelemetry->discoveredClipCount = summary.finalClipCount;
        }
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
        if (session.analysisTelemetry.has_value()) {
            session.analysisTelemetry->estimatedRemainingMs = std::nullopt;
        }
    }
}

}  // namespace badminton

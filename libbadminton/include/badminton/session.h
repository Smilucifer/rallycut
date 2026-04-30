#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace badminton {

// ── Enums (mirror Rust domain/models.rs, serde rename_all = "snake_case") ──

enum class AnalysisStatus {
    Idle,
    Ready,
    Running,
    Completed,
    Failed,
    Stopped,
};

enum class ExportStatus {
    Idle,
    Running,
    Succeeded,
    Failed,
};

// ── Structs (mirror Rust domain/models.rs, serde rename_all = "camelCase") ──

struct AnalysisProgress {
    std::string stage;
    std::string message;
    std::optional<uint32_t> current;
    std::optional<uint32_t> total;
    std::optional<float> percent;
};

struct AnalysisStageTelemetry {
    std::string stageKey;
    std::string label;
    int64_t startedElapsedMs = 0;
    int64_t lastUpdatedElapsedMs = 0;
    int64_t durationMs = 0;
    uint32_t eventCount = 0;
    std::optional<float> percentStart;
    std::optional<float> percentEnd;
};

struct AnalysisRuntimeTelemetry {
    int64_t elapsedMs = 0;
    std::optional<int64_t> estimatedRemainingMs;
    std::optional<int64_t> firstClipElapsedMs;
    uint32_t discoveredClipCount = 0;
    std::string currentStageKey;
    std::string currentStageLabel;
    std::string currentStageMessage;
    std::optional<float> overallPercent;
    std::vector<AnalysisStageTelemetry> stages;
};

struct AnalysisSummaryTelemetry {
    int64_t totalElapsedMs = 0;
    std::optional<int64_t> firstClipElapsedMs;
    uint32_t finalClipCount = 0;
    std::vector<AnalysisStageTelemetry> stages;
};

struct ClipSnapshot {
    std::string clipId;
    uint32_t sequenceIndex = 0;
    double rawStartTime = 0.0;
    double rawEndTime = 0.0;
    double effectiveStartTime = 0.0;
    double effectiveEndTime = 0.0;
    bool checkedForExport = false;
    bool manuallyAdjusted = false;
    std::optional<float> confidence;
    std::optional<std::string> label;
};

struct ExportState {
    ExportStatus status = ExportStatus::Idle;
    std::optional<std::string> outputDirectory;
    std::vector<std::string> exportedClipIds;
    std::optional<std::string> errorMessage;
};

struct VideoEntry {
    std::string videoPath;
    std::string videoName;
    AnalysisStatus analysisStatus = AnalysisStatus::Idle;
    bool queuedForAnalysis = false;
    std::optional<AnalysisProgress> progress;
    std::vector<ClipSnapshot> clips;
    std::optional<std::string> selectedClipId;
    ExportState exportState;
    std::optional<std::string> errorMessage;
};

struct SessionData {
    std::optional<std::string> sessionId;
    std::optional<std::string> videoPath;
    std::optional<std::string> videoName;
    AnalysisStatus analysisStatus = AnalysisStatus::Idle;
    std::optional<AnalysisProgress> progress;
    std::optional<AnalysisRuntimeTelemetry> analysisTelemetry;
    std::optional<AnalysisSummaryTelemetry> analysisSummary;
    std::vector<ClipSnapshot> clips;
    std::optional<std::string> selectedClipId;
    ExportState exportState;
    std::optional<std::string> errorMessage;

    std::vector<VideoEntry> videoLibrary;
    int activeVideoIndex = -1;
};

// ── Config ──

struct Config {
    std::string pythonWorkerPath = "python/";
    std::string pythonVenvPath = "python/.venv";
    std::string ffmpegPath = "ffmpeg";
    std::string httpHost = "127.0.0.1";
    uint16_t httpPort = 17890;
    std::string outputBaseDir;
};

}  // namespace badminton

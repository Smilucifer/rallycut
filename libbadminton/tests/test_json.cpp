#include <cassert>
#include <cstdio>
#include <string>

#include "badminton/ipc/messages.h"
#include "badminton/json_serializer.h"
#include "badminton/orchestrator.h"

using namespace badminton;

static void test_serialize_session_data_full() {
    SessionData s;
    s.sessionId = "s1";
    s.videoPath = "C:/videos/test.mp4";
    s.videoName = "test.mp4";
    s.analysisStatus = AnalysisStatus::Completed;
    s.progress = AnalysisProgress{"scan", "done", 10, 10, 100.0f};
    s.clips.push_back(ClipSnapshot{
        "clip-1", 0, 10.0, 20.0, 10.0, 20.0,
        true, false, 0.95f, "rally"
    });
    s.selectedClipId = "clip-1";
    s.exportState = ExportState{ExportStatus::Succeeded, "D:/output", {"clip-1"}, std::nullopt};

    VideoEntry entry;
    entry.videoPath = "C:/videos/test.mp4";
    entry.videoName = "test.mp4";
    entry.analysisStatus = AnalysisStatus::Completed;
    entry.queuedForAnalysis = false;
    entry.clips = s.clips;
    entry.exportState = s.exportState;
    s.videoLibrary.push_back(entry);
    s.activeVideoIndex = 0;

    auto j = nlohmann::json(s);
    assert(j["sessionId"] == "s1");
    assert(j["videoPath"] == "C:/videos/test.mp4");
    assert(j["analysisStatus"] == "completed");
    assert(j["clips"][0]["checkedForExport"] == true);
    assert(j["videoLibrary"][0]["queuedForAnalysis"] == false);
    assert(j["exportState"]["status"] == "succeeded");
}

static void test_round_trip_session_data() {
    SessionData original;
    original.sessionId = "round-trip-session";
    original.videoPath = "/videos/game.mp4";
    original.videoName = "game.mp4";
    original.analysisStatus = AnalysisStatus::Running;
    original.progress = AnalysisProgress{"phase1", "processing", 5, 10, 50.0f};
    original.clips.push_back(ClipSnapshot{
        "c0", 0, 5.0, 15.0, 5.0, 15.0,
        false, false, std::nullopt, std::nullopt
    });

    VideoEntry entry;
    entry.videoPath = "/videos/game.mp4";
    entry.videoName = "game.mp4";
    entry.analysisStatus = AnalysisStatus::Running;
    entry.queuedForAnalysis = true;
    entry.clips = original.clips;
    original.videoLibrary.push_back(entry);
    original.activeVideoIndex = 0;

    auto j = nlohmann::json(original);
    auto restored = j.get<SessionData>();

    assert(restored.sessionId == original.sessionId);
    assert(restored.videoPath == original.videoPath);
    assert(restored.analysisStatus == original.analysisStatus);
    assert(restored.progress.has_value());
    assert(restored.progress->percent == 50.0f);
    assert(restored.clips.size() == 1);
    assert(restored.clips[0].clipId == "c0");
    assert(restored.videoLibrary.size() == 1);
    assert(restored.videoLibrary[0].queuedForAnalysis == true);
}

static void test_enum_snake_case() {
    nlohmann::json j;
    j = AnalysisStatus::Idle;       assert(j == "idle");
    j = AnalysisStatus::Ready;      assert(j == "ready");
    j = AnalysisStatus::Running;    assert(j == "running");
    j = AnalysisStatus::Completed;  assert(j == "completed");
    j = AnalysisStatus::Failed;     assert(j == "failed");
    j = AnalysisStatus::Stopped;    assert(j == "stopped");
}

static void test_parse_analysis_benchmark_event() {
    const auto event = ipc::parseEventLine(
        R"({"type":"analysis_benchmark","session_id":"s1","payload":{"elapsed_ms":1200,"first_clip_elapsed_ms":450,"clip_count":1,"stages":[]}})"
    );

    assert(event.eventType == "analysis_benchmark");
    assert(event.sessionId == "s1");
    assert(event.payload["first_clip_elapsed_ms"] == 450);
}

static void test_parse_analysis_progress_event_with_runtime_telemetry() {
    const auto event = ipc::parseEventLine(
        R"({"type":"analysis_progress","session_id":"s1","payload":{"stage":"scan","message":"Scanning","current":2,"total":4,"percent":50.0,"elapsed_ms":1200,"estimated_remaining_ms":1200,"discovered_clip_count":1,"first_clip_elapsed_ms":900}})"
    );

    assert(event.eventType == "analysis_progress");
    assert(event.payload["elapsed_ms"] == 1200);
    assert(event.payload["discovered_clip_count"] == 1);
}

static void test_apply_runtime_progress_updates_stage_history() {
    SessionData session;
    badminton::ipc::EventEnvelope first;
    first.eventType = "analysis_progress";
    first.sessionId = "s1";
    first.payload = nlohmann::json::parse(R"({
        "stage": "scan",
        "message": "Scanning visual activity",
        "current": 1,
        "total": 4,
        "percent": 25.0,
        "elapsed_ms": 800,
        "estimated_remaining_ms": 2400,
        "discovered_clip_count": 0,
        "first_clip_elapsed_ms": null
    })");

    badminton::ipc::EventEnvelope second = first;
    second.payload["current"] = 3;
    second.payload["percent"] = 75.0;
    second.payload["elapsed_ms"] = 1800;
    second.payload["estimated_remaining_ms"] = 600;

    PythonWorkerRunner::applyEvent(session, first);
    PythonWorkerRunner::applyEvent(session, second);

    assert(session.analysisTelemetry.has_value());
    assert(session.analysisTelemetry->stages.size() == 1);
    assert(session.analysisTelemetry->stages[0].stageKey == "scan");
    assert(session.analysisTelemetry->stages[0].label == "Scanning visual activity");
    assert(session.analysisTelemetry->stages[0].startedElapsedMs == 800);
    assert(session.analysisTelemetry->stages[0].lastUpdatedElapsedMs == 1800);
    assert(session.analysisTelemetry->stages[0].durationMs == 1000);
    assert(session.analysisTelemetry->stages[0].eventCount == 2);
    assert(session.analysisTelemetry->stages[0].percentStart.has_value());
    assert(*session.analysisTelemetry->stages[0].percentStart == 25.0f);
    assert(session.analysisTelemetry->stages[0].percentEnd.has_value());
    assert(*session.analysisTelemetry->stages[0].percentEnd == 75.0f);
}

static void test_apply_benchmark_preserves_summary_data() {
    SessionData session;
    badminton::ipc::EventEnvelope event;
    event.eventType = "analysis_benchmark";
    event.sessionId = "s1";
    event.payload = nlohmann::json::parse(R"({
        "elapsed_ms": 2400,
        "first_clip_elapsed_ms": 700,
        "clip_count": 3,
        "stages": [
            {
                "stage": "scan",
                "label": "Scan",
                "first_elapsed_ms": 300,
                "last_elapsed_ms": 1800,
                "duration_ms": 1500,
                "events": 4,
                "percent_start": 20.0,
                "percent_end": 80.0
            }
        ]
    })");

    PythonWorkerRunner::applyEvent(session, event);

    assert(session.analysisSummary.has_value());
    assert(session.analysisSummary->totalElapsedMs == 2400);
    assert(session.analysisSummary->finalClipCount == 3);
    assert(session.analysisSummary->stages[0].stageKey == "scan");
}

static void test_analysis_failed_clears_eta_but_keeps_runtime_telemetry() {
    SessionData session;
    session.analysisStatus = AnalysisStatus::Running;
    session.analysisTelemetry = AnalysisRuntimeTelemetry{
        1500,
        900,
        std::nullopt,
        0,
        "scan",
        "Scanning",
        "Scanning visual activity",
        35.0f,
        {}
    };

    badminton::ipc::EventEnvelope event;
    event.eventType = "analysis_failed";
    event.sessionId = "s1";
    event.payload = nlohmann::json::parse(R"({"error":"Scan failed"})");

    PythonWorkerRunner::applyEvent(session, event);

    assert(session.analysisStatus == AnalysisStatus::Failed);
    assert(session.analysisTelemetry.has_value());
    assert(!session.analysisTelemetry->estimatedRemainingMs.has_value());
    assert(session.analysisTelemetry->elapsedMs == 1500);
}

static void test_round_trip_analysis_telemetry() {
    SessionData original;
    original.analysisStatus = AnalysisStatus::Running;
    original.analysisTelemetry = AnalysisRuntimeTelemetry{
        1200,
        800,
        450,
        2,
        "scan",
        "Scan",
        "Scanning visual activity",
        60.0f,
        {
            AnalysisStageTelemetry{"roi", "ROI", 200, 400, 200, 1, 10.0f, 20.0f},
            AnalysisStageTelemetry{"scan", "Scan", 500, 1200, 700, 2, 25.0f, 60.0f},
        },
    };
    original.analysisSummary = AnalysisSummaryTelemetry{
        2000,
        700,
        3,
        {
            AnalysisStageTelemetry{"roi", "ROI", 200, 400, 200, 1, 10.0f, 20.0f},
        },
    };

    auto json = nlohmann::json(original);
    auto restored = json.get<SessionData>();

    assert(restored.analysisTelemetry.has_value());
    assert(restored.analysisTelemetry->currentStageKey == "scan");
    assert(restored.analysisTelemetry->discoveredClipCount == 2);
    assert(restored.analysisSummary.has_value());
    assert(restored.analysisSummary->finalClipCount == 3);
    assert(restored.analysisSummary->stages[0].label == "ROI");
}

int main() {
    std::puts("=== libbadminton JSON contract tests ===");
    test_serialize_session_data_full();
    test_round_trip_session_data();
    test_round_trip_analysis_telemetry();
    test_enum_snake_case();
    test_parse_analysis_benchmark_event();
    std::puts("All tests passed.");
    return 0;
}

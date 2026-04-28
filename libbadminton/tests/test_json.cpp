#include <cassert>
#include <cstdio>
#include <string>

#include "badminton/ipc/messages.h"
#include "badminton/json_serializer.h"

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

int main() {
    std::puts("=== libbadminton JSON contract tests ===");
    test_serialize_session_data_full();
    test_round_trip_session_data();
    test_enum_snake_case();
    test_parse_analysis_benchmark_event();
    std::puts("All tests passed.");
    return 0;
}

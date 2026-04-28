#include "badminton/json_serializer.h"

namespace badminton {

// ── AnalysisProgress ──
void to_json(nlohmann::json& j, const AnalysisProgress& p) {
    j = nlohmann::json::object();
    if (!p.stage.empty()) j["stage"] = p.stage;
    if (!p.message.empty()) j["message"] = p.message;
    if (p.current.has_value()) j["current"] = *p.current;
    else j["current"] = nullptr;
    if (p.total.has_value()) j["total"] = *p.total;
    else j["total"] = nullptr;
    if (p.percent.has_value()) j["percent"] = *p.percent;
    else j["percent"] = nullptr;
}
void from_json(const nlohmann::json& j, AnalysisProgress& p) {
    p.stage = j.value("stage", "");
    p.message = j.value("message", "");
    if (j.contains("current") && !j["current"].is_null()) p.current = j["current"].get<uint32_t>();
    else p.current = std::nullopt;
    if (j.contains("total") && !j["total"].is_null()) p.total = j["total"].get<uint32_t>();
    else p.total = std::nullopt;
    if (j.contains("percent") && !j["percent"].is_null()) p.percent = j["percent"].get<float>();
    else p.percent = std::nullopt;
}

// ── ClipSnapshot ──
void to_json(nlohmann::json& j, const ClipSnapshot& c) {
    j = nlohmann::json::object();
    j["clipId"] = c.clipId;
    j["sequenceIndex"] = c.sequenceIndex;
    j["rawStartTime"] = c.rawStartTime;
    j["rawEndTime"] = c.rawEndTime;
    j["effectiveStartTime"] = c.effectiveStartTime;
    j["effectiveEndTime"] = c.effectiveEndTime;
    j["checkedForExport"] = c.checkedForExport;
    j["manuallyAdjusted"] = c.manuallyAdjusted;
    if (c.confidence.has_value()) j["confidence"] = *c.confidence;
    else j["confidence"] = nullptr;
    if (c.label.has_value()) j["label"] = *c.label;
    else j["label"] = nullptr;
}
void from_json(const nlohmann::json& j, ClipSnapshot& c) {
    j.at("clipId").get_to(c.clipId);
    j.at("sequenceIndex").get_to(c.sequenceIndex);
    j.at("rawStartTime").get_to(c.rawStartTime);
    j.at("rawEndTime").get_to(c.rawEndTime);
    j.at("effectiveStartTime").get_to(c.effectiveStartTime);
    j.at("effectiveEndTime").get_to(c.effectiveEndTime);
    if (j.contains("checkedForExport")) j.at("checkedForExport").get_to(c.checkedForExport);
    j.at("manuallyAdjusted").get_to(c.manuallyAdjusted);
    if (j.contains("confidence") && !j["confidence"].is_null()) c.confidence = j["confidence"].get<float>();
    else c.confidence = std::nullopt;
    if (j.contains("label") && !j["label"].is_null()) c.label = j["label"].get<std::string>();
    else c.label = std::nullopt;
}

// ── ExportState ──
void to_json(nlohmann::json& j, const ExportState& e) {
    j = nlohmann::json::object();
    j["status"] = e.status;
    if (e.outputDirectory.has_value()) j["outputDirectory"] = *e.outputDirectory;
    else j["outputDirectory"] = nullptr;
    j["exportedClipIds"] = e.exportedClipIds;
    if (e.errorMessage.has_value()) j["errorMessage"] = *e.errorMessage;
    else j["errorMessage"] = nullptr;
}
void from_json(const nlohmann::json& j, ExportState& e) {
    j.at("status").get_to(e.status);
    if (j.contains("outputDirectory") && !j["outputDirectory"].is_null()) e.outputDirectory = j["outputDirectory"].get<std::string>();
    else e.outputDirectory = std::nullopt;
    if (j.contains("exportedClipIds")) j.at("exportedClipIds").get_to(e.exportedClipIds);
    if (j.contains("errorMessage") && !j["errorMessage"].is_null()) e.errorMessage = j["errorMessage"].get<std::string>();
    else e.errorMessage = std::nullopt;
}

// ── VideoEntry ──
void to_json(nlohmann::json& j, const VideoEntry& v) {
    j = nlohmann::json::object();
    j["videoPath"] = v.videoPath;
    j["videoName"] = v.videoName;
    j["analysisStatus"] = v.analysisStatus;
    j["queuedForAnalysis"] = v.queuedForAnalysis;
    if (v.progress.has_value()) j["progress"] = *v.progress;
    else j["progress"] = nullptr;
    j["clips"] = v.clips;
    if (v.selectedClipId.has_value()) j["selectedClipId"] = *v.selectedClipId;
    else j["selectedClipId"] = nullptr;
    j["exportState"] = v.exportState;
    if (v.errorMessage.has_value()) j["errorMessage"] = *v.errorMessage;
    else j["errorMessage"] = nullptr;
}
void from_json(const nlohmann::json& j, VideoEntry& v) {
    j.at("videoPath").get_to(v.videoPath);
    j.at("videoName").get_to(v.videoName);
    j.at("analysisStatus").get_to(v.analysisStatus);
    if (j.contains("queuedForAnalysis")) j.at("queuedForAnalysis").get_to(v.queuedForAnalysis);
    else v.queuedForAnalysis = false;
    if (j.contains("progress") && !j["progress"].is_null()) v.progress = j["progress"].get<AnalysisProgress>();
    else v.progress = std::nullopt;
    if (j.contains("clips")) j.at("clips").get_to(v.clips);
    if (j.contains("selectedClipId") && !j["selectedClipId"].is_null()) v.selectedClipId = j["selectedClipId"].get<std::string>();
    else v.selectedClipId = std::nullopt;
    if (j.contains("exportState")) j.at("exportState").get_to(v.exportState);
    else v.exportState = ExportState{};
    if (j.contains("errorMessage") && !j["errorMessage"].is_null()) v.errorMessage = j["errorMessage"].get<std::string>();
    else v.errorMessage = std::nullopt;
}

// ── SessionData ──
void to_json(nlohmann::json& j, const SessionData& s) {
    j = nlohmann::json::object();
    if (s.sessionId.has_value()) j["sessionId"] = *s.sessionId;
    else j["sessionId"] = nullptr;
    if (s.videoPath.has_value()) j["videoPath"] = *s.videoPath;
    else j["videoPath"] = nullptr;
    if (s.videoName.has_value()) j["videoName"] = *s.videoName;
    else j["videoName"] = nullptr;
    j["analysisStatus"] = s.analysisStatus;
    if (s.progress.has_value()) j["progress"] = *s.progress;
    else j["progress"] = nullptr;
    j["clips"] = s.clips;
    if (s.selectedClipId.has_value()) j["selectedClipId"] = *s.selectedClipId;
    else j["selectedClipId"] = nullptr;
    j["exportState"] = s.exportState;
    if (s.errorMessage.has_value()) j["errorMessage"] = *s.errorMessage;
    else j["errorMessage"] = nullptr;
    j["videoLibrary"] = s.videoLibrary;
    j["activeVideoIndex"] = s.activeVideoIndex;
}
void from_json(const nlohmann::json& j, SessionData& s) {
    if (j.contains("sessionId") && !j["sessionId"].is_null()) s.sessionId = j["sessionId"].get<std::string>();
    else s.sessionId = std::nullopt;
    if (j.contains("videoPath") && !j["videoPath"].is_null()) s.videoPath = j["videoPath"].get<std::string>();
    else s.videoPath = std::nullopt;
    if (j.contains("videoName") && !j["videoName"].is_null()) s.videoName = j["videoName"].get<std::string>();
    else s.videoName = std::nullopt;
    j.at("analysisStatus").get_to(s.analysisStatus);
    if (j.contains("progress") && !j["progress"].is_null()) s.progress = j["progress"].get<AnalysisProgress>();
    else s.progress = std::nullopt;
    if (j.contains("clips")) j.at("clips").get_to(s.clips);
    if (j.contains("selectedClipId") && !j["selectedClipId"].is_null()) s.selectedClipId = j["selectedClipId"].get<std::string>();
    else s.selectedClipId = std::nullopt;
    if (j.contains("exportState")) j.at("exportState").get_to(s.exportState);
    else s.exportState = ExportState{};
    if (j.contains("errorMessage") && !j["errorMessage"].is_null()) s.errorMessage = j["errorMessage"].get<std::string>();
    else s.errorMessage = std::nullopt;
    if (j.contains("videoLibrary")) j.at("videoLibrary").get_to(s.videoLibrary);
    if (j.contains("activeVideoIndex")) j.at("activeVideoIndex").get_to(s.activeVideoIndex);
}

// ── Config ──
void to_json(nlohmann::json& j, const Config& c) {
    j = nlohmann::json::object();
    j["pythonWorkerPath"] = c.pythonWorkerPath;
    j["pythonVenvPath"] = c.pythonVenvPath;
    j["ffmpegPath"] = c.ffmpegPath;
    j["httpHost"] = c.httpHost;
    j["httpPort"] = c.httpPort;
    j["outputBaseDir"] = c.outputBaseDir;
}
void from_json(const nlohmann::json& j, Config& c) {
    j.at("pythonWorkerPath").get_to(c.pythonWorkerPath);
    j.at("pythonVenvPath").get_to(c.pythonVenvPath);
    j.at("ffmpegPath").get_to(c.ffmpegPath);
    j.at("httpHost").get_to(c.httpHost);
    j.at("httpPort").get_to(c.httpPort);
    j.at("outputBaseDir").get_to(c.outputBaseDir);
}

}  // namespace badminton

#pragma once

#include <nlohmann/json.hpp>

#include "badminton/session.h"

namespace badminton {

// ── Enum JSON mapping (mirrors Rust serde snake_case) ──

NLOHMANN_JSON_SERIALIZE_ENUM(AnalysisStatus, {
    {AnalysisStatus::Idle, "idle"},
    {AnalysisStatus::Ready, "ready"},
    {AnalysisStatus::Running, "running"},
    {AnalysisStatus::Completed, "completed"},
    {AnalysisStatus::Failed, "failed"},
    {AnalysisStatus::Stopped, "stopped"},
})

NLOHMANN_JSON_SERIALIZE_ENUM(ExportStatus, {
    {ExportStatus::Idle, "idle"},
    {ExportStatus::Running, "running"},
    {ExportStatus::Succeeded, "succeeded"},
    {ExportStatus::Failed, "failed"},
})

// ── Struct JSON mapping (camelCase field names match C++ member names exactly) ──

void to_json(nlohmann::json& j, const AnalysisProgress& p);
void from_json(const nlohmann::json& j, AnalysisProgress& p);

void to_json(nlohmann::json& j, const AnalysisStageTelemetry& t);
void from_json(const nlohmann::json& j, AnalysisStageTelemetry& t);

void to_json(nlohmann::json& j, const AnalysisRuntimeTelemetry& t);
void from_json(const nlohmann::json& j, AnalysisRuntimeTelemetry& t);

void to_json(nlohmann::json& j, const AnalysisSummaryTelemetry& t);
void from_json(const nlohmann::json& j, AnalysisSummaryTelemetry& t);

void to_json(nlohmann::json& j, const ClipSnapshot& c);
void from_json(const nlohmann::json& j, ClipSnapshot& c);

void to_json(nlohmann::json& j, const ExportState& e);
void from_json(const nlohmann::json& j, ExportState& e);

void to_json(nlohmann::json& j, const VideoEntry& v);
void from_json(const nlohmann::json& j, VideoEntry& v);

void to_json(nlohmann::json& j, const SessionData& s);
void from_json(const nlohmann::json& j, SessionData& s);

void to_json(nlohmann::json& j, const Config& c);
void from_json(const nlohmann::json& j, Config& c);

}  // namespace badminton

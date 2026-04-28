#pragma once

#include <optional>
#include <string>

#include <nlohmann/json.hpp>

namespace badminton::ipc {

struct EventEnvelope {
    std::string eventType;
    std::string sessionId;
    nlohmann::json payload;
};

struct ProgressPayload {
    std::string stage;
    std::string message;
    std::optional<uint32_t> current;
    std::optional<uint32_t> total;
    std::optional<float> percent;
};

struct ClipDiscoveredPayload {
    std::string clipId;
    uint32_t sequenceIndex = 0;
    double rawStartTime = 0.0;
    double rawEndTime = 0.0;
    double effectiveStartTime = 0.0;
    double effectiveEndTime = 0.0;
    std::optional<float> confidence;
    std::optional<std::string> label;
};

struct ClipRefinedPayload {
    std::string clipId;
    double effectiveStartTime = 0.0;
    double effectiveEndTime = 0.0;
};

struct AnalysisCompletedPayload {
    uint32_t clipCount = 0;
};

struct AnalysisFailedPayload {
    std::string error;
};

EventEnvelope parseEventLine(const std::string& line);

}  // namespace badminton::ipc

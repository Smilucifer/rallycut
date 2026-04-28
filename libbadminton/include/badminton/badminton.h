#pragma once

#include <functional>
#include <string>
#include <vector>

#include "session.h"

namespace badminton {

// ── Observer callback ──
using SnapshotCallback = std::function<void(const SessionData&)>;

// ── Lifecycle ──
void initialize(const Config& config);
void shutdown();
bool isInitialized();

// ── Session ──
const SessionData& session();
SessionData snapshot();  // deep copy

// ── Actions ──
SessionData selectVideo(const std::string& path);
SessionData addVideo(const std::string& path);
SessionData switchActiveVideo(int index);
SessionData removeVideo(int index);
SessionData clearSelectedVideo();
SessionData startAnalysisForVideo(int index);
void startAnalysis();
void stopAnalysis();

// ── Clip operations ──
void setClipExportChecked(const std::string& clipId, bool checked);
void adjustClipBoundary(const std::string& clipId, double startTime, double endTime);
SessionData removeClip(const std::string& clipId);

// ── Export ──
void exportSelectedClips(const std::string& outputDir,
                         const std::vector<std::string>& clipIds);

// ── Video asset URL (for QMediaPlayer) ──
std::string videoAssetUrl();

// ── Observer pattern (replaces Tauri events + SSE) ──
int subscribeSnapshot(SnapshotCallback callback);
void unsubscribeSnapshot(int handle);

}  // namespace badminton

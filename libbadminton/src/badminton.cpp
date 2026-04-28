#include "badminton/badminton.h"

#include <QDebug>

#include <algorithm>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include <QProcess>
#include <QString>

#include "badminton/json_serializer.h"
#include "runtime.h"

namespace {

void syncActiveToLibrary(const std::shared_ptr<badminton::SessionData>& s) {
    if (s->activeVideoIndex < 0 || static_cast<size_t>(s->activeVideoIndex) >= s->videoLibrary.size()) {
        qWarning() << "[badminton] syncActiveToLibrary: invalid index" << s->activeVideoIndex;
        return;
    }
    auto& entry = s->videoLibrary[s->activeVideoIndex];
    entry.videoPath = s->videoPath.value_or("");
    entry.videoName = s->videoName.value_or("");
    entry.analysisStatus = s->analysisStatus;
    entry.queuedForAnalysis = (s->analysisStatus == badminton::AnalysisStatus::Ready || s->analysisStatus == badminton::AnalysisStatus::Idle)
        ? entry.queuedForAnalysis
        : false;
    entry.progress = s->progress;
    entry.clips = s->clips;
    entry.selectedClipId = s->selectedClipId;
    entry.exportState = s->exportState;
    entry.errorMessage = s->errorMessage;
}

void syncActiveFromLibrary(const std::shared_ptr<badminton::SessionData>& s) {
    if (s->activeVideoIndex < 0 || static_cast<size_t>(s->activeVideoIndex) >= s->videoLibrary.size()) {
        qWarning() << "[badminton] syncActiveFromLibrary: invalid index" << s->activeVideoIndex;
        return;
    }
    const auto& entry = s->videoLibrary[s->activeVideoIndex];
    s->videoPath = entry.videoPath.empty() ? std::optional<std::string>{} : entry.videoPath;
    s->videoName = entry.videoName.empty() ? std::optional<std::string>{} : entry.videoName;
    s->analysisStatus = entry.analysisStatus;
    s->progress = entry.progress;
    s->clips = entry.clips;
    s->selectedClipId = entry.selectedClipId;
    s->exportState = entry.exportState;
    s->errorMessage = entry.errorMessage;
}

}  // namespace

namespace badminton {

void initialize(const Config& config) {
    CoreRuntime::instance().initialize(config);
}

void shutdown() {
    CoreRuntime::instance().shutdown();
}

bool isInitialized() {
    return CoreRuntime::instance().isInitialized();
}

const SessionData& session() {
    return *CoreRuntime::instance().session();
}

SessionData snapshot() {
    auto mutex = CoreRuntime::instance().sessionMutex();
    auto state = CoreRuntime::instance().session();
    std::lock_guard<std::mutex> lock(*mutex);
    return *state;
}

SessionData selectVideo(const std::string& path) {
    return addVideo(path);
}

SessionData addVideo(const std::string& path) {
    auto mutex = CoreRuntime::instance().sessionMutex();
    auto state = CoreRuntime::instance().session();
    {
        std::lock_guard<std::mutex> lock(*mutex);
        auto sep = path.find_last_of("\\/");
        VideoEntry entry;
        entry.videoPath = path;
        entry.videoName = (sep != std::string::npos) ? path.substr(sep + 1) : path;
        entry.analysisStatus = AnalysisStatus::Ready;
        entry.queuedForAnalysis = true;

        state->videoLibrary.push_back(std::move(entry));
        state->activeVideoIndex = static_cast<int>(state->videoLibrary.size()) - 1;
        state->sessionId = std::to_string(std::time(nullptr));
        qDebug() << "[badminton] addVideo:" << path.c_str()
                 << "libSize=" << state->videoLibrary.size()
                 << "activeIdx=" << state->activeVideoIndex;
        syncActiveFromLibrary(state);
    }
    CoreRuntime::instance().notifyObservers();
    return snapshot();
}

SessionData switchActiveVideo(int index) {
    auto mutex = CoreRuntime::instance().sessionMutex();
    auto state = CoreRuntime::instance().session();
    {
        std::lock_guard<std::mutex> lock(*mutex);
        if (index < 0 || static_cast<size_t>(index) >= state->videoLibrary.size()) return snapshot();
        syncActiveToLibrary(state);
        state->activeVideoIndex = index;
        syncActiveFromLibrary(state);
    }
    CoreRuntime::instance().notifyObservers();
    return snapshot();
}

SessionData removeVideo(int index) {
    auto mutex = CoreRuntime::instance().sessionMutex();
    auto state = CoreRuntime::instance().session();
    {
        std::lock_guard<std::mutex> lock(*mutex);
        if (index < 0 || static_cast<size_t>(index) >= state->videoLibrary.size()) return snapshot();
        state->videoLibrary.erase(state->videoLibrary.begin() + index);
        if (state->videoLibrary.empty()) {
            *state = SessionData{};
        } else {
            if (state->activeVideoIndex >= static_cast<int>(state->videoLibrary.size())) {
                state->activeVideoIndex = static_cast<int>(state->videoLibrary.size()) - 1;
            } else if (state->activeVideoIndex > index) {
                state->activeVideoIndex--;
            }
            if (state->activeVideoIndex == index) {
                // removed the active one, the next in line is now active
            }
            syncActiveFromLibrary(state);
        }
    }
    CoreRuntime::instance().notifyObservers();
    return snapshot();
}

SessionData clearSelectedVideo() {
    auto mutex = CoreRuntime::instance().sessionMutex();
    auto state = CoreRuntime::instance().session();
    {
        std::lock_guard<std::mutex> lock(*mutex);
        *state = SessionData{};
    }
    CoreRuntime::instance().notifyObservers();
    return snapshot();
}

SessionData startAnalysisForVideo(int index) {
    auto mutex = CoreRuntime::instance().sessionMutex();
    auto state = CoreRuntime::instance().session();
    {
        std::lock_guard<std::mutex> lock(*mutex);
        if (index < 0 || static_cast<size_t>(index) >= state->videoLibrary.size()) {
            return snapshot();
        }
        syncActiveToLibrary(state);
        state->activeVideoIndex = index;
        syncActiveFromLibrary(state);
    }
    startAnalysis();
    return snapshot();
}

void startAnalysis() {
    auto& runtime = CoreRuntime::instance();
    auto mutex = runtime.sessionMutex();
    auto state = runtime.session();

    PythonWorkerRunner::StartConfig startConfig;
    {
        std::lock_guard<std::mutex> lock(*mutex);
        if (!state->videoPath.has_value()) {
            throw std::runtime_error("No video selected");
        }
        syncActiveToLibrary(state);
        state->analysisStatus = AnalysisStatus::Running;
        if (state->activeVideoIndex >= 0 && static_cast<size_t>(state->activeVideoIndex) < state->videoLibrary.size()) {
            state->videoLibrary[static_cast<size_t>(state->activeVideoIndex)].queuedForAnalysis = false;
        }
        state->progress = std::nullopt;
        state->clips.clear();
        state->errorMessage = std::nullopt;

        const auto& config = runtime.config();
        startConfig.pythonExecutable = config.pythonVenvPath.empty()
            ? "python"
            : config.pythonVenvPath + "/Scripts/python.exe";
        startConfig.workingDirectory = config.pythonWorkerPath;
        startConfig.sessionId = state->sessionId.value_or(std::to_string(std::time(nullptr)));
        startConfig.videoPath = *state->videoPath;
    }

    runtime.notifyObservers();
    runtime.worker().start(startConfig, mutex, state, [&runtime, mutex, state]() {
        {
            std::lock_guard<std::mutex> lock(*mutex);
            syncActiveToLibrary(state);
        }
        runtime.notifyObservers();
    });
}

void stopAnalysis() {
    auto& runtime = CoreRuntime::instance();
    runtime.worker().stop();
    {
        auto mutex = runtime.sessionMutex();
        auto state = runtime.session();
        std::lock_guard<std::mutex> lock(*mutex);
        if (state->analysisStatus == AnalysisStatus::Running) {
            state->analysisStatus = AnalysisStatus::Stopped;
            state->progress = std::nullopt;
        }
        syncActiveToLibrary(state);
    }
    runtime.notifyObservers();
}

void setClipExportChecked(const std::string& clipId, bool checked) {
    auto mutex = CoreRuntime::instance().sessionMutex();
    auto state = CoreRuntime::instance().session();
    {
        std::lock_guard<std::mutex> lock(*mutex);
        for (auto& clip : state->clips) {
            if (clip.clipId == clipId) {
                clip.checkedForExport = checked;
                break;
            }
        }
        syncActiveToLibrary(state);
    }
    CoreRuntime::instance().notifyObservers();
}

void adjustClipBoundary(const std::string& clipId, double startTime, double endTime) {
    auto mutex = CoreRuntime::instance().sessionMutex();
    auto state = CoreRuntime::instance().session();
    {
        std::lock_guard<std::mutex> lock(*mutex);
        for (auto& clip : state->clips) {
            if (clip.clipId == clipId) {
                clip.effectiveStartTime = startTime;
                clip.effectiveEndTime = endTime;
                clip.manuallyAdjusted = true;
                break;
            }
        }
        syncActiveToLibrary(state);
    }
    CoreRuntime::instance().notifyObservers();
}

SessionData removeClip(const std::string& clipId) {
    auto mutex = CoreRuntime::instance().sessionMutex();
    auto state = CoreRuntime::instance().session();
    {
        std::lock_guard<std::mutex> lock(*mutex);
        state->clips.erase(
            std::remove_if(state->clips.begin(), state->clips.end(),
                           [&](const ClipSnapshot& clip) { return clip.clipId == clipId; }),
            state->clips.end());
        if (state->selectedClipId == clipId) {
            state->selectedClipId = std::nullopt;
        }
        state->exportState.exportedClipIds.erase(
            std::remove(state->exportState.exportedClipIds.begin(),
                        state->exportState.exportedClipIds.end(), clipId),
            state->exportState.exportedClipIds.end());
        syncActiveToLibrary(state);
    }
    CoreRuntime::instance().notifyObservers();
    return snapshot();
}

void exportSelectedClips(const std::string& outputDir,
                         const std::vector<std::string>& clipIds) {
    auto& runtime = CoreRuntime::instance();
    auto mutex = runtime.sessionMutex();
    auto state = runtime.session();

    {
        std::lock_guard<std::mutex> lock(*mutex);
        if (outputDir.empty()) {
            state->exportState.status = ExportStatus::Failed;
            state->exportState.errorMessage = "未选择导出目录";
            runtime.notifyObservers();
            return;
        }
        if (clipIds.empty()) {
            state->exportState.status = ExportStatus::Failed;
            state->exportState.errorMessage = "没有可导出的片段";
            runtime.notifyObservers();
            return;
        }
        state->exportState.status = ExportStatus::Running;
        state->exportState.outputDirectory = outputDir;
        state->exportState.exportedClipIds.clear();
        state->exportState.errorMessage = std::nullopt;
    }
    runtime.notifyObservers();

    std::string videoPath;
    std::vector<std::tuple<std::string, double, double>> clipWork;
    {
        std::lock_guard<std::mutex> lock(*mutex);
        videoPath = state->videoPath.value_or("");
        for (const auto& cid : clipIds) {
            auto it = std::find_if(state->clips.begin(), state->clips.end(),
                [&](const ClipSnapshot& c) { return c.clipId == cid; });
            if (it != state->clips.end() && it->effectiveEndTime > it->effectiveStartTime) {
                clipWork.emplace_back(cid, it->effectiveStartTime, it->effectiveEndTime);
            }
        }
    }

    if (videoPath.empty()) {
        std::lock_guard<std::mutex> lock(*mutex);
        state->exportState.status = ExportStatus::Failed;
        state->exportState.errorMessage = "未加载视频文件";
        runtime.notifyObservers();
        return;
    }

    const std::string ffmpegPath = runtime.config().ffmpegPath;

    std::thread([outputDir, videoPath, ffmpegPath, clipWork, mutex, state, &runtime]() {
        for (size_t i = 0; i < clipWork.size(); ++i) {
            const auto& [cid, start, end] = clipWork[i];
            const double duration = end - start;

            const QString outPath = QString::fromStdString(outputDir)
                + QString("/clip_%1_%2.mp4")
                    .arg(i + 1)
                    .arg(QString::fromStdString(cid));

            QProcess ffmpeg;
            ffmpeg.setProgram(QString::fromStdString(ffmpegPath));
            ffmpeg.setArguments({
                QStringLiteral("-y"),
                QStringLiteral("-ss"), QString::number(start, 'f', 3),
                QStringLiteral("-i"), QString::fromStdString(videoPath),
                QStringLiteral("-to"), QString::number(duration, 'f', 3),
                QStringLiteral("-c"), QStringLiteral("copy"),
                QStringLiteral("-avoid_negative_ts"), QStringLiteral("make_zero"),
                outPath,
            });
            ffmpeg.start();
            if (!ffmpeg.waitForStarted(5000)) {
                std::lock_guard<std::mutex> lock(*mutex);
                state->exportState.status = ExportStatus::Failed;
                state->exportState.errorMessage = "无法启动 FFmpeg: " + ffmpeg.errorString().toStdString();
                runtime.notifyObservers();
                return;
            }
            ffmpeg.waitForFinished(60000);

            if (ffmpeg.exitCode() != 0) {
                std::lock_guard<std::mutex> lock(*mutex);
                state->exportState.status = ExportStatus::Failed;
                state->exportState.errorMessage = "FFmpeg 导出失败: "
                    + ffmpeg.readAllStandardError().toStdString();
                runtime.notifyObservers();
                return;
            }

            {
                std::lock_guard<std::mutex> lock(*mutex);
                state->exportState.exportedClipIds.push_back(cid);
            }
            runtime.notifyObservers();
        }

        {
            std::lock_guard<std::mutex> lock(*mutex);
            state->exportState.status = ExportStatus::Succeeded;
        }
        runtime.notifyObservers();
    }).detach();
}

std::string videoAssetUrl() {
    auto s = snapshot();
    return s.videoPath.value_or("");
}

int subscribeSnapshot(SnapshotCallback callback) {
    return CoreRuntime::instance().addObserver(std::move(callback));
}

void unsubscribeSnapshot(int handle) {
    CoreRuntime::instance().removeObserver(handle);
}

}  // namespace badminton

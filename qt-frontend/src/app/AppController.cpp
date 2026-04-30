#include "AppController.h"

#include "core/Log.h"

#include <QFileDialog>
#include <QMetaObject>
#include <QString>
#include <QWidget>

AppController::AppController(QObject* parent)
    : QObject(parent) {
    if (!badminton::isInitialized()) {
        badminton::Config config;
        config.pythonWorkerPath = "D:/ClaudeWorkspace/code/badminton-qt/python";
        config.pythonVenvPath.clear();
        badminton::initialize(config);
    }

    analysisKickTimer_ = new QTimer(this);
    analysisKickTimer_->setSingleShot(true);
    connect(analysisKickTimer_, &QTimer::timeout, this, [this]() {
        maybeStartNextQueuedAnalysis(badminton::snapshot());
    });

    sessionRefreshTimer_ = new QTimer(this);
    sessionRefreshTimer_->setSingleShot(true);
    connect(sessionRefreshTimer_, &QTimer::timeout, this, [this]() {
        syncDisplayedClipsFromPending();
        emit sessionChanged();
        if (displayedClipCount_ < pendingSession_.clips.size()) {
            scheduleDeferredSessionRefresh();
        }
    });

    refreshSnapshot();
    pendingSession_ = session_;
    lastAnalysisStatus_ = session_.analysisStatus;
    subscriptionHandle_ = badminton::subscribeSnapshot([this](const badminton::SessionData& snapshot) {
        QMetaObject::invokeMethod(this, [this, snapshot]() {
            BAD_LOG("ctrl", "observer: nClips=" << snapshot.clips.size()
                << " nVideos=" << snapshot.videoLibrary.size()
                << " activeIdx=" << snapshot.activeVideoIndex);

            const auto previousStatus = lastAnalysisStatus_;
            pendingSession_ = snapshot;
            lastAnalysisStatus_ = snapshot.analysisStatus;

            if (snapshot.analysisStatus == badminton::AnalysisStatus::Running) {
                session_.videoLibrary = snapshot.videoLibrary;
                session_.analysisStatus = snapshot.analysisStatus;
                session_.progress = snapshot.progress;
                session_.analysisTelemetry = snapshot.analysisTelemetry;
                session_.analysisSummary = snapshot.analysisSummary;
                session_.errorMessage = snapshot.errorMessage;
                session_.videoPath = snapshot.videoPath;
                session_.videoName = snapshot.videoName;
                session_.sessionId = snapshot.sessionId;
                session_.selectedClipId = snapshot.selectedClipId;
                session_.exportState = snapshot.exportState;
                session_.clips = snapshot.clips;
                displayedClipCount_ = session_.clips.size();
                emit videoLibraryChanged();
                emit sessionChanged();
            } else {
                session_.videoLibrary = snapshot.videoLibrary;
                session_.analysisStatus = snapshot.analysisStatus;
                session_.progress = snapshot.progress;
                session_.analysisTelemetry = snapshot.analysisTelemetry;
                session_.analysisSummary = snapshot.analysisSummary;
                session_.errorMessage = snapshot.errorMessage;
                session_.videoPath = snapshot.videoPath;
                session_.videoName = snapshot.videoName;
                session_.sessionId = snapshot.sessionId;
                session_.selectedClipId = snapshot.selectedClipId;
                session_.exportState = snapshot.exportState;
                emit videoLibraryChanged();
                if (snapshot.clips.size() > displayedClipCount_) {
                    scheduleDeferredSessionRefresh();
                } else {
                    emit sessionChanged();
                }
            }

            if (previousStatus.has_value()
                && *previousStatus == badminton::AnalysisStatus::Running
                && snapshot.analysisStatus != badminton::AnalysisStatus::Running) {
                scheduleMaybeStartNextQueuedAnalysis();
            }
        });
    });
}

AppController::~AppController() {
    if (analysisKickTimer_) {
        analysisKickTimer_->stop();
    }
    if (sessionRefreshTimer_) {
        sessionRefreshTimer_->stop();
    }
    if (subscriptionHandle_ != 0) {
        badminton::unsubscribeSnapshot(subscriptionHandle_);
        subscriptionHandle_ = 0;
    }
    badminton::stopAnalysis();
    badminton::shutdown();
}

const badminton::SessionData& AppController::session() const {
    return session_;
}

const badminton::ClipSnapshot* AppController::selectedClip() const {
    if (!selectedClipId_.has_value()) {
        return nullptr;
    }
    for (const auto& clip : session_.clips) {
        if (clip.clipId == *selectedClipId_) {
            return &clip;
        }
    }
    return nullptr;
}

void AppController::selectVideo(QWidget* parent) {
    const QString path = QFileDialog::getOpenFileName(
        parent,
        QString::fromUtf8("选择原视频"),
        QString::fromUtf8("D:/ClaudeWorkspace"),
        QString::fromUtf8("视频文件 (*.mp4 *.mov *.mkv *.avi);;所有文件 (*.*)"));
    if (path.isEmpty()) {
        return;
    }
    addVideo(path);
}

void AppController::addVideo(const QString& path) {
    BAD_LOG("ctrl", "addVideo begin:" << path);
    const auto before = badminton::snapshot();
    badminton::addVideo(path.toStdString());
    BAD_LOG("ctrl", "after badminton::addVideo");
    refreshSnapshot();
    BAD_LOG("ctrl", "after refreshSnapshot, videoLibrary=" << session_.videoLibrary.size());
    markQueuedVideo(path);
    BAD_LOG("ctrl", "after markQueuedVideo");

    if (!hasAutoSwitchedFirstVideo_ && before.videoLibrary.empty() && !session_.videoLibrary.empty()) {
        hasAutoSwitchedFirstVideo_ = true;
        selectedClipId_.reset();
        BAD_LOG("ctrl", "emit sessionChanged for first video full refresh");
        emit sessionChanged();
    } else {
        BAD_LOG("ctrl", "emit videoLibraryChanged only");
        emit videoLibraryChanged();
    }

    BAD_LOG("ctrl", "scheduleMaybeStartNextQueuedAnalysis");
    scheduleMaybeStartNextQueuedAnalysis();
}

void AppController::switchVideo(int index) {
    badminton::switchActiveVideo(index);
    selectedClipId_.reset();
}

void AppController::removeVideo(int index) {
    badminton::removeVideo(index);
    selectedClipId_.reset();
}

void AppController::startAnalysis() {
    if (!session_.videoPath.has_value()) {
        return;
    }
    badminton::startAnalysis();
    selectedClipId_.reset();
}

void AppController::selectClip(const QString& clipId) {
    selectedClipId_ = clipId.toStdString();
    emit sessionChanged();
}

void AppController::removeClip(const QString& clipId) {
    badminton::removeClip(clipId.toStdString());
}

void AppController::adjustClipBoundary(const QString& clipId, double startSec, double endSec) {
    badminton::adjustClipBoundary(clipId.toStdString(), startSec, endSec);
}

void AppController::setClipExportChecked(const QString& clipId, bool checked) {
    badminton::setClipExportChecked(clipId.toStdString(), checked);
}

void AppController::exportClips(const QString& outputDir) {
    std::vector<std::string> clipIds;
    for (const auto& clip : session_.clips) {
        if (clip.checkedForExport) {
            clipIds.push_back(clip.clipId);
        }
    }
    badminton::exportSelectedClips(outputDir.toStdString(), clipIds);
}

void AppController::refreshSnapshot() {
    pendingSession_ = badminton::snapshot();
    session_ = pendingSession_;
    displayedClipCount_ = session_.clips.size();
    if (selectedClipId_.has_value()) {
        bool found = false;
        for (const auto& clip : session_.clips) {
            if (clip.clipId == *selectedClipId_) {
                found = true;
                break;
            }
        }
        if (!found) {
            selectedClipId_.reset();
        }
    }
}

void AppController::syncDisplayedClipsFromPending() {
    session_.videoLibrary = pendingSession_.videoLibrary;
    session_.analysisStatus = pendingSession_.analysisStatus;
    session_.progress = pendingSession_.progress;
    session_.analysisTelemetry = pendingSession_.analysisTelemetry;
    session_.analysisSummary = pendingSession_.analysisSummary;
    session_.errorMessage = pendingSession_.errorMessage;
    session_.videoPath = pendingSession_.videoPath;
    session_.videoName = pendingSession_.videoName;
    session_.sessionId = pendingSession_.sessionId;
    session_.selectedClipId = pendingSession_.selectedClipId;
    session_.exportState = pendingSession_.exportState;

    session_.clips = pendingSession_.clips;
    displayedClipCount_ = session_.clips.size();

    if (selectedClipId_.has_value()) {
        bool found = false;
        for (const auto& clip : session_.clips) {
            if (clip.clipId == *selectedClipId_) {
                found = true;
                break;
            }
        }
        if (!found && !session_.clips.empty()) {
            selectedClipId_ = session_.clips.front().clipId;
        }
    }
}

void AppController::markQueuedVideo(const QString& path) {
    for (auto& entry : session_.videoLibrary) {
        if (QString::fromStdString(entry.videoPath) == path) {
            entry.queuedForAnalysis = true;
            break;
        }
    }
}

bool AppController::hasRunningVideo(const badminton::SessionData& snapshot) const {
    for (const auto& entry : snapshot.videoLibrary) {
        if (entry.analysisStatus == badminton::AnalysisStatus::Running) {
            return true;
        }
    }
    return false;
}

std::optional<int> AppController::nextQueuedVideoIndex(const badminton::SessionData& snapshot) const {
    for (size_t i = 0; i < snapshot.videoLibrary.size(); ++i) {
        const auto& entry = snapshot.videoLibrary[i];
        if (entry.queuedForAnalysis && entry.analysisStatus != badminton::AnalysisStatus::Running) {
            return static_cast<int>(i);
        }
    }
    return std::nullopt;
}

void AppController::scheduleMaybeStartNextQueuedAnalysis() {
    if (analysisKickTimer_ && !analysisKickTimer_->isActive()) {
        analysisKickTimer_->start(2500);
    }
}

void AppController::scheduleDeferredSessionRefresh() {
    if (sessionRefreshTimer_ && !sessionRefreshTimer_->isActive()) {
        sessionRefreshTimer_->start(100);
    }
}

void AppController::maybeStartNextQueuedAnalysis(const badminton::SessionData& snapshot) {
    if (hasRunningVideo(snapshot)) {
        return;
    }
    const auto next = nextQueuedVideoIndex(snapshot);
    if (!next.has_value()) {
        return;
    }
    badminton::startAnalysisForVideo(*next);
}

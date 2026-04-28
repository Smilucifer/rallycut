#pragma once

#include <QObject>
#include <QTimer>

#include "badminton/badminton.h"

class QWidget;

class AppController final : public QObject {
    Q_OBJECT

public:
    explicit AppController(QObject* parent = nullptr);
    ~AppController() override;

    const badminton::SessionData& session() const;
    const badminton::ClipSnapshot* selectedClip() const;

public slots:
    void selectVideo(QWidget* parent = nullptr);
    void addVideo(const QString& path);
    void switchVideo(int index);
    void removeVideo(int index);
    void startAnalysis();
    void selectClip(const QString& clipId);
    void removeClip(const QString& clipId);
    void adjustClipBoundary(const QString& clipId, double startSec, double endSec);
    void setClipExportChecked(const QString& clipId, bool checked);
    void exportClips(const QString& outputDir);

signals:
    void sessionChanged();
    void videoLibraryChanged();

private:
    void refreshSnapshot();
    void syncDisplayedClipsFromPending();
    void markQueuedVideo(const QString& path);
    bool hasRunningVideo(const badminton::SessionData& snapshot) const;
    std::optional<int> nextQueuedVideoIndex(const badminton::SessionData& snapshot) const;
    void scheduleMaybeStartNextQueuedAnalysis();
    void scheduleDeferredSessionRefresh();
    void maybeStartNextQueuedAnalysis(const badminton::SessionData& snapshot);

    badminton::SessionData session_;
    badminton::SessionData pendingSession_;
    std::optional<std::string> selectedClipId_;
    int subscriptionHandle_ = 0;
    bool hasAutoSwitchedFirstVideo_ = false;
    std::optional<badminton::AnalysisStatus> lastAnalysisStatus_;
    QTimer* analysisKickTimer_ = nullptr;
    QTimer* sessionRefreshTimer_ = nullptr;
    std::size_t displayedClipCount_ = 0;
};

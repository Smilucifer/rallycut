#pragma once

#include <QFrame>

#include "badminton/session.h"

class QLabel;
class QAudioOutput;
class QMediaPlayer;
class QStackedWidget;
class QVideoWidget;
class QPushButton;
class TimelineSlider;

class PreviewPanel final : public QFrame {
    Q_OBJECT

public:
    explicit PreviewPanel(QWidget* parent = nullptr);
    ~PreviewPanel() override;
    void bindSession(const badminton::SessionData& session, const badminton::ClipSnapshot* selectedClip);
    void stopPlayback();

signals:
    void clipBoundaryAdjusted(double newStartSec, double newEndSec);

private:
    QLabel* modeLabel_ = nullptr;
    QLabel* statLabel_ = nullptr;
    QLabel* aspectLabel_ = nullptr;
    QLabel* emptyTitleLabel_ = nullptr;
    QLabel* emptyMetaLabel_ = nullptr;
    QLabel* timeLabel_ = nullptr;
    QLabel* errorLabel_ = nullptr;
    QAudioOutput* audioOutput_ = nullptr;
    QMediaPlayer* player_ = nullptr;
    QVideoWidget* videoWidget_ = nullptr;
    QStackedWidget* monitorStack_ = nullptr;
    QPushButton* playPauseButton_ = nullptr;
    QPushButton* seekStartButton_ = nullptr;
    QPushButton* seekBackButton_ = nullptr;
    QPushButton* seekForwardButton_ = nullptr;
    QPushButton* seekEndButton_ = nullptr;
    bool hasVideo_ = false;
    bool clipMode_ = false;
    qint64 clipStartMs_ = 0;
    qint64 clipEndMs_ = 0;
    qint64 pendingPreviewPositionMs_ = -1;
    std::string visibleWindowClipId_;
    double visibleWindowStartSec_ = 0.0;
    double visibleWindowEndSec_ = 0.0;

    // Timeline
    std::string clipId_;
    TimelineSlider* timelineSlider_ = nullptr;
};

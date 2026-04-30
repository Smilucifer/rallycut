#include "PreviewPanel.h"
#include "TimelineSlider.h"

#include "core/Log.h"

#include <QAudioOutput>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMediaPlayer>
#include <QPushButton>
#include <QStackedWidget>
#include <QUrl>
#include <QVBoxLayout>
#include <QVideoWidget>
#include <QWidget>

namespace {

QLabel* makeLabel(QWidget* parent, const QString& text, const QString& objectName = {}) {
    auto* label = new QLabel(text, parent);
    if (!objectName.isEmpty()) {
        label->setObjectName(objectName);
    }
    return label;
}

QPushButton* makeButton(QWidget* parent, const QString& text, const QString& objectName = {}) {
    auto* button = new QPushButton(text, parent);
    if (!objectName.isEmpty()) {
        button->setObjectName(objectName);
    }
    button->setCursor(Qt::PointingHandCursor);
    button->setMinimumHeight(34);
    return button;
}

QString formatMillis(qint64 millis) {
    if (millis <= 0) {
        return QString::fromUtf8("00:00.00");
    }
    const qint64 totalSeconds = millis / 1000;
    const qint64 minutes = totalSeconds / 60;
    const qint64 seconds = totalSeconds % 60;
    const qint64 centiseconds = (millis % 1000) / 10;
    return QString::fromUtf8("%1:%2.%3")
        .arg(minutes, 2, 10, QLatin1Char('0'))
        .arg(seconds, 2, 10, QLatin1Char('0'))
        .arg(centiseconds, 2, 10, QLatin1Char('0'));
}

QString formatDurationShortOptional(std::optional<int64_t> millis) {
    if (!millis.has_value()) {
        return QString::fromUtf8("--");
    }
    const qint64 totalSeconds = *millis / 1000;
    return QString::fromUtf8("%1:%2")
        .arg(totalSeconds / 60, 2, 10, QLatin1Char('0'))
        .arg(totalSeconds % 60, 2, 10, QLatin1Char('0'));
}

QString formatDurationShortValue(int64_t millis) {
    return formatDurationShortOptional(std::optional<int64_t>{millis});
}

QString analysisStatusText(badminton::AnalysisStatus status) {
    switch (status) {
    case badminton::AnalysisStatus::Ready:
        return QString::fromUtf8("Ready");
    case badminton::AnalysisStatus::Running:
        return QString::fromUtf8("Running");
    case badminton::AnalysisStatus::Completed:
        return QString::fromUtf8("Completed");
    case badminton::AnalysisStatus::Failed:
        return QString::fromUtf8("Failed");
    case badminton::AnalysisStatus::Stopped:
        return QString::fromUtf8("Stopped");
    default:
        return QString::fromUtf8("Idle");
    }
}

}  // namespace

PreviewPanel::PreviewPanel(QWidget* parent)
    : QFrame(parent) {
    setObjectName("previewPanel");
    setFrameShape(QFrame::NoFrame);

    player_ = new QMediaPlayer(this);
    audioOutput_ = new QAudioOutput(this);
    audioOutput_->setVolume(1.0f);
    audioOutput_->setMuted(false);
    player_->setAudioOutput(audioOutput_);

    videoWidget_ = new QVideoWidget(this);
    player_->setVideoOutput(videoWidget_);

    connect(player_, &QMediaPlayer::positionChanged, this, [this](qint64 position) {
        if (clipMode_) {
            if (position >= clipEndMs_) {
                player_->pause();
                player_->setPosition(clipEndMs_);
                playPauseButton_->setText(QString::fromUtf8("▶"));
            } else if (position < clipStartMs_) {
                player_->setPosition(clipStartMs_);
            }
        }
        timeLabel_->setText(QString::fromUtf8("%1 / %2")
            .arg(formatMillis(player_->position()))
            .arg(formatMillis(player_->duration())));
        if (clipMode_) {
            timelineSlider_->setPlaybackPosition(position / 1000.0);
        }
    });
    connect(player_, &QMediaPlayer::durationChanged, this, [this](qint64 duration) {
        timeLabel_->setText(QString::fromUtf8("%1 / %2")
            .arg(formatMillis(player_->position()))
            .arg(formatMillis(duration)));
        if (pendingPreviewPositionMs_ >= 0 && duration > 0) {
            BAD_LOG("preview", "durationChanged apply pending position=" << pendingPreviewPositionMs_ << " duration=" << duration);
            player_->pause();
            player_->setPosition(pendingPreviewPositionMs_);
            pendingPreviewPositionMs_ = -1;
        }
        if (clipMode_ && duration > 0) {
            timelineSlider_->setDuration(duration / 1000.0);
        }
    });
    connect(player_, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState state) {
        playPauseButton_->setText(state == QMediaPlayer::PlayingState ? QString::fromUtf8("⏸") : QString::fromUtf8("▶"));
    });

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 10, 10, 6);
    layout->setSpacing(10);

    auto* overlay = new QWidget(this);
    overlay->setObjectName("previewOverlay");
    auto* overlayLayout = new QHBoxLayout(overlay);
    overlayLayout->setContentsMargins(2, 0, 2, 1);
    overlayLayout->setSpacing(8);

    auto* leftMeta = new QWidget(overlay);
    auto* leftMetaLayout = new QVBoxLayout(leftMeta);
    leftMetaLayout->setContentsMargins(0, 0, 0, 0);
    leftMetaLayout->setSpacing(1);
    modeLabel_ = makeLabel(leftMeta, QString::fromUtf8("原视频"), "monitorMode");
    leftMetaLayout->addWidget(modeLabel_);

    auto* rightMeta = new QWidget(overlay);
    auto* rightMetaLayout = new QVBoxLayout(rightMeta);
    rightMetaLayout->setContentsMargins(0, 0, 0, 0);
    rightMetaLayout->setSpacing(1);
    statLabel_ = makeLabel(rightMeta, QString::fromUtf8("Monitor"), "monitorStat");
    statLabel_->setAlignment(Qt::AlignRight);
    aspectLabel_ = makeLabel(rightMeta, QString::fromUtf8("16:9 · Idle"), "monitorMeta");
    aspectLabel_->setAlignment(Qt::AlignRight);
    rightMetaLayout->addWidget(statLabel_);
    rightMetaLayout->addWidget(aspectLabel_);

    overlayLayout->addWidget(leftMeta, 1);
    overlayLayout->addWidget(rightMeta, 0);

    auto* frameShell = new QFrame(this);
    frameShell->setObjectName("previewShell");
    auto* shellLayout = new QVBoxLayout(frameShell);
    shellLayout->setContentsMargins(12, 12, 12, 12);
    shellLayout->setSpacing(0);

    auto* frame = new QFrame(frameShell);
    frame->setObjectName("previewMonitor");
    auto* frameLayout = new QVBoxLayout(frame);
    frameLayout->setContentsMargins(0, 0, 0, 0);
    frameLayout->setSpacing(0);

    monitorStack_ = new QStackedWidget(frame);
    monitorStack_->setObjectName("previewMonitorStack");

    auto* emptyState = new QWidget(frame);
    auto* emptyLayout = new QVBoxLayout(emptyState);
    emptyLayout->setContentsMargins(24, 24, 24, 24);
    emptyLayout->setSpacing(10);
    emptyLayout->addStretch();
    emptyTitleLabel_ = makeLabel(emptyState, QString::fromUtf8("等待导入原视频"), "monitorEmptyTitle");
    emptyTitleLabel_->setAlignment(Qt::AlignCenter);
    emptyLayout->addWidget(emptyTitleLabel_);
    emptyMetaLabel_ = makeLabel(emptyState, QString::fromUtf8("QMediaPlayer / QVideoWidget 将接入到这里"), "monitorEmptyMeta");
    emptyMetaLabel_->setAlignment(Qt::AlignCenter);
    emptyLayout->addWidget(emptyMetaLabel_);
    emptyLayout->addStretch();

    monitorStack_->addWidget(emptyState);
    monitorStack_->addWidget(videoWidget_);
    frameLayout->addWidget(monitorStack_);
    shellLayout->addWidget(frame);

    auto* controlShell = new QFrame(this);
    controlShell->setObjectName("transportBar");
    auto* controlShellLayout = new QVBoxLayout(controlShell);
    controlShellLayout->setContentsMargins(18, 8, 18, 10);
    controlShellLayout->setSpacing(7);

    timelineSlider_ = new TimelineSlider(controlShell);
    timelineSlider_->setVisible(false);
    connect(timelineSlider_, &TimelineSlider::clipBoundaryChanged, this, [this](double startSec, double endSec) {
        clipStartMs_ = static_cast<qint64>(startSec * 1000.0);
        clipEndMs_ = static_cast<qint64>(endSec * 1000.0);
        emit clipBoundaryAdjusted(startSec, endSec);
    });
    connect(timelineSlider_, &TimelineSlider::seekRequested, this, [this](double posSec) {
        player_->setPosition(static_cast<qint64>(posSec * 1000.0));
    });
    controlShellLayout->addWidget(timelineSlider_);

    auto* transport = new QWidget(controlShell);
    auto* transportLayout = new QHBoxLayout(transport);
    transportLayout->setContentsMargins(0, 2, 0, 0);
    transportLayout->setSpacing(10);

    seekStartButton_ = makeButton(transport, QString::fromUtf8("|◀"), "transportButton");
    connect(seekStartButton_, &QPushButton::clicked, this, [this]() {
        if (!hasVideo_) return;
        player_->setPosition(clipMode_ ? clipStartMs_ : 0);
    });
    transportLayout->addWidget(seekStartButton_);

    seekBackButton_ = makeButton(transport, QString::fromUtf8("-5s"), "transportButton");
    connect(seekBackButton_, &QPushButton::clicked, this, [this]() {
        if (!hasVideo_) return;
        const qint64 lower = clipMode_ ? clipStartMs_ : 0;
        player_->setPosition(qMax(lower, player_->position() - 5000));
    });
    transportLayout->addWidget(seekBackButton_);

    playPauseButton_ = makeButton(transport, QString::fromUtf8("▶"), "transportButtonPrimary");
    connect(playPauseButton_, &QPushButton::clicked, this, [this]() {
        if (!hasVideo_) {
            return;
        }
        if (player_->playbackState() == QMediaPlayer::PlayingState) {
            player_->pause();
        } else {
            if (clipMode_ && player_->position() >= clipEndMs_) {
                player_->setPosition(clipStartMs_);
            }
            player_->play();
        }
    });
    transportLayout->addWidget(playPauseButton_);

    seekForwardButton_ = makeButton(transport, QString::fromUtf8("+5s"), "transportButton");
    connect(seekForwardButton_, &QPushButton::clicked, this, [this]() {
        if (!hasVideo_) return;
        const qint64 upper = clipMode_ ? clipEndMs_ : player_->duration();
        player_->setPosition(qMin(upper, player_->position() + 5000));
    });
    transportLayout->addWidget(seekForwardButton_);

    seekEndButton_ = makeButton(transport, QString::fromUtf8("▶|"), "transportButton");
    connect(seekEndButton_, &QPushButton::clicked, this, [this]() {
        if (!hasVideo_) return;
        player_->setPosition(clipMode_ ? clipEndMs_ : player_->duration());
    });
    transportLayout->addWidget(seekEndButton_);

    transportLayout->addSpacing(6);
    transportLayout->addStretch();
    timeLabel_ = makeLabel(transport, QString::fromUtf8("00:00.00 / 00:00.00"), "transportTimeLabel");
    transportLayout->addWidget(timeLabel_);

    controlShellLayout->addWidget(transport);

    layout->addWidget(overlay, 0);
    layout->addWidget(frameShell, 1);
    layout->addWidget(controlShell, 0);
}

PreviewPanel::~PreviewPanel() {
    stopPlayback();
}

void PreviewPanel::stopPlayback() {
    if (player_) {
        player_->stop();
        player_->setSource(QUrl());
    }
    if (audioOutput_) {
        audioOutput_->setMuted(true);
        audioOutput_->setVolume(0.0f);
    }
}

void PreviewPanel::bindSession(const badminton::SessionData& session, const badminton::ClipSnapshot* selectedClip) {
    hasVideo_ = session.videoName.has_value() && session.videoPath.has_value();
    clipMode_ = selectedClip != nullptr;
    clipId_ = clipMode_ ? selectedClip->clipId : std::string{};
    clipStartMs_ = clipMode_ ? static_cast<qint64>(selectedClip->effectiveStartTime * 1000.0) : 0;
    clipEndMs_ = clipMode_ ? static_cast<qint64>(selectedClip->effectiveEndTime * 1000.0) : 0;

    BAD_LOG("preview", "bindSession: hasVideo=" << hasVideo_ << " clipMode=" << clipMode_
        << " clipId=" << clipId_ << " timelineVis=" << clipMode_);

    modeLabel_->setText(clipMode_ ? QString::fromUtf8("片段预览") : (hasVideo_ ? QString::fromUtf8("原视频") : QString::fromUtf8("空闲")));
    statLabel_->setText(QString::fromUtf8("Monitor"));
    aspectLabel_->setText(QString::fromUtf8("16:9 · %1").arg(analysisStatusText(session.analysisStatus)));
    emptyTitleLabel_->setText(hasVideo_ ? QString::fromUtf8("视频已加载") : QString::fromUtf8("等待导入原视频"));
    emptyMetaLabel_->setText(hasVideo_
        ? QString::fromUtf8("可使用底部播放控件预览当前内容")
        : QString::fromUtf8("QMediaPlayer / QVideoWidget 将接入到这里"));

    if (session.errorMessage.has_value() && !session.errorMessage->empty()) {
        emptyMetaLabel_->setText(QString::fromStdString(*session.errorMessage));
    }

    timelineSlider_->setVisible(clipMode_);
    const bool clipChanged = visibleWindowClipId_ != clipId_;
    if (clipMode_) {
        const double durationSec = player_->duration() / 1000.0;
        const double totalSec = durationSec > 0.0 ? durationSec : (clipEndMs_ / 1000.0 + 60.0);
        const double clipStartSec = clipStartMs_ / 1000.0;
        const double clipEndSec = clipEndMs_ / 1000.0;
        if (clipChanged) {
            visibleWindowClipId_ = clipId_;
            visibleWindowStartSec_ = qMax(0.0, clipStartSec - 5.0);
            visibleWindowEndSec_ = qMin(totalSec, clipEndSec + 5.0);
        }
        timelineSlider_->setDuration(totalSec);
        timelineSlider_->setVisibleRange(visibleWindowStartSec_, visibleWindowEndSec_);
        timelineSlider_->setClipRange(clipStartSec, clipEndSec);
        timelineSlider_->setPlaybackPosition(player_->position() / 1000.0);
    } else {
        visibleWindowClipId_.clear();
    }

    seekStartButton_->setEnabled(hasVideo_);
    seekBackButton_->setEnabled(hasVideo_);
    playPauseButton_->setEnabled(hasVideo_);
    seekForwardButton_->setEnabled(hasVideo_);
    seekEndButton_->setEnabled(hasVideo_);

    if (hasVideo_) {
        const auto url = QUrl::fromLocalFile(QString::fromStdString(*session.videoPath));
        const qint64 targetPosition = clipMode_ ? clipStartMs_ : 0;
        BAD_LOG("preview", "hasVideo bind sourceChanged=" << (player_->source() != url)
            << " targetPosition=" << targetPosition);
        if (player_->source() != url) {
            pendingPreviewPositionMs_ = targetPosition;
            BAD_LOG("preview", "setSource pending=" << pendingPreviewPositionMs_);
            player_->setSource(url);
        } else if (clipMode_) {
            pendingPreviewPositionMs_ = -1;
        }
        audioOutput_->setMuted(false);
        audioOutput_->setVolume(1.0f);
        monitorStack_->setCurrentWidget(videoWidget_);
        if (clipMode_ && player_->playbackState() != QMediaPlayer::PlayingState) {
            if (clipChanged && (player_->position() < clipStartMs_ || player_->position() > clipEndMs_)) {
                player_->setPosition(clipStartMs_);
            }
        }
    } else {
        pendingPreviewPositionMs_ = -1;
        player_->stop();
        player_->setSource(QUrl());
        monitorStack_->setCurrentIndex(0);
        playPauseButton_->setText(QString::fromUtf8("▶"));
    }

    timeLabel_->setText(QString::fromUtf8("%1 / %2")
        .arg(formatMillis(player_->position()))
        .arg(formatMillis(player_->duration())));
}

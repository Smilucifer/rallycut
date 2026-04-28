#include "ActionBar.h"

#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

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

QString analysisStatusText(badminton::AnalysisStatus status) {
    switch (status) {
    case badminton::AnalysisStatus::Ready:
        return QString::fromUtf8("待识别");
    case badminton::AnalysisStatus::Running:
        return QString::fromUtf8("识别中");
    case badminton::AnalysisStatus::Completed:
        return QString::fromUtf8("识别完成");
    case badminton::AnalysisStatus::Failed:
        return QString::fromUtf8("识别失败");
    case badminton::AnalysisStatus::Stopped:
        return QString::fromUtf8("已停止");
    default:
        return QString::fromUtf8("未开始");
    }
}

QString formatDuration(qint64 seconds) {
    return QString::fromUtf8("%1:%2")
        .arg(seconds / 60, 2, 10, QLatin1Char('0'))
        .arg(seconds % 60, 2, 10, QLatin1Char('0'));
}

}  // namespace

ActionBar::ActionBar(QWidget* parent)
    : QFrame(parent) {
    setObjectName("actionBarPanel");
    setFrameShape(QFrame::NoFrame);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(14, 10, 14, 10);
    layout->setSpacing(12);

    auto* left = new QFrame(this);
    left->setObjectName("actionMetaBlock");
    auto* leftLayout = new QHBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(12);

    auto* statusBar = new QFrame(left);
    statusBar->setObjectName("rowAccentBarActive");
    statusBar->setFixedWidth(4);
    leftLayout->addWidget(statusBar);

    auto* statusText = new QWidget(left);
    auto* statusTextLayout = new QVBoxLayout(statusText);
    statusTextLayout->setContentsMargins(0, 0, 0, 0);
    statusTextLayout->setSpacing(4);
    primaryLabel_ = makeLabel(statusText, QString::fromUtf8("原视频模式"), "actionPrimary");
    secondaryLabel_ = makeLabel(statusText, QString::fromUtf8("未选择视频"), "actionSecondary");
    errorLabel_ = makeLabel(statusText, QString(), "errorLabel");
    errorLabel_->setVisible(false);
    errorLabel_->setWordWrap(true);
    statusTextLayout->addWidget(primaryLabel_);
    statusTextLayout->addWidget(secondaryLabel_);
    statusTextLayout->addWidget(errorLabel_);
    leftLayout->addWidget(statusText, 1);

    auto* right = new QFrame(this);
    right->setObjectName("actionExportBlock");
    auto* rightLayout = new QHBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(10);

    auto* exportMeta = new QWidget(right);
    auto* exportMetaLayout = new QVBoxLayout(exportMeta);
    exportMetaLayout->setContentsMargins(0, 0, 0, 0);
    exportMetaLayout->setSpacing(1);
    exportMetaLayout->addWidget(makeLabel(exportMeta, QString::fromUtf8("导出工作流"), "actionHint"));
    exportStatusLabel_ = makeLabel(exportMeta, QString::fromUtf8("导出未开始"), "actionPrimary");
    exportMetaLayout->addWidget(exportStatusLabel_);

    auto* buttonGroup = new QFrame(right);
    buttonGroup->setObjectName("actionButtonGroup");
    auto* buttonLayout = new QHBoxLayout(buttonGroup);
    buttonLayout->setContentsMargins(0, 0, 0, 0);
    buttonLayout->setSpacing(8);

    folderButton_ = makeButton(buttonGroup, QString::fromUtf8("🗁 导出目录"), "folderButton");
    folderButton_->setMinimumWidth(150);
    exportButton_ = makeButton(buttonGroup, QString::fromUtf8("⇪ 开始导出"), "exportButton");
    exportButton_->setMinimumWidth(112);
    exportButton_->setEnabled(false);

    connect(folderButton_, &QPushButton::clicked, this, [this]() {
        const QString dir = QFileDialog::getExistingDirectory(this,
            QString::fromUtf8("选择导出目录"),
            outputDir_.isEmpty() ? QString() : outputDir_);
        if (!dir.isEmpty()) {
            outputDir_ = dir;
            folderButton_->setText(QString::fromUtf8("🗁 %1").arg(outputDir_));
            exportButton_->setEnabled(true);
        }
    });
    connect(exportButton_, &QPushButton::clicked, this, [this]() {
        if (!outputDir_.isEmpty()) {
            emit exportRequested(outputDir_);
        }
    });

    rightLayout->addWidget(exportMeta, 0, Qt::AlignVCenter);
    buttonLayout->addWidget(folderButton_, 0, Qt::AlignVCenter);
    buttonLayout->addWidget(exportButton_, 0, Qt::AlignVCenter);
    rightLayout->addWidget(buttonGroup, 0, Qt::AlignVCenter);

    elapsedTimer_ = new QTimer(this);
    elapsedTimer_->setInterval(1000);
    connect(elapsedTimer_, &QTimer::timeout, this, [this]() {
        updateRunningText();
    });

    layout->addWidget(left, 1);
    layout->addStretch(1);
    right->setMinimumWidth(500);
    layout->addWidget(right, 0, Qt::AlignRight | Qt::AlignVCenter);
}

void ActionBar::bindSession(const badminton::SessionData& session) {
    primaryLabel_->setText(QString::fromUtf8("原视频模式 · %1").arg(analysisStatusText(session.analysisStatus)));
    currentProgress_ = session.progress;

    if (session.videoName.has_value()) {
        secondaryLabel_->setText(QString::fromStdString(*session.videoName));
    } else {
        secondaryLabel_->setText(QString::fromUtf8("未选择视频"));
    }

    switch (session.analysisStatus) {
    case badminton::AnalysisStatus::Running:
        if (!elapsedTimer_->isActive()) {
            analysisTimer_.start();
            frozenSecs_ = 0;
            elapsedTimer_->start();
        }
        updateRunningText();
        break;
    case badminton::AnalysisStatus::Completed:
    case badminton::AnalysisStatus::Failed:
    case badminton::AnalysisStatus::Stopped:
        if (elapsedTimer_->isActive()) {
            frozenSecs_ = analysisTimer_.elapsed() / 1000;
            elapsedTimer_->stop();
        }
        break;
    default:
        if (elapsedTimer_->isActive()) {
            elapsedTimer_->stop();
        }
        frozenSecs_ = 0;
        break;
    }

    if (session.analysisStatus == badminton::AnalysisStatus::Running) {
        updateRunningText();
    } else if (session.analysisStatus == badminton::AnalysisStatus::Completed) {
        primaryLabel_->setText(QString::fromUtf8("原视频模式 · 识别完成 %1").arg(formatDuration(frozenSecs_)));
    } else if (session.analysisStatus == badminton::AnalysisStatus::Failed) {
        primaryLabel_->setText(QString::fromUtf8("原视频模式 · 识别失败 %1").arg(formatDuration(frozenSecs_)));
    } else if (session.analysisStatus == badminton::AnalysisStatus::Stopped) {
        primaryLabel_->setText(QString::fromUtf8("原视频模式 · 已停止 %1").arg(formatDuration(frozenSecs_)));
    } else {
        primaryLabel_->setText(QString::fromUtf8("原视频模式 · %1").arg(analysisStatusText(session.analysisStatus)));
    }

    const bool canExport = session.analysisStatus == badminton::AnalysisStatus::Completed
        && !session.clips.empty() && !outputDir_.isEmpty()
        && session.exportState.status != badminton::ExportStatus::Running;
    exportButton_->setEnabled(canExport);

    switch (session.exportState.status) {
    case badminton::ExportStatus::Running:
        exportStatusLabel_->setText(QString::fromUtf8("导出中"));
        break;
    case badminton::ExportStatus::Succeeded:
        exportStatusLabel_->setText(QString::fromUtf8("导出完成"));
        break;
    case badminton::ExportStatus::Failed:
        exportStatusLabel_->setText(QString::fromUtf8("导出失败"));
        break;
    default:
        exportStatusLabel_->setText(QString::fromUtf8("导出未开始"));
        break;
    }

    if (session.exportState.errorMessage.has_value() && !session.exportState.errorMessage->empty()) {
        errorLabel_->setText(QString::fromStdString(*session.exportState.errorMessage));
        errorLabel_->setVisible(true);
    } else if (session.errorMessage.has_value() && !session.errorMessage->empty()) {
        errorLabel_->setText(QString::fromStdString(*session.errorMessage));
        errorLabel_->setVisible(true);
    } else {
        errorLabel_->clear();
        errorLabel_->setVisible(false);
    }
}

void ActionBar::updateRunningText() {
    const qint64 elapsedSec = analysisTimer_.isValid() ? analysisTimer_.elapsed() / 1000 : 0;
    QString detail = QString::fromUtf8("已用 %1").arg(formatDuration(elapsedSec));

    if (currentProgress_.has_value()) {
        const auto& progress = *currentProgress_;
        if (progress.percent.has_value()) {
            const double percent = std::max(0.0f, std::min(100.0f, *progress.percent));
            detail += QString::fromUtf8(" · %1%").arg(percent, 0, 'f', 0);
            if (percent > 0.1 && percent < 99.9) {
                const auto estimatedTotal = static_cast<qint64>(elapsedSec / (percent / 100.0));
                const auto remaining = std::max<qint64>(0, estimatedTotal - elapsedSec);
                detail += QString::fromUtf8(" · 预计剩余 %1").arg(formatDuration(remaining));
            }
        }
        if (!progress.message.empty()) {
            detail += QString::fromUtf8(" · %1").arg(QString::fromStdString(progress.message));
        }
    } else {
        detail += QString::fromUtf8(" · 正在准备");
    }

    primaryLabel_->setText(QString::fromUtf8("原视频模式 · 识别中"));
    secondaryLabel_->setText(detail);
}

#include "VideoLibraryPanel.h"

#include "core/Log.h"

#include <QEvent>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWidget>

namespace {

QPushButton* makeButton(QWidget* parent, const QString& text, const QString& objectName = {}) {
    auto* button = new QPushButton(text, parent);
    if (!objectName.isEmpty()) {
        button->setObjectName(objectName);
    }
    button->setCursor(Qt::PointingHandCursor);
    button->setMinimumHeight(34);
    return button;
}

QString analysisStatusText(const badminton::VideoEntry& entry) {
    if (entry.analysisStatus == badminton::AnalysisStatus::Running) {
        return QString::fromUtf8("分析中");
    }
    if (entry.queuedForAnalysis) {
        return QString::fromUtf8("等待分析");
    }
    switch (entry.analysisStatus) {
    case badminton::AnalysisStatus::Ready:
        return QString::fromUtf8("待分析");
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

}  // namespace

VideoLibraryPanel::VideoLibraryPanel(QWidget* parent)
    : QFrame(parent) {
    setObjectName("videoLibraryPanel");
    setFrameShape(QFrame::NoFrame);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto* header = new QWidget(this);
    header->setObjectName("videoLibraryPanelHeader");
    auto* headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(16, 14, 16, 10);
    headerLayout->setSpacing(8);
    auto* titleLabel = new QLabel(QString::fromUtf8("视频库"), header);
    titleLabel->setObjectName("panelTitle");
    headerLayout->addWidget(titleLabel);
    headerLayout->addStretch();
    layout->addWidget(header);

    auto* body = new QWidget(this);
    body->setObjectName("videoLibraryPanelBody");
    auto* bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(10, 2, 10, 10);
    bodyLayout->setSpacing(6);

    importButton_ = makeButton(body, QString::fromUtf8("📁 导入原视频"), "toolbarButton");
    connect(importButton_, &QPushButton::clicked, this, [this]() {
        const QStringList paths = QFileDialog::getOpenFileNames(
            this,
            QString::fromUtf8("选择原视频（可多选）"),
            QString(),
            QString::fromUtf8("视频文件 (*.mp4 *.mov *.mkv *.avi);;所有文件 (*.*)"));
        if (paths.isEmpty()) return;
        for (const QString& path : paths) {
            emit videoImportRequested(path);
        }
    });
    bodyLayout->addWidget(importButton_);

    scrollArea_ = new QScrollArea(body);
    scrollArea_->setObjectName("videoLibraryScroll");
    scrollArea_->setWidgetResizable(true);
    scrollArea_->setFrameShape(QFrame::NoFrame);
    scrollArea_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    listBody_ = new QWidget;
    listBody_->setObjectName("videoLibraryListBody");
    listLayout_ = new QVBoxLayout(listBody_);
    listLayout_->setContentsMargins(0, 4, 0, 0);
    listLayout_->setSpacing(2);
    listLayout_->addStretch();
    scrollArea_->setWidget(listBody_);

    emptyLabel_ = new QLabel(QString::fromUtf8("暂无视频 · 点击上方按钮导入"), listBody_);
    emptyLabel_->setObjectName("rowMeta");
    emptyLabel_->setAlignment(Qt::AlignCenter);
    emptyLabel_->setContentsMargins(0, 20, 0, 20);
    listLayout_->insertWidget(0, emptyLabel_);

    bodyLayout->addWidget(scrollArea_, 1);
    layout->addWidget(body);
}

void VideoLibraryPanel::bindSession(const badminton::SessionData& session) {
    rebuildVideoList(session);
}

bool VideoLibraryPanel::eventFilter(QObject* obj, QEvent* event) {
    if (event->type() == QEvent::MouseButtonPress) {
        auto* mouseEvent = static_cast<QMouseEvent*>(event);
        if (mouseEvent->button() == Qt::LeftButton) {
            QVariant prop = obj->property("videoIndex");
            if (prop.isValid()) {
                emit videoSwitchRequested(prop.toInt());
                return true;
            }
        }
    }
    return QFrame::eventFilter(obj, event);
}

void VideoLibraryPanel::rebuildVideoList(const badminton::SessionData& session) {
    BAD_LOG("video", "rebuildVideoList: n=" << session.videoLibrary.size()
        << " activeIdx=" << session.activeVideoIndex
        << " layoutCount=" << listLayout_->count());
    // Remove old video rows (skip emptyLabel_ and stretch)
    while (listLayout_->count() > 2) {
        const int idx = listLayout_->count() - 2;
        auto* item = listLayout_->takeAt(idx);
        if (item->widget() && item->widget() != emptyLabel_) {
            item->widget()->removeEventFilter(this);
            item->widget()->deleteLater();
        }
        delete item;
    }

    if (session.videoLibrary.empty()) {
        emptyLabel_->setVisible(true);
        return;
    }
    emptyLabel_->setVisible(false);

    const bool showRemove = session.videoLibrary.size() > 1;

    for (size_t i = 0; i < session.videoLibrary.size(); ++i) {
        const auto& entry = session.videoLibrary[i];
        const bool isActive = static_cast<int>(i) == session.activeVideoIndex;

        auto* row = new QFrame(listBody_);
        row->setObjectName(isActive ? "videoSourceRowActive" : "videoSourceRow");
        row->setCursor(Qt::PointingHandCursor);
        row->setProperty("videoIndex", static_cast<int>(i));
        row->installEventFilter(this);

        auto* rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 0, 0, 0);
        rowLayout->setSpacing(0);

        auto* accentBar = new QFrame(row);
        accentBar->setObjectName(isActive ? "rowAccentBarActive" : "rowAccentBar");
        accentBar->setFixedWidth(3);
        rowLayout->addWidget(accentBar);

        auto* contentShell = new QWidget(row);
        contentShell->setObjectName("rowContentShell");
        auto* contentLayout = new QHBoxLayout(contentShell);
        contentLayout->setContentsMargins(11, 8, 8, 8);
        contentLayout->setSpacing(6);

        auto* textBlock = new QWidget(contentShell);
        auto* textLayout = new QVBoxLayout(textBlock);
        textLayout->setContentsMargins(0, 0, 0, 0);
        textLayout->setSpacing(2);

        auto* nameLabel = new QLabel(QString::fromStdString(entry.videoName), textBlock);
        nameLabel->setObjectName("rowTitle");
        textLayout->addWidget(nameLabel);

        auto* metaLabel = new QLabel(
            QString::fromUtf8("%1").arg(analysisStatusText(entry)),
            textBlock);
        metaLabel->setObjectName("rowMeta");
        textLayout->addWidget(metaLabel);

        contentLayout->addWidget(textBlock, 1);

        if (showRemove) {
            auto* removeBtn = new QPushButton(QString::fromUtf8("✕"), contentShell);
            removeBtn->setObjectName("rowRemoveButton");
            removeBtn->setCursor(Qt::PointingHandCursor);
            removeBtn->setFixedSize(24, 24);
            removeBtn->setFlat(true);
            const int idx = static_cast<int>(i);
            connect(removeBtn, &QPushButton::clicked, this, [this, idx]() {
                emit videoRemoveRequested(idx);
            });
            contentLayout->addWidget(removeBtn);
        }

        rowLayout->addWidget(contentShell, 1);
        listLayout_->insertWidget(listLayout_->count() - 1, row);
    }
    BAD_LOG("video", "rebuildVideoList done: layoutCount=" << listLayout_->count());
}

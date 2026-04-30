#include "MainWindow.h"

#include "../app/AppController.h"
#include "actions/ActionBar.h"
#include "clips/ClipListPanel.h"
#include "preview/PreviewPanel.h"
#include "video/VideoLibraryPanel.h"

#include <QCloseEvent>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPalette>
#include <QPushButton>
#include <QScrollArea>
#include <QSplitter>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

QLabel* MainWindow::buildSectionLabel(const QString& text, const QString& objectName) {
    auto* label = new QLabel(text);
    if (!objectName.isEmpty()) {
        label->setObjectName(objectName);
    }
    return label;
}

QPushButton* MainWindow::buildGhostButton(const QString& text, const QString& objectName) {
    auto* button = new QPushButton(text);
    if (!objectName.isEmpty()) {
        button->setObjectName(objectName);
    }
    button->setCursor(Qt::PointingHandCursor);
    button->setMinimumHeight(34);
    return button;
}

QWidget* MainWindow::buildPanel(const QString& title, const QString& objectName, bool withBodyScrollArea) {
    auto* panel = new QFrame;
    panel->setObjectName(objectName);
    panel->setFrameShape(QFrame::NoFrame);

    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto* header = new QWidget(panel);
    header->setObjectName(objectName + "Header");
    auto* headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(16, 14, 16, 10);
    headerLayout->setSpacing(8);

    auto* titleLabel = buildSectionLabel(title, "panelTitle");
    headerLayout->addWidget(titleLabel);
    headerLayout->addStretch();
    layout->addWidget(header);

    if (withBodyScrollArea) {
        auto* scroll = new QScrollArea(panel);
        scroll->setObjectName(objectName + "Scroll");
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

        auto* body = new QWidget;
        body->setObjectName(objectName + "Body");
        auto* bodyLayout = new QVBoxLayout(body);
        bodyLayout->setContentsMargins(10, 2, 10, 10);
        bodyLayout->setSpacing(4);
        bodyLayout->addStretch();
        scroll->setWidget(body);
        layout->addWidget(scroll);
    } else {
        auto* body = new QWidget(panel);
        body->setObjectName(objectName + "Body");
        auto* bodyLayout = new QVBoxLayout(body);
        bodyLayout->setContentsMargins(10, 2, 10, 10);
        bodyLayout->setSpacing(8);
        bodyLayout->addStretch();
        layout->addWidget(body);
    }

    return panel;
}

QFrame* MainWindow::buildVideoLibraryPanel() {
    videoLibraryPanel_ = new VideoLibraryPanel;
    return videoLibraryPanel_;
}

QFrame* MainWindow::buildClipListPanel() {
    clipListPanel_ = new ClipListPanel;
    return clipListPanel_;
}

QFrame* MainWindow::buildPreviewPanel() {
    previewPanel_ = new PreviewPanel;
    return previewPanel_;
}

QFrame* MainWindow::buildActionBarPanel() {
    actionBar_ = new ActionBar;
    return actionBar_;
}

QPushButton* MainWindow::buildTitleBarButton(const QString& text, const QString& objectName) {
    auto* button = new QPushButton(text);
    button->setObjectName(objectName);
    button->setCursor(Qt::PointingHandCursor);
    button->setFixedSize(34, 24);
    button->setFocusPolicy(Qt::NoFocus);
    return button;
}

QWidget* MainWindow::buildTitleBar() {
    auto* titleBar = new QWidget(this);
    titleBar->setObjectName("windowTitleBar");
    titleBar->installEventFilter(this);

    auto* layout = new QHBoxLayout(titleBar);
    layout->setContentsMargins(14, 10, 10, 10);
    layout->setSpacing(10);

    auto* brandDot = new QFrame(titleBar);
    brandDot->setObjectName("titleBrandDot");
    brandDot->setFixedSize(16, 16);
    brandDot->installEventFilter(this);
    layout->addWidget(brandDot, 0, Qt::AlignVCenter);

    auto* appTitle = new QLabel(QString::fromUtf8("RallyCut"), titleBar);
    appTitle->setObjectName("windowTitleText");
    appTitle->installEventFilter(this);
    layout->addWidget(appTitle, 0, Qt::AlignVCenter);

    layout->addSpacing(18);

    titleModeLabel_ = new QLabel(QString::fromUtf8("原视频预览"), titleBar);
    titleModeLabel_->setObjectName("windowModeLabel");
    titleModeLabel_->installEventFilter(this);
    layout->addWidget(titleModeLabel_, 0, Qt::AlignVCenter);

    titleDetailLabel_ = new QLabel(QString::fromUtf8("未选择视频"), titleBar);
    titleDetailLabel_->setObjectName("windowDetailLabel");
    titleDetailLabel_->installEventFilter(this);
    layout->addWidget(titleDetailLabel_, 0, Qt::AlignVCenter);

    layout->addStretch();

    minimizeButton_ = buildTitleBarButton(QString::fromUtf8("—"), "titleBarButton");
    maximizeButton_ = buildTitleBarButton(QString::fromUtf8("□"), "titleBarButton");
    closeButton_ = buildTitleBarButton(QString::fromUtf8("×"), "titleBarCloseButton");

    connect(minimizeButton_, &QPushButton::clicked, this, &QWidget::showMinimized);
    connect(maximizeButton_, &QPushButton::clicked, this, [this]() {
        isMaximized() ? showNormal() : showMaximized();
        updateWindowStateButtons();
    });
    connect(closeButton_, &QPushButton::clicked, this, &QWidget::close);

    layout->addWidget(minimizeButton_);
    layout->addWidget(maximizeButton_);
    layout->addWidget(closeButton_);

    return titleBar;
}

void MainWindow::applyTheme() {
    setStyleSheet(R"(
        QMainWindow {
            background: #151515;
            color: rgba(255,255,255,0.96);
        }
        #rootFrame {
            background: #151515;
        }
        #windowTitleBar {
            background: #1a1a1a;
            border-bottom: 1px solid rgba(255,255,255,0.06);
        }
        #titleBrandDot {
            border: 2px solid #60CDFF;
            border-radius: 8px;
            background: transparent;
        }
        #windowTitleText {
            color: rgba(255,255,255,0.98);
            font-size: 13px;
            font-weight: 700;
        }
        #windowModeLabel {
            color: rgba(255,255,255,0.96);
            font-size: 12px;
            font-weight: 700;
        }
        #windowDetailLabel {
            color: rgba(255,255,255,0.55);
            font-size: 11px;
            font-weight: 500;
        }
        #titleBarButton,
        #titleBarCloseButton {
            background: transparent;
            color: rgba(255,255,255,0.7);
            border: 1px solid rgba(255,255,255,0.08);
            border-radius: 4px;
            padding: 0;
        }
        #titleBarButton:hover {
            background: rgba(255,255,255,0.06);
            border-color: rgba(255,255,255,0.14);
            color: rgba(255,255,255,0.96);
        }
        #titleBarCloseButton:hover {
            background: rgba(214,70,84,0.22);
            border-color: rgba(255,255,255,0.14);
            color: white;
        }
        QSplitter::handle {
            background: rgba(255,255,255,0.04);
        }
        #leftContainer {
            background: #1d1d1d;
            border-right: 1px solid rgba(255,255,255,0.06);
        }
        #rightContainer {
            background: #171717;
        }
        #videoLibraryPanel,
        #clipsPanel,
        #clipsPanelViewport,
        #clipsPanelBody {
            background: transparent;
            border: none;
        }
        #videoLibraryPanelHeader,
        #clipsPanelHeader {
            background: transparent;
            border: none;
        }
        #previewPanel {
            background: transparent;
        }
        #previewShell,
        #transportBar,
        #actionBarPanel,
        #timelineSlider {
            background: #232323;
            border: 1px solid rgba(255,255,255,0.07);
            border-radius: 8px;
        }
        #previewMonitor {
            background: #080808;
            border: 1px solid rgba(255,255,255,0.05);
            border-radius: 4px;
        }
        #panelTitle {
            color: rgba(255,255,255,0.66);
            font-size: 11px;
            font-weight: 700;
            letter-spacing: 0.4px;
        }
        #toolbarButton {
            background: #252525;
            color: rgba(255,255,255,0.96);
            border: 1px solid rgba(255,255,255,0.08);
            border-radius: 4px;
            padding: 7px 12px;
            text-align: left;
            font-size: 12px;
            font-weight: 600;
        }
        #toolbarButton:hover {
            background: #2a2a2a;
            border-color: rgba(255,255,255,0.14);
        }
        #videoSourceRow,
        #videoSourceRowActive,
        #clipListItem,
        #clipListItemActive {
            background: transparent;
            border: 1px solid transparent;
            border-radius: 6px;
        }
        #rowContentShell {
            background: transparent;
            border-radius: 6px;
        }
        #rowAccentBar {
            background: transparent;
            border-radius: 0 2px 2px 0;
        }
        #rowAccentBarActive {
            background: #60CDFF;
            border-radius: 0 2px 2px 0;
        }
        #videoSourceRow:hover,
        #clipListItem:hover {
            background: rgba(255,255,255,0.03);
        }
        #videoSourceRowActive,
        #clipListItemActive {
            background: #2a2a2a;
            border: 1px solid rgba(255,255,255,0.08);
        }
        #rowTitle,
        #actionPrimary {
            color: rgba(255,255,255,0.98);
            font-size: 12px;
            font-weight: 700;
        }
        #rowMeta,
        #actionSecondary,
        #actionHint,
        #exportStatusLabel,
        #transportTimeLabel,
        #monitorMeta,
        #monitorEmptyMeta {
            color: rgba(255,255,255,0.62);
            font-size: 10px;
        }
        #actionHint {
            color: rgba(255,255,255,0.48);
            font-size: 9px;
            letter-spacing: 0.2px;
        }
        #errorLabel {
            color: #f38ba8;
            font-size: 11px;
        }
        #monitorMode {
            color: rgba(255,255,255,0.98);
            font-size: 13px;
            font-weight: 700;
        }
        #monitorStat {
            color: rgba(255,255,255,0.58);
            font-size: 10px;
            font-weight: 600;
            letter-spacing: 0.3px;
        }
        #monitorEmptyTitle {
            color: rgba(255,255,255,0.86);
            font-size: 22px;
            font-weight: 600;
        }
        #transportButton,
        #transportButtonPrimary,
        #folderButton,
        #exportButton,
        #primaryCtaButton {
            background: #252525;
            color: rgba(255,255,255,0.96);
            border: 1px solid rgba(255,255,255,0.08);
            border-radius: 4px;
            padding: 7px 12px;
            font-size: 11px;
            min-height: 32px;
        }
        #folderButton {
            text-align: left;
            padding-left: 12px;
            padding-right: 12px;
        }
        #exportButton {
            min-width: 118px;
        }
        #transportButton {
            min-width: 38px;
            max-width: 38px;
            padding: 0;
            font-size: 11px;
            font-weight: 600;
        }
        #transportButtonPrimary {
            min-width: 46px;
            max-width: 46px;
            min-height: 46px;
            max-height: 46px;
            border-radius: 23px;
            padding: 0;
            font-size: 15px;
        }
        #transportButton:hover,
        #folderButton:hover {
            background: #2b2b2b;
            border-color: rgba(255,255,255,0.14);
        }
        #transportButtonPrimary,
        #primaryCtaButton,
        #exportButton,
        #clipCheckBox::indicator:checked {
            background: #60CDFF;
            color: #081018;
            border: 1px solid rgba(255,255,255,0.14);
            font-weight: 700;
        }
        #transportButtonPrimary:hover,
        #primaryCtaButton:hover,
        #exportButton:hover {
            background: #7dd8ff;
            border-color: rgba(255,255,255,0.22);
        }
        #actionMetaBlock,
        #actionPrimaryBlock,
        #actionExportBlock {
            background: transparent;
            border: none;
        }
        #clipCheckBox {
            spacing: 0px;
        }
        #clipCheckBox::indicator {
            width: 16px;
            height: 16px;
            border-radius: 4px;
            border: 1px solid rgba(255,255,255,0.22);
            background: rgba(255,255,255,0.04);
        }
        #clipCheckBox::indicator:hover {
            border-color: rgba(255,255,255,0.36);
        }
        #rowRemoveButton {
            background: transparent;
            color: rgba(255,255,255,0.28);
            border: none;
            font-size: 12px;
            font-weight: 600;
        }
        #rowRemoveButton:hover {
            color: #f38ba8;
            background: rgba(243,139,168,0.12);
            border-radius: 4px;
        }
        QScrollArea {
            background: transparent;
            border: none;
        }
        QScrollArea > QWidget > QWidget {
            background: transparent;
        }
        QScrollBar:vertical {
            background: transparent;
            width: 8px;
            margin: 4px 2px 4px 0;
        }
        QScrollBar::handle:vertical {
            background: rgba(255,255,255,0.14);
            min-height: 30px;
            border-radius: 4px;
        }
        QScrollBar::handle:vertical:hover {
            background: rgba(255,255,255,0.22);
        }
        QScrollBar::add-line:vertical,
        QScrollBar::sub-line:vertical,
        QScrollBar::add-page:vertical,
        QScrollBar::sub-page:vertical {
            background: none;
            border: none;
            height: 0;
        }
    )");
}

void MainWindow::syncFromController() {
    const auto& session = controller_->session();
    const auto* selectedClip = controller_->selectedClip();

    if (selectedClip) {
        titleModeLabel_->setText(QString::fromUtf8("片段预览"));
        titleDetailLabel_->setText(QString::fromUtf8("切片 %1 · %2 → %3")
            .arg(selectedClip->sequenceIndex + 1)
            .arg(selectedClip->effectiveStartTime, 0, 'f', 2)
            .arg(selectedClip->effectiveEndTime, 0, 'f', 2));
    } else if (session.videoName.has_value()) {
        titleModeLabel_->setText(QString::fromUtf8("原视频预览"));
        titleDetailLabel_->setText(QString::fromStdString(*session.videoName));
    } else {
        titleModeLabel_->setText(QString::fromUtf8("原视频预览"));
        titleDetailLabel_->setText(QString::fromUtf8("未选择视频"));
    }

    if (videoLibraryPanel_) {
        videoLibraryPanel_->bindSession(session);
    }
    if (clipListPanel_) {
        clipListPanel_->bindSession(session, selectedClip ? std::optional<std::string>(selectedClip->clipId) : std::nullopt);
    }
    if (previewPanel_) {
        previewPanel_->bindSession(session, selectedClip);
    }
    if (actionBar_) {
        actionBar_->bindSession(session);
    }
}

void MainWindow::updateWindowStateButtons() {
    if (maximizeButton_) {
        maximizeButton_->setText(isMaximized() ? QString::fromUtf8("❐") : QString::fromUtf8("□"));
    }
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (previewPanel_) {
        previewPanel_->stopPlayback();
    }
    QMainWindow::closeEvent(event);
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
    if (titleBar_ && (watched == titleBar_ || titleBar_->isAncestorOf(qobject_cast<QWidget*>(watched)))) {
        auto* mouseEvent = dynamic_cast<QMouseEvent*>(event);
        if (mouseEvent && event->type() == QEvent::MouseButtonDblClick && mouseEvent->button() == Qt::LeftButton) {
            isMaximized() ? showNormal() : showMaximized();
            updateWindowStateButtons();
            return true;
        }
        if (mouseEvent && event->type() == QEvent::MouseButtonPress && mouseEvent->button() == Qt::LeftButton) {
            if (auto* widget = qobject_cast<QWidget*>(watched)) {
                if (widget == minimizeButton_ || widget == maximizeButton_ || widget == closeButton_) {
                    return QMainWindow::eventFilter(watched, event);
                }
            }
            draggingWindow_ = true;
            dragOffset_ = mouseEvent->globalPosition().toPoint() - frameGeometry().topLeft();
            return true;
        }
        if (mouseEvent && event->type() == QEvent::MouseMove && draggingWindow_ && !isMaximized()) {
            move(mouseEvent->globalPosition().toPoint() - dragOffset_);
            return true;
        }
        if (event->type() == QEvent::MouseButtonRelease) {
            draggingWindow_ = false;
            return true;
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent) {
    controller_ = new AppController(this);

    setWindowTitle(QString::fromUtf8("RallyCut"));
    resize(1440, 900);
    setMinimumSize(1200, 760);
    setWindowFlags(windowFlags() | Qt::FramelessWindowHint);

    auto* root = new QWidget(this);
    root->setObjectName("rootFrame");
    auto* rootLayout = new QVBoxLayout(root);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    titleBar_ = buildTitleBar();
    rootLayout->addWidget(titleBar_);

    auto* contentArea = new QWidget(root);
    contentArea->setObjectName("contentArea");
    auto* contentLayout = new QHBoxLayout(contentArea);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(0);

    auto* splitter = new QSplitter(Qt::Horizontal, contentArea);
    splitter->setChildrenCollapsible(false);
    splitter->setHandleWidth(1);

    auto* left = new QWidget(splitter);
    left->setObjectName("leftContainer");
    auto* leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(0);
    leftLayout->addWidget(buildVideoLibraryPanel(), 2);
    leftLayout->addWidget(buildClipListPanel(), 3);

    auto* right = new QWidget(splitter);
    right->setObjectName("rightContainer");
    auto* rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(12, 12, 12, 12);
    rightLayout->setSpacing(12);
    rightLayout->addWidget(buildPreviewPanel(), 1);
    rightLayout->addWidget(buildActionBarPanel(), 0);

    splitter->addWidget(left);
    splitter->addWidget(right);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({295, 1145});

    contentLayout->addWidget(splitter);
    rootLayout->addWidget(contentArea, 1);
    setCentralWidget(root);
    applyTheme();
    updateWindowStateButtons();

    QPalette palette = this->palette();
    palette.setColor(QPalette::Window, QColor("#151515"));
    palette.setColor(QPalette::WindowText, QColor("#f5f6f8"));
    setPalette(palette);

    connect(controller_, &AppController::sessionChanged, this, &MainWindow::syncFromController);
    connect(controller_, &AppController::videoLibraryChanged, this, &MainWindow::syncFromController);
    connect(videoLibraryPanel_, &VideoLibraryPanel::selectVideoRequested, controller_, &AppController::selectVideo);
    connect(videoLibraryPanel_, &VideoLibraryPanel::videoImportRequested, controller_, &AppController::addVideo);
    connect(videoLibraryPanel_, &VideoLibraryPanel::videoSwitchRequested, controller_, &AppController::switchVideo);
    connect(videoLibraryPanel_, &VideoLibraryPanel::videoRemoveRequested, controller_, &AppController::removeVideo);
    connect(clipListPanel_, &ClipListPanel::clipSelected, controller_, &AppController::selectClip);
    connect(clipListPanel_, &ClipListPanel::clipRemoveRequested, controller_, &AppController::removeClip);

    connect(previewPanel_, &PreviewPanel::clipBoundaryAdjusted, this, [this](double startSec, double endSec) {
        const auto* clip = controller_->selectedClip();
        if (clip) {
            controller_->adjustClipBoundary(QString::fromStdString(clip->clipId), startSec, endSec);
            syncFromController();
        }
    });
    connect(clipListPanel_, &ClipListPanel::clipExportCheckChanged, controller_, &AppController::setClipExportChecked);
    connect(actionBar_, &ActionBar::exportRequested, controller_, &AppController::exportClips);
    syncFromController();
}

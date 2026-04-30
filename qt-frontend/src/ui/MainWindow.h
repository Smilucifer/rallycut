#pragma once

#include <QFrame>
#include <QMainWindow>
#include <QPoint>

class ActionBar;
class AppController;
class ClipListPanel;
class PreviewPanel;
class VideoLibraryPanel;
class QLabel;
class QPushButton;
class QVBoxLayout;
class QWidget;

class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void closeEvent(QCloseEvent* event) override;

private:
    QWidget* buildPanel(const QString& title, const QString& objectName, bool withBodyScrollArea = false);
    QFrame* buildVideoLibraryPanel();
    QFrame* buildClipListPanel();
    QFrame* buildPreviewPanel();
    QFrame* buildActionBarPanel();
    QWidget* buildTitleBar();
    QLabel* buildSectionLabel(const QString& text, const QString& objectName = {});
    QPushButton* buildGhostButton(const QString& text, const QString& objectName = {});
    QPushButton* buildTitleBarButton(const QString& text, const QString& objectName);
    void applyTheme();
    void syncFromController();
    void updateWindowStateButtons();

    AppController* controller_ = nullptr;
    VideoLibraryPanel* videoLibraryPanel_ = nullptr;
    ClipListPanel* clipListPanel_ = nullptr;
    PreviewPanel* previewPanel_ = nullptr;
    ActionBar* actionBar_ = nullptr;
    QWidget* titleBar_ = nullptr;
    QLabel* titleModeLabel_ = nullptr;
    QLabel* titleDetailLabel_ = nullptr;
    QPushButton* minimizeButton_ = nullptr;
    QPushButton* maximizeButton_ = nullptr;
    QPushButton* closeButton_ = nullptr;
    bool draggingWindow_ = false;
    QPoint dragOffset_;
};

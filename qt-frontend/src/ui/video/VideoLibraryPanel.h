#pragma once

#include <QFrame>
#include <QScrollArea>

#include "badminton/session.h"

class QLabel;
class QPushButton;
class QVBoxLayout;

class VideoLibraryPanel final : public QFrame {
    Q_OBJECT

public:
    explicit VideoLibraryPanel(QWidget* parent = nullptr);
    void bindSession(const badminton::SessionData& session);

protected:
    bool eventFilter(QObject* obj, QEvent* event) override;

signals:
    void selectVideoRequested(QWidget* parent);
    void videoImportRequested(const QString& path);
    void videoSwitchRequested(int index);
    void videoRemoveRequested(int index);

private:
    void rebuildVideoList(const badminton::SessionData& session);

    QScrollArea* scrollArea_ = nullptr;
    QWidget* listBody_ = nullptr;
    QVBoxLayout* listLayout_ = nullptr;
    QPushButton* importButton_ = nullptr;
    QLabel* emptyLabel_ = nullptr;
};

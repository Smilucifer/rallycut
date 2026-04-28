#pragma once

#include <QFrame>

#include "badminton/session.h"

class QScrollArea;
class QWidget;
class QVBoxLayout;

class ClipListPanel final : public QFrame {
    Q_OBJECT

public:
    explicit ClipListPanel(QWidget* parent = nullptr);
    void bindSession(const badminton::SessionData& session, const std::optional<std::string>& selectedClipId);

signals:
    void clipSelected(const QString& clipId);
    void clipRemoveRequested(const QString& clipId);
    void clipExportCheckChanged(const QString& clipId, bool checked);

private:
    QWidget* buildListBody();

    QWidget* listBody_ = nullptr;
    QVBoxLayout* listLayout_ = nullptr;
};

#pragma once

#include <QElapsedTimer>
#include <QFrame>

#include "badminton/session.h"

class QLabel;
class QPushButton;
class QTimer;

class ActionBar final : public QFrame {
    Q_OBJECT

public:
    explicit ActionBar(QWidget* parent = nullptr);
    void bindSession(const badminton::SessionData& session);

signals:
    void exportRequested(const QString& outputDir);

private:
    void updateRunningText();

    QLabel* primaryLabel_ = nullptr;
    QLabel* secondaryLabel_ = nullptr;
    QLabel* exportStatusLabel_ = nullptr;
    QLabel* errorLabel_ = nullptr;
    QPushButton* folderButton_ = nullptr;
    QPushButton* exportButton_ = nullptr;
    QString outputDir_;

    QTimer* elapsedTimer_ = nullptr;
    QElapsedTimer analysisTimer_;
    qint64 frozenSecs_ = 0;
    std::optional<badminton::AnalysisProgress> currentProgress_;
};

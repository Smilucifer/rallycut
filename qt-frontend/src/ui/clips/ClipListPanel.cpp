#include "ClipListPanel.h"

#include <optional>

#include <QCheckBox>
#include <QFrame>
#include <QObject>
#include <QPushButton>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QWidget>

namespace {

class ClickableClipRow final : public QFrame {
public:
    explicit ClickableClipRow(const QString& clipId, QWidget* parent = nullptr)
        : QFrame(parent), clipId_(clipId) {}

    std::function<void(const QString&)> onClick;

protected:
    void mousePressEvent(QMouseEvent* event) override {
        QFrame::mousePressEvent(event);
        if (event->button() == Qt::LeftButton && onClick) {
            onClick(clipId_);
        }
    }

private:
    QString clipId_;
};

QLabel* makeLabel(QWidget* parent, const QString& text, const QString& objectName) {
    auto* label = new QLabel(text, parent);
    label->setObjectName(objectName);
    return label;
}

QWidget* makeClipRow(QWidget* parent,
                     const QString& clipId,
                     const QString& title,
                     const QString& meta,
                     bool active,
                     bool checkedForExport,
                     std::function<void(const QString&)> onClick,
                     std::function<void(const QString&)> onRemove = {},
                     std::function<void(const QString&, bool)> onCheckChanged = {}) {
    auto* row = new ClickableClipRow(clipId, parent);
    row->setObjectName(active ? "clipListItemActive" : "clipListItem");
    row->setCursor(Qt::PointingHandCursor);
    row->onClick = std::move(onClick);
    auto* rowLayout = new QHBoxLayout(row);
    rowLayout->setContentsMargins(0, 0, 0, 0);
    rowLayout->setSpacing(0);

    auto* accentBar = new QFrame(row);
    accentBar->setObjectName(active ? "rowAccentBarActive" : "rowAccentBar");
    accentBar->setFixedWidth(3);
    rowLayout->addWidget(accentBar);

    auto* contentShell = new QWidget(row);
    contentShell->setObjectName("rowContentShell");
    auto* contentLayout = new QHBoxLayout(contentShell);
    contentLayout->setContentsMargins(11, 7, 12, 7);
    contentLayout->setSpacing(8);

    if (onCheckChanged) {
        auto* checkBox = new QCheckBox(contentShell);
        checkBox->setObjectName("clipCheckBox");
        checkBox->setChecked(checkedForExport);
        checkBox->setFocusPolicy(Qt::NoFocus);
        QObject::connect(checkBox, &QCheckBox::toggled, row, [onCheckChanged, clipId](bool checked) {
            onCheckChanged(clipId, checked);
        });
        contentLayout->addWidget(checkBox);
    }

    auto* textBlock = new QWidget(contentShell);
    auto* textLayout = new QVBoxLayout(textBlock);
    textLayout->setContentsMargins(0, 0, 0, 0);
    textLayout->setSpacing(2);
    textLayout->addWidget(makeLabel(textBlock, title, "rowTitle"));
    textLayout->addWidget(makeLabel(textBlock, meta, "rowMeta"));
    contentLayout->addWidget(textBlock, 1);

    if (onRemove) {
        auto* removeBtn = new QPushButton(QString::fromUtf8("✕"), contentShell);
        removeBtn->setObjectName("rowRemoveButton");
        removeBtn->setCursor(Qt::PointingHandCursor);
        removeBtn->setFixedSize(24, 24);
        removeBtn->setFlat(true);
        QObject::connect(removeBtn, &QPushButton::clicked, row, [onRemove, clipId]() {
            onRemove(clipId);
        });
        contentLayout->addWidget(removeBtn);
    }
    rowLayout->addWidget(contentShell, 1);
    return row;
}

}  // namespace

QWidget* ClipListPanel::buildListBody() {
    listBody_ = new QWidget;
    listBody_->setObjectName("clipsPanelBody");
    listLayout_ = new QVBoxLayout(listBody_);
    listLayout_->setContentsMargins(10, 2, 10, 10);
    listLayout_->setSpacing(4);
    listLayout_->addStretch();
    return listBody_;
}

ClipListPanel::ClipListPanel(QWidget* parent)
    : QFrame(parent) {
    setObjectName("clipsPanel");
    setFrameShape(QFrame::NoFrame);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto* header = new QWidget(this);
    header->setObjectName("clipsPanelHeader");
    auto* headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(16, 14, 16, 10);
    headerLayout->setSpacing(8);
    headerLayout->addWidget(makeLabel(header, QString::fromUtf8("切片列表"), "panelTitle"));
    headerLayout->addStretch();
    layout->addWidget(header);

    auto* scroll = new QScrollArea(this);
    scroll->setObjectName("clipsPanelScroll");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->viewport()->setObjectName("clipsPanelViewport");
    scroll->setWidget(buildListBody());
    layout->addWidget(scroll);

    bindSession(badminton::SessionData{}, std::nullopt);
}

void ClipListPanel::bindSession(const badminton::SessionData& session, const std::optional<std::string>& selectedClipId) {
    while (listLayout_->count() > 0) {
        auto* item = listLayout_->takeAt(0);
        if (auto* widget = item->widget()) {
            widget->deleteLater();
        }
        delete item;
    }

    if (session.clips.empty()) {
        listLayout_->addWidget(makeClipRow(listBody_, QString(), QString::fromUtf8("暂无切片"), QString::fromUtf8("开始识别后切片会出现在这里"), false, false, {}));
        listLayout_->addStretch();
        return;
    }

    for (size_t i = 0; i < session.clips.size(); ++i) {
        const auto& clip = session.clips[i];
        const auto title = QString::fromUtf8("切片 %1").arg(clip.sequenceIndex + 1);
        const auto meta = QString::fromUtf8("%1 → %2")
            .arg(clip.effectiveStartTime, 0, 'f', 2)
            .arg(clip.effectiveEndTime, 0, 'f', 2);
        const bool active = selectedClipId.has_value() && clip.clipId == *selectedClipId;
        listLayout_->addWidget(makeClipRow(listBody_, QString::fromStdString(clip.clipId), title, meta, active,
            clip.checkedForExport,
            [this](const QString& clipId) { emit clipSelected(clipId); },
            [this](const QString& clipId) { emit clipRemoveRequested(clipId); },
            [this](const QString& clipId, bool checked) { emit clipExportCheckChanged(clipId, checked); }));
    }
    listLayout_->addStretch();
}

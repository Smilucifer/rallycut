#pragma once

#include <QWidget>

class TimelineSlider final : public QWidget {
    Q_OBJECT

public:
    explicit TimelineSlider(QWidget* parent = nullptr);

    void setDuration(double totalSeconds);
    void setVisibleRange(double startSec, double endSec);
    void setClipRange(double startSec, double endSec);
    void setPlaybackPosition(double positionSec);

signals:
    void clipBoundaryChanged(double newStartSec, double newEndSec);
    void seekRequested(double positionSec);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    enum class DragTarget { None, PreHandle, PostHandle, Cursor };

    int pixelFromTime(double timeSec) const;
    double timeFromPixel(int pixel) const;

    double totalDuration_ = 0.0;
    double visibleStartSec_ = 0.0;
    double visibleEndSec_ = 0.0;
    double clipStartSec_ = 0.0;
    double clipEndSec_ = 0.0;
    double cursorSec_ = 0.0;

    DragTarget dragTarget_ = DragTarget::None;
    bool boundaryDirty_ = false;

    static constexpr int padding_ = 24;
    static constexpr int trackHeight_ = 2;
    static constexpr int handleWidth_ = 6;
    static constexpr int handleHitMargin_ = 14;
    static constexpr int cursorWidth_ = 8;
};

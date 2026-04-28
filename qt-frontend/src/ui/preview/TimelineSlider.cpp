#include "TimelineSlider.h"

#include <QMouseEvent>
#include <QPainter>
#include <algorithm>

TimelineSlider::TimelineSlider(QWidget* parent)
    : QWidget(parent) {
    setObjectName("timelineSlider");
    setMinimumHeight(48);
    setMaximumHeight(48);
    setCursor(Qt::ArrowCursor);
    setMouseTracking(true);
}

void TimelineSlider::setDuration(double totalSeconds) {
    totalDuration_ = totalSeconds;
    if (visibleEndSec_ <= visibleStartSec_) {
        visibleStartSec_ = 0.0;
        visibleEndSec_ = totalSeconds;
    }
    update();
}

void TimelineSlider::setVisibleRange(double startSec, double endSec) {
    visibleStartSec_ = std::max(0.0, startSec);
    visibleEndSec_ = std::max(visibleStartSec_ + 0.1, endSec);
    if (totalDuration_ > 0.0) {
        visibleEndSec_ = std::min(visibleEndSec_, totalDuration_);
    }
    update();
}

void TimelineSlider::setClipRange(double startSec, double endSec) {
    if (dragTarget_ == DragTarget::PreHandle || dragTarget_ == DragTarget::PostHandle) {
        return;
    }
    clipStartSec_ = startSec;
    clipEndSec_ = endSec;
    cursorSec_ = std::clamp(cursorSec_, clipStartSec_, clipEndSec_);
    update();
}

void TimelineSlider::setPlaybackPosition(double positionSec) {
    cursorSec_ = std::clamp(positionSec, clipStartSec_, clipEndSec_);
    update();
}

int TimelineSlider::pixelFromTime(double timeSec) const {
    const double visibleSpan = visibleEndSec_ - visibleStartSec_;
    if (visibleSpan <= 0.0) return padding_;
    const double fraction = (timeSec - visibleStartSec_) / visibleSpan;
    return padding_ + static_cast<int>(fraction * (width() - 2 * padding_));
}

double TimelineSlider::timeFromPixel(int pixel) const {
    const int usableWidth = width() - 2 * padding_;
    if (usableWidth <= 0) return visibleStartSec_;
    const double fraction = static_cast<double>(pixel - padding_) / usableWidth;
    const double timeSec = visibleStartSec_ + fraction * (visibleEndSec_ - visibleStartSec_);
    return std::clamp(timeSec, visibleStartSec_, visibleEndSec_);
}

void TimelineSlider::resizeEvent(QResizeEvent*) {
    update();
}

void TimelineSlider::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const int w = width();
    const int h = height();
    const int trackY = 12;
    const int labelY = 34;

    const int prePx = pixelFromTime(clipStartSec_);
    const int postPx = pixelFromTime(clipEndSec_);
    const int curPx = pixelFromTime(cursorSec_);

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 18));
    p.drawRoundedRect(QRectF(padding_, trackY, w - 2 * padding_, trackHeight_), 1.0, 1.0);

    p.setBrush(QColor(96, 205, 255, 225));
    p.drawRoundedRect(QRectF(prePx, trackY, qMax(1, postPx - prePx), trackHeight_), 1.0, 1.0);

    const QColor handleBase(96, 205, 255);
    const QColor handleHover(125, 216, 255);
    const bool preHovered = dragTarget_ == DragTarget::PreHandle;
    const bool postHovered = dragTarget_ == DragTarget::PostHandle;

    p.setBrush(preHovered ? handleHover : handleBase);
    p.drawRoundedRect(QRectF(prePx - 1, trackY - 7, 2, 16), 1.0, 1.0);
    p.drawEllipse(QPointF(prePx, trackY + 1.0), 4.0, 4.0);

    p.setBrush(postHovered ? handleHover : handleBase);
    p.drawRoundedRect(QRectF(postPx - 1, trackY - 7, 2, 16), 1.0, 1.0);
    p.drawEllipse(QPointF(postPx, trackY + 1.0), 4.0, 4.0);

    p.setBrush(QColor(96, 205, 255));
    p.drawEllipse(QPointF(curPx, trackY + 1.0), 5.0, 5.0);

    p.setPen(QColor(245, 246, 248, 120));
    QFont font = p.font();
    font.setPixelSize(10);
    p.setFont(font);

    auto fmt = [](double sec) -> QString {
        const int totalSec = static_cast<int>(sec);
        const int m = totalSec / 60;
        const int s = totalSec % 60;
        return QString::fromUtf8("%1:%2")
            .arg(m, 2, 10, QLatin1Char('0'))
            .arg(s, 2, 10, QLatin1Char('0'));
    };

    p.drawText(QPointF(prePx - 6, labelY), fmt(clipStartSec_));
    p.drawText(QPointF(postPx - 32, labelY), fmt(clipEndSec_));
}

void TimelineSlider::mousePressEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton) return;
    if (totalDuration_ <= 0.0) return;

    const int mx = event->position().x();
    const int prePx = pixelFromTime(clipStartSec_);
    const int postPx = pixelFromTime(clipEndSec_);
    const int curPx = pixelFromTime(cursorSec_);

    if (std::abs(mx - prePx) <= handleHitMargin_) {
        dragTarget_ = DragTarget::PreHandle;
        boundaryDirty_ = false;
        setCursor(Qt::SplitHCursor);
        grabMouse();
        event->accept();
    } else if (std::abs(mx - postPx) <= handleHitMargin_) {
        dragTarget_ = DragTarget::PostHandle;
        boundaryDirty_ = false;
        setCursor(Qt::SplitHCursor);
        grabMouse();
        event->accept();
    } else if (mx >= prePx && mx <= postPx) {
        if (std::abs(mx - curPx) <= handleHitMargin_) {
            dragTarget_ = DragTarget::Cursor;
            setCursor(Qt::SizeHorCursor);
            grabMouse();
            event->accept();
        } else {
            const double newTime = timeFromPixel(mx);
            cursorSec_ = std::clamp(newTime, clipStartSec_, clipEndSec_);
            emit seekRequested(cursorSec_);
            update();
            event->accept();
        }
    }
}

void TimelineSlider::mouseMoveEvent(QMouseEvent* event) {
    const int mx = event->position().x();
    const int prePx = pixelFromTime(clipStartSec_);
    const int postPx = pixelFromTime(clipEndSec_);
    const int curPx = pixelFromTime(cursorSec_);

    if (dragTarget_ == DragTarget::None) {
        if (std::abs(mx - prePx) <= handleHitMargin_ || std::abs(mx - postPx) <= handleHitMargin_) {
            setCursor(Qt::SplitHCursor);
        } else if (mx >= prePx && mx <= postPx) {
            setCursor(std::abs(mx - curPx) <= handleHitMargin_ ? Qt::SizeHorCursor : Qt::PointingHandCursor);
        } else {
            setCursor(Qt::ArrowCursor);
        }
        return;
    }

    if (dragTarget_ == DragTarget::PreHandle) {
        double newStart = timeFromPixel(mx);
        newStart = std::clamp(newStart, 0.0, clipEndSec_ - 0.1);
        if (newStart != clipStartSec_) {
            clipStartSec_ = newStart;
            if (cursorSec_ < clipStartSec_) cursorSec_ = clipStartSec_;
            boundaryDirty_ = true;
            update();
        }
    } else if (dragTarget_ == DragTarget::PostHandle) {
        double newEnd = timeFromPixel(mx);
        const double maxEnd = totalDuration_ > 0.0 ? totalDuration_ : clipEndSec_ + 60.0;
        newEnd = std::clamp(newEnd, clipStartSec_ + 0.1, maxEnd);
        if (newEnd != clipEndSec_) {
            clipEndSec_ = newEnd;
            if (cursorSec_ > clipEndSec_) cursorSec_ = clipEndSec_;
            boundaryDirty_ = true;
            update();
        }
    } else if (dragTarget_ == DragTarget::Cursor) {
        double newCursor = timeFromPixel(mx);
        newCursor = std::clamp(newCursor, clipStartSec_, clipEndSec_);
        if (newCursor != cursorSec_) {
            cursorSec_ = newCursor;
            emit seekRequested(cursorSec_);
            update();
        }
    }
}

void TimelineSlider::mouseReleaseEvent(QMouseEvent* event) {
    const bool commitBoundary =
        boundaryDirty_ &&
        (dragTarget_ == DragTarget::PreHandle || dragTarget_ == DragTarget::PostHandle);
    if (dragTarget_ != DragTarget::None) {
        releaseMouse();
    }
    dragTarget_ = DragTarget::None;
    boundaryDirty_ = false;
    setCursor(Qt::ArrowCursor);
    if (commitBoundary) {
        emit clipBoundaryChanged(clipStartSec_, clipEndSec_);
        event->accept();
    }
}

#include "ui/preview/TimelineSlider.h"

#include <QSignalSpy>
#include <QTest>

class TimelineSliderTest : public QObject {
    Q_OBJECT

private slots:
    void externalClipRangeRefreshDoesNotCancelBoundaryDrag();
};

void TimelineSliderTest::externalClipRangeRefreshDoesNotCancelBoundaryDrag() {
    TimelineSlider slider;
    slider.resize(400, 48);
    slider.setDuration(100.0);
    slider.setVisibleRange(0.0, 100.0);
    slider.setClipRange(10.0, 20.0);
    slider.setPlaybackPosition(15.0);
    slider.show();
    QVERIFY(QTest::qWaitForWindowExposed(&slider));

    QSignalSpy boundarySpy(&slider, &TimelineSlider::clipBoundaryChanged);
    QVERIFY(boundarySpy.isValid());

    QTest::mousePress(&slider, Qt::LeftButton, Qt::NoModifier, QPoint(59, 12));
    QTest::mouseMove(&slider, QPoint(77, 12));

    slider.setClipRange(10.0, 20.0);

    QTest::mouseRelease(&slider, Qt::LeftButton, Qt::NoModifier, QPoint(77, 12));

    QCOMPARE(boundarySpy.count(), 1);
    const auto args = boundarySpy.takeFirst();
    const double newStart = args.at(0).toDouble();
    const double newEnd = args.at(1).toDouble();
    QVERIFY(newStart > 14.5);
    QVERIFY(newStart < 15.5);
    QCOMPARE(newEnd, 20.0);
}

QTEST_MAIN(TimelineSliderTest)

#include "test_timeline_slider.moc"

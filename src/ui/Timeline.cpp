#include "Timeline.h"

#include <QMouseEvent>
#include <QPainter>
#include <QSignalBlocker>
#include <QStyleOptionSlider>
#include <limits>

Timeline::Timeline(QWidget *parent) : QSlider(Qt::Horizontal, parent)
{
    setObjectName("timeline");
    setAccessibleName(tr("Videoposition"));
    setTracking(false);
    setMinimumHeight(24);
    connect(this, &QSlider::valueChanged, this, [this](int value) {
        if (!isSliderDown())
            emit seekRequested(time(value));
    });
}

void Timeline::setDuration(qint64 ms)
{
    const QSignalBlocker blocker(this);
    length = ms;
    setRange(0, int(qMin<qint64>(length, std::numeric_limits<int>::max())));
}

int Timeline::tick(qint64 ms) const
{
    return length ? qRound(double(ms) / length * maximum()) : 0;
}

qint64 Timeline::time(int value) const
{
    return maximum() ? qRound64(double(value) / maximum() * length) : 0;
}

void Timeline::showPosition(qint64 ms)
{
    if (!isSliderDown()) {
        const QSignalBlocker blocker(this);
        setValue(tick(qBound<qint64>(0, ms, length)));
    }
}

void Timeline::showSection(const std::optional<varnamala::Segment> &segment)
{
    section = segment;
    update();
}

void Timeline::paintEvent(QPaintEvent *event)
{
    QSlider::paintEvent(event);
    if (!section || !length)
        return;
    QStyleOptionSlider option;
    initStyleOption(&option);
    const auto x = [&](qint64 ms) {
        option.sliderPosition = tick(ms);
        return style()->subControlRect(QStyle::CC_Slider, &option,
                                        QStyle::SC_SliderHandle, this).center().x();
    };
    const int a = x(section->start);
    const int b = x(section->end);
    QPainter painter(this);
    painter.fillRect(a, height() - 5, qMax(3, b - a), 4, QColor("#116961"));
    painter.setPen(QPen(QColor("#b66c11"), 2));
    for (int pos : {a, b})
        painter.drawLine(pos, height() - 8, pos, height() - 1);
}

void Timeline::dragTo(int x)
{
    QStyleOptionSlider option;
    initStyleOption(&option);
    const int widthOfHandle = style()->pixelMetric(QStyle::PM_SliderLength, &option, this);
    setSliderPosition(QStyle::sliderValueFromPosition(0, maximum(), x - widthOfHandle / 2,
                                                       width() - widthOfHandle));
    emit dragging(time(sliderPosition()));
}

void Timeline::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton)
        return;
    setSliderDown(true);
    dragTo(event->x());
}

void Timeline::mouseMoveEvent(QMouseEvent *event)
{
    if (isSliderDown())
        dragTo(event->x());
}

void Timeline::mouseReleaseEvent(QMouseEvent *event)
{
    if (!isSliderDown() || event->button() != Qt::LeftButton)
        return;
    dragTo(event->x());
    const auto destination = time(sliderPosition());
    {
        const QSignalBlocker blocker(this);
        setSliderDown(false);
        setValue(tick(destination));
    }
    emit seekRequested(destination);
}

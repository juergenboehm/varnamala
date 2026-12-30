#pragma once

#include "model/Mapping.h"
#include <QSlider>

class Timeline : public QSlider
{
    Q_OBJECT
public:
    explicit Timeline(QWidget *parent = nullptr);
    void setDuration(qint64 ms);
    void showPosition(qint64 ms);
    void showSection(const std::optional<varnamala::Segment> &segment);

signals:
    void dragging(qint64 ms);
    void seekRequested(qint64 ms);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    int tick(qint64 ms) const;
    qint64 time(int value) const;
    void dragTo(int x);

    qint64 length = 0;
    std::optional<varnamala::Segment> section;
};

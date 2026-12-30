#pragma once

#include "model/Mapping.h"
#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class TimeEditor;
class QPushButton;
class QSettings;
class QSlider;
class QSpinBox;
class VideoSegmentPlayer;

class PlaybackPanel : public QWidget
{
    Q_OBJECT
public:
    explicit PlaybackPanel(VideoSegmentPlayer *player);
    void setSelection(const varnamala::Mapping &mapping, int index, bool testing, bool editing);
    TimeEditor *editor() const { return tools; }
    void togglePlayback();
    void restorePreferences(const QSettings &settings);
    void savePreferences(QSettings &settings) const;

private:
    void updateControls();
    void restartSection();

    VideoSegmentPlayer *player;
    bool practice = false;
    std::optional<varnamala::Segment> section;
    TimeEditor *tools;
    QWidget *loop;
    QLabel *glyph;
    QLabel *name;
    QLabel *status;
    QPushButton *play;
    QPushButton *restart;
    QCheckBox *repeat;
    QSpinBox *delay;
    QComboBox *tempo;
    QSlider *volume;
};

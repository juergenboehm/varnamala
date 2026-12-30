#pragma once

#include "model/EntryDraft.h"
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class Timeline;
class VideoSegmentPlayer;

class TimeEditor : public QWidget
{
    Q_OBJECT
public:
    explicit TimeEditor(VideoSegmentPlayer *source);
    void load(const varnamala::Mapping &mapping, int index, bool editing);
    void discard();
    void focusCharacter();
    bool modified() const;
    bool valid() const { return error.isEmpty(); }
    const varnamala::Akshara &entry() const { return candidate; }
    void mark(bool beginning);

signals:
    void applyRequested();
    void draftChanged();

private:
    varnamala::EntryDraft fields() const;
    void validate();
    bool freePlaybackActive() const;
    void updatePlayer();
    void showPosition(qint64 ms);
    void enableMarking();
    void step(QLineEdit *field, int direction);

    VideoSegmentPlayer *player;
    Timeline *timeline;
    QLabel *position;
    QLabel *duration;
    QLabel *span;
    QLabel *hint;
    QLabel *draftState;
    QWidget *metadata;
    QWidget *actions;
    QLineEdit *character;
    QLineEdit *iast;
    QComboBox *group;
    QComboBox *increment;
    QLineEdit *start;
    QLineEdit *end;
    QPushButton *freePlay;
    QPushButton *markIn;
    QPushButton *markOut;
    QPushButton *segment;
    QPushButton *preview;
    QPushButton *apply;
    QPushButton *revert;
    QPushButton *clearTimes;
    QWidget *steps;
    varnamala::Mapping mapping;
    int index = -1;
    bool editing = false;
    bool loading = false;
    varnamala::EntryDraft original;
    varnamala::Akshara candidate;
    QString error;
};

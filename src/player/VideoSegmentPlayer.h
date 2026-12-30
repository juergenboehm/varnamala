#pragma once

#include "PlaybackController.h"
#include <QElapsedTimer>
#include <QMediaPlayer>
#include <QTimer>
#include <QWidget>

class QVideoWidget;

class VideoSegmentPlayer : public QWidget, private PlaybackSource
{
    Q_OBJECT
public:
    using State = PlaybackController::State;
    explicit VideoSegmentPlayer(QWidget *parent = nullptr);

    bool openFile(const QString &path);
    void closeFile();
    State state() const { return control.state(); }
    bool ready() const { return control.available() && !seeking(); }
    bool playing() const { return control.playing(); }
    bool hasSection() const { return control.hasSection(); }
    bool startPending() const { return control.startPending(); }
    bool seeking() const { return state() == State::Seeking; }
    bool seek(qint64 pos) { return control.seek(pos); }
    bool playSegment(qint64 start, qint64 end) { return control.playSegment(start, end); }
    bool preview(qint64 start, qint64 end)
    {
        return control.playSegment(start, end, PlaybackController::Mode::Preview);
    }
    void playFree() { control.playFree(); }
    void pause() { control.pause(); }
    void resume() { control.resume(); }
    bool restart() { return control.restart(); }
    void stopForModeChange() { control.stopForModeChange(); }
    void setRepeating(bool enabled) { control.setRepeating(enabled); }
    bool repeating() const { return control.repeating(); }
    void setDelaySeconds(int seconds) { control.setDelaySeconds(seconds); }
    int delaySeconds() const { return control.delaySeconds(); }

    void setRate(qreal rate);
    void setVolume(int volume);
    qint64 position() const override { return media ? media->position() : 0; }
    qint64 duration() const override { return length; }
    bool hasAudio() const { return media && media->isAudioAvailable(); }
    qreal rate() const { return media ? media->playbackRate() : requestedRate; }

signals:
    void changed();
    void positionChanged(qint64 position);
    void positioned(qint64 position);
    void finished(qint64 position);
    void failed(const QString &message);

private:
    void releaseMedia();
    bool loaded() const override;
    bool atEnd() const override;
    void reload() override;
    void setPosition(qint64 pos) override { media->setPosition(pos); }
    void startPlayback() override { media->play(); }
    void pausePlayback() override;

    QVideoWidget *video;
    QMediaPlayer *media = nullptr;
    QElapsedTimer clock;
    QTimer poll;
    PlaybackController control;
    qint64 length = 0;
    int volume = 100;
    qreal requestedRate = 1.0;
};

#pragma once

#include <QObject>
#include <functional>
#include <optional>

// Das Backend liefert aktuelle Werte, auch wenn noch alte Signale eintreffen.
class PlaybackSource
{
public:
    virtual ~PlaybackSource() = default;
    virtual bool loaded() const = 0;
    virtual bool atEnd() const = 0;
    virtual qint64 duration() const = 0;
    virtual qint64 position() const = 0;
    virtual void reload() = 0;
    virtual void setPosition(qint64 ms) = 0;
    virtual void startPlayback() = 0;
    virtual void pausePlayback() = 0;
};

class PlaybackController : public QObject
{
    Q_OBJECT
public:
    enum class State { Empty, Loading, Ready, Seeking, FreePlaying, SegmentPlaying,
                       Paused, Finished, RepeatWait, Error };
    Q_ENUM(State)
    enum class Mode { Free, Preview, Learning };
    using Clock = std::function<qint64()>;

    PlaybackController(PlaybackSource &source, Clock now);
    State state() const { return current; }
    bool playing() const;
    bool available() const;
    bool hasSection() const { return desired.mode != Mode::Free; }
    bool startPending() const { return current == State::Seeking && playAfterSeek; }
    bool repeating() const { return repeat; }
    int delaySeconds() const { return delay; }

    void beginLoading();
    void clear();
    bool seek(qint64 position);
    bool playSegment(qint64 start, qint64 end, Mode mode = Mode::Learning);
    void playFree();
    void pause();
    void resume();
    bool restart();
    void stopForModeChange();
    void setRepeating(bool enabled);
    void setDelaySeconds(int seconds);

    // Die Uhr läuft in realen Millisekunden. Nur Medienpositionen beenden Abschnitte.
    void tick();
    void positionReported(qint64 position);
    void mediaEnded();
    void fail(const QString &message);

signals:
    void changed();
    void positioned(qint64 position);
    void finished(qint64 position);
    void failed(const QString &message);

private:
    struct Request {
        Mode mode = Mode::Free;
        qint64 start = 0;
        qint64 end = 0;
    };
    void reset(State state);
    void request(Request next, bool autoplay);
    void dispatchSeek();
    void checkSeek();
    void play();
    void finish(qint64 position);

    PlaybackSource &source;
    Clock now;
    State current = State::Empty;
    Request desired;
    std::optional<qint64> inFlight;
    bool playAfterSeek = false;
    bool repeat = false;
    int delay = 2;
    qint64 deadline = 0;
};

#include "PlaybackController.h"

#include <utility>

PlaybackController::PlaybackController(PlaybackSource &source, Clock now)
    : source(source), now(std::move(now))
{
}

bool PlaybackController::playing() const
{
    return current == State::FreePlaying || current == State::SegmentPlaying;
}

bool PlaybackController::available() const
{
    return current != State::Empty && current != State::Loading && current != State::Error;
}

void PlaybackController::beginLoading()
{
    reset(State::Loading);
}

void PlaybackController::clear()
{
    reset(State::Empty);
}

void PlaybackController::reset(State state)
{
    current = state;
    desired = {};
    inFlight.reset();
    playAfterSeek = false;
    repeat = false;
    deadline = state == State::Loading ? now() + 10000 : 0;
    emit changed();
}

bool PlaybackController::seek(qint64 position)
{
    if (!available() || position < 0 || position > source.duration())
        return false;
    request({Mode::Free, position, 0}, false);
    return true;
}

bool PlaybackController::playSegment(qint64 start, qint64 end, Mode mode)
{
    if (!available() || mode == Mode::Free || start < 0 || start >= end || end > source.duration())
        return false;
    request({mode, start, end}, true);
    return true;
}

void PlaybackController::request(Request next, bool autoplay)
{
    // Qt kennzeichnet Positionssignale nicht mit einer Auftragsnummer.
    // Es gibt genau einen laufenden Sprung und nur den jüngsten Wunsch.
    desired = next;
    playAfterSeek = autoplay;
    if (current != State::Seeking) {
        current = State::Seeking;
        deadline = now() + 5000;
        if (source.atEnd()) {
            // Erst beim nächsten Auftrag neu laden. So bleibt das Schlussbild erhalten.
            source.reload();
        } else {
            source.pausePlayback();
            dispatchSeek();
        }
    }
    emit changed();
}

void PlaybackController::dispatchSeek()
{
    if (current != State::Seeking)
        return;
    inFlight = desired.start;
    deadline = now() + 5000;
    source.setPosition(*inFlight);
}

void PlaybackController::tick()
{
    switch (current) {
    case State::Loading:
        if (source.loaded() && source.duration() > 0) {
            current = State::Ready;
            emit changed();
        } else if (now() >= deadline) {
            fail(tr("Kein abspielbares Video mit bekannter Dauer und Sprungfunktion gefunden."));
        }
        break;
    case State::Seeking:
        if (now() >= deadline)
            fail(tr("Die Zielposition wurde innerhalb von fünf Sekunden nicht erreicht."));
        else if (source.loaded())
            checkSeek();
        break;
    case State::RepeatWait:
        if (now() >= deadline)
            restart();
        break;
    default:
        break;
    }
}

void PlaybackController::checkSeek()
{
    if (!inFlight) {
        // Nach dem Medienende warte auf das neu geladene Video.
        if (!source.atEnd()) {
            source.pausePlayback();
            dispatchSeek();
        }
        return;
    }
    const auto pos = source.position();
    if (qAbs(pos - *inFlight) > 2)
        return;
    if (*inFlight != desired.start) {
        dispatchSeek();
        return;
    }
    if (desired.mode != Mode::Free && pos >= desired.end)
        return;

    inFlight.reset();
    current = State::Paused;
    const bool autoplay = playAfterSeek;
    playAfterSeek = false;
    if (autoplay)
        play();
    if (current != State::Error)
        emit positioned(pos);
    emit changed();
}

void PlaybackController::play()
{
    current = desired.mode == Mode::Free ? State::FreePlaying : State::SegmentPlaying;
    source.startPlayback();
}

void PlaybackController::playFree()
{
    if (!available())
        return;
    if (current == State::Seeking) {
        request({Mode::Free, desired.start, 0}, true);
    } else if (source.atEnd() || source.position() >= source.duration()) {
        request({}, true);
    } else {
        desired = {};
        play();
        emit changed();
    }
}

void PlaybackController::pause()
{
    if (current == State::Seeking) {
        playAfterSeek = false;
    } else if (current == State::RepeatWait) {
        current = State::Finished;
    } else if (playing()) {
        current = State::Paused;
        source.pausePlayback();
    } else {
        return;
    }
    emit changed();
}

void PlaybackController::resume()
{
    if (current == State::Seeking) {
        playAfterSeek = true;
        emit changed();
    } else if (current == State::Ready || current == State::Paused) {
        if (desired.mode == Mode::Free) {
            playFree();
        } else if (source.position() >= desired.end || source.position() < desired.start) {
            restart();
        } else {
            play();
            emit changed();
        }
    } else if (current == State::Finished || current == State::RepeatWait) {
        if (!restart())
            playFree();
    }
}

bool PlaybackController::restart()
{
    if (!available() || desired.mode == Mode::Free)
        return false;
    request(desired, true);
    return true;
}

void PlaybackController::positionReported(qint64 position)
{
    // Ein verspätetes Signal allein darf den neuen Abschnitt nicht beenden.
    // Am echten Dateiende kann pause() zurück auf 0 springen. Dort auf EOS warten.
    if (current != State::SegmentPlaying || desired.end == source.duration()
        || position < desired.end)
        return;
    const auto actual = source.position();
    if (actual >= desired.end)
        finish(actual);
}

void PlaybackController::mediaEnded()
{
    if (playing() && source.atEnd())
        finish(source.duration());
}

void PlaybackController::finish(qint64 position)
{
    const bool loop = desired.mode == Mode::Learning && repeat;
    current = loop ? State::RepeatWait : State::Finished;
    deadline = now() + delay * 1000;
    if (!source.atEnd())
        source.pausePlayback();
    emit finished(position);
    emit changed();
}

void PlaybackController::setRepeating(bool enabled)
{
    repeat = enabled;
    if (!repeat && current == State::RepeatWait)
        current = State::Finished;
    emit changed();
}

void PlaybackController::setDelaySeconds(int seconds)
{
    const int next = qBound(0, seconds, 30);
    if (current == State::RepeatWait)
        deadline += (next - delay) * 1000;
    delay = next;
    emit changed();
}

void PlaybackController::stopForModeChange()
{
    repeat = false;
    playAfterSeek = false;
    desired = {};
    if (current == State::Seeking) {
        desired.start = inFlight.value_or(0);
    } else if (available()) {
        const bool running = playing();
        current = State::Ready;
        if (running)
            source.pausePlayback();
    }
    emit changed();
}

void PlaybackController::fail(const QString &message)
{
    if (current == State::Error)
        return;
    current = State::Error;
    desired = {};
    inFlight.reset();
    playAfterSeek = false;
    repeat = false;
    source.pausePlayback();
    emit failed(message);
    emit changed();
}

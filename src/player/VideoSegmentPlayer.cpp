#include "VideoSegmentPlayer.h"

#include <QFileInfo>
#include <QVBoxLayout>
#include <QVideoWidget>

VideoSegmentPlayer::VideoSegmentPlayer(QWidget *parent)
    : QWidget(parent), video(new QVideoWidget(this)),
      control(*this, [this] { return clock.elapsed(); })
{
    video->setAspectRatioMode(Qt::KeepAspectRatio);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(video);

    clock.start();
    poll.setInterval(10);
    poll.setTimerType(Qt::PreciseTimer);
    connect(&poll, &QTimer::timeout, &control, &PlaybackController::tick);
    connect(&control, &PlaybackController::changed, this, [this] {
        const bool needed = state() == State::Loading || seeking() || state() == State::RepeatWait;
        if (needed && !poll.isActive())
            poll.start();
        else if (!needed)
            poll.stop();
        emit changed();
    });
    connect(&control, &PlaybackController::positioned, this, &VideoSegmentPlayer::positioned);
    connect(&control, &PlaybackController::failed, this, &VideoSegmentPlayer::failed);
    connect(&control, &PlaybackController::finished, this, &VideoSegmentPlayer::finished);
}

bool VideoSegmentPlayer::openFile(const QString &path)
{
    const QFileInfo file(path);
    if (!file.isFile() || !file.isReadable()) {
        emit failed(tr("Datei nicht lesbar: %1").arg(path));
        return false;
    }

    releaseMedia();
    media = new QMediaPlayer(this, QMediaPlayer::VideoSurface);
    control.beginLoading();
    media->setVideoOutput(video);
    media->setNotifyInterval(10);
    media->setVolume(volume);
    connect(media, &QMediaPlayer::durationChanged, this, [this](qint64 duration) {
        // Beim erneuten Laden nach EndOfMedia meldet Qt kurzzeitig 0.
        if (duration > 0) {
            length = duration;
            emit changed();
        }
    });
    connect(media, &QMediaPlayer::audioAvailableChanged, this, &VideoSegmentPlayer::changed);
    connect(media, &QMediaPlayer::mediaStatusChanged, this, [this](auto status) {
        if (status == QMediaPlayer::EndOfMedia)
            control.mediaEnded();
        else if (status == QMediaPlayer::InvalidMedia)
            control.fail(tr("Das Video konnte nicht geladen werden. %1").arg(media->errorString()));
    });
    connect(media, QOverload<QMediaPlayer::Error>::of(&QMediaPlayer::error), this, [this](auto code) {
        if (code != QMediaPlayer::NoError)
            control.fail(tr("Medienfehler: %1").arg(media->errorString()));
    });
    connect(media, &QMediaPlayer::positionChanged, this, [this](qint64 pos) {
        if (ready()) {
            emit positionChanged(position());
            control.positionReported(pos);
        }
    });
    media->setMedia(QUrl::fromLocalFile(file.absoluteFilePath()));
    media->setPlaybackRate(requestedRate);
    return state() != State::Error;
}

void VideoSegmentPlayer::releaseMedia()
{
    poll.stop();
    if (!media)
        return;
    media->disconnect(this);
    media->stop();
    media->setVideoOutput(static_cast<QVideoWidget *>(nullptr));
    media->deleteLater();
    media = nullptr;
    length = 0;
}

void VideoSegmentPlayer::closeFile()
{
    releaseMedia();
    control.clear();
}

bool VideoSegmentPlayer::loaded() const
{
    const auto status = media->mediaStatus();
    return media->isSeekable() && media->isVideoAvailable() && media->duration() > 0
        && (status == QMediaPlayer::LoadedMedia || status == QMediaPlayer::BufferedMedia
            || status == QMediaPlayer::EndOfMedia);
}

bool VideoSegmentPlayer::atEnd() const
{
    return media->mediaStatus() == QMediaPlayer::EndOfMedia;
}

void VideoSegmentPlayer::reload()
{
    const auto source = media->media();
    media->setMedia(QMediaContent());
    media->setMedia(source);
    media->setPlaybackRate(requestedRate);
}

void VideoSegmentPlayer::pausePlayback()
{
    if (!atEnd() && media->mediaStatus() != QMediaPlayer::InvalidMedia)
        media->pause();
}

void VideoSegmentPlayer::setRate(qreal rate)
{
    requestedRate = rate;
    if (media)
        media->setPlaybackRate(rate);
}

void VideoSegmentPlayer::setVolume(int value)
{
    volume = value;
    if (media)
        media->setVolume(value);
}

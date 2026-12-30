#include "app/VideoOutput.h"
#include "player/VideoSegmentPlayer.h"

#include <QApplication>
#include <QAudioProbe>
#include <QElapsedTimer>
#include <QScreen>
#include <QSignalSpy>
#include <QTest>
#include <QTextStream>
#include <QVideoProbe>
#include <QVideoWidget>

// Nur für den Referenzfilm. Keine Zuordnung für den Lernbetrieb.
struct Trial {
    qint64 from;
    qint64 start;
    qint64 end;
    double rate;
};

// Kurzer, sichtbarer Durchlauf für M03. Die Rückmeldungen prüfen den Ablauf.
// Ob die Striche zu sehen sind, beurteilt die Person vor dem Bildschirm.
static bool checkControls(VideoSegmentPlayer &player)
{
    using State = VideoSegmentPlayer::State;
    QSignalSpy positioned(&player, &VideoSegmentPlayer::positioned);
    QSignalSpy finished(&player, &VideoSegmentPlayer::finished);
    const auto step = [&](const QString &name) {
        player.setWindowTitle("Varṇamālā · M03 · " + name);
        qInfo().noquote() << name;
    };

    step("Schneller Wechsel इ → ह → इ");
    if (!player.playSegment(38500, 44100) || !positioned.wait(6000))
        return false;
    QTest::qWait(500);
    if (!player.playSegment(629700, 635000) || !player.playSegment(38500, 44100)
        || !positioned.wait(6000) || positioned.count() != 2
        || qAbs(positioned.last().first().toLongLong() - 38500) > 2)
        return false;

    step("Pause und Fortsetzen");
    QTest::qWait(1000);
    player.pause();
    const auto paused = player.position();
    QTest::qWait(500);
    if (player.state() != State::Paused || qAbs(player.position() - paused) > 10
        || paused <= 38500 || paused >= 44100)
        return false;
    player.resume();
    if (!finished.wait(8000) || finished.count() != 1 || positioned.count() != 2)
        return false;

    step("Wiederholung ट mit einer Sekunde Schreibpause");
    player.setRepeating(true);
    player.setDelaySeconds(1);
    if (!player.playSegment(360400, 365200) || !finished.wait(10000)
        || player.state() != State::RepeatWait)
        return false;
    QElapsedTimer elapsed;
    elapsed.start();
    if (!positioned.wait(7000) || !player.playing() || elapsed.elapsed() < 980
        || qAbs(positioned.last().first().toLongLong() - 360400) > 2)
        return false;
    qInfo() << "Zeit bis zur neuen Startposition (ms)" << elapsed.elapsed();
    if (!finished.wait(8000) || player.state() != State::RepeatWait)
        return false;

    step("Wiederholung in der Schreibpause ausschalten");
    player.setRepeating(false);
    QTest::qWait(1300);
    if (player.state() != State::Finished || positioned.count() != 4)
        return false;

    step("Einmalige Probe ह bei eingeschalteter Wiederholung");
    player.setRepeating(true);
    if (!player.preview(629700, 635000) || !finished.wait(10000))
        return false;
    QTest::qWait(1300);
    return player.state() == State::Finished && positioned.count() == 5 && finished.count() == 4;
}

// Eine QVideoProbe verändert den Ausgabepfad und kann den Fehler verdecken.
// Deshalb nur die sichtbare Videofläche des eigenen Testfensters abtasten.
enum class Frame { Normal, Green, Dark, Unavailable };

static Frame sampleFrame(QVideoWidget &video)
{
    const auto image = video.screen()->grabWindow(video.winId()).toImage();
    if (image.isNull())
        return Frame::Unavailable;
    int green = 0, dark = 0;
    for (int y = 1; y <= 9; ++y) {
        for (int x = 1; x <= 9; ++x) {
            const auto rgb = image.pixel(x * image.width() / 10, y * image.height() / 10);
            if (qGreen(rgb) > qRed(rgb) + 55 && qGreen(rgb) > qBlue(rgb) + 55)
                ++green;
            if (qGray(rgb) < 18)
                ++dark;
        }
    }
    if (green >= 65)
        return Frame::Green;
    return dark >= 75 ? Frame::Dark : Frame::Normal;
}

static bool checkSteps(VideoSegmentPlayer &player)
{
    auto *video = player.findChild<QVideoWidget *>();
    if (!video || player.duration() < 630500)
        return false;
    player.playFree();
    QTest::qWait(320);
    player.pause();
    QSignalSpy positioned(&player, &VideoSegmentPlayer::positioned);
    int count = 0, green = 0, lateGreen = 0, lateDark = 0;
    for (int target : {38500, 96700, 360400, 629700}) {
        for (const int step : {0, 33, 33, 33, 33, 33, 33, 33, 33, 33,
                               -33, -33, -33, -33, -33, -33, -33, -33,
                               100, 100, 100, 100, -100, -100, -100}) {
            target += step;
            if (!player.seek(target) || !positioned.wait(5100)
                || qAbs(player.position() - target) > 2) {
                qCritical() << "Sprung fehlgeschlagen bei" << target;
                return false;
            }
            const auto first = sampleFrame(*video);
            QTest::qWait(90);
            const auto late = sampleFrame(*video);
            if (first == Frame::Unavailable || late == Frame::Unavailable)
                return false;
            ++count;
            green += first == Frame::Green;
            lateGreen += late == Frame::Green;
            lateDark += late == Frame::Dark;
        }
    }
    qInfo() << count << "Sprünge, sofort grün" << green
            << "nach 90 ms grün" << lateGreen << "dunkel" << lateDark;
    return !green && !lateGreen && !lateDark;
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    configureVideoOutput();
    const bool controls = argc == 3 && app.arguments().at(1) == "--steuerung";
    const bool steps = argc == 3 && app.arguments().at(1) == "--feinschritte";
    if (argc != 2 && !controls && !steps) {
        qCritical("Aufruf: media_check [--steuerung|--feinschritte] <Referenzfilm>");
        return 2;
    }
    if (steps && app.platformName() != "xcb") {
        qCritical("Die Bildprüfung benötigt ein sichtbares X11-Fenster.");
        return 2;
    }
    VideoSegmentPlayer player;
    player.setWindowTitle(steps ? "Varṇamālā · M05 · Feinschritte" : "Varṇamālā · M03");
    player.resize(steps ? QSize(640, 360) : QSize(800, 450));
    if (steps)
        player.setRate(0.75);
    player.setVolume(steps ? 0 : 20);
    player.show();
    QObject::connect(&player, &VideoSegmentPlayer::failed, [](const QString &message) {
        qCritical().noquote() << message;
    });
    if (!player.openFile(app.arguments().last())
        || !QTest::qWaitFor([&] { return player.ready(); }, 10000)) {
        qCritical("Video nicht bereit.");
        return 1;
    }

    if (steps)
        return checkSteps(player) ? 0 : 1;
    if (controls) {
        const bool ok = checkControls(player);
        qInfo() << (ok ? "Steuerungstest bestanden." : "Steuerungstest fehlgeschlagen.")
                << player.state() << player.position();
        return ok ? 0 : 1;
    }

    auto *media = player.findChild<QMediaPlayer *>();
    QVideoProbe video;
    QAudioProbe audio;
    qInfo() << "Dauer (ms)" << player.duration() << "Ton" << player.hasAudio()
            << "Video-/Audioprobe" << video.setSource(media) << audio.setSource(media);
    if (player.duration() < 685900)
        return 1;

    QVector<Trial> trials;
    for (int i = 0; i < 5; ++i) {
        for (auto from : {10000, 665000}) {
            trials.append({from, 38500, 44100, 1.0});
            trials.append({from, 360400, 365200, 1.0});
            trials.append({from, 629700, 635000, 1.0});
        }
    }
    for (double rate : {0.75, 0.5}) {
        trials.append({665000, 38500, 44100, rate});
        trials.append({10000, 360400, 365200, rate});
        trials.append({10000, 629700, 635000, rate});
    }
    trials.append({665000, 679600, 685900, 1.0});
    trials.append({665000, 679600, player.duration(), 1.0});

    QTextStream out(stdout);
    out << "from,start,end,rate,seek_ms,reached,first_progress_ms,elapsed_ms,signals,stop,held,video_first_us,video_last_us,audio_first_us,audio_last_us" << Qt::endl;
    for (const auto &t : trials) {
        player.setWindowTitle(QString("Varṇamālā · M03 · %1 ms → %2 ms · %3×")
                              .arg(t.from).arg(t.start).arg(t.rate));
        player.setRate(t.rate);
        QSignalSpy seek(&player, &VideoSegmentPlayer::positioned);
        if (!player.seek(t.from) || !seek.wait(6000))
            return 1;
        QTest::qWait(250);
        if (qAbs(player.position() - t.from) > 2)
            return 1;

        QElapsedTimer clock;
        qint64 seekMs = -1, reached = -1, firstProgress = -1, elapsed = -1;
        qint64 videoFirst = -1, videoLast = -1, audioFirst = -1, audioLast = -1;
        int signalsCount = 0;
        QObject scope;
        QObject::connect(&video, &QVideoProbe::videoFrameProbed, &scope, [&](const QVideoFrame &f) {
            if (videoFirst < 0)
                videoFirst = f.startTime();
            videoLast = f.startTime();
        });
        QObject::connect(&audio, &QAudioProbe::audioBufferProbed, &scope, [&](const QAudioBuffer &b) {
            if (audioFirst < 0)
                audioFirst = b.startTime();
            audioLast = b.startTime();
        });
        QObject::connect(&player, &VideoSegmentPlayer::positioned, &scope, [&](qint64 pos) {
            seekMs = clock.elapsed();
            reached = pos;
        });
        QObject::connect(&player, &VideoSegmentPlayer::positionChanged, &scope, [&](qint64 pos) {
            if (seekMs < 0 || elapsed >= 0 || pos <= t.start)
                return;
            if (firstProgress < 0)
                firstProgress = clock.elapsed();
            ++signalsCount;
        });
        QObject::connect(&player, &VideoSegmentPlayer::finished, &scope, [&] {
            elapsed = clock.elapsed();
        });
        QSignalSpy done(&player, &VideoSegmentPlayer::finished);
        clock.start();
        if (!player.playSegment(t.start, t.end) || !done.wait(20000)) {
            qCritical() << "Zeitüberschreitung bei" << t.start << player.position();
            return 1;
        }
        QTest::qWait(350);
        out << t.from << ',' << t.start << ',' << t.end << ',' << player.rate()
            << ',' << seekMs << ',' << reached << ',' << firstProgress << ',' << elapsed
            << ',' << signalsCount << ',' << done.first().first().toLongLong() << ','
            << player.position() << ',' << videoFirst << ',' << videoLast << ','
            << audioFirst << ',' << audioLast << Qt::endl;
        if (player.playing() || done.count() != 1)
            return 1;
    }
}

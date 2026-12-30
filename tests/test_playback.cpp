#include "player/PlaybackController.h"

#include <QSignalSpy>
#include <QTest>

namespace {

using State = PlaybackController::State;
using Mode = PlaybackController::Mode;

struct SimulatedSource : PlaybackSource {
    bool ready = true;
    bool ended = false;
    bool running = false;
    qint64 length = 10000;
    qint64 pos = 0;
    QVector<qint64> seeks;
    QVector<qint64> starts;
    int reloads = 0;

    bool loaded() const override { return ready; }
    bool atEnd() const override { return ended; }
    qint64 duration() const override { return length; }
    qint64 position() const override { return pos; }
    void reload() override
    {
        ++reloads;
        ready = false;
        ended = false;
        pos = 0;
    }
    void setPosition(qint64 target) override { seeks.append(target); }
    void startPlayback() override
    {
        running = true;
        starts.append(pos);
    }
    void pausePlayback() override { running = false; }
};

// Ein Sprung ändert die simulierte Position erst bei arrive(). Signale und die
// tatsächlich abfragbare Position lassen sich unabhängig voneinander verzögern.
struct Fixture {
    SimulatedSource media;
    qint64 time = 0;
    PlaybackController player{media, [this] { return time; }};
    QSignalSpy positioned{&player, &PlaybackController::positioned};
    QSignalSpy finished{&player, &PlaybackController::finished};
    QSignalSpy failed{&player, &PlaybackController::failed};

    Fixture()
    {
        player.beginLoading();
        player.tick();
    }
    void advance(int ms)
    {
        time += ms;
        player.tick();
    }
    void arrive(qint64 pos)
    {
        media.pos = pos;
        advance(10);
    }
    void progress(qint64 pos)
    {
        media.pos = pos;
        player.positionReported(pos);
    }
};

} // namespace

class TestPlayback : public QObject
{
    Q_OBJECT
private slots:
    void loading()
    {
        Fixture f;
        f.media.ready = false;
        f.player.beginLoading();
        QVERIFY(!f.player.playSegment(100, 200));
        f.advance(9000);
        f.media.ready = true;
        f.media.length = 0;
        f.advance(999);
        QCOMPARE(f.player.state(), State::Loading);
        f.advance(1);
        QCOMPARE(f.player.state(), State::Error);
        QCOMPARE(f.failed.count(), 1);
        f.media.length = 5000;
        f.advance(10000);
        QCOMPARE(f.player.state(), State::Error);
        f.player.beginLoading();
        f.player.tick();
        QCOMPARE(f.player.state(), State::Ready);
        QVERIFY(!f.player.playSegment(900, 6000));
        QVERIFY(!f.player.playSegment(100, 100));
        QVERIFY(f.media.seeks.isEmpty());
    }

    void newestRequestWins()
    {
        Fixture f;
        QVERIFY(f.player.playSegment(8000, 9000));
        QVERIFY(f.player.playSegment(2000, 3000));
        QVERIFY(f.player.playSegment(8000, 8500));
        f.player.positionReported(8000);
        f.advance(250);
        QCOMPARE(f.player.state(), State::Seeking);
        QVERIFY(f.media.starts.isEmpty());
        f.arrive(8000);
        QCOMPARE(f.media.seeks, QVector<qint64>({8000}));
        QCOMPARE(f.media.starts, QVector<qint64>({8000}));
        f.progress(8500);
        QCOMPARE(f.finished.count(), 1);
        QCOMPARE(f.player.state(), State::Finished);
    }

    void backwardAndDelayedReports()
    {
        Fixture f;
        f.player.playSegment(7000, 8000);
        f.arrive(7000);
        f.progress(7500);
        f.player.playSegment(4000, 4500);
        QVERIFY(!f.media.running);
        f.player.playSegment(6000, 6500);
        f.player.playSegment(100, 500);
        f.player.positionReported(8001);
        f.arrive(4000);
        QCOMPARE(f.media.seeks, QVector<qint64>({7000, 4000, 100}));
        QCOMPARE(f.positioned.count(), 1);
        QCOMPARE(f.media.starts.size(), 1);
        f.arrive(4000);
        f.player.positionReported(100);
        QCOMPARE(f.player.state(), State::Seeking);
        f.arrive(100);
        QCOMPARE(f.media.starts, QVector<qint64>({7000, 100}));
        f.player.positionReported(7999);
        f.player.mediaEnded();
        QCOMPARE(f.player.state(), State::SegmentPlaying);
        QCOMPARE(f.finished.count(), 0);
        f.progress(501);
        QCOMPARE(f.finished.count(), 1);
        QCOMPARE(f.media.pos, 501);
    }

    void pauseAndResume()
    {
        Fixture f;
        f.player.playSegment(100, 400);
        f.player.pause();
        f.arrive(100);
        QCOMPARE(f.player.state(), State::Paused);
        QVERIFY(f.media.starts.isEmpty());
        f.player.resume();
        f.progress(230);
        f.player.pause();
        f.player.positionReported(500);
        f.advance(20000);
        QCOMPARE(f.player.state(), State::Paused);
        QCOMPARE(f.finished.count(), 0);
        f.player.resume();
        QCOMPARE(f.media.starts, QVector<qint64>({100, 230}));
        f.progress(400);
        QVERIFY(f.player.restart());
        f.arrive(100);
        QCOMPARE(f.media.starts.last(), 100);
        QCOMPARE(f.player.state(), State::SegmentPlaying);
    }

    void seekTimeout()
    {
        Fixture f;
        f.player.playSegment(1000, 2000);
        f.player.positionReported(1000);
        f.advance(4999);
        QCOMPARE(f.player.state(), State::Seeking);
        f.advance(1);
        QCOMPARE(f.player.state(), State::Error);
        QVERIFY(!f.media.running);
        QCOMPARE(f.failed.count(), 1);
        QVERIFY(f.failed.first().first().toString().contains("Zielposition"));
        f.arrive(1000);
        QVERIFY(f.media.starts.isEmpty());
        QVERIFY(!f.player.seek(0));
    }

    void independentClocks()
    {
        Fixture f;
        QVERIFY(!f.player.repeating());
        QCOMPARE(f.player.delaySeconds(), 2);
        f.player.setRepeating(true);
        f.player.playSegment(100, 600);
        f.arrive(100);
        f.advance(30000);
        f.progress(599);
        QCOMPARE(f.player.state(), State::SegmentPlaying);
        f.progress(601);
        QCOMPARE(f.player.state(), State::RepeatWait);
        QVERIFY(!f.media.running);
        f.advance(1999);
        QCOMPARE(f.media.seeks.size(), 1);
        f.advance(1);
        QCOMPARE(f.media.seeks.size(), 2);
        f.arrive(100);
        QCOMPARE(f.media.starts.size(), 2);
        f.progress(600);
        f.player.setRepeating(false);
        f.advance(2000);
        QCOMPARE(f.media.starts.size(), 2);
        QCOMPARE(f.player.state(), State::Finished);
    }

    void cancelWaitingOnSelection()
    {
        Fixture f;
        f.player.setDelaySeconds(31);
        QCOMPARE(f.player.delaySeconds(), 30);
        f.player.setRepeating(true);
        f.player.playSegment(50, 200);
        f.arrive(50);
        f.progress(200);
        f.player.playSegment(500, 3000);
        f.arrive(500);
        f.advance(30000);
        QCOMPARE(f.media.seeks, QVector<qint64>({50, 500}));
        QCOMPARE(f.player.state(), State::SegmentPlaying);
        f.progress(3000);
        f.player.pause();
        f.advance(30000);
        QCOMPARE(f.player.state(), State::Finished);
        QCOMPARE(f.media.seeks.size(), 2);
    }

    void previewAndFreePlayNeverLoop()
    {
        Fixture f;
        f.player.setRepeating(true);
        f.player.setDelaySeconds(-5);
        QCOMPARE(f.player.delaySeconds(), 0);
        f.player.playSegment(100, 500, Mode::Preview);
        f.arrive(100);
        f.progress(500);
        f.advance(5000);
        QCOMPARE(f.player.state(), State::Finished);
        QCOMPARE(f.media.starts.size(), 1);
        f.player.playFree();
        f.progress(9000);
        QCOMPARE(f.player.state(), State::FreePlaying);
        f.media.ended = true;
        f.player.mediaEnded();
        f.advance(5000);
        QCOMPARE(f.player.state(), State::Finished);
        QCOMPARE(f.finished.count(), 2);
        QCOMPARE(f.media.seeks.size(), 1);
    }

    void endOfMediaOnlyOnce()
    {
        Fixture f;
        f.player.setRepeating(true);
        f.player.setDelaySeconds(0);
        f.player.playSegment(9000, 10000);
        f.arrive(9000);
        f.progress(10000);
        QCOMPARE(f.finished.count(), 0);
        f.media.ended = true;
        f.player.mediaEnded();
        f.player.mediaEnded();
        f.progress(10000);
        QCOMPARE(f.finished.count(), 1);
        QCOMPARE(f.player.state(), State::RepeatWait);
        f.advance(0);
        QCOMPARE(f.media.reloads, 1);
        f.player.mediaEnded();
        f.advance(50);
        QCOMPARE(f.player.state(), State::Seeking);
        f.media.ready = true;
        f.advance(10);
        f.arrive(9000);
        QCOMPARE(f.media.starts, QVector<qint64>({9000, 9000}));
        f.progress(9999);
        f.media.ended = true;
        f.player.mediaEnded();
        f.progress(10000);
        QCOMPARE(f.finished.count(), 2);
    }

    void modeChangeAndFileChange()
    {
        Fixture f;
        f.player.setRepeating(true);
        f.player.playSegment(1000, 2000);
        f.player.playSegment(3000, 4000);
        f.player.stopForModeChange();
        f.arrive(1000);
        QVERIFY(!f.player.repeating());
        QVERIFY(f.media.starts.isEmpty());
        QVERIFY(!f.player.restart());

        f.player.setRepeating(true);
        f.player.playSegment(3000, 4000);
        f.arrive(3000);
        f.progress(4000);
        f.player.stopForModeChange();
        f.advance(20000);
        QCOMPARE(f.player.state(), State::Ready);
        QVERIFY(!f.media.running);
        QVERIFY(!f.player.repeating());

        f.player.playSegment(1500, 2500);
        f.player.beginLoading();
        f.media.ready = false;
        f.arrive(1500);
        f.player.positionReported(2500);
        f.media.ready = true;
        f.advance(5000);
        QCOMPARE(f.player.state(), State::Ready);
        QCOMPARE(f.media.starts.size(), 1);
        QVERIFY(!f.player.restart());
    }

    void failureDuringWait()
    {
        Fixture f;
        f.player.setRepeating(true);
        f.player.playSegment(100, 300);
        f.arrive(100);
        f.progress(300);
        f.player.fail("Fehler");
        f.advance(5000);
        QCOMPARE(f.player.state(), State::Error);
        QCOMPARE(f.media.seeks.size(), 1);
        QCOMPARE(f.failed.count(), 1);
        QVERIFY(!f.media.running);
    }
};

QTEST_GUILESS_MAIN(TestPlayback)
#include "test_playback.moc"

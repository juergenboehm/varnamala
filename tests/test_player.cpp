#include "app/MappingDocument.h"
#include "app/VideoOutput.h"
#include "player/VideoSegmentPlayer.h"
#include "storage/MappingFile.h"
#include "ui/PlayerWindow.h"
#include "ui/AksharaGrid.h"

#include <QAction>
#include <QLabel>
#include <QMessageBox>
#include <QSplitter>
#include <QTimer>

#include <QCheckBox>
#include <QFile>
#include <QSpinBox>
#include <QLineEdit>
#include <QProcess>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalSpy>
#include <QSlider>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTest>
#include <QVideoWidget>
#include <QWindow>

class TestPlayer : public QObject
{
    Q_OBJECT
    QTemporaryDir preferences;
    QString clip;

private slots:
    void initTestCase()
    {
        configureVideoOutput();
        QVERIFY(preferences.isValid());
        QCoreApplication::setOrganizationName("varnamala-tests");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, preferences.path());
        const auto ffmpeg = QStandardPaths::findExecutable("ffmpeg");
        if (ffmpeg.isEmpty())
            return;
        const auto path = preferences.filePath("Test mit Leerzeichen.webm");
        QProcess generator;
        generator.start(ffmpeg, {"-loglevel", "error", "-f", "lavfi", "-i",
                                 "testsrc2=size=160x90:rate=30", "-t", "2",
                                 "-c:v", "libvpx", "-threads", "2", "-an", path});
        QVERIFY(generator.waitForFinished(5000));
        if (generator.exitCode() == 0)
            clip = path;
    }

    void noMedia()
    {
        VideoSegmentPlayer player;
        QVERIFY(!player.ready());
        QVERIFY(!player.seek(0));
        QVERIFY(!player.playSegment(0, 1000));
        player.resume();
        QVERIFY(!player.playing());
        QVERIFY(!player.seeking());
    }

    void invalidFile()
    {
        VideoSegmentPlayer player;
        QSignalSpy failure(&player, &VideoSegmentPlayer::failed);
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QVERIFY(!player.openFile(directory.path()));
        QVERIFY(!player.openFile(directory.filePath("fehlt.webm")));
        QVERIFY(!player.openFile("https://example.invalid/video.webm"));
        QCOMPARE(failure.count(), 3);
        QVERIFY(!player.ready());
    }

    void initialWindow()
    {
        PlayerWindow window;
        window.show();
        for (auto *field : window.findChildren<QLineEdit *>())
            QVERIFY(!field->isEnabled());
        for (auto *slider : window.findChildren<QSlider *>())
            QVERIFY(!slider->isEnabled());
        int enabled = 0;
        for (auto *button : window.findChildren<QPushButton *>()) {
            if (button->isEnabled()) {
                QVERIFY(button->text().contains("öffnen") || button->text().contains("Video"));
                ++enabled;
            }
        }
        QCOMPARE(enabled, 2);
        window.openFile(QString());
        QVERIFY(window.statusBar()->currentMessage().contains("nicht lesbar"));
    }

    void syntheticVideo()
    {
        if (clip.isEmpty())
            QSKIP("Der optionale Wiedergabetest benötigt FFmpeg mit libvpx.");
        const auto &path = clip;
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        PlayerWindow window;
        window.show();
        auto *player = window.findChild<VideoSegmentPlayer *>();
        QVERIFY(player);
        QFile json(directory.filePath("liste.json"));
        QVERIFY(json.open(QIODevice::WriteOnly));
        const QByteArray data = R"({"version":1,"video":"alt.webm","aksharas":[
            {"group":"Vokale","devanagari":"अ","iast":"a","start":1700,"end":2000}
        ]})";
        QCOMPARE(json.write(data), qint64(data.size()));
        json.close();
        varnamala::MappingDocument doc;
        QCOMPARE(doc.beginOpen(json.fileName()), QString());
        QVERIFY(doc.needsReplacement());
        QCOMPARE(doc.confirmReplacement(path), QString());
        QFile active(preferences.filePath("leer.json"));
        QVERIFY(active.open(QIODevice::WriteOnly));
        active.write(R"({"version":1,"video":"Test mit Leerzeichen.webm","aksharas":[]})");
        active.close();
        window.openMapping(active.fileName());
        QTRY_VERIFY(player->ready());
        QCOMPARE(player->duration(), 2000);
        QCOMPARE(doc.activate(path, player->duration()), QString());
        QVERIFY(doc.isModified());
        const auto segment = doc.mapping().aksharas.first().segment;
        QVERIFY(segment);
        QVERIFY(!player->playing());
        QVERIFY(!player->seek(-1));
        QVERIFY(!player->seek(2001));
        QVERIFY(!player->playSegment(-1, 200));
        QVERIFY(!player->playSegment(200, 200));
        QVERIFY(!player->playSegment(201, 200));
        QVERIFY(!player->playSegment(0, 2001));

        auto *start = window.findChild<QLineEdit *>("segmentStart");
        auto *end = window.findChild<QLineEdit *>("segmentEnd");
        QVERIFY(start && end);
        QCOMPARE(end->text(), QString("00:02.000"));
        QPushButton *playSegment = nullptr;
        for (auto *button : window.findChildren<QPushButton *>())
            if (button->text() == "Abschnitt abspielen")
                playSegment = button;
        QVERIFY(playSegment);
        start->setText("00:01.000");
        for (const auto *invalid : {"00:00.900", "00:02.001", "00:00.XX"}) {
            end->setText(invalid);
            QVERIFY(!playSegment->isEnabled());
        }

        end->setText("00:01.500");
        QVERIFY(playSegment->isEnabled());
        QSignalSpy finished(player, &VideoSegmentPlayer::finished);
        playSegment->click();
        QTRY_VERIFY(player->playing());
        player->pause();
        QVERIFY(!player->playing());
        QCOMPARE(finished.count(), 0);
        player->resume();
        QTRY_COMPARE(finished.count(), 1);
        QVERIFY(!player->playing());
        QVERIFY(player->position() >= 1500);

        QVERIFY(player->seek(100));
        QTRY_VERIFY(!player->seeking());
        QVERIFY(!player->playing());
        QVERIFY(qAbs(player->position() - 100) <= 2);
        QVERIFY(player->playSegment(segment->start, segment->end));
        QTRY_COMPARE(finished.count(), 2);
        QTest::qWait(100);
        QCOMPARE(finished.count(), 2);
        QVERIFY(!player->playing());
        QCOMPARE(player->position(), player->duration());

        QVERIFY(player->playSegment(0, 400));
        QTRY_COMPARE(finished.count(), 3);
        QVERIFY(!player->playing());
        QVERIFY(player->position() >= 400 && player->position() < 1000);

        // A läuft, B wird angefordert, dann noch im Sprung zurück nach A.
        QSignalSpy positioned(player, &VideoSegmentPlayer::positioned);
        QVERIFY(player->playSegment(200, 850));
        QTRY_VERIFY(player->playing());
        QVERIFY(player->playSegment(1300, 1800));
        QVERIFY(player->playSegment(200, 650));
        QTRY_COMPARE(finished.count(), 4);
        QCOMPARE(positioned.count(), 2);
        QVERIFY(qAbs(positioned.last().first().toLongLong() - 200) <= 2);
        QVERIFY(player->position() >= 650 && player->position() < 1000);

        auto *repeat = window.findChild<QCheckBox *>("repeat");
        auto *delay = window.findChild<QSpinBox *>();
        QVERIFY(repeat && delay);
        QVERIFY(!repeat->isChecked());
        QCOMPARE(delay->value(), 2);
        delay->setValue(0);
        repeat->click();
        QVERIFY(player->repeating());
        QVERIFY(player->playSegment(1100, 1300));
        QVERIFY(player->playSegment(200, 400));
        QVERIFY(player->playSegment(1100, 1350));
        QTRY_VERIFY(finished.count() >= 6);
        repeat->click();
        QTRY_VERIFY(!player->playing() && !player->seeking());
        QCOMPARE(player->state(), VideoSegmentPlayer::State::Finished);
        QVERIFY(player->position() >= 1350 && player->position() < 1700);

        delay->setValue(1);
        repeat->click();
        const int before = finished.count();
        QVERIFY(player->playSegment(150, 350));
        QTRY_COMPARE(finished.count(), before + 1);
        QCOMPARE(player->state(), VideoSegmentPlayer::State::RepeatWait);
        window.openFile(path);
        QTRY_VERIFY(player->ready());
        QVERIFY(!player->repeating());
        QVERIFY(!repeat->isChecked());
        QVERIFY(!player->playing());
        QVERIFY(player->playSegment(1400, 1600));
        player->pause();
        QTRY_VERIFY(!player->seeking());
        QVERIFY(!player->playing());
        QVERIFY(qAbs(player->position() - 1400) <= 2);
        player->resume();
        QTRY_COMPARE(finished.count(), before + 2);
        QVERIFY(!player->playing());

        repeat->click();
        delay->setValue(0);
        player->setRate(0.5);
        QVERIFY(player->preview(600, 800));
        QTRY_COMPARE(finished.count(), before + 3);
        QCOMPARE(player->state(), VideoSegmentPlayer::State::Finished);
        QVERIFY(player->repeating());
        player->playFree();
        QTRY_VERIFY(player->position() > 900);
        QCOMPARE(player->state(), VideoSegmentPlayer::State::FreePlaying);
        player->stopForModeChange();
        QCOMPARE(player->state(), VideoSegmentPlayer::State::Ready);
        QVERIFY(!repeat->isChecked());
        QVERIFY(!player->playing());
    }

    void keyboardGrid()
    {
        AksharaGrid grid;
        const varnamala::Segment segment{10, 300};
        grid.setMapping({"video", {
            {"Vokale", "अ", "a", segment}, {"Vokale", "आ", "ā", {}},
            {"Vokale", "इ", "i", segment}, {"Konsonanten", "ज्ञ", "jña", segment}
        }});
        grid.resize(460, 450);
        grid.show();
        QTRY_VERIFY(grid.isVisible());
        const auto keys = grid.findChildren<QPushButton *>("letter");
        QCOMPARE(keys.size(), 4);
        QVERIFY(!keys[1]->isEnabled());
        QVERIFY(keys[1]->accessibleName().contains("Keine Zeitmarken"));
        QSignalSpy activation(&grid, &AksharaGrid::activated);
        keys[0]->setFocus();
        QTRY_VERIFY(keys[0]->hasFocus());
        for (auto *key : keys) {
            int lines = 0;
            for (auto *label : key->findChildren<QLabel *>())
                lines += label->sizeHint().height();
            QVERIFY(key->height() >= lines);
        }
        QTest::keyClick(keys[0], Qt::Key_Right);
        QVERIFY(keys[2]->hasFocus());
        QCOMPARE(activation.count(), 0);
        QTest::keyClick(keys[2], Qt::Key_Down);
        QVERIFY(keys[3]->hasFocus());
        QTest::keyClick(keys[3], Qt::Key_Return);
        QCOMPARE(activation.count(), 1);
        QCOMPARE(activation.first().first().toInt(), 3);
        QVERIFY(keys[3]->isChecked());
        QTest::keyClick(keys[3], Qt::Key_Up);
        QVERIFY(keys[0]->hasFocus());
        grid.setIastVisible(false);
        for (auto *label : keys[3]->findChildren<QLabel *>())
            QCOMPARE(label->isVisible(), label->text() == "ज्ञ");
        grid.resize(225, 260);
        QTRY_VERIFY(keys[2]->y() > keys[0]->y());
        QVERIFY(keys[3]->isChecked());
    }

    void referenceGrid()
    {
        varnamala::Mapping lesson;
        const auto path = QFINDTESTDATA("../examples/M07.json");
        QCOMPARE(varnamala::MappingFile::read(path, lesson), QString());
        AksharaGrid grid;
        grid.setMapping(lesson);
        grid.resize(300, 450);
        grid.show();
        const auto keys = grid.findChildren<QPushButton *>("letter");
        QCOMPARE(keys.size(), 49);
        auto *viewport = grid.findChild<QScrollArea *>()->viewport();
        auto visible = [viewport](QPushButton *key) {
            return viewport->rect().contains(key->mapTo(viewport, key->rect().center()));
        };
        keys.first()->setFocus();
        QTRY_VERIFY(keys.first()->hasFocus());
        for (int i = 0; i < keys.size(); ++i) {
            if (i)
                QTest::keyClick(keys.at(i - 1), Qt::Key_Tab);
            auto *key = keys.at(i);
            QVERIFY2(key->hasFocus() && visible(key), qPrintable(key->accessibleName()));
        }
        QTest::keyClick(keys.last(), Qt::Key_Return);
        QVERIFY(keys.last()->isChecked());
        grid.resize(225, 300);
        QTest::qWait(50);
        QTRY_VERIFY(visible(keys.last()));
        grid.setIastVisible(false);
        QTest::qWait(50);
        QTRY_VERIFY(visible(keys.last()));
        grid.setIastVisible(true);
        QTest::qWait(50);
        QTRY_VERIFY(visible(keys.last()));
        QVERIFY(keys.last()->isChecked());
    }

    void learningWindow()
    {
        if (clip.isEmpty())
            QSKIP("Der optionale Wiedergabetest benötigt FFmpeg mit libvpx.");
        QFile mapping(preferences.filePath("lernen.json"));
        QVERIFY(mapping.open(QIODevice::WriteOnly));
        mapping.write(R"({"version":1,"video":"Test mit Leerzeichen.webm","aksharas":[
            {"group":"Vokale","devanagari":"इ","iast":"i","start":100,"end":850},
            {"group":"Konsonanten","devanagari":"ट","iast":"ṭa","start":1250,"end":1600},
            {"group":"Konsonanten","devanagari":"ह","iast":"ha"}
        ]})");
        mapping.close();
        PlayerWindow window;
        window.resize(770, 550);
        window.show();
        window.openMapping(mapping.fileName());
        auto *player = window.findChild<VideoSegmentPlayer *>();
        QTRY_VERIFY(player->ready());
        QVERIFY(!player->playing());
        auto *grid = window.findChild<AksharaGrid *>();
        const auto letters = grid->findChildren<QPushButton *>("letter");
        QCOMPARE(letters.size(), 3);
        QVERIFY(!letters[2]->isEnabled());
        auto *play = window.findChild<QPushButton *>("play");
        auto *restart = window.findChild<QPushButton *>("restart");
        auto *repeat = window.findChild<QCheckBox *>("repeat");
        auto *selection = window.findChild<QLabel *>("selection");
        QVERIFY(!play->isEnabled());
        QSignalSpy starts(player, &VideoSegmentPlayer::positioned);
        QSignalSpy stops(player, &VideoSegmentPlayer::finished);
        letters[0]->click();
        letters[1]->click();
        letters[0]->click();
        QTRY_VERIFY(player->playing());
        QCOMPARE(starts.count(), 1);
        QCOMPARE(starts.first().first().toLongLong(), 100);
        QCOMPARE(selection->text(), QString("i  ·  Vokale"));
        QVERIFY(letters[0]->isChecked() && !letters[1]->isChecked());
        player->setFocus();
        QTest::keyClick(player, Qt::Key_Space);
        QCOMPARE(player->state(), VideoSegmentPlayer::State::Paused);
        play->click();
        QVERIFY(player->playing());
        restart->click();
        QTRY_COMPARE(starts.count(), 2);
        letters[0]->click();
        QTRY_COMPARE(starts.count(), 3);
        repeat->click();
        QTRY_COMPARE(stops.count(), 1);
        QCOMPARE(player->state(), VideoSegmentPlayer::State::RepeatWait);
        letters[1]->click();
        QTRY_COMPARE(starts.count(), 4);
        QCOMPARE(starts.last().first().toLongLong(), 1250);
        QAction *mode = nullptr;
        for (auto *action : window.findChildren<QAction *>())
            if (action->text().contains("Wiedergabeprüfung"))
                mode = action;
        QVERIFY(mode);
        mode->trigger();
        QVERIFY(!player->playing() && !player->repeating());
        QVERIFY(letters[1]->isChecked());
        auto *start = window.findChild<QLineEdit *>("segmentStart");
        QCOMPARE(start->text(), QString("00:01.250"));
        QVERIFY(start->isVisible());
        mode->trigger();
        QVERIFY(!start->isVisible());
        QVERIFY(letters[1]->isChecked());
        QVERIFY(!player->playing());
        play->click();
        QTRY_COMPARE(stops.count(), 2);

        // Der bisherige Film und die Auswahl bleiben nach einem Fehler benutzbar.
        QFile broken(preferences.filePath("zu-lang.json"));
        QVERIFY(broken.open(QIODevice::WriteOnly));
        broken.write(R"({"version":1,"video":"Test mit Leerzeichen.webm","aksharas":[
            {"group":"Vokale","devanagari":"इ","iast":"i","start":100,"end":9000}
        ]})");
        broken.close();
        window.openMapping(broken.fileName());
        QTRY_VERIFY(window.statusBar()->currentMessage().contains("zu kurz"));
        QTRY_VERIFY(grid->isEnabled());
        QVERIFY(letters[1]->isChecked());
        QVERIFY(!player->playing());
        letters[0]->click();
        QTRY_VERIFY(player->playing());
        player->pause();

        auto *across = qobject_cast<QSplitter *>(window.centralWidget());
        auto *left = qobject_cast<QSplitter *>(across->widget(0));
        QCOMPARE(across->widget(1), grid);
        QVERIFY(!across->childrenCollapsible() && !left->childrenCollapsible());
        const auto held = player->position();
        auto *media = player->findChild<QMediaPlayer *>();
        auto *edit = window.findChild<QAction *>("edit");
        edit->trigger();
        window.resize(1080, 700);
        across->setSizes({690, 380});
        left->setSizes({300, 330});
        QCoreApplication::processEvents();
        QVERIFY(grid->isVisible() && player->isVisible() && start->isVisible());
        QCOMPARE(grid->height(), left->height());
        QVERIFY(grid->x() >= left->width());
        QVERIFY(letters[0]->isChecked());
        QCOMPARE(start->text(), QString("00:00.100"));
        edit->trigger();
        window.resize(770, 550);
        across->setSizes({465, 299});
        left->setSizes({260, 220});
        grid->setIastVisible(false);
        window.findChild<QSpinBox *>()->setValue(8);
        QCoreApplication::processEvents();
        QVERIFY(letters[0]->isChecked() && player->isVisible() && !start->isVisible());
        QCOMPARE(player->findChild<QMediaPlayer *>(), media);
        QVERIFY(qAbs(player->position() - held) <= 10);
        const auto widths = across->sizes();
        const auto heights = left->sizes();
        QVERIFY(window.close());
        PlayerWindow restored;
        restored.show();
        restored.restoreLastFile();
        auto *loaded = restored.findChild<VideoSegmentPlayer *>();
        QTRY_VERIFY(loaded->ready());
        QVERIFY(!loaded->playing());
        QVERIFY(!restored.findChild<AksharaGrid *>()->iastVisible());
        QCOMPARE(restored.findChild<QSpinBox *>()->value(), 8);
        auto *outer = qobject_cast<QSplitter *>(restored.centralWidget());
        auto *inner = qobject_cast<QSplitter *>(outer->widget(0));
        QVERIFY(qAbs(outer->sizes().last() - widths.last()) <= 2);
        QVERIFY(qAbs(inner->sizes().last() - heights.last()) <= 2);
        QVERIFY(!restored.isWindowModified());
        restored.openFile(clip);
        QTRY_VERIFY(restored.isWindowModified());
        QTimer::singleShot(0, [] {
            if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
                box->button(QMessageBox::Cancel)->click();
        });
        QVERIFY(!restored.windowHandle()->close());
        QVERIFY(restored.isVisible());
        QVERIFY(loaded->ready());
        QVERIFY(loaded->findChild<QVideoWidget *>()->mediaObject());
    }

    void windowClose_data()
    {
        QTest::addColumn<QString>("phase");
        for (auto phase : {"loading", "ready", "seeking", "playing", "waiting", "menu"})
            QTest::newRow(phase) << QString(phase);
    }

    void windowClose()
    {
        QFETCH(QString, phase);
        if (clip.isEmpty())
            QSKIP("Der optionale Wiedergabetest benötigt FFmpeg mit libvpx.");
        QFile mapping(preferences.filePath("schliessen.json"));
        QVERIFY(mapping.open(QIODevice::WriteOnly));
        mapping.write(R"({"version":1,"video":"Test mit Leerzeichen.webm","aksharas":[
            {"group":"Vokale","devanagari":"इ","iast":"i","start":100,"end":500}
        ]})");
        mapping.close();
        PlayerWindow window;
        window.show();
        window.openMapping(mapping.fileName());
        auto *player = window.findChild<VideoSegmentPlayer *>();
        auto *video = player->findChild<QVideoWidget *>();
        QVERIFY(video->mediaObject());
        if (phase != "loading") {
            QTRY_VERIFY(player->ready());
            if (phase != "ready") {
                player->setRepeating(true);
                window.findChild<QPushButton *>("letter")->click();
                if (phase == "seeking")
                    QVERIFY(player->seeking());
                else if (phase == "waiting")
                    QTRY_COMPARE(player->state(), VideoSegmentPlayer::State::RepeatWait);
                else
                    QTRY_VERIFY(player->playing());
            }
        }

        if (phase == "menu") {
            auto *quit = window.findChild<QAction *>("quit");
            QVERIFY(quit);
            quit->trigger();
        } else {
            // Schließen über das native Fenster wie beim Klick auf das Fensterkreuz.
            QVERIFY(window.windowHandle()->close());
        }
        QVERIFY(!window.isVisible());
        QVERIFY(!video->mediaObject());
        QCOMPARE(player->state(), VideoSegmentPlayer::State::Empty);
        QVERIFY(!player->repeating());
        QVERIFY(!player->startPending());
    }

    void x11VideoOutput()
    {
        const char *window = "QT_GSTREAMER_WINDOW_VIDEOSINK";
        const char *widget = "QT_GSTREAMER_WIDGET_VIDEOSINK";
        const char *gl = "GST_GL_PLATFORM";
        const char *rank = "GST_PLUGIN_FEATURE_RANK";
        const auto oldRank = qgetenv(rank);
        qunsetenv(rank);
        const auto oldWindow = qgetenv(window);
        const auto oldWidget = qgetenv(widget);
        const auto oldGl = qgetenv(gl);
        qunsetenv(window);
        qunsetenv(widget);
        qunsetenv(gl);
        configureVideoOutput("offscreen");
        const bool unchanged = !qEnvironmentVariableIsSet(window) && !qEnvironmentVariableIsSet(widget)
            && !qEnvironmentVariableIsSet(gl) && !qEnvironmentVariableIsSet(rank);
        qputenv(rank, "other:80");
        configureVideoOutput("xcb");
        configureVideoOutput("xcb");
        const auto rankDefault = qgetenv(rank);
        const auto windowDefault = qgetenv(window);
        const auto widgetDefault = qgetenv(widget);
        const auto glDefault = qgetenv(gl);
        qputenv(window, "xvimagesink");
        qputenv(widget, "ximagesink");
        qputenv(gl, "glx");
        qputenv(rank, "avdec_vp8:400");
        configureVideoOutput("xcb");
        const auto windowOverride = qgetenv(window);
        const auto widgetOverride = qgetenv(widget);
        const auto glOverride = qgetenv(gl);
        const auto rankOverride = qgetenv(rank);
        oldRank.isNull() ? qunsetenv(rank) : qputenv(rank, oldRank);
        oldWindow.isNull() ? qunsetenv(window) : qputenv(window, oldWindow);
        oldWidget.isNull() ? qunsetenv(widget) : qputenv(widget, oldWidget);
        oldGl.isNull() ? qunsetenv(gl) : qputenv(gl, oldGl);

        QVERIFY(unchanged);
        QCOMPARE(rankDefault, QByteArray("other:80,vp8dec:512"));
        QCOMPARE(rankOverride, QByteArray("avdec_vp8:400"));
        QCOMPARE(windowDefault, QByteArray("glimagesink"));
        QCOMPARE(widgetDefault, QByteArray("none"));
        QCOMPARE(glDefault, QByteArray("egl"));
        QCOMPARE(windowOverride, QByteArray("xvimagesink"));
        QCOMPARE(widgetOverride, QByteArray("ximagesink"));
        QCOMPARE(glOverride, QByteArray("glx"));
    }
};

QTEST_MAIN(TestPlayer)
#include "test_player.moc"

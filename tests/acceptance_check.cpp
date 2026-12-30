#include "app/VideoOutput.h"
#include "player/VideoSegmentPlayer.h"
#include "storage/MappingFile.h"
#include "ui/PlayerWindow.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QPushButton>
#include <QSignalSpy>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QTest>

// Bewusst außerhalb von CTest. Erster Strich, Standbild und Ton sind am
// Arbeitsplatz zu beurteilen. Die Messwerte prüfen nur den Transport.
class AcceptanceCheck : public QObject
{
    Q_OBJECT
private slots:
    void referenceFilm()
    {
        using State = VideoSegmentPlayer::State;
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
        QSettings().setValue("volume", 20);

        varnamala::Mapping sample;
        const auto example = QFINDTESTDATA("../examples/M04.json");
        QCOMPARE(varnamala::MappingFile::read(example, sample), QString());
        sample.video = QFileInfo(QCoreApplication::arguments().at(1)).canonicalFilePath();
        const auto path = directory.filePath("M06.json");
        QCOMPARE(varnamala::MappingFile::write(path, sample), QString());

        PlayerWindow window;
        window.show();
        window.openMapping(path);
        auto *player = window.findChild<VideoSegmentPlayer *>();
        QTRY_VERIFY_WITH_TIMEOUT(player->ready(), 11000);
        QVERIFY(!player->playing());
        QVERIFY(player->hasAudio());
        QVERIFY(qAbs(player->duration() - 691289) <= 2);
        const auto letters = window.findChildren<QPushButton *>("letter");
        QCOMPARE(letters.size(), 4);
        auto *edit = window.findChild<QAction *>("edit");
        auto *preview = window.findChild<QPushButton *>("preview");
        auto *play = window.findChild<QPushButton *>("play");
        auto *restart = window.findChild<QPushButton *>("restart");
        auto *repeat = window.findChild<QCheckBox *>("repeat");
        auto *delay = window.findChild<QSpinBox *>();
        auto *tempo = window.findChild<QComboBox *>("tempo");
        QVERIFY(edit && preview && play && restart && repeat && delay && tempo);
        delay->setValue(1);
        QSignalSpy starts(player, &VideoSegmentPlayer::positioned);
        QSignalSpy stops(player, &VideoSegmentPlayer::finished);

        // Jede Lernwiedergabe springt vorwärts, die zugehörige Probe zurück.
        const QList<double> rates{1.0, 0.75, 0.5, 1.0};
        for (int i = 0; i < letters.size(); ++i) {
            const auto &entry = sample.aksharas.at(i);
            QVERIFY(entry.segment);
            const auto section = *entry.segment;
            tempo->setCurrentIndex(tempo->findData(rates[i]));
            QCOMPARE(player->rate(), rates[i]);
            for (bool probe : {false, true}) {
                const auto from = player->position();
                const auto title = QString("M06 · %1 · %2 · %3× · %4")
                    .arg(entry.devanagari, probe ? "Probe" : "Lernen")
                    .arg(rates[i]).arg(from < section.start ? "vorwärts" : "rückwärts");
                qInfo().noquote() << title << "von" << from << "nach" << section.start;
                QVERIFY(probe ? from > section.start : from < section.start);
                starts.clear();
                stops.clear();
                if (probe) {
                    edit->trigger();
                    QVERIFY(edit->isChecked() && preview->isEnabled());
                    QVERIFY(letters[i]->isChecked());
                    preview->click();
                } else {
                    if (i == 0) {
                        letters[0]->click();
                        letters[2]->click();
                    }
                    letters[i]->click();
                }
                window.setWindowTitle(title);
                QVERIFY(player->isVisible() && letters[i]->isChecked());
                QVERIFY(starts.wait(6000));
                QCOMPARE(starts.count(), 1);
                QVERIFY(qAbs(starts.last().first().toLongLong() - section.start) <= 2);
                QElapsedTimer elapsed;
                elapsed.start();
                if (!probe && i == 0) {
                    QTest::qWait(700);
                    play->click();
                    QCOMPARE(player->state(), State::Paused);
                    const auto paused = player->position();
                    QTest::qWait(450);
                    QVERIFY(qAbs(player->position() - paused) <= 10);
                    play->click();
                    QTRY_VERIFY(player->position() > paused + 200);
                    restart->click();
                    QVERIFY(starts.wait(6000));
                    QCOMPARE(starts.count(), 2);
                    QVERIFY(qAbs(starts.last().first().toLongLong() - section.start) <= 2);
                    elapsed.restart();
                }
                const bool loop = !probe && i == 1;
                if (loop)
                    repeat->click();
                const int passes = loop ? 2 : 1;
                qint64 held = 0;
                for (int pass = 0; pass < passes; ++pass) {
                    QVERIFY(stops.wait(18000));
                    const auto elapsedMs = elapsed.elapsed();
                    const auto reported = stops.last().first().toLongLong();
                    QCOMPARE(stops.count(), pass + 1);
                    QVERIFY(reported >= section.end);
                    QVERIFY(qAbs(elapsedMs - (section.end - section.start) / rates[i]) < 500);
                    QCOMPARE(player->state(), loop ? State::RepeatWait : State::Finished);
                    // finished meldet den Auslöser von pause(). Die Backend-Uhr
                    // kann bis zum tatsächlichen Stillstand noch weiterlaufen.
                    QTest::qWait(100);
                    held = player->position();
                    qInfo() << "Endmarke" << section.end << "Signal" << reported
                            << "Stand" << held << "Laufzeit" << elapsedMs;
                    QVERIFY(held >= section.end);
                    QTest::qWait(400);
                    QCOMPARE(player->position(), held);
                    if (loop && pass == 0) {
                        QVERIFY(starts.wait(6000));
                        QCOMPARE(starts.count(), 2);
                        QVERIFY(qAbs(starts.last().first().toLongLong() - section.start) <= 2);
                        elapsed.restart();
                    } else if (loop) {
                        repeat->click();
                        QTest::qWait(900);
                        QCOMPARE(starts.count(), 2);
                        QCOMPARE(player->state(), State::Finished);
                    }
                }
                if (probe) {
                    edit->trigger();
                    QVERIFY(!edit->isChecked() && letters[i]->isChecked());
                    QCOMPARE(player->position(), held);
                }
            }
        }
        QVERIFY(!window.isWindowModified());
        QVERIFY(window.close());
    }
};

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    configureVideoOutput();
    if (argc != 2 || !QFileInfo(app.arguments().at(1)).isFile()) {
        qCritical("Aufruf: acceptance_check <Referenzfilm>");
        return 2;
    }
    app.setOrganizationName("varnamala-m06");
    AcceptanceCheck check;
    return QTest::qExec(&check, 1, argv);
}

#include "acceptance_check.moc"

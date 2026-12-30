#include "app/VideoOutput.h"
#include "model/EntryDraft.h"
#include "player/VideoSegmentPlayer.h"
#include "storage/MappingFile.h"
#include "ui/PlayerWindow.h"
#include "ui/Timeline.h"
#include "ui/TimeEditor.h"

#include <QAction>
#include <QComboBox>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QWindow>

using namespace varnamala;

namespace {
void reply(QString label)
{
    QTimer::singleShot(0, [label] {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        QVERIFY(box);
        for (auto *key : box->buttons()) {
            if (key->text().remove('&') == label && key->isEnabled()) {
                key->click();
                return;
            }
        }
        box->reject();
        QFAIL(qPrintable(label));
    });
}

void choosePath(QString path)
{
    QTimer::singleShot(0, [path] {
        auto *dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
        QVERIFY(dialog);
        if (path.isEmpty()) {
            dialog->reject();
            return;
        }
        const QFileInfo target(path);
        dialog->setDirectory(target.absolutePath());
        auto *name = dialog->findChild<QLineEdit *>("fileNameEdit");
        name->setFocus();
        name->selectAll();
        QTest::keyClicks(name, target.fileName());
        if (dialog->selectedFiles() != QStringList{path}) {
            dialog->reject();
            QFAIL("Falsches Speicherziel im Testdialog.");
        }
        QMetaObject::invokeMethod(dialog, "accept");
    });
}

struct Window : PlayerWindow {
    VideoSegmentPlayer *player = findChild<VideoSegmentPlayer *>();
    TimeEditor *editor = findChild<TimeEditor *>();
    QLineEdit *field(const QString &name) { return findChild<QLineEdit *>(name); }
    QPushButton *button(const QString &name) { return findChild<QPushButton *>(name); }
    QAction *action(const QString &name) { return findChild<QAction *>(name); }
    QList<QPushButton *> letters() { return findChildren<QPushButton *>("letter"); }
    void enter(QString glyph, QString iast, QString group, QString start = {}, QString end = {})
    {
        field("devanagari")->setText(glyph);
        field("iast")->setText(iast);
        findChild<QComboBox *>("groupName")->setCurrentText(group);
        field("segmentStart")->setText(start);
        field("segmentEnd")->setText(end);
    }
};
}

class TestEditor : public QObject
{
    Q_OBJECT
    QTemporaryDir directory;
    QString clip;
    QString file;

private slots:
    void initTestCase()
    {
        configureVideoOutput();
        QVERIFY(directory.isValid());
        QCoreApplication::setOrganizationName("varnamala-editor-test");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
        QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
        const auto ffmpeg = QStandardPaths::findExecutable("ffmpeg");
        if (ffmpeg.isEmpty())
            return;
        const auto video = directory.filePath("film.webm");
        if (QProcess::execute(ffmpeg, {"-loglevel", "error", "-f", "lavfi", "-i",
            "testsrc2=size=160x90:rate=30", "-t", "2", "-c:v", "libvpx", "-threads", "2",
            "-an", video}) != 0)
            return;
        clip = video;
        file = directory.filePath("test.json");
        QFile json(file);
        QVERIFY(json.open(QIODevice::WriteOnly));
        json.write(R"({"version":1,"video":"film.webm","aksharas":[
            {"devanagari":"इ","iast":"i","group":"Vokale","start":100,"end":500},
            {"devanagari":"ट","iast":"ṭa","group":"Konsonanten","start":500,"end":1000},
            {"devanagari":"ह","iast":"ha","group":"Konsonanten"}
        ]})");
    }

    void draft()
    {
        Mapping mapping{"/video", {{"A", "इ", "i", {}}, {"B", "ट", "ṭa", {}}, {"A", "आ", "ā", {}}}};
        QCOMPARE(groupNeighbor(mapping.aksharas, 0, 1), 2);
        QCOMPARE(groupNeighbor(mapping.aksharas, 2, -1), 0);
        QCOMPARE(groupNeighbor(mapping.aksharas, 1, 1), -1);
        auto draft = EntryDraft::fromEntry(mapping.aksharas.first());
        Akshara result;
        QCOMPARE(draft.validate(mapping, 0, 2000, result), QString());
        QVERIFY(!result.segment);
        QVERIFY(!draft.validate(mapping, -1, 2000, result).isEmpty());
        draft.end = "00:02.000";
        QVERIFY(draft.validate(mapping, 0, 2000, result).contains("Anfang"));
        draft.start = "00:01.100";
        QCOMPARE(draft.validate(mapping, 0, 2000, result), QString());
        QCOMPARE(result.segment->start, 1100);
        QCOMPARE(result.segment->end, 2000);
        for (const auto &invalid : {"", "00:01.100", "00:01.099", "00:02.001", "x"}) {
            draft.end = invalid;
            QVERIFY(!draft.validate(mapping, 0, 2000, result).isEmpty());
        }
        QVERIFY(!mapping.aksharas.first().segment);
    }

    void groupOrder()
    {
        if (clip.isEmpty())
            QSKIP("FFmpeg mit libvpx fehlt.");
        Window w;
        w.show();
        w.openFile(clip);
        QTRY_VERIFY(w.player->ready());
        auto *group = w.findChild<QComboBox *>("groupName");
        QVERIFY(group->isEditable());
        QVERIFY(group->currentText().isEmpty());
        QCOMPARE(group->count(), standardGroups().size());
        QCOMPARE(group->itemText(0), QString("Vokale"));
        QCOMPARE(group->itemText(group->count() - 1), QString("Konjunkte"));
        QVERIFY(group->findText("Palatale") > group->findText("Gutturale"));
        w.enter("च", "ca", "Palatale");
        w.button("apply")->click();
        w.button("addEntry")->click();
        w.enter("अ", "a", "Vokale");
        w.button("apply")->click();
        const auto headers = w.findChildren<QLabel *>("group");
        QCOMPARE(headers.size(), 2);
        QCOMPARE(headers[0]->text(), QString("Vokale"));
        QCOMPARE(headers[1]->text(), QString("Palatale"));
        QTRY_VERIFY(headers[0]->y() < headers[1]->y());
        QCOMPARE(w.letters()[1]->nextInFocusChain(), w.letters()[0]);
        QVERIFY(!w.button("moveEarlier")->isEnabled());
        QVERIFY(!w.button("moveLater")->isEnabled());
        w.button("addEntry")->click();
        w.enter("छ", "cha", "palatal");
        w.button("apply")->click();
        QVERIFY(w.button("moveEarlier")->isEnabled());
        w.button("moveEarlier")->click();
        QCOMPARE(w.field("devanagari")->text(), QString("छ"));
        QVERIFY(w.button("moveLater")->isEnabled());
        w.button("addEntry")->click();
        w.enter("१", "1", "Zahlen");
        w.button("apply")->click();
        QCOMPARE(group->itemText(group->count() - 1), QString("Zahlen"));
    }

    void freePlaybackToggle()
    {
        if (clip.isEmpty())
            QSKIP("FFmpeg mit libvpx fehlt.");
        using State = VideoSegmentPlayer::State;
        Window w;
        w.show();
        w.openFile(clip);
        QTRY_VERIFY(w.player->ready());
        auto *freePlay = w.button("freePlay");
        QCOMPARE(freePlay->text(), QString("Frei abspielen"));
        freePlay->click();
        QCOMPARE(freePlay->text(), QString("Halt"));
        QCOMPARE(w.player->state(), State::FreePlaying);
        QTRY_VERIFY(w.player->position() > 200);
        freePlay->click();
        QCOMPARE(freePlay->text(), QString("Frei abspielen"));
        QCOMPARE(w.player->state(), State::Paused);
        const auto held = w.player->position();
        QTest::qWait(150);
        QVERIFY(qAbs(w.player->position() - held) <= 10);
        freePlay->click();
        QCOMPARE(freePlay->text(), QString("Halt"));
        QVERIFY(w.player->position() >= held - 10);
        QTRY_VERIFY(w.player->position() > held + 80);

        w.player->setFocus();
        QTest::keyClick(w.player, Qt::Key_Space);
        QCOMPARE(freePlay->text(), QString("Frei abspielen"));
        w.button("play")->click();
        QCOMPARE(freePlay->text(), QString("Halt"));
        w.button("forward")->click();
        QTRY_VERIFY(w.player->ready());
        QCOMPARE(freePlay->text(), QString("Frei abspielen"));
        QVERIFY(w.player->preview(100, 800));
        QTRY_COMPARE(w.player->state(), State::SegmentPlaying);
        QCOMPARE(freePlay->text(), QString("Frei abspielen"));

        QVERIFY(w.player->seek(1700));
        QTRY_VERIFY(w.player->ready());
        freePlay->click();
        QTRY_COMPARE(w.player->state(), State::Finished);
        QCOMPARE(freePlay->text(), QString("Frei abspielen"));
        // Auch beim Neuladen am Filmende lässt sich der Start noch abbrechen.
        freePlay->click();
        QCOMPARE(freePlay->text(), QString("Halt"));
        freePlay->click();
        QTRY_COMPARE(w.player->state(), State::Paused);
        QCOMPARE(freePlay->text(), QString("Frei abspielen"));
        QVERIFY(!w.editor->modified());
    }

    void editing()
    {
        if (clip.isEmpty())
            QSKIP("FFmpeg mit libvpx fehlt.");
        Window w;
        w.show();
        w.openMapping(file);
        QTRY_VERIFY(w.player->ready());
        QVERIFY(!w.letters().last()->isEnabled());
        w.action("edit")->trigger();
        QVERIFY(w.letters().last()->isEnabled());
        w.letters()[0]->click();
        QVERIFY(!w.player->playing());
        QVERIFY(!w.editor->modified());
        QVERIFY(!w.isWindowModified());
        auto *start = w.field("segmentStart");
        auto *end = w.field("segmentEnd");
        auto *hint = w.findChild<QLabel *>("editorHint");
        QCOMPARE(start->text(), QString("00:00.100"));
        end->clear();
        QVERIFY(w.editor->modified());
        QVERIFY(!w.button("apply")->isEnabled());
        QVERIFY(!w.button("preview")->isEnabled());
        QVERIFY(hint->text().contains("Ende"));
        reply("Abbrechen");
        w.letters()[1]->click();
        QVERIFY(w.letters()[0]->isChecked());
        QVERIFY(end->text().isEmpty());
        reply("Abbrechen");
        w.action("edit")->trigger();
        QVERIFY(w.action("edit")->isChecked());
        reply("Abbrechen");
        w.action("save")->trigger();
        reply("Abbrechen");
        QVERIFY(!w.windowHandle()->close());
        reply("Abbrechen");
        w.openFile(clip);
        QVERIFY(w.editor->modified());
        end->setText("00:00.050");
        QVERIFY(hint->text().contains("nach dem Anfang"));
        end->setText("00:00.500");
        QVERIFY(!w.editor->modified());
        QVERIFY(hint->text().isEmpty());
        w.button("segmentEndMore")->click();
        QCOMPARE(end->text(), QString("00:00.533"));
        QVERIFY(hint->text().contains("ट"));
        QVERIFY(w.button("apply")->isEnabled());
        QSignalSpy finished(w.player, &VideoSegmentPlayer::finished);
        w.button("preview")->click();
        QTRY_COMPARE(finished.count(), 1);
        QVERIFY(w.player->position() >= 533);
        QVERIFY(!w.player->repeating());
        QVERIFY(!w.isWindowModified());
        w.button("revert")->click();
        QCOMPARE(end->text(), QString("00:00.500"));

        auto *timeline = w.findChild<Timeline *>();
        QSignalSpy seeks(timeline, &Timeline::seekRequested);
        QTest::mousePress(timeline, Qt::LeftButton, Qt::NoModifier, QPoint(10, 5));
        QVERIFY(!w.button("markIn")->isEnabled());
        QCOMPARE(seeks.count(), 0);
        QTest::mouseRelease(timeline, Qt::LeftButton, Qt::NoModifier, QPoint(timeline->width()/2, 5));
        QCOMPARE(seeks.count(), 1);
        QVERIFY(!w.button("markOut")->isEnabled());
        QTRY_VERIFY(w.player->ready());
        QVERIFY(qAbs(w.player->position() - 1000) < 15);
        QVERIFY(w.player->seek(0));
        QTRY_VERIFY(w.player->ready());
        w.button("back")->click();
        QTRY_VERIFY(w.player->ready());
        QCOMPARE(w.player->position(), 0);
        w.findChild<QComboBox *>("increment")->setCurrentIndex(1);
        w.button("forward")->click();
        QTRY_VERIFY(w.player->ready());
        QCOMPARE(w.player->position(), 100);
        w.button("clearTimes")->click();
        QVERIFY(w.button("apply")->isEnabled());
        QVERIFY(!w.button("preview")->isEnabled());
        w.player->setFocus();
        QTest::keyClick(w.player, Qt::Key_I);
        QCOMPARE(start->text(), QString("00:00.100"));
        QVERIFY(w.player->seek(700));
        QTest::keyClick(w.player, Qt::Key_O);
        QVERIFY(end->text().isEmpty());
        QTRY_VERIFY(w.player->ready());
        QTest::keyClick(w.player, Qt::Key_O);
        QCOMPARE(end->text(), QString("00:00.700"));
        w.field("iast")->setFocus();
        QTest::keyClicks(w.field("iast"), "io");
        QCOMPARE(start->text(), QString("00:00.100"));
        reply("Verwerfen");
        w.letters()[1]->click();
        QVERIFY(!w.editor->modified());
        w.button("clearTimes")->click();
        w.button("apply")->click();
        QVERIFY(w.isWindowModified());
        w.action("edit")->trigger();
        QVERIFY(!w.letters()[1]->isEnabled());
        w.action("edit")->trigger();
        reply("No");
        w.button("removeEntry")->click();
        QCOMPARE(w.letters().size(), 3);
        reply("Yes");
        w.button("removeEntry")->click();
        QCOMPARE(w.letters().size(), 2);
    }

    void partialListSaveAs()
    {
        if (clip.isEmpty())
            QSKIP("FFmpeg mit libvpx fehlt.");
        QVERIFY(QDir(directory.path()).mkpath("kopie"));
        const auto copy = directory.filePath("kopie/teilweise.json");
        Mapping original;
        QCOMPARE(MappingFile::read(file, original), QString());
        Window w;
        w.show();
        w.openMapping(file);
        QTRY_VERIFY(w.player->ready());
        w.action("edit")->trigger();
        w.letters()[1]->click();
        w.field("segmentEnd")->setText("00:01.023");
        w.button("apply")->click();
        QVERIFY(w.isWindowModified());
        reply("Cancel");
        w.openFile(clip);
        QVERIFY(w.isWindowModified());
        QCOMPARE(w.field("segmentEnd")->text(), QString("00:01.023"));
        choosePath(copy);
        w.action("saveAs")->trigger();
        QVERIFY2(!w.isWindowModified(), qPrintable(w.statusBar()->currentMessage()));

        Mapping saved;
        QCOMPARE(MappingFile::read(file, saved), QString());
        QVERIFY(saved == original);
        QCOMPARE(MappingFile::read(copy, saved), QString());
        auto expected = original;
        expected.aksharas[1].segment->end = 1023;
        QVERIFY(saved == expected);
        QVERIFY(!saved.aksharas[2].segment);

        QFile missing(directory.filePath("fehlend.json"));
        QVERIFY(missing.open(QIODevice::WriteOnly));
        missing.write(R"({"version":1,"video":"fehlt.webm","aksharas":[]})");
        missing.close();
        reply("No");
        w.openMapping(missing.fileName());
        QVERIFY(w.player->ready());
        QVERIFY(w.letters()[1]->isChecked());
        QCOMPARE(w.field("segmentEnd")->text(), QString("00:01.023"));
        QVERIFY(w.close());

        Window restored;
        restored.show();
        restored.restoreLastFile();
        QTRY_VERIFY(restored.player->ready());
        QCOMPARE(restored.letters().size(), 3);
        QVERIFY(!restored.letters()[2]->isEnabled());
        restored.action("edit")->trigger();
        restored.letters()[1]->click();
        QCOMPARE(restored.field("segmentEnd")->text(), QString("00:01.023"));
    }

    void roundTrip()
    {
        if (clip.isEmpty())
            QSKIP("FFmpeg mit libvpx fehlt.");
        const auto path = directory.filePath("neu.json");
        {
            Window w;
            w.show();
            w.openFile(clip);
            QTRY_VERIFY(w.player->ready());
            QVERIFY(w.action("edit")->isChecked());
            QVERIFY(w.letters().isEmpty());
            w.enter("इ","i","Vokale","00:00.100","00:00.400");
            w.button("apply")->click();
            w.button("addEntry")->click();
            w.enter("ट","ṭa","Konsonanten","00:00.500","00:00.900");
            w.button("apply")->click();
            w.button("addEntry")->click();
            w.enter("ह","ha","Konsonanten","00:01.100","00:01.500");
            reply("Übernehmen");
            w.letters().first()->click();
            QCOMPARE(w.letters().size(), 3);
            w.letters().last()->click();
            w.button("moveEarlier")->click();
            QVERIFY(w.letters()[1]->accessibleName().contains("ह"));
            w.button("moveLater")->click();
            QVERIFY(w.letters()[2]->accessibleName().contains("ह"));
            choosePath({});
            w.action("save")->trigger();
            QVERIFY(w.isWindowModified());
            choosePath(path);
            w.action("save")->trigger();
            QVERIFY2(!w.isWindowModified(), qPrintable(w.statusBar()->currentMessage()));
            QVERIFY(w.close());
        }
        Mapping loaded;
        QCOMPARE(MappingFile::read(path, loaded), QString());
        QCOMPARE(loaded.aksharas.size(), 3);
        QCOMPARE(loaded.aksharas.last().segment->end, 1500);
        Window restored;
        restored.show();
        restored.restoreLastFile();
        QTRY_VERIFY(restored.player->ready());
        QVERIFY(!restored.player->playing());
        QVERIFY(!restored.action("edit")->isChecked());
        QSignalSpy finished(restored.player, &VideoSegmentPlayer::finished);
        for (int i = 0; i < 3; ++i) {
            restored.letters().at(i)->click();
            QTRY_COMPARE(finished.count(), i + 1);
            QVERIFY(restored.player->position() >= loaded.aksharas[i].segment->end);
        }
        restored.action("edit")->trigger();
        restored.field("iast")->setText("h");
        reply("Übernehmen");
        restored.action("save")->trigger();
        QVERIFY(!restored.isWindowModified());
        QVERIFY(QFile::rename(path, path + ".bak"));
        QVERIFY(QDir().mkdir(path));
        restored.field("iast")->setText("ha");
        restored.button("apply")->click();
        restored.action("save")->trigger();
        QVERIFY(restored.isWindowModified());
        QVERIFY(restored.statusBar()->currentMessage().contains("Speicherziel"));
        QVERIFY(QDir().rmdir(path));
        restored.action("save")->trigger();
        QVERIFY(!restored.isWindowModified());
        QVERIFY(restored.close());
    }
};

QTEST_MAIN(TestEditor)
#include "test_editor.moc"

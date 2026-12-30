#include "app/VideoOutput.h"
#include "model/MediaTime.h"
#include "player/VideoSegmentPlayer.h"
#include "storage/MappingFile.h"
#include "ui/PlayerWindow.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QFileInfo>
#include <QPushButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

// Manuelle Einzelprüfung einer fertig markierten Lerndatei im Hauptfenster.
// Je Gruppe von außen nach innen abwechseln, damit Sprünge in beide
// Richtungen vorkommen. Keine Änderungen an Zuordnung oder Nutzereinstellungen.
static bool checkGroup(PlayerWindow &window, const QString &path,
                       const varnamala::Group &group,
                       const varnamala::Mapping &mapping)
{
    window.openMapping(path);
    auto *player = window.findChild<VideoSegmentPlayer *>();
    if (!QTest::qWaitFor([&] { return player->ready(); }, 12000))
        return false;
    const auto letters = window.findChildren<QPushButton *>("letter");
    if (letters.size() != mapping.aksharas.size())
        return false;
    QSignalSpy started(player, &VideoSegmentPlayer::positioned);
    QSignalSpy stopped(player, &VideoSegmentPlayer::finished);
    for (int i = 0; i < group.indices.size(); ++i) {
        const auto offset = i % 2 == 0 ? i / 2 : group.indices.size() - 1 - i / 2;
        const int index = group.indices.at(offset);
        const auto &entry = mapping.aksharas.at(index);
        if (!window.isVisible() || !entry.segment || !letters[index]->isEnabled())
            return false;
        const auto range = *entry.segment;
        const QString title = QString("M07 · %1 · %2 · %3 · %4–%5").arg(
            group.name, entry.devanagari, entry.iast, MediaTime::format(range.start),
            MediaTime::format(range.end));
        qInfo().noquote() << title;
        started.clear();
        stopped.clear();
        letters[index]->click();
        window.setWindowTitle(title);
        if (!started.wait(6000) || qAbs(started.first().first().toLongLong() - range.start) > 2)
            return false;
        if (!stopped.wait(int(range.end - range.start) + 5000))
            return false;
        QTest::qWait(100);
        const auto held = player->position();
        QTest::qWait(600);
        qInfo() << "Start" << started.first().first().toLongLong() << "Halt" << held
                << "Abweichung (ms)" << held - range.end;
        if (held < range.end || held != player->position() || started.count() != 1
            || stopped.count() != 1 || player->state() != VideoSegmentPlayer::State::Finished)
            return false;
    }
    return true;
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    configureVideoOutput();
    app.setOrganizationName("varnamala-m07");
    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addOption({"stumm", "Ohne hörbaren Ton prüfen."});
    parser.addPositionalArgument("Datei", "Vollständig markierte JSON-Zuordnung mit lokalem Video.");
    parser.addPositionalArgument("Lautgruppe", "Nur diese Gruppe prüfen.", "[Lautgruppe]");
    parser.process(app);
    const auto args = parser.positionalArguments();
    if (args.isEmpty() || args.size() > 2)
        parser.showHelp(2);
    QTemporaryDir directory;
    if (!directory.isValid())
        return 1;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, directory.path());
    QSettings().setValue("volume", parser.isSet("stumm") ? 0 : 20);

    varnamala::Mapping mapping;
    const auto error = varnamala::MappingFile::read(args.first(), mapping);
    if (!error.isEmpty() || !QFileInfo(mapping.video).isFile()) {
        qCritical().noquote() << (error.isEmpty() ? "Video fehlt: " + mapping.video : error);
        return 1;
    }
    PlayerWindow window;
    window.show();
    int checked = 0;
    for (const auto &group : mapping.groups()) {
        if (args.size() == 2 && group.name != varnamala::displayGroup(args.last()))
            continue;
        if (!checkGroup(window, args.first(), group, mapping)) {
            qCritical().noquote() << "Prüfung abgebrochen in" << group.name;
            return 1;
        }
        checked += group.indices.size();
    }
    window.close();
    qInfo() << checked << "Abschnitte technisch geprüft.";
    return checked ? 0 : 1;
}

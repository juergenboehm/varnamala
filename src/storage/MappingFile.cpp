#include "MappingFile.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <cerrno>
#include <cmath>
#include <sys/stat.h>
#include <utility>

namespace varnamala::MappingFile {
namespace {

// Qt 5 stellt JSON-Zahlen als double bereit. Keine gerundeten Zeitmarken speichern.
constexpr qint64 maxJsonInteger = (qint64(1) << 53) - 1;

QString checkFields(const QJsonObject &object, const QStringList &allowed)
{
    for (auto it = object.begin(); it != object.end(); ++it) {
        if (!allowed.contains(it.key()))
            return QStringLiteral("Unbekanntes Feld „%1“.").arg(it.key());
    }
    return {};
}

bool milliseconds(const QJsonValue &value)
{
    const double n = value.toDouble(-1);
    return n >= 0 && n <= maxJsonInteger && std::trunc(n) == n;
}

QString readEntry(const QJsonValue &value, Akshara &entry)
{
    if (!value.isObject())
        return QStringLiteral("Im Feld „aksharas“ wird ein Objekt erwartet.");
    const auto object = value.toObject();
    const auto error = checkFields(object, {"group", "devanagari", "iast", "start", "end"});
    if (!error.isEmpty())
        return error;

    for (const auto *key : {"group", "devanagari", "iast"}) {
        if (!object.value(key).isString())
            return QStringLiteral("Feld „%1“ fehlt oder ist kein Text.").arg(key);
    }
    entry.group = object.value("group").toString();
    entry.devanagari = object.value("devanagari").toString();
    entry.iast = object.value("iast").toString();
    if (object.contains("start") || object.contains("end")) {
        for (const auto *key : {"start", "end"}) {
            if (!milliseconds(object.value(key)))
                return QStringLiteral("Feld „%1“ fehlt oder enthält keine gültige ganze Millisekundenzahl.")
                    .arg(key);
        }
        entry.segment = Segment{qint64(object.value("start").toDouble()),
                                qint64(object.value("end").toDouble())};
    }
    return {};
}

QString directoryOf(const QString &path)
{
    const auto dir = QFileInfo(path).dir();
    const auto resolved = dir.canonicalPath();
    return resolved.isEmpty() ? dir.absolutePath() : resolved;
}

QString checkTarget(const QString &path, const QString &video)
{
    // stat folgt symbolischen Links. Gerät und Inode erkennen auch harte Links.
    struct stat source{}, target{};
    if (::stat(QFile::encodeName(video).constData(), &source) != 0 || !S_ISREG(source.st_mode))
        return QStringLiteral("Videodatei nicht gefunden: %1").arg(video);
    if (::stat(QFile::encodeName(path).constData(), &target) == 0) {
        if (source.st_dev == target.st_dev && source.st_ino == target.st_ino)
            return QStringLiteral("Die Zuordnung darf die Videodatei nicht überschreiben.");
        if (!S_ISREG(target.st_mode))
            return QStringLiteral("Das Speicherziel ist keine reguläre Datei: %1").arg(path);
    } else if (errno != ENOENT || QFileInfo(path).isSymLink()) {
        return QStringLiteral("Das Speicherziel lässt sich nicht prüfen: %1").arg(path);
    }
    return {};
}

} // namespace

QString read(const QString &path, Mapping &result)
{
    if (!isLocalPath(path) || !QFileInfo(path).isFile())
        return QStringLiteral("Eine lokale Zuordnungsdatei ist erforderlich.");
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QStringLiteral("Öffnen von „%1“ fehlgeschlagen: %2").arg(path, file.errorString());
    const auto data = file.readAll();
    if (file.error() != QFileDevice::NoError)
        return QStringLiteral("Lesen von „%1“ fehlgeschlagen: %2").arg(path, file.errorString());

    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError)
        return QStringLiteral("Ungültiges JSON bei Byte %1: %2")
            .arg(parseError.offset).arg(parseError.errorString());
    if (!document.isObject())
        return QStringLiteral("Die Zuordnungsdatei muss ein JSON-Objekt enthalten.");

    const auto root = document.object();
    const auto fieldsError = checkFields(root, {"version", "video", "aksharas"});
    if (!fieldsError.isEmpty())
        return fieldsError;
    if (root.value("version").toDouble() != 1)
        return QStringLiteral("Feld „version“: Nur Version 1 wird unterstützt.");
    const auto video = root.value("video").toString();
    if (!isLocalPath(video))
        return QStringLiteral("Feld „video“: Ein lokaler Dateipfad ist erforderlich.");
    if (!root.value("aksharas").isArray())
        return QStringLiteral("Feld „aksharas“ fehlt oder ist keine Liste.");

    Mapping candidate;
    const auto videoPath = QDir(directoryOf(path)).filePath(video);
    const auto canonical = QFileInfo(videoPath).canonicalFilePath();
    candidate.video = canonical.isEmpty() ? QDir::cleanPath(videoPath) : canonical;
    const auto list = root.value("aksharas").toArray();
    for (int i = 0; i < list.size(); ++i) {
        Akshara entry;
        const auto error = readEntry(list.at(i), entry);
        if (!error.isEmpty())
            return QStringLiteral("Eintrag %1: %2").arg(i + 1).arg(error);
        candidate.aksharas.append(entry);
    }
    const auto error = candidate.validateStructure();
    if (error.isEmpty())
        result = std::move(candidate);
    return error;
}

QString write(const QString &path, const Mapping &mapping)
{
    if (!isLocalPath(path))
        return QStringLiteral("Ein lokales Speicherziel ist erforderlich.");
    auto error = mapping.validateStructure();
    if (!error.isEmpty())
        return error;
    error = checkTarget(path, mapping.video);
    if (!error.isEmpty())
        return error;

    QJsonArray list;
    for (const auto &a : mapping.aksharas) {
        QJsonObject entry{{"group", a.group}, {"devanagari", a.devanagari}, {"iast", a.iast}};
        if (a.segment) {
            if (a.segment->end > maxJsonInteger)
                return QStringLiteral("Eintrag %1, Feld „end“: Zeitwert zu groß.").arg(list.size() + 1);
            entry.insert("start", a.segment->start);
            entry.insert("end", a.segment->end);
        }
        list.append(entry);
    }

    auto video = QDir(directoryOf(path)).relativeFilePath(mapping.video);
    if (!isLocalPath(video))
        video.prepend("./");
    const QJsonObject root{{"version", 1}, {"video", video}, {"aksharas", list}};
    const auto data = QJsonDocument(root).toJson(QJsonDocument::Indented);

    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
        return QStringLiteral("Speichern von „%1“ fehlgeschlagen: %2").arg(path, file.errorString());
    return {};
}

} // namespace varnamala::MappingFile

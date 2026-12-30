#include "Mapping.h"

#include <QDir>
#include <QHash>
#include <QRegularExpression>

namespace varnamala {
namespace {

bool hasVisibleText(const QString &text)
{
    for (uint c : text.toUcs4()) {
        if (QChar::isPrint(c) && !QChar::isSpace(c) && !QChar::isMark(c))
            return true;
    }
    return false;
}

QString entryError(int index, const QString &field, const QString &detail)
{
    return QStringLiteral("Eintrag %1, Feld „%2“: %3").arg(index + 1).arg(field, detail);
}

} // namespace

bool isLocalPath(const QString &path)
{
    static const QRegularExpression scheme(QStringLiteral("^[a-zA-Z][a-zA-Z0-9+.-]*:"));
    return hasVisibleText(path) && !path.contains(QChar::Null)
        && !path.startsWith("//") && !path.startsWith("\\\\")
        && !path.startsWith(":/") && !scheme.match(path).hasMatch();
}

QString Mapping::validateStructure() const
{
    if (!isLocalPath(video) || !QDir::isAbsolutePath(video))
        return QStringLiteral("Feld „video“: Ein lokaler Dateipfad ist erforderlich.");

    QHash<QString, int> first;
    for (int i = 0; i < aksharas.size(); ++i) {
        const auto &a = aksharas.at(i);
        if (!hasVisibleText(a.group))
            return entryError(i, "group", "Die Lautgruppe fehlt.");
        if (!hasVisibleText(a.devanagari))
            return entryError(i, "devanagari", "Das Zeichen fehlt.");
        if (!hasVisibleText(a.iast))
            return entryError(i, "iast", "Die Umschrift fehlt.");

        const auto key = a.devanagari.normalized(QString::NormalizationForm_C);
        if (first.contains(key))
            return entryError(i, "devanagari",
                              QStringLiteral("Dasselbe Zeichen steht bereits in Eintrag %1.")
                                  .arg(first.value(key) + 1));
        first.insert(key, i);

        if (a.segment && a.segment->start < 0)
            return entryError(i, "start", "Der Anfang darf nicht negativ sein.");
        if (a.segment && a.segment->end <= a.segment->start)
            return entryError(i, "end", "Das Ende muss nach dem Anfang liegen.");
    }
    return {};
}

QString Mapping::validateDuration(qint64 duration) const
{
    if (duration <= 0)
        return QStringLiteral("Die Videodauer ist noch unbekannt.");

    QStringList affected;
    for (int i = 0; i < aksharas.size(); ++i) {
        const auto &a = aksharas.at(i);
        if (a.segment && a.segment->end > duration)
            affected << QStringLiteral("Eintrag %1 (%2)").arg(i + 1).arg(a.devanagari);
    }
    if (!affected.isEmpty())
        return QStringLiteral("Feld „end“: Das Video ist zu kurz für %1.").arg(affected.join(", "));
    return {};
}

const QStringList &standardGroups()
{
    static const QStringList names{
        "Vokale", "Diphthonge", "Anusvāra", "Visarga",
        "Gutturale", "Palatale", "Retroflexe", "Dentale", "Labiale",
        "Halbvokale", "Zischlaute", "Hauchlaut", "Konjunkte"
    };
    return names;
}

QString displayGroup(const QString &name)
{
    // Auch vor der Einführung der Auswahlliste frei eingegebene Bezeichnungen
    // einordnen, ohne die gespeicherten Gruppen umzubenennen.
    static const QHash<QString, QString> names = [] {
        QHash<QString, QString> result{
            {"anusvara", "Anusvāra"}, {"velar", "Gutturale"}, {"velare", "Gutturale"},
            {"zerebrale", "Retroflexe"}, {"zerebral", "Retroflexe"},
            {"cerebrale", "Retroflexe"}, {"cerebral", "Retroflexe"},
            {"sibilanten", "Zischlaute"}, {"sibilant", "Zischlaute"},
            {"hauchlaute", "Hauchlaut"}, {"ligaturen", "Konjunkte"},
            {"ligatur", "Konjunkte"}
        };
        for (const auto &label : standardGroups()) {
            const auto key = label.toCaseFolded();
            result.insert(key, label);
            if (key.endsWith('e'))
                result.insert(key.left(key.size() - 1), label);
        }
        return result;
    }();
    return names.value(name.trimmed().normalized(QString::NormalizationForm_C).toCaseFolded(), name);
}

QVector<Group> Mapping::groups() const
{
    QVector<Group> result;
    QHash<QString, int> positions;
    for (const auto &name : standardGroups()) {
        positions.insert(name, result.size());
        result.append(Group{name, {}});
    }
    for (int i = 0; i < aksharas.size(); ++i) {
        const auto name = displayGroup(aksharas.at(i).group);
        if (!positions.contains(name)) {
            positions.insert(name, result.size());
            result.append(Group{name, {}});
        }
        result[positions.value(name)].indices.append(i);
    }
    for (int i = standardGroups().size() - 1; i >= 0; --i)
        if (result[i].indices.isEmpty())
            result.removeAt(i);
    return result;
}

QStringList Mapping::overlaps(const Segment &candidate, int excludeIndex) const
{
    QStringList result;
    for (int i = 0; i < aksharas.size(); ++i) {
        const auto &a = aksharas.at(i);
        if (i != excludeIndex && a.segment && a.segment->intersects(candidate))
            result << a.devanagari;
    }
    return result;
}

} // namespace varnamala

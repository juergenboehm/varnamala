#include "EntryDraft.h"
#include "MediaTime.h"

namespace varnamala {

EntryDraft EntryDraft::fromEntry(const Akshara &entry)
{
    return {entry.devanagari, entry.iast, entry.group,
            entry.segment ? MediaTime::format(entry.segment->start) : QString(),
            entry.segment ? MediaTime::format(entry.segment->end) : QString()};
}

bool EntryDraft::operator==(const EntryDraft &other) const
{
    return devanagari == other.devanagari && iast == other.iast && group == other.group
        && start == other.start && end == other.end;
}

QString EntryDraft::checkTimes(qint64 duration, std::optional<Segment> &result) const
{
    result.reset();
    if (start.isEmpty() && end.isEmpty())
        return {};
    if (start.isEmpty())
        return QStringLiteral("Der Anfang fehlt. Mit I setzen oder beide Zeitmarken entfernen.");
    if (end.isEmpty())
        return QStringLiteral("Das Ende fehlt. Mit O setzen oder beide Zeitmarken entfernen.");
    const auto a = MediaTime::parse(start);
    const auto b = MediaTime::parse(end);
    if (!a || !b)
        return QStringLiteral("%1 bitte als mm:ss.mmm eingeben.").arg(!a ? "Anfang" : "Ende");
    if (*a >= duration)
        return QStringLiteral("Der Anfang muss vor dem Videoende liegen.");
    if (*a >= *b)
        return QStringLiteral("Das Ende muss nach dem Anfang liegen.");
    if (*b > duration)
        return QStringLiteral("Das Ende liegt außerhalb des Videos.");
    result = Segment{*a, *b};
    return {};
}

QString EntryDraft::validate(const Mapping &mapping, int index, qint64 duration, Akshara &result) const
{
    Akshara entry{group.trimmed(), devanagari.trimmed(), iast.trimmed(), {}};
    auto error = checkTimes(duration, entry.segment);
    if (!error.isEmpty())
        return error;
    Mapping candidate = mapping;
    if (index == -1)
        candidate.aksharas.append(entry);
    else if (index >= 0 && index < candidate.aksharas.size())
        candidate.aksharas[index] = entry;
    else
        return QStringLiteral("Das ausgewählte Zeichen ist nicht mehr vorhanden.");
    error = candidate.validateStructure();
    if (error.isEmpty())
        result = entry;
    return error;
}

int groupNeighbor(const QVector<Akshara> &entries, int index, int direction)
{
    if (index < 0 || index >= entries.size() || (direction != 1 && direction != -1))
        return -1;
    const auto group = displayGroup(entries[index].group);
    for (int i = index + direction; i >= 0 && i < entries.size(); i += direction)
        if (displayGroup(entries[i].group) == group)
            return i;
    return -1;
}

} // namespace varnamala

#pragma once

#include <QStringList>
#include <QVector>
#include <optional>

namespace varnamala {

struct Segment {
    qint64 start = 0;
    qint64 end = 0;

    bool intersects(const Segment &other) const
    {
        return start < other.end && other.start < end;
    }
    bool operator==(const Segment &other) const
    {
        return start == other.start && end == other.end;
    }
};

struct Akshara {
    QString group;
    QString devanagari;
    QString iast;
    std::optional<Segment> segment;

    bool operator==(const Akshara &other) const
    {
        return group == other.group && devanagari == other.devanagari
            && iast == other.iast && segment == other.segment;
    }
};

struct Group {
    QString name;
    QVector<int> indices;
};

struct Mapping {
    // Im Arbeitsspeicher immer absolut. Die JSON-Datei darf relative Pfade enthalten.
    QString video;
    QVector<Akshara> aksharas;

    QString validateStructure() const;
    QString validateDuration(qint64 duration) const;
    QVector<Group> groups() const;
    QStringList overlaps(const Segment &candidate, int excludeIndex = -1) const;

    bool operator==(const Mapping &other) const
    {
        return video == other.video && aksharas == other.aksharas;
    }
};

bool isLocalPath(const QString &path);
const QStringList &standardGroups();
QString displayGroup(const QString &name);

} // namespace varnamala

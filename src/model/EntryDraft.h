#pragma once

#include "Mapping.h"

namespace varnamala {

// Rohtexte bleiben auch bei unvollständigen oder ungültigen Eingaben erhalten.
struct EntryDraft {
    QString devanagari;
    QString iast;
    QString group;
    QString start;
    QString end;

    static EntryDraft fromEntry(const Akshara &entry);
    bool operator==(const EntryDraft &other) const;
    QString checkTimes(qint64 duration, std::optional<Segment> &result) const;
    QString validate(const Mapping &mapping, int index, qint64 duration, Akshara &result) const;
};

// Liefert die Position des Nachbarn in derselben Lautgruppe oder -1.
int groupNeighbor(const QVector<Akshara> &entries, int index, int direction);

} // namespace varnamala

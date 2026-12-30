#pragma once

#include "model/Mapping.h"

namespace varnamala {

// Beim Dateiwechsel bleibt der aktive Stand bis zur Prüfung des geladenen
// Videos erhalten. Fehlertexte sind leer, wenn die Operation erfolgreich war.
class MappingDocument
{
public:
    QString beginNew(const QString &video);
    QString beginOpen(const QString &filePath);
    QString pendingVideo() const;
    bool needsReplacement() const;
    QString confirmReplacement(const QString &video);
    QString activate(const QString &loadedVideo, qint64 duration);
    void cancelOpen() { pending.reset(); }

    const Mapping &mapping() const { return current; }
    const QString &filePath() const { return path; }
    qint64 duration() const { return videoDuration; }
    bool isActive() const { return videoDuration > 0; }
    bool isModified() const { return isActive() && (!saved || !(current == *saved)); }

    QString replaceEntries(const QVector<Akshara> &entries);
    QString saveAs(const QString &filePath);
    QString save() { return saveAs(path); }

private:
    struct Pending {
        Mapping original;
        QString filePath;
        QString replacement;
    };
    std::optional<Pending> pending;
    Mapping current;
    std::optional<Mapping> saved;
    QString path;
    qint64 videoDuration = 0;
};

} // namespace varnamala

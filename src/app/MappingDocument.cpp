#include "MappingDocument.h"
#include "storage/MappingFile.h"

#include <QFileInfo>
#include <utility>

namespace varnamala {
namespace {

QString readableVideo(const QString &path)
{
    if (!isLocalPath(path))
        return {};
    const QFileInfo file(path);
    return file.isFile() && file.isReadable() ? file.canonicalFilePath() : QString();
}

} // namespace

QString MappingDocument::beginNew(const QString &video)
{
    cancelOpen();
    const auto source = readableVideo(video);
    if (source.isEmpty())
        return QStringLiteral("Das lokale Video ist nicht lesbar: %1").arg(video);
    pending = Pending{Mapping{source, {}}, {}, {}};
    return {};
}

QString MappingDocument::beginOpen(const QString &filePath)
{
    cancelOpen();
    Pending candidate;
    const auto error = MappingFile::read(filePath, candidate.original);
    if (!error.isEmpty())
        return error;
    candidate.filePath = QFileInfo(filePath).absoluteFilePath();
    pending = std::move(candidate);
    return {};
}

QString MappingDocument::pendingVideo() const
{
    if (!pending)
        return {};
    return pending->replacement.isEmpty() ? pending->original.video : pending->replacement;
}

bool MappingDocument::needsReplacement() const
{
    return pending && readableVideo(pendingVideo()).isEmpty();
}

QString MappingDocument::confirmReplacement(const QString &video)
{
    if (!pending)
        return QStringLiteral("Es ist keine Zuordnung zum Öffnen vorgemerkt.");
    const auto source = readableVideo(video);
    if (source.isEmpty())
        return QStringLiteral("Das Ersatzvideo ist nicht lesbar: %1").arg(video);
    pending->replacement = source;
    return {};
}

QString MappingDocument::activate(const QString &loadedVideo, qint64 duration)
{
    if (!pending || readableVideo(loadedVideo) != pendingVideo())
        return QStringLiteral("Das geladene Video passt nicht zur vorgemerkten Zuordnung.");
    const auto error = pending->original.validateDuration(duration);
    if (!error.isEmpty())
        return error;

    current = pending->original;
    current.video = pendingVideo();
    path = pending->filePath;
    videoDuration = duration;
    if (path.isEmpty())
        saved.reset();
    else
        saved = std::move(pending->original);
    cancelOpen();
    return {};
}

QString MappingDocument::replaceEntries(const QVector<Akshara> &entries)
{
    if (!isActive())
        return QStringLiteral("Es ist keine Zuordnung geöffnet.");
    Mapping candidate{current.video, entries};
    auto error = candidate.validateStructure();
    if (error.isEmpty())
        error = candidate.validateDuration(videoDuration);
    if (error.isEmpty())
        current = std::move(candidate);
    return error;
}

QString MappingDocument::saveAs(const QString &filePath)
{
    if (!isActive())
        return QStringLiteral("Es ist keine Zuordnung geöffnet.");
    const auto error = MappingFile::write(filePath, current);
    if (error.isEmpty()) {
        path = QFileInfo(filePath).absoluteFilePath();
        saved = current;
    }
    return error;
}

} // namespace varnamala

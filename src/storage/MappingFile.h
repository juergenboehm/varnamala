#pragma once

#include "model/Mapping.h"

namespace varnamala::MappingFile {

// Ein leerer Rückgabewert bedeutet Erfolg. read() prüft noch keine Videodauer.
QString read(const QString &path, Mapping &result);
QString write(const QString &path, const Mapping &mapping);

} // namespace varnamala::MappingFile

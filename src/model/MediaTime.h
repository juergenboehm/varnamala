#pragma once

#include <QRegularExpression>
#include <QString>
#include <limits>
#include <optional>

namespace MediaTime {
inline QString format(qint64 ms)
{
    return QStringLiteral("%1:%2.%3").arg(ms / 60000, 2, 10, QChar('0'))
        .arg(ms / 1000 % 60, 2, 10, QChar('0')).arg(ms % 1000, 3, 10, QChar('0'));
}

inline std::optional<qint64> parse(const QString &text)
{
    static const QRegularExpression pattern(R"(^([0-9]{1,15}):([0-5][0-9])\.([0-9]{3})\z)");
    const auto match = pattern.match(text);
    if (!match.hasMatch())
        return std::nullopt;
    const auto minutes = match.captured(1).toLongLong();
    const auto rest = match.captured(2).toInt() * 1000 + match.captured(3).toInt();
    if (minutes > (std::numeric_limits<qint64>::max() - rest) / 60000)
        return std::nullopt;
    return minutes * 60000 + rest;
}
}

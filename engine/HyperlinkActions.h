#pragma once
#include <QByteArray>
#include <QString>

namespace lm {
inline constexpr qsizetype MaximumHyperlinkTextBytes = 64 * 1024;
inline constexpr qsizetype MaximumHyperlinkUrlBytes = 8 * 1024;

QString hyperlinkInputError(const QString &text, const QString &url);
QByteArray hyperlinkArguments(const QString &text, const QString &url);
} // namespace lm

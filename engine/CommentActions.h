#pragma once
#include <QByteArray>
#include <QString>
namespace lm {
inline constexpr qsizetype MaximumCommentTextBytes = 64 * 1024;
inline constexpr qsizetype MaximumCommentAuthorBytes = 1024;
QString commentInputError(const QString &text, const QString &author);
QByteArray commentArguments(const QString &text, const QString &author);
} // namespace lm

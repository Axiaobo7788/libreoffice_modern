#pragma once
#include <QByteArray>
#include <QString>

namespace lm {
inline constexpr int BookmarkReferenceFieldType = 13;
inline constexpr int BookmarkReferenceSubtype = 2;
inline constexpr int PageReferenceFormat = 0;

QString referenceTargetError(const QString &target);
QByteArray pageReferenceArguments(const QString &target);
} // namespace lm

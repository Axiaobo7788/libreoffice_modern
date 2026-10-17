#pragma once
#include <QByteArray>
#include <QString>
#include <QVariantMap>

namespace lm {
inline constexpr qsizetype MaximumSectionNameBytes = 1024;

QString sectionNameError(const QString &name);
QString localizedSectionError(const QString &error);
QByteArray sectionArguments(const QString &name);
bool sectionRemovalResultPayloadValid(const QVariantMap &payload);
} // namespace lm

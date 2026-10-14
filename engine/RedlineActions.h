#pragma once
#include <QByteArray>
#include <QString>

namespace lm {
QString redlineIdentityError(const QString &id);
QByteArray redlineArguments(const QString &argumentName, const QString &id);
} // namespace lm

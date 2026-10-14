#include "RedlineActions.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <limits>

namespace lm {
QString redlineIdentityError(const QString &id) {
  if (id.isEmpty() || id.size() > 10 || (id.size() > 1 && id.startsWith('0')))
    return QStringLiteral("Tracked-change identity is unavailable or malformed");
  quint64 value = 0;
  for (const auto ch : id) {
    if (!ch.isDigit())
      return QStringLiteral("Tracked-change identity is unavailable or malformed");
    value = value * 10 + ch.digitValue();
    if (value > std::numeric_limits<quint32>::max())
      return QStringLiteral("Tracked-change identity is unavailable or malformed");
  }
  return value == 0
      ? QStringLiteral("Tracked-change identity is unavailable or malformed")
      : QString();
}

QByteArray redlineArguments(const QString &argumentName, const QString &id) {
  if (!redlineIdentityError(id).isEmpty()) return {};
  bool ok = false;
  const auto value = id.toUInt(&ok);
  if (!ok || argumentName.isEmpty()) return {};
  return QJsonDocument(QJsonObject{
      {argumentName,
       QJsonObject{{"type", "uint32"}, {"value", qint64(value)}}}})
      .toJson(QJsonDocument::Compact);
}
} // namespace lm

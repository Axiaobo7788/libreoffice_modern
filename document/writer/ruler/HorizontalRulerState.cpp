#include "HorizontalRulerState.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <cmath>
#include <limits>

namespace lm {
namespace {

constexpr qint64 kMaximumRulerMagnitudeMm100 = 10000000;
constexpr qsizetype kMaximumRulerTabs = 512;

bool boundedInteger(const QJsonObject &object, const char *name, int *result) {
  const auto value = object.value(QLatin1StringView(name));
  qint64 parsed = 0;
  bool ok = false;
  if (value.isDouble()) {
    const double number = value.toDouble();
    ok = std::isfinite(number) && std::floor(number) == number &&
         number >= std::numeric_limits<int>::min() &&
         number <= std::numeric_limits<int>::max();
    if (ok)
      parsed = static_cast<qint64>(number);
  } else if (value.isString()) {
    parsed = value.toString().toLongLong(&ok);
  }
  if (!ok || parsed < -kMaximumRulerMagnitudeMm100 ||
      parsed > kMaximumRulerMagnitudeMm100)
    return false;
  *result = static_cast<int>(parsed);
  return true;
}

bool supportedUnit(const QString &unit) {
  static const QStringList units{QStringLiteral("mm"),
                                 QStringLiteral("cm"),
                                 QStringLiteral("m"),
                                 QStringLiteral("km"),
                                 QStringLiteral("\""),
                                 QStringLiteral("'"),
                                 QStringLiteral("miles"),
                                 QStringLiteral("pt"),
                                 QStringLiteral("pc"),
                                 QStringLiteral("ch"),
                                 QStringLiteral("li")};
  return units.contains(unit);
}

} // namespace

void HorizontalRulerState::reset() { *this = {}; }

bool HorizontalRulerState::parse(const QByteArray &payload,
                                 HorizontalRulerState *state,
                                 QString *error) {
  const auto reject = [&](const QString &message) {
    if (error)
      *error = message;
    return false;
  };
  if (!state)
    return reject(QStringLiteral("Missing horizontal-ruler destination"));

  QJsonParseError parseError;
  const auto document = QJsonDocument::fromJson(payload, &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isObject())
    return reject(QStringLiteral("Malformed horizontal-ruler payload"));

  const auto object = document.object();
  HorizontalRulerState parsed;
  if (!boundedInteger(object, "margin1", &parsed.margin1Mm100) ||
      !boundedInteger(object, "margin2", &parsed.margin2Mm100) ||
      !boundedInteger(object, "leftOffset", &parsed.leftOffsetMm100) ||
      !boundedInteger(object, "pageOffset", &parsed.pageOffsetMm100) ||
      !boundedInteger(object, "pageWidth", &parsed.pageWidthMm100) ||
      parsed.pageWidthMm100 <= 0 ||
      parsed.margin1Mm100 > parsed.margin2Mm100)
    return reject(QStringLiteral("Invalid horizontal-ruler geometry"));

  parsed.unit = object.value(QStringLiteral("unit")).toString().trimmed();
  if (!supportedUnit(parsed.unit))
    return reject(QStringLiteral("Unsupported horizontal-ruler unit"));

  const auto tabsValue = object.value(QStringLiteral("tabs"));
  if (!tabsValue.isUndefined()) {
    if (!tabsValue.isArray() || tabsValue.toArray().size() > kMaximumRulerTabs)
      return reject(QStringLiteral("Invalid horizontal-ruler tabs"));
    for (const auto &tabValue : tabsValue.toArray()) {
      if (!tabValue.isObject())
        return reject(QStringLiteral("Invalid horizontal-ruler tab"));
      const auto tabObject = tabValue.toObject();
      HorizontalRulerTabState tab;
      if (!boundedInteger(tabObject, "position", &tab.positionMm100) ||
          !boundedInteger(tabObject, "style", &tab.style) || tab.style < 0 ||
          tab.style > 65535)
        return reject(QStringLiteral("Invalid horizontal-ruler tab"));
      parsed.tabs.append(tab);
    }
  }

  parsed.valid = true;
  *state = std::move(parsed);
  if (error)
    error->clear();
  return true;
}

} // namespace lm

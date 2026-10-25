#include "HorizontalRulerState.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <cctype>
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

bool officialObjectTabs(const QByteArray &payload,
                        QList<QJsonObject> *tabObjects) {
  if (!tabObjects)
    return false;
  tabObjects->clear();

  const auto key = payload.indexOf("\"tabs\"");
  if (key < 0)
    return false;
  auto cursor = key + qsizetype(sizeof("\"tabs\"") - 1);
  while (cursor < payload.size() && std::isspace(
             static_cast<unsigned char>(payload.at(cursor))))
    ++cursor;
  if (cursor >= payload.size() || payload.at(cursor++) != ':')
    return false;
  while (cursor < payload.size() && std::isspace(
             static_cast<unsigned char>(payload.at(cursor))))
    ++cursor;
  if (cursor >= payload.size() || payload.at(cursor) != '{')
    return false;

  const auto objectStart = cursor++;
  qsizetype childStart = -1;
  int depth = 1;
  bool inString = false;
  bool escaped = false;
  for (; cursor < payload.size() && depth > 0; ++cursor) {
    const char value = payload.at(cursor);
    if (inString) {
      if (escaped)
        escaped = false;
      else if (value == '\\')
        escaped = true;
      else if (value == '"')
        inString = false;
      continue;
    }
    if (value == '"') {
      inString = true;
      continue;
    }
    if (value == '{') {
      if (depth == 1)
        childStart = cursor;
      ++depth;
      continue;
    }
    if (value != '}')
      continue;
    --depth;
    if (depth == 1 && childStart >= 0) {
      QJsonParseError error;
      const auto child = QJsonDocument::fromJson(
          payload.mid(childStart, cursor - childStart + 1), &error);
      if (error.error != QJsonParseError::NoError || !child.isObject() ||
          tabObjects->size() >= kMaximumRulerTabs)
        return false;
      tabObjects->append(child.object());
      childStart = -1;
    }
  }
  if (depth != 0 || inString || childStart >= 0)
    return false;

  const auto rawInterior = payload.mid(objectStart + 1,
                                       cursor - objectStart - 2).trimmed();
  return rawInterior.isEmpty() || !tabObjects->isEmpty();
}

bool appendTab(const QJsonObject &tabObject,
               QList<HorizontalRulerTabState> *tabs) {
  HorizontalRulerTabState tab;
  if (!boundedInteger(tabObject, "position", &tab.positionMm100) ||
      !boundedInteger(tabObject, "style", &tab.style) || tab.style < 0 ||
      tab.style > 65535)
    return false;
  tabs->append(tab);
  return true;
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
    if (tabsValue.isArray()) {
      if (tabsValue.toArray().size() > kMaximumRulerTabs)
        return reject(QStringLiteral("Invalid horizontal-ruler tabs"));
      for (const auto &tabValue : tabsValue.toArray()) {
        if (!tabValue.isObject() ||
            !appendTab(tabValue.toObject(), &parsed.tabs))
          return reject(QStringLiteral("Invalid horizontal-ruler tab"));
      }
    } else if (tabsValue.isObject()) {
      // JsonWriter::startNode("") emits repeated empty member names for the
      // official Writer tab sequence. QJsonObject intentionally collapses
      // duplicate names, so scan the already syntax-validated raw node to
      // preserve each direct child object.
      for (const auto &value : tabsValue.toObject())
        if (!value.isObject())
          return reject(QStringLiteral("Invalid horizontal-ruler tabs"));
      QList<QJsonObject> tabObjects;
      if (!officialObjectTabs(payload, &tabObjects))
        return reject(QStringLiteral("Invalid horizontal-ruler tabs"));
      for (const auto &tabObject : tabObjects)
        if (!appendTab(tabObject, &parsed.tabs))
          return reject(QStringLiteral("Invalid horizontal-ruler tab"));
    } else {
      return reject(QStringLiteral("Invalid horizontal-ruler tabs"));
    }
  }

  parsed.valid = true;
  *state = std::move(parsed);
  if (error)
    error->clear();
  return true;
}

} // namespace lm

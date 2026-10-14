#include "RedlineCatalogue.h"
#include "RedlineActions.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <cmath>

namespace lm {
namespace {
bool boundedText(const QString &value, qsizetype bytes, bool allowLayout = false) {
  if (value.toUtf8().size() > bytes) return false;
  for (qsizetype i = 0; i < value.size(); ++i) {
    const auto ch = value.at(i);
    if (ch.isHighSurrogate()) {
      if (i + 1 >= value.size() || !value.at(i + 1).isLowSurrogate())
        return false;
      ++i;
    } else if (ch.isLowSurrogate() ||
               (ch.category() == QChar::Other_Control &&
                !(allowLayout && (ch == '\n' || ch == '\r' || ch == '\t')))) {
      return false;
    }
  }
  return true;
}

QRectF boundedRectangle(const QString &value, const QSize &documentSize,
                        bool *ok) {
  const auto fields = value.split(',');
  if (fields.size() != 4) {
    *ok = false;
    return {};
  }
  bool parsed[4]{};
  const double x = fields[0].trimmed().toDouble(&parsed[0]);
  const double y = fields[1].trimmed().toDouble(&parsed[1]);
  const double width = fields[2].trimmed().toDouble(&parsed[2]);
  const double height = fields[3].trimmed().toDouble(&parsed[3]);
  const bool finite = std::isfinite(x) && std::isfinite(y) &&
                      std::isfinite(width) && std::isfinite(height);
  const bool inside = documentSize.isEmpty() ||
      (x + width <= documentSize.width() + 1.0 &&
       y + height <= documentSize.height() + 1.0);
  *ok = parsed[0] && parsed[1] && parsed[2] && parsed[3] && finite &&
        x >= 0 && y >= 0 && width >= 0 && height > 0 && inside;
  return *ok ? QRectF(x, y, width, height) : QRectF();
}
} // namespace

RedlineCatalogue parseRedlineCatalogue(const QByteArray &json,
                                       const QSize &documentSize) {
  RedlineCatalogue result;
  const auto fail = [&](const QString &reason) {
    result.redlines.clear();
    result.error = QStringLiteral("Native tracked-change catalogue malformed: ") + reason;
    return result;
  };
  if (json.isEmpty()) return fail(QStringLiteral("empty response"));
  if (json.size() > MaximumRedlineCatalogueBytes)
    return fail(QStringLiteral("response exceeds byte limit"));
  QJsonParseError parseError;
  const auto root = QJsonDocument::fromJson(json, &parseError);
  if (parseError.error != QJsonParseError::NoError || !root.isObject() ||
      !root.object().value("redlines").isArray())
    return fail(QStringLiteral("missing redlines array"));
  const auto values = root.object().value("redlines").toArray();
  if (values.size() > MaximumRedlines)
    return fail(QStringLiteral("redline count exceeds limit"));
  QSet<QString> identities;
  for (const auto &value : values) {
    if (!value.isObject()) return fail(QStringLiteral("non-object entry"));
    const auto object = value.toObject();
    const auto index = object.value("index");
    if (!index.isDouble() || !std::isfinite(index.toDouble()) ||
        std::floor(index.toDouble()) != index.toDouble() ||
        index.toDouble() < 1 || index.toDouble() > 4294967295.0)
      return fail(QStringLiteral("invalid identity"));
    const auto id = QString::number(quint32(index.toDouble()));
    if (!redlineIdentityError(id).isEmpty() || identities.contains(id))
      return fail(QStringLiteral("duplicate or invalid identity"));
    const auto author = object.value("author").toString();
    const auto type = object.value("type").toString();
    const auto comment = object.value("comment").toString();
    const auto description = object.value("description").toString();
    const auto dateTime = object.value("dateTime").toString();
    if (type.isEmpty() || description.isEmpty() ||
        !boundedText(author, 1024) || !boundedText(type, 256) ||
        !boundedText(comment, 64 * 1024, true) ||
        !boundedText(description, 64 * 1024, true) ||
        !boundedText(dateTime, 256))
      return fail(QStringLiteral("invalid text field"));
    QVariantList ranges;
    const auto rangeParts = object.value("textRange").toString().split(';', Qt::SkipEmptyParts);
    if (rangeParts.isEmpty() || rangeParts.size() > 128)
      return fail(QStringLiteral("invalid text range count"));
    for (const auto &part : rangeParts) {
      bool ok = false;
      const auto range = boundedRectangle(part.trimmed(), documentSize, &ok);
      if (!ok) return fail(QStringLiteral("invalid text range"));
      ranges.append(range);
    }
    identities.insert(id);
    result.redlines.append(QVariantMap{{"id", id}, {"author", author},
        {"type", type}, {"comment", comment}, {"description", description},
        {"dateTime", dateTime}, {"ranges", ranges}});
  }
  result.error.clear();
  return result;
}

bool validateRedlineCatalogue(const QVariantList &redlines,
                              const QSize &documentSize, QString *error) {
  if (redlines.size() > MaximumRedlines) {
    *error = QStringLiteral("Malformed tracked-change catalogue");
    return false;
  }
  QSet<QString> identities;
  for (const auto &value : redlines) {
    const auto redline = value.toMap();
    const auto id = redline.value("id").toString();
    const auto ranges = redline.value("ranges").toList();
    if (redline.size() != 7 || !redlineIdentityError(id).isEmpty() ||
        identities.contains(id) || redline.value("type").toString().isEmpty() ||
        redline.value("description").toString().isEmpty() ||
        !boundedText(redline.value("author").toString(), 1024) ||
        !boundedText(redline.value("type").toString(), 256) ||
        !boundedText(redline.value("comment").toString(), 64 * 1024, true) ||
        !boundedText(redline.value("description").toString(), 64 * 1024, true) ||
        !boundedText(redline.value("dateTime").toString(), 256) ||
        ranges.isEmpty() || ranges.size() > 128) {
      *error = QStringLiteral("Malformed tracked-change catalogue");
      return false;
    }
    for (const auto &rangeValue : ranges) {
      const auto rectangle = rangeValue.toRectF();
      const bool valid = std::isfinite(rectangle.x()) &&
          std::isfinite(rectangle.y()) && std::isfinite(rectangle.width()) &&
          std::isfinite(rectangle.height()) && rectangle.x() >= 0 &&
          rectangle.y() >= 0 && rectangle.width() >= 0 &&
          rectangle.height() > 0 &&
          (documentSize.isEmpty() ||
           (rectangle.right() <= documentSize.width() + 1.0 &&
            rectangle.bottom() <= documentSize.height() + 1.0));
      if (!valid) {
        *error = QStringLiteral("Malformed tracked-change catalogue");
        return false;
      }
    }
    identities.insert(id);
  }
  error->clear();
  return true;
}

QRectF redlineNavigationTarget(const QVariantMap &redline) {
  const auto ranges = redline.value("ranges").toList();
  return ranges.isEmpty() ? QRectF() : ranges.first().toRectF();
}
} // namespace lm

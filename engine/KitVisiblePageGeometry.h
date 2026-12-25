#pragma once

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <QRectF>
#include <QSize>
#include <QVariantList>

#include <cmath>
#include <optional>

namespace lm {

struct KitVisiblePage {
  int number = 0;
  QRectF bounds;
  QRectF printBounds;
  QRectF intersection;
};

struct KitVisiblePageGeometry {
  int viewId = -1;
  int pageCount = 0;
  QString pageStatus;
  QRectF visible;
  QList<KitVisiblePage> pages;

  QVariantList pagePayload() const {
    QVariantList result;
    result.reserve(pages.size());
    for (const auto &page : pages) {
      result.push_back(QVariantMap{
          {QStringLiteral("number"), page.number},
          {QStringLiteral("bounds"), page.bounds},
          {QStringLiteral("printBounds"), page.printBounds},
          {QStringLiteral("intersection"), page.intersection},
      });
    }
    return result;
  }
};

namespace visible_page_geometry_detail {

inline std::optional<int> exactInteger(const QJsonValue &value) {
  if (!value.isDouble() || !std::isfinite(value.toDouble()) ||
      value.toDouble() != value.toInt())
    return std::nullopt;
  return value.toInt();
}

inline std::optional<QRectF> rect(const QJsonValue &value,
                                 bool allowNegativeOrigin = false) {
  if (!value.isObject())
    return std::nullopt;
  const auto object = value.toObject();
  if (object.size() != 4)
    return std::nullopt;
  const auto x = exactInteger(object.value(QStringLiteral("x")));
  const auto y = exactInteger(object.value(QStringLiteral("y")));
  const auto width = exactInteger(object.value(QStringLiteral("width")));
  const auto height = exactInteger(object.value(QStringLiteral("height")));
  if (!x || !y || !width || !height ||
      (!allowNegativeOrigin && (*x < 0 || *y < 0)) || *width <= 0 ||
      *height <= 0 || std::abs(qint64(*x)) > 1000000000 - *width ||
      std::abs(qint64(*y)) > 1000000000 - *height)
    return std::nullopt;
  return QRectF(*x, *y, *width, *height);
}

inline bool inside(const QRectF &inner, const QRectF &outer) {
  return inner.left() >= outer.left() && inner.top() >= outer.top() &&
      inner.right() <= outer.right() && inner.bottom() <= outer.bottom();
}

} // namespace visible_page_geometry_detail

inline std::optional<KitVisiblePageGeometry>
parseKitVisiblePageGeometry(const QByteArray &bytes, int expectedView,
                            const QRect &expectedVisible,
                            const QSize &documentSize,
                            QString *error = nullptr) {
  const auto fail = [&](const QString &reason)
      -> std::optional<KitVisiblePageGeometry> {
    if (error)
      *error = reason;
    return std::nullopt;
  };
  if (bytes.isEmpty() || bytes.size() > 262144 || expectedView < 0 ||
      expectedVisible.width() <= 0 || expectedVisible.height() <= 0 ||
      documentSize.width() <= 0 || documentSize.height() <= 0)
    return fail(QStringLiteral("Malformed Writer visible-page geometry"));

  QJsonParseError parseError;
  const auto document = QJsonDocument::fromJson(bytes, &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isObject())
    return fail(QStringLiteral("Malformed Writer visible-page geometry"));
  const auto object = document.object();
  const auto schema = visible_page_geometry_detail::exactInteger(
      object.value(QStringLiteral("schema")));
  const auto status = object.value(QStringLiteral("status"));
  const auto view = visible_page_geometry_detail::exactInteger(
      object.value(QStringLiteral("viewId")));
  const auto count = visible_page_geometry_detail::exactInteger(
      object.value(QStringLiteral("pageCount")));
  const auto pageStatus = object.value(QStringLiteral("pageStatus"));
  const auto visible = visible_page_geometry_detail::rect(
      object.value(QStringLiteral("visible")), true);
  const auto pageArray = object.value(QStringLiteral("pages"));
  if (object.size() != 7 || !schema || *schema != 2 || !status.isString() ||
      status.toString() != QStringLiteral("ready") || !view ||
      *view != expectedView || !count || *count < 1 || *count > 65535 ||
      !pageStatus.isString() || pageStatus.toString().isEmpty() ||
      pageStatus.toString().size() > 4096 ||
      !visible || *visible != QRectF(expectedVisible) || !pageArray.isArray() ||
      pageArray.toArray().size() > 256)
    return fail(QStringLiteral("Writer visible-page geometry identity mismatch"));

  KitVisiblePageGeometry result;
  result.viewId = *view;
  result.pageCount = *count;
  result.pageStatus = pageStatus.toString();
  result.visible = *visible;
  const QRectF documentBounds(0, 0, documentSize.width(),
                              documentSize.height());
  int previousPage = 0;
  for (const auto &value : pageArray.toArray()) {
    if (!value.isObject())
      return fail(QStringLiteral("Malformed Writer visible-page geometry"));
    const auto page = value.toObject();
    const auto number = visible_page_geometry_detail::exactInteger(
        page.value(QStringLiteral("number")));
    const auto bounds = visible_page_geometry_detail::rect(
        page.value(QStringLiteral("bounds")));
    const auto printBounds = visible_page_geometry_detail::rect(
        page.value(QStringLiteral("printBounds")));
    const auto intersection = visible_page_geometry_detail::rect(
        page.value(QStringLiteral("intersection")));
    if (page.size() != 4 || !number || *number <= previousPage ||
        *number > result.pageCount || !bounds || !printBounds ||
        !intersection ||
        !visible_page_geometry_detail::inside(*bounds, documentBounds) ||
        !visible_page_geometry_detail::inside(*printBounds, *bounds) ||
        !visible_page_geometry_detail::inside(*intersection, *bounds) ||
        !visible_page_geometry_detail::inside(*intersection, result.visible) ||
        bounds->intersected(result.visible) != *intersection)
      return fail(QStringLiteral("Malformed Writer visible-page geometry"));
    result.pages.push_back(
        {*number, *bounds, *printBounds, *intersection});
    previousPage = *number;
  }
  if (error)
    error->clear();
  return result;
}

} // namespace lm

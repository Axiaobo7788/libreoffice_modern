#include "ViewLayoutState.h"

#include "engine/PageNavigation.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>
#include <algorithm>
#include <cmath>

namespace lm {

bool validViewLayoutMode(const QString &mode) {
  return mode == QStringLiteral("single") ||
      mode == QStringLiteral("automatic") ||
      mode == QStringLiteral("book");
}

QByteArray viewLayoutArguments(const QString &mode) {
  if (!validViewLayoutMode(mode))
    return {};
  const int columns = mode == QStringLiteral("single") ? 1
      : mode == QStringLiteral("book") ? 2 : 0;
  const bool book = mode == QStringLiteral("book");
  return QJsonDocument(QJsonObject{
      {"ViewLayout", QJsonObject{
          {"type", "[]com.sun.star.beans.PropertyValue"},
          {"value", QJsonObject{
              {"Columns", QJsonObject{{"type", "long"},
                                      {"value", columns}}},
              {"BookMode", QJsonObject{{"type", "boolean"},
                                       {"value", book}}}}}}}})
      .toJson(QJsonDocument::Compact);
}

QVector<QRectF> viewLayoutPageRectangles(const QByteArray &raw, int count) {
  if (count < 1 || count > 65535 || raw.size() > 1024 * 1024)
    return {};
  const auto encoded = raw.split(';');
  if (encoded.size() != count)
    return {};
  QVector<QRectF> pages;
  pages.reserve(count);
  for (const auto &item : encoded) {
    const auto page = pageRectangle(item);
    if (page.isEmpty())
      return {};
    pages.append(page);
  }
  return pages;
}

namespace {
bool sameCoordinate(double a, double b) {
  return std::abs(a - b) <= 1.0;
}

bool oneColumn(const QVector<QRectF> &pages) {
  if (pages.isEmpty())
    return false;
  const double x = pages.constFirst().x();
  double previousY = -1.0;
  for (const auto &page : pages) {
    if (!sameCoordinate(page.x(), x) || page.y() <= previousY)
      return false;
    previousY = page.y();
  }
  return true;
}

bool bookGeometry(const QVector<QRectF> &pages) {
  if (pages.isEmpty())
    return false;
  if (pages.size() == 1)
    return true; // The exact typed receipt is the only observable distinction.

  // Writer book view leaves the first page alone on the right, then places
  // subsequent pages in facing pairs. Two-page documents still prove the
  // offset because page two starts a later row on the left.
  const auto first = pages.at(0);
  const auto second = pages.at(1);
  if (!(first.x() > second.x() + 1.0) || !(second.y() > first.y() + 1.0))
    return false;
  bool pairedRowObserved = false;
  for (int i = 1; i < pages.size(); i += 2) {
    const auto left = pages.at(i);
    if (i + 1 >= pages.size())
      break;
    const auto right = pages.at(i + 1);
    if (!sameCoordinate(left.y(), right.y()) ||
        !(left.x() + left.width() <= right.x() + 1.0))
      return false;
    pairedRowObserved = true;
    if (i + 2 < pages.size() &&
        !(pages.at(i + 2).y() > left.y() + 1.0))
      return false;
  }
  return pages.size() == 2 || pairedRowObserved;
}
} // namespace

bool viewLayoutGeometryMatches(const QString &mode,
                               const QVector<QRectF> &pages) {
  if (!validViewLayoutMode(mode) || pages.isEmpty())
    return false;
  // One physical page has no observable row/column distinction. The exact
  // typed command receipt remains authoritative for that case, while the
  // rectangle still proves that Core returned valid native page geometry.
  if (pages.size() == 1)
    return true;
  if (mode == QStringLiteral("single"))
    return oneColumn(pages);
  if (mode == QStringLiteral("book"))
    return bookGeometry(pages);
  // Automatic may resolve to one or multiple ordinary columns according to
  // viewport width, but it must not retain Book's asymmetric first spread.
  return !bookGeometry(pages);
}

ViewLayoutWorkerState::ViewLayoutWorkerState(QObject *parent)
    : QObject(parent) {
  deadline = new QTimer(this);
  deadline->setSingleShot(true);
}

void ViewLayoutWorkerState::begin(quint64 requestTicket,
                                  const QString &requestedMode,
                                  int undoCount, int redoCount) {
  ticket = requestTicket;
  target = requestedMode;
  receiptObserved = false;
  receiptModified = false;
  undoBefore = undoCount;
  redoBefore = redoCount;
}

void ViewLayoutWorkerState::reset() {
  deadline->stop();
  ticket = 0;
  target.clear();
  receiptObserved = false;
  receiptModified = false;
  undoBefore = redoBefore = -1;
}

} // namespace lm

#pragma once
#include <QByteArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRectF>
#include <cmath>
namespace lm {
// Writer25.8.3.2 physical page extents, not its always-zero getPart().
inline QRectF pageRectangle(QByteArray raw, bool caret = false) {
  if (raw.startsWith('{')) raw = QJsonDocument::fromJson(raw).object().value("rectangle").toString().toUtf8();
  const auto values = raw.split(',');
  if (values.size() != 4) return {};
  double n[4];
  for (int i = 0; i < 4; ++i) {
    bool ok = false; n[i] = values[i].trimmed().toDouble(&ok);
    if (!ok || !std::isfinite(n[i]) || n[i] < 0 || n[i] > 1e9) return {};
  }
  if (n[3] <= 0 || (caret ? n[2] < 0 : n[2] <= 0)) return {};
  return QRectF(n[0], n[1], n[2], n[3]);
}
inline QRectF physicalPageRectangle(const QByteArray &raw, int page, int count) {
  // SwWrtShell::GotoPage uses a 16-bit physical page index. Bound metadata too.
  if (count < 1 || count > 65535 || page < 1 || page > count || raw.size() > 1024 * 1024) return {};
  const auto pages = raw.split(';');
  if (pages.size() != count) return {};
  return pageRectangle(pages[page - 1]);
}
inline bool caretInsidePage(const QRectF &caret, const QRectF &page) {
  return !page.isEmpty() && std::isfinite(caret.x()) && std::isfinite(caret.y()) &&
      std::isfinite(caret.width()) && std::isfinite(caret.height()) &&
      caret.width() >= 0 && caret.height() > 0 && page.contains(caret.topLeft()) &&
      caret.bottom() <= page.bottom();
}
inline int physicalPageForCaret(const QByteArray &raw, int count, const QRectF &caret) {
  if (count < 1 || count > 65535 || raw.size() > 1024 * 1024) return 0;
  const auto pages = raw.split(';');
  if (pages.size() != count) return 0;
  for (int i = 0; i < count; ++i) {
    const auto extent = pageRectangle(pages[i]);
    if (extent.isEmpty()) return 0;
    if (caretInsidePage(caret, extent)) return i + 1;
  }
  return 0; // Unknown geometry is not synthesized from getPart().
}
} // namespace lm

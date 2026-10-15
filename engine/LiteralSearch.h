#pragma once
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRectF>
#include <QString>
namespace lm {
// Writer 25.8 SvxSearchItem/FindBar: literal FIND only. ExecuteSearch also
// implements replacement; raw UNO arguments never enter this read-only API.
inline bool validLiteralSearch(const QString &text) {
  return !text.isEmpty() && text.size() <= 1024 && !text.contains(QChar(0)) &&
         !text.contains('\n') && !text.contains('\r') &&
         QString::fromUtf8(text.toUtf8()) == text;
}
inline bool validLiteralReplacement(const QString &text) {
  return text.size() <= 1024 && !text.contains(QChar(0)) &&
         !text.contains('\n') && !text.contains('\r') &&
         QString::fromUtf8(text.toUtf8()) == text;
}
inline QByteArray literalSearchArguments(const QString &text, bool backward, bool matchCase) {
  QJsonObject args;
  const auto property = [&](const char *name, const char *type, QJsonValue value) {
    args[name] = QJsonObject{{"type", type}, {"value", value}};
  };
  property("SearchItem.SearchString", "string", text);
  property("SearchItem.CellType", "short", 1);
  property("SearchItem.Backward", "boolean", backward);
  property("SearchItem.SearchFlags", "long", 0);
  property("SearchItem.TransliterateFlags", "long", (matchCase ? 0 : 0x100) | 0x40000000);
  property("SearchItem.Command", "short", 0);
  property("SearchItem.AlgorithmType", "short", 0);
  property("SearchItem.AlgorithmType2", "short", 1);
  property("SearchItem.SearchFormatted", "boolean", false);
  property("UseAttrItemList", "boolean", false);
  return QJsonDocument(args).toJson(QJsonDocument::Compact);
}
inline QByteArray literalReplacementArguments(const QString &text,
                                              const QString &replacement,
                                              bool backward, bool matchCase,
                                              int command) {
  if (!validLiteralSearch(text) || !validLiteralReplacement(replacement))
    return {};
  // Writer 25.8 SvxSearchCmd: REPLACE=2, REPLACE_ALL=3. Keep this typed
  // boundary closed to every other search mode.
  if (command != 2 && command != 3) return {};
  QJsonObject args;
  const auto property = [&](const char *name, const char *type,
                            QJsonValue value) {
    args[name] = QJsonObject{{"type", type}, {"value", value}};
  };
  property("SearchItem.SearchString", "string", text);
  property("SearchItem.ReplaceString", "string", replacement);
  property("SearchItem.CellType", "short", 1);
  property("SearchItem.Backward", "boolean", backward);
  property("SearchItem.SearchFlags", "long", 0);
  property("SearchItem.TransliterateFlags", "long",
           (matchCase ? 0 : 0x100) | 0x40000000);
  property("SearchItem.Command", "short", command);
  property("SearchItem.AlgorithmType", "short", 0);
  property("SearchItem.AlgorithmType2", "short", 1);
  property("SearchItem.SearchFormatted", "boolean", false);
  property("UseAttrItemList", "boolean", false);
  return QJsonDocument(args).toJson(QJsonDocument::Compact);
}
inline QByteArray literalReplaceArguments(const QString &text,
                                          const QString &replacement,
                                          bool backward, bool matchCase) {
  return literalReplacementArguments(text, replacement, backward, matchCase, 2);
}
inline QByteArray literalReplaceAllArguments(const QString &text,
                                             const QString &replacement,
                                             bool matchCase) {
  return literalReplacementArguments(text, replacement, false, matchCase, 3);
}
inline QRectF literalSearchRectangle(const QByteArray &payload, const QString &text) {
  if (payload.size() > 65536) return {};
  const auto result = QJsonDocument::fromJson(payload).object();
  // Actual 25.8 Writer callbacks use string "false" and string part "0".
  const auto all = result.value("highlightAll");
  if (result.value("searchString") != text ||
      !(all == QJsonValue("false") || all == QJsonValue(false))) return {};
  const auto entries = result.value("searchResultSelection").toArray();
  if (entries.size() != 1) return {};
  const auto entry = entries[0].toObject();
  if (entry.value("part") != QJsonValue("0")) return {};
  const auto rectangles = entry.value("rectangles").toString().split(';');
  if (rectangles.isEmpty() || rectangles.size() > 256) return {};
  QRectF bounds;
  for (const auto &rectangle : rectangles) {
    const auto fields = rectangle.split(',');
    if (fields.size() != 4) return {};
    int values[4];
    for (int i = 0; i < 4; ++i) {
      bool ok = false; values[i] = fields[i].trimmed().toInt(&ok);
      if (!ok || values[i] < 0 || (i >= 2 && values[i] == 0)) return {};
    }
    const QRectF item(values[0], values[1], values[2], values[3]);
    bounds = bounds.isEmpty() ? item : bounds.united(item);
  }
  return bounds;
}
} // namespace lm

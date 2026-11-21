#pragma once
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRectF>
#include <QString>
#include <limits>
namespace lm {
struct LiteralSearchRange {
  QString paragraph;
  int cursor = -1;
  int anchor = -1;
  QRectF caret;
};
struct LiteralFindAllSelection {
  int count = 0;
  QRectF bounds;
  bool valid = false;
};

// Writer 25.8 SvxSearchItem/FindBar: bounded literal FIND/FIND_ALL only.
// ExecuteSearch also implements replacement; raw UNO arguments never enter
// this read-only API.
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
inline QByteArray literalSearchArgumentsForCommand(const QString &text,
                                                   bool backward,
                                                   bool matchCase,
                                                   int command,
                                                   bool wholeWords,
                                                   bool selectionOnly = false) {
  if (!validLiteralSearch(text) || (command != 0 && command != 1) ||
      (selectionOnly && command != 1)) return {};
  QJsonObject args;
  const auto property = [&](const char *name, const char *type, QJsonValue value) {
    args[name] = QJsonObject{{"type", type}, {"value", value}};
  };
  property("SearchItem.SearchString", "string", text);
  property("SearchItem.CellType", "short", 1);
  property("SearchItem.Backward", "boolean", backward);
  // LibreOffice 25.8 SearchFlags.idl: NORM_WORD_ONLY. SvxSearchItem
  // SetSelectionFlag sets REG_NOT_BEGINOFLINE | REG_NOT_ENDOFLINE.
  property("SearchItem.SearchFlags", "long",
           (wholeWords ? 0x10 : 0) | (selectionOnly ? 0x1800 : 0));
  property("SearchItem.TransliterateFlags", "long", (matchCase ? 0 : 0x100) | 0x40000000);
  property("SearchItem.Command", "short", command);
  property("SearchItem.AlgorithmType", "short", 0);
  property("SearchItem.AlgorithmType2", "short", 1);
  property("SearchItem.SearchFormatted", "boolean", false);
  property("UseAttrItemList", "boolean", false);
  return QJsonDocument(args).toJson(QJsonDocument::Compact);
}
inline QByteArray literalSearchArguments(const QString &text, bool backward,
                                         bool matchCase,
                                         bool wholeWords = false) {
  return literalSearchArgumentsForCommand(text, backward, matchCase, 0,
                                          wholeWords);
}
inline QByteArray literalFindAllArguments(const QString &text,
                                          bool matchCase,
                                          bool wholeWords = false,
                                          bool selectionOnly = false) {
  // Writer 25.8 SvxSearchCmd::FIND_ALL is command 1; it has no backward variant.
  return literalSearchArgumentsForCommand(text, false, matchCase, 1,
                                          wholeWords, selectionOnly);
}
inline QByteArray literalReplacementArguments(const QString &text,
                                              const QString &replacement,
                                              bool backward, bool matchCase,
                                              int command, bool wholeWords,
                                              bool selectionOnly = false) {
  if (!validLiteralSearch(text) || !validLiteralReplacement(replacement))
    return {};
  // Writer 25.8 SvxSearchCmd: REPLACE=2, REPLACE_ALL=3. Keep this typed
  // boundary closed to every other search mode.
  if ((command != 2 && command != 3) || (selectionOnly && command != 3))
    return {};
  QJsonObject args;
  const auto property = [&](const char *name, const char *type,
                            QJsonValue value) {
    args[name] = QJsonObject{{"type", type}, {"value", value}};
  };
  property("SearchItem.SearchString", "string", text);
  property("SearchItem.ReplaceString", "string", replacement);
  property("SearchItem.CellType", "short", 1);
  property("SearchItem.Backward", "boolean", backward);
  // SvxSearchItem::SetSelection in 25.8.3.2 adds both REG_NOT_*OFLINE flags.
  property("SearchItem.SearchFlags", "long",
           (wholeWords ? 0x10 : 0) | (selectionOnly ? 0x1800 : 0));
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
                                          bool backward, bool matchCase,
                                          bool wholeWords = false) {
  return literalReplacementArguments(text, replacement, backward, matchCase, 2,
                                     wholeWords);
}
inline QByteArray literalReplaceAllArguments(const QString &text,
                                             const QString &replacement,
                                             bool matchCase,
                                             bool wholeWords = false,
                                             bool selectionOnly = false) {
  return literalReplacementArguments(text, replacement, false, matchCase, 3,
                                     wholeWords, selectionOnly);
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
inline LiteralFindAllSelection literalFindAllSelection(
    const QByteArray &payload, const QString &text) {
  LiteralFindAllSelection parsed;
  if (payload.isEmpty() || payload.size() > 65536) return parsed;
  QJsonParseError parseError;
  const auto document = QJsonDocument::fromJson(payload, &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isObject())
    return parsed;
  const auto result = document.object();
  const auto all = result.value("highlightAll");
  if (result.value("searchString") != text ||
      !(all == QJsonValue("true") || all == QJsonValue(true)))
    return parsed;
  const auto entries = result.value("searchResultSelection").toArray();
  if (entries.isEmpty() || entries.size() > 256) return parsed;
  QRectF bounds;
  int totalRectangles = 0;
  for (const auto &entryValue : entries) {
    if (!entryValue.isObject()) return {};
    const auto entry = entryValue.toObject();
    if (entry.value("part") != QJsonValue("0") ||
        !entry.value("rectangles").isString())
      return {};
    const auto rectangles =
        entry.value("rectangles").toString().split(';', Qt::KeepEmptyParts);
    if (rectangles.isEmpty() || totalRectangles + rectangles.size() > 1024)
      return {};
    totalRectangles += rectangles.size();
    for (const auto &rectangle : rectangles) {
      const auto fields = rectangle.split(',', Qt::KeepEmptyParts);
      if (fields.size() != 4) return {};
      qint64 values[4];
      for (int i = 0; i < 4; ++i) {
        bool ok = false;
        values[i] = fields[i].trimmed().toLongLong(&ok);
        if (!ok || values[i] < 0 || (i >= 2 && values[i] == 0) ||
            values[i] > std::numeric_limits<int>::max())
          return {};
      }
      if (values[0] + values[2] > std::numeric_limits<int>::max() ||
          values[1] + values[3] > std::numeric_limits<int>::max())
        return {};
      const QRectF item(values[0], values[1], values[2], values[3]);
      bounds = bounds.isEmpty() ? item : bounds.united(item);
    }
  }
  parsed.count = entries.size();
  parsed.bounds = bounds;
  parsed.valid = !bounds.isEmpty();
  return parsed;
}
} // namespace lm

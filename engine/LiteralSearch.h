#pragma once
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRectF>
#include <QString>
#include <limits>
#include <string>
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

// Writer 25.8 SvxSearchItem/FindBar: bounded literal or regex FIND/FIND_ALL only.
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
inline int literalTransliterationFlags(bool matchCase, bool matchDiacritics) {
  // Writer 25.8 Find toolbar and TransliterationModulesExtra.idl.
  return (matchCase ? 0 : 0x100) | (matchDiacritics ? 0 : 0x40000000);
}
inline QString withoutLiteralDiacritics(const QString &text) {
  // Core's ignoreDiacritics_CTL uses NFD; [:M:] Remove; NFC.
  // This is a cross-check of a Core selection, never a search or edit.
  const auto scalars = text.normalized(QString::NormalizationForm_D).toUcs4();
  std::u32string retained;
  retained.reserve(scalars.size());
  for (const auto scalar : scalars) {
    const auto category = QChar::category(scalar);
    if (category != QChar::Mark_NonSpacing &&
        category != QChar::Mark_SpacingCombining &&
        category != QChar::Mark_Enclosing)
      retained.push_back(static_cast<char32_t>(scalar));
  }
  return QString::fromUcs4(retained.data(), retained.size())
      .normalized(QString::NormalizationForm_C);
}
inline bool literalSelectionMatches(const QString &selected, const QString &query,
                                    bool matchCase, bool matchDiacritics) {
  const auto sensitivity = matchCase ? Qt::CaseSensitive : Qt::CaseInsensitive;
  if (selected.isEmpty() || selected.size() > 8192 ||
      query.isEmpty() || query.size() > 1024)
    return false;
  if (selected.compare(query, sensitivity) == 0)
    return true;
  if (matchDiacritics)
    return false;
  const auto foldedQuery = withoutLiteralDiacritics(query);
  return !foldedQuery.isEmpty() &&
      withoutLiteralDiacritics(selected).compare(foldedQuery, sensitivity) == 0;
}
inline QByteArray literalSearchArgumentsForCommand(const QString &text,
                                                   bool backward,
                                                   bool matchCase,
                                                   int command,
                                                   bool wholeWords,
                                                   bool selectionOnly,
                                                   bool matchDiacritics = false,
                                                   bool regularExpression = false) {
  if (!validLiteralSearch(text) || (command != 0 && command != 1) ||
      (selectionOnly && command != 1) ||
      (regularExpression && (wholeWords || selectionOnly))) return {};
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
  property("SearchItem.TransliterateFlags", "long",
           literalTransliterationFlags(matchCase, matchDiacritics));
  property("SearchItem.Command", "short", command);
  // Writer 25.8.3.2 SearchAlgorithms and SearchAlgorithms2 IDLs.
  property("SearchItem.AlgorithmType", "short", regularExpression ? 1 : 0);
  property("SearchItem.AlgorithmType2", "short", regularExpression ? 2 : 1);
  property("SearchItem.SearchFormatted", "boolean", false);
  property("UseAttrItemList", "boolean", false);
  return QJsonDocument(args).toJson(QJsonDocument::Compact);
}
inline QByteArray literalSearchArguments(const QString &text, bool backward,
                                         bool matchCase,
                                         bool wholeWords = false,
                                         bool matchDiacritics = false,
                                         bool regularExpression = false) {
  return literalSearchArgumentsForCommand(text, backward, matchCase, 0,
                                          wholeWords, false, matchDiacritics,
                                          regularExpression);
}
inline QByteArray literalFindAllArguments(const QString &text,
                                          bool matchCase,
                                          bool wholeWords = false,
                                          bool selectionOnly = false,
                                          bool matchDiacritics = false,
                                          bool regularExpression = false) {
  // Writer 25.8 SvxSearchCmd::FIND_ALL is command 1; it has no backward variant.
  return literalSearchArgumentsForCommand(text, false, matchCase, 1,
                                          wholeWords, selectionOnly, matchDiacritics,
                                          regularExpression);
}
inline QByteArray literalReplacementArguments(const QString &text,
                                              const QString &replacement,
                                              bool backward, bool matchCase,
                                              int command, bool wholeWords,
                                              bool selectionOnly,
                                              bool matchDiacritics = false,
                                              bool regularExpression = false) {
  if (!validLiteralSearch(text) || !validLiteralReplacement(replacement))
    return {};
  // Writer 25.8 SvxSearchCmd: REPLACE=2, REPLACE_ALL=3. Keep this typed
  // boundary closed to every other search mode.
  if ((command != 2 && command != 3) || (selectionOnly && command != 3) ||
      (regularExpression && (wholeWords || selectionOnly)))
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
           literalTransliterationFlags(matchCase, matchDiacritics));
  property("SearchItem.Command", "short", command);
  // Writer 25.8.3.2 SearchAlgorithms and SearchAlgorithms2 IDLs.
  property("SearchItem.AlgorithmType", "short", regularExpression ? 1 : 0);
  property("SearchItem.AlgorithmType2", "short", regularExpression ? 2 : 1);
  property("SearchItem.SearchFormatted", "boolean", false);
  property("UseAttrItemList", "boolean", false);
  return QJsonDocument(args).toJson(QJsonDocument::Compact);
}
inline QByteArray literalReplaceArguments(const QString &text,
                                          const QString &replacement,
                                          bool backward, bool matchCase,
                                          bool wholeWords = false,
                                          bool matchDiacritics = false,
                                          bool regularExpression = false) {
  return literalReplacementArguments(text, replacement, backward, matchCase, 2,
                                     wholeWords, false, matchDiacritics,
                                     regularExpression);
}
inline QByteArray literalReplaceAllArguments(const QString &text,
                                             const QString &replacement,
                                             bool matchCase,
                                             bool wholeWords = false,
                                             bool selectionOnly = false,
                                             bool matchDiacritics = false,
                                             bool regularExpression = false) {
  return literalReplacementArguments(text, replacement, false, matchCase, 3,
                                     wholeWords, selectionOnly, matchDiacritics,
                                     regularExpression);
}
inline QRectF literalRectangleListBounds(const QString &rectangleList,
                                         int &totalRectangles,
                                         int maxTotalRectangles) {
  if (rectangleList.isEmpty())
    return {};
  const auto rectangles = rectangleList.split(';', Qt::KeepEmptyParts);
  if (rectangles.isEmpty() ||
      totalRectangles + rectangles.size() > maxTotalRectangles)
    return {};
  totalRectangles += rectangles.size();
  QRectF entryBounds;
  for (const auto &rectangle : rectangles) {
    const auto fields = rectangle.split(',', Qt::KeepEmptyParts);
    if (fields.size() != 4) return {};
    qint64 values[4];
    for (int i = 0; i < 4; ++i) {
      bool ok = false;
      values[i] = fields[i].trimmed().toLongLong(&ok);
      if (!ok || values[i] < 0 ||
          values[i] > std::numeric_limits<int>::max())
        return {};
    }
    if (values[0] + values[2] > std::numeric_limits<int>::max() ||
        values[1] + values[3] > std::numeric_limits<int>::max())
      return {};
    // Writer 25.8.3.2 emits a zero-height sub-rectangle alongside positive-area
    // rectangles for empty-paragraph regex matches such as ^$ and $.
    if (values[2] == 0 || values[3] == 0)
      continue;
    const QRectF item(values[0], values[1], values[2], values[3]);
    entryBounds = entryBounds.isEmpty() ? item : entryBounds.united(item);
  }
  return entryBounds;
}
inline QRectF literalTextSelectionBounds(const QByteArray &payload) {
  if (payload.isEmpty() || payload.size() > 65536)
    return {};
  int totalRectangles = 0;
  return literalRectangleListBounds(QString::fromUtf8(payload),
                                    totalRectangles, 256);
}
inline QRectF literalSelectionEntryBounds(const QJsonObject &entry,
                                          int &totalRectangles,
                                          int maxTotalRectangles) {
  if (entry.value("part") != QJsonValue("0") ||
      !entry.value("rectangles").isString())
    return {};
  return literalRectangleListBounds(entry.value("rectangles").toString(),
                                    totalRectangles, maxTotalRectangles);
}
inline QRectF literalSearchRectangle(const QByteArray &payload, const QString &text) {
  if (payload.size() > 65536) return {};
  QJsonParseError parseError;
  const auto document = QJsonDocument::fromJson(payload, &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isObject())
    return {};
  const auto result = document.object();
  // Actual 25.8 Writer callbacks use string "false" and string part "0".
  const auto all = result.value("highlightAll");
  if (result.value("searchString") != text ||
      !(all == QJsonValue("false") || all == QJsonValue(false))) return {};
  const auto entries = result.value("searchResultSelection").toArray();
  if (entries.size() != 1 || !entries[0].isObject()) return {};
  int totalRectangles = 0;
  return literalSelectionEntryBounds(entries[0].toObject(), totalRectangles, 256);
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
    const auto entryBounds = literalSelectionEntryBounds(
        entryValue.toObject(), totalRectangles, 1024);
    if (entryBounds.isEmpty()) return {};
    bounds = bounds.isEmpty() ? entryBounds : bounds.united(entryBounds);
  }
  parsed.count = entries.size();
  parsed.bounds = bounds;
  parsed.valid = !bounds.isEmpty();
  return parsed;
}
} // namespace lm

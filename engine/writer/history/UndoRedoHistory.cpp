#include "UndoRedoHistory.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <algorithm>
#include <cmath>

namespace lm {
namespace {

QStringList parseActions(const QByteArray &payload, int expectedCount,
                         QString *error) {
  if (expectedCount < 0 || expectedCount > MaximumUndoRedoHistoryEntries) {
    *error = QStringLiteral("Undo/redo history count is outside the supported range");
    return {};
  }
  if (payload.isEmpty() || payload.size() > MaximumUndoRedoHistoryBytes) {
    *error = QStringLiteral("Undo/redo history payload has an invalid size");
    return {};
  }
  QJsonParseError parseError;
  const auto document = QJsonDocument::fromJson(payload, &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
    *error = QStringLiteral("Undo/redo history payload is not valid JSON");
    return {};
  }
  const auto root = document.object();
  const auto actionsValue = root.value(QStringLiteral("actions"));
  // boost::property_tree cannot preserve the type of an empty child and the
  // pinned LibreOffice implementation consequently serializes an empty
  // action stack as {"actions":""}. Non-empty stacks remain JSON arrays.
  if (expectedCount == 0 && actionsValue.isString() &&
      actionsValue.toString().isEmpty())
    return {};
  if (!actionsValue.isArray()) {
    *error = QStringLiteral("Undo/redo history payload has no actions array");
    return {};
  }
  const auto actions = actionsValue.toArray();
  if (actions.size() != expectedCount ||
      actions.size() > MaximumUndoRedoHistoryEntries) {
    *error = QStringLiteral("Undo/redo history does not match the native count");
    return {};
  }
  struct IndexedComment {
    int index = -1;
    QString comment;
  };
  QList<IndexedComment> entries;
  entries.reserve(actions.size());
  QSet<int> indices;
  for (const auto &value : actions) {
    if (!value.isObject()) {
      *error = QStringLiteral("Undo/redo history contains a non-object action");
      return {};
    }
    const auto action = value.toObject();
    const auto indexValue = action.value(QStringLiteral("index"));
    const auto commentValue = action.value(QStringLiteral("comment"));
    if ((!indexValue.isDouble() && !indexValue.isString()) ||
        !commentValue.isString()) {
      *error = QStringLiteral("Undo/redo history action has an invalid identity");
      return {};
    }
    int index = -1;
    if (indexValue.isString()) {
      bool converted = false;
      const auto text = indexValue.toString();
      index = text.toInt(&converted);
      if (!converted || QString::number(index) != text)
        index = -1;
    } else {
      const double rawIndex = indexValue.toDouble();
      if (std::isfinite(rawIndex) && std::floor(rawIndex) == rawIndex &&
          rawIndex >= 0 && rawIndex <= MaximumUndoRedoHistoryEntries)
        index = int(rawIndex);
    }
    // boost::property_tree serializes numeric leaves as strings in the
    // official payload; retain numeric JSON support for forward compatibility.
    if (index < 0 || index >= actions.size()) {
      *error = QStringLiteral("Undo/redo history action index is invalid");
      return {};
    }
    const QString comment = commentValue.toString();
    const bool hasControl = std::any_of(
        comment.cbegin(), comment.cend(), [](QChar character) {
          const auto code = character.unicode();
          return code < 0x20 || code == 0x7f;
        });
    if (indices.contains(index) || comment.isEmpty() ||
        comment.toUtf8().size() > 4096 || hasControl) {
      *error = QStringLiteral("Undo/redo history action label is invalid");
      return {};
    }
    indices.insert(index);
    entries.push_back({index, comment});
  }
  std::sort(entries.begin(), entries.end(),
            [](const IndexedComment &left, const IndexedComment &right) {
              return left.index < right.index;
            });
  QStringList result;
  result.reserve(entries.size());
  for (int index = 0; index < entries.size(); ++index) {
    if (entries.at(index).index != index) {
      *error = QStringLiteral("Undo/redo history action indices are not contiguous");
      return {};
    }
    result.push_back(entries.at(index).comment);
  }
  return result;
}

} // namespace

UndoRedoHistory parseUndoRedoHistory(const QByteArray &undoPayload,
                                     const QByteArray &redoPayload,
                                     int undoCount, int redoCount) {
  UndoRedoHistory result;
  result.undo = parseActions(undoPayload, undoCount, &result.error);
  if (!result.error.isEmpty())
    return result;
  result.redo = parseActions(redoPayload, redoCount, &result.error);
  if (!result.error.isEmpty()) {
    result.undo.clear();
    result.redo.clear();
  }
  return result;
}

QByteArray undoRedoStepArguments(const QString &commandId, int steps) {
  QString property;
  if (commandId == QStringLiteral("edit.undo"))
    property = QStringLiteral("Undo");
  else if (commandId == QStringLiteral("edit.redo"))
    property = QStringLiteral("Redo");
  else
    return {};
  if (steps < 1 || steps > 65535)
    return {};
  return QJsonDocument(QJsonObject{
      {property,
       QJsonObject{{QStringLiteral("type"),
                    QStringLiteral("unsigned short")},
                   {QStringLiteral("value"), steps}}}})
      .toJson(QJsonDocument::Compact);
}

} // namespace lm

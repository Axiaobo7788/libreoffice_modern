#include "BookmarkActions.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QUrl>

namespace lm {
QString bookmarkNameError(const QString &name) {
  if (name.isEmpty())
    return "Enter a bookmark name";
  if (name.toUtf8().size() > MaximumBookmarkNameBytes)
    return "Bookmark name exceeds the 1024-byte input budget";
  static const QString forbidden = QStringLiteral("/\\@*?\",#;");
  for (const auto character : name) {
    if (character.unicode() < 0x20 || character == QChar(0x7f) ||
        forbidden.contains(character))
      return "Bookmark names cannot contain control characters or /\\@*?\",#;";
  }
  return {};
}

QString bookmarkIdentityError(const QString &name) {
  if (name.isEmpty())
    return "Bookmark identity is empty";
  if (name.toUtf8().size() > 4096)
    return "Bookmark identity exceeds the 4096-byte catalogue budget";
  for (const auto character : name) {
    if (character == QChar::Null || character.unicode() < 0x20 ||
        character == QChar(0x7f))
      return "Bookmark identity contains control characters";
  }
  return {};
}

QByteArray bookmarkArguments(const QString &name) {
  return QJsonDocument(QJsonObject{
      {"Bookmark", QJsonObject{{"type", "string"}, {"value", name}}}})
      .toJson(QJsonDocument::Compact);
}

QByteArray deleteBookmarkArguments(const QString &name) {
  return QJsonDocument(QJsonObject{
      {"Bookmark", QJsonObject{{"type", "string"}, {"value", name}}}})
      .toJson(QJsonDocument::Compact);
}

QByteArray goToBookmarkArguments(const QString &name) {
  return QJsonDocument(QJsonObject{
      {"GotoMark", QJsonObject{{"type", "string"}, {"value", name}}}})
      .toJson(QJsonDocument::Compact);
}

QByteArray bookmarkCatalogueCommand(const QString &name) {
  QByteArray command(".uno:Bookmarks");
  if (!name.isEmpty())
    command += "?namePrefix=" + QUrl::toPercentEncoding(name);
  return command;
}

QByteArray currentBookmarkCommand(const QString &name) {
  QByteArray command(".uno:Bookmark");
  if (!name.isEmpty())
    command += "?namePrefix=" + QUrl::toPercentEncoding(name);
  return command;
}

BookmarkCatalogue parseBookmarkCatalogue(const QByteArray &payload) {
  BookmarkCatalogue result;
  if (payload.isEmpty() || payload.size() > MaximumBookmarkCatalogueBytes) {
    result.error = "LibreOffice returned an unavailable bookmark catalogue";
    return result;
  }
  QJsonParseError parseError;
  const auto document = QJsonDocument::fromJson(payload, &parseError);
  const auto root = document.object();
  if (parseError.error != QJsonParseError::NoError || !document.isObject() ||
      !root.value("bookmarks").isArray()) {
    result.error = "LibreOffice returned a malformed bookmark catalogue";
    return result;
  }
  const auto bookmarks = root.value("bookmarks").toArray();
  if (bookmarks.size() > 16384) {
    result.error = "LibreOffice bookmark catalogue exceeds the entry budget";
    return result;
  }
  result.names.reserve(bookmarks.size());
  QSet<QString> identities;
  for (const auto &entry : bookmarks) {
    const auto object = entry.toObject();
    const auto name = object.value("name");
    if (!entry.isObject() || !name.isString() ||
        !bookmarkIdentityError(name.toString()).isEmpty() ||
        identities.contains(name.toString())) {
      result.names.clear();
      result.error = "LibreOffice returned a malformed bookmark identity";
      return result;
    }
    identities.insert(name.toString());
    result.names.append(name.toString());
  }
  return result;
}

bool bookmarkDeletionResultPayloadValid(const QVariantMap &payload) {
  return payload.value("intent").metaType() ==
          QMetaType::fromType<quint64>() &&
      payload.value("name").metaType() == QMetaType::fromType<QString>() &&
      payload.value("generation").metaType() ==
          QMetaType::fromType<quint64>() &&
      payload.value("deleted").metaType() == QMetaType::fromType<bool>() &&
      payload.value("mutationStarted").metaType() ==
          QMetaType::fromType<bool>() &&
      payload.value("error").metaType() == QMetaType::fromType<QString>();
}

BookmarkDeletionOutcome classifyBookmarkDeletion(
    const QStringList &before, const QStringList &after, const QString &name,
    int undoBefore, int redoBefore, int undoAfter, int redoAfter,
    bool receiptObserved) {
  auto expected = before;
  const bool uniqueTarget = expected.removeOne(name) &&
      !expected.contains(name);
  BookmarkDeletionOutcome outcome;
  outcome.deleted = uniqueTarget && after == expected && undoBefore >= 0 &&
      undoAfter == undoBefore + 1 && redoAfter == 0;
  // A catalogue/history snapshot taken by the deadline is not a terminal
  // no-op proof: without the command receipt, the queued native mutation may
  // still arrive late. Successful exact mutation has its own stronger proof.
  outcome.unchanged = !outcome.deleted && receiptObserved && after == before &&
      undoBefore >= 0 && redoBefore >= 0 && undoAfter == undoBefore &&
      redoAfter == redoBefore;
  return outcome;
}

CurrentBookmark parseCurrentBookmark(const QByteArray &payload) {
  CurrentBookmark result;
  if (payload.isEmpty() || payload.size() > MaximumBookmarkCatalogueBytes) {
    result.error = "LibreOffice returned an unavailable current bookmark";
    return result;
  }
  QJsonParseError parseError;
  const auto document = QJsonDocument::fromJson(payload, &parseError);
  const auto root = document.object();
  if (parseError.error != QJsonParseError::NoError || !document.isObject() ||
      !root.value("bookmark").isObject()) {
    result.error = "LibreOffice returned a malformed current bookmark";
    return result;
  }
  const auto name = root.value("bookmark").toObject().value("name");
  // Collapsed point bookmarks are deliberately reported as an empty object by
  // Writer 25.8.3.2. An absent name is therefore a valid, bounded result.
  if (name.isUndefined() || name.isNull())
    return result;
  if (!name.isString() || name.toString().toUtf8().size() > 4096) {
    result.error = "LibreOffice returned a malformed current bookmark identity";
    return result;
  }
  if (const auto error = bookmarkIdentityError(name.toString());
      !error.isEmpty()) {
    result.error = "LibreOffice returned a malformed current bookmark identity";
    return result;
  }
  result.name = name.toString();
  return result;
}
} // namespace lm

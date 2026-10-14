#include "BookmarkActions.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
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

QByteArray bookmarkArguments(const QString &name) {
  return QJsonDocument(QJsonObject{
      {"Bookmark", QJsonObject{{"type", "string"}, {"value", name}}}})
      .toJson(QJsonDocument::Compact);
}

QByteArray bookmarkCatalogueCommand(const QString &name) {
  QByteArray command(".uno:Bookmarks");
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
  for (const auto &entry : bookmarks) {
    const auto object = entry.toObject();
    const auto name = object.value("name");
    if (!entry.isObject() || !name.isString() || name.toString().toUtf8().size() > 4096) {
      result.names.clear();
      result.error = "LibreOffice returned a malformed bookmark identity";
      return result;
    }
    result.names.append(name.toString());
  }
  return result;
}
} // namespace lm

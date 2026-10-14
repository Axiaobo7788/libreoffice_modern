#include "CommentActions.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <limits>
namespace lm {
static bool unsupportedText(const QString &value, bool allowLayoutControls) {
  for (qsizetype i = 0; i < value.size(); ++i) {
    const auto ch = value.at(i);
    if (ch.isHighSurrogate()) {
      if (i + 1 >= value.size() || !value.at(i + 1).isLowSurrogate())
        return true;
      ++i;
      continue;
    }
    if (ch.isLowSurrogate()) return true;
    if (ch.category() == QChar::Other_Control &&
        !(allowLayoutControls && (ch == '\n' || ch == '\r' || ch == '\t')))
      return true;
  }
  return false;
}
QString commentInputError(const QString &text, const QString &author) {
  if (text.trimmed().isEmpty()) return "Comment text is required";
  if (text.toUtf8().size() > MaximumCommentTextBytes)
    return "Comment text exceeds the 64 KiB input budget";
  if (author.trimmed().isEmpty()) return "Comment author is required";
  if (author.toUtf8().size() > MaximumCommentAuthorBytes)
    return "Comment author exceeds the 1 KiB input budget";
  if (unsupportedText(text, true))
    return "Comment text contains an unsupported control character";
  if (unsupportedText(author, false))
    return "Comment author contains an unsupported control character";
  return {};
}
QByteArray commentArguments(const QString &text, const QString &author) {
  return QJsonDocument(QJsonObject{
      {"Text", QJsonObject{{"type", "string"}, {"value", text}}},
      {"Author", QJsonObject{{"type", "string"}, {"value", author}}}})
      .toJson(QJsonDocument::Compact);
}
QString commentIdentityError(const QString &id, bool allowRoot) {
  if (id.isEmpty() || id.size() > 10)
    return "Comment identity is unavailable or malformed";
  if (id.size() > 1 && id.startsWith('0'))
    return "Comment identity is unavailable or malformed";
  quint64 value = 0;
  for (const auto ch : id) {
    if (!ch.isDigit()) return "Comment identity is unavailable or malformed";
    value = value * 10 + ch.digitValue();
    if (value > std::numeric_limits<quint32>::max())
      return "Comment identity is unavailable or malformed";
  }
  if (!allowRoot && value == 0)
    return "Comment identity is unavailable or malformed";
  return {};
}
QByteArray commentDeletionArguments(const QString &id) {
  if (!commentIdentityError(id).isEmpty()) return {};
  return QJsonDocument(QJsonObject{
      {"Id", QJsonObject{{"type", "string"}, {"value", id}}}})
      .toJson(QJsonDocument::Compact);
}
} // namespace lm

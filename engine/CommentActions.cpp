#include "CommentActions.h"
#include <QJsonDocument>
#include <QJsonObject>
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
} // namespace lm

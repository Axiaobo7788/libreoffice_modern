#include "HyperlinkActions.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>

namespace lm {
QString hyperlinkInputError(const QString &text, const QString &url) {
  if (text.isEmpty())
    return "Hyperlink text is required";
  if (text.toUtf8().size() > MaximumHyperlinkTextBytes)
    return "Hyperlink text exceeds the 64 KiB input budget";
  for (const auto character : text)
    if (character.category() == QChar::Other_Control ||
        character.category() == QChar::Other_Surrogate)
      return "Hyperlink text cannot contain control characters";

  if (url.toUtf8().size() > MaximumHyperlinkUrlBytes)
    return "Hyperlink URL exceeds the 8 KiB input budget";
  const QUrl parsed(url, QUrl::StrictMode);
  const auto scheme = parsed.scheme().toLower();
  if (!parsed.isValid() || (scheme != "http" && scheme != "https") ||
      parsed.host().isEmpty())
    return "Enter a complete http:// or https:// web address";
  for (const auto character : url)
    if (character.category() == QChar::Other_Control ||
        character.category() == QChar::Other_Surrogate)
      return "Hyperlink URL cannot contain control characters";
  return {};
}

QByteArray hyperlinkArguments(const QString &text, const QString &url) {
  return QJsonDocument(QJsonObject{
      {"Hyperlink.Text", QJsonObject{{"type", "string"}, {"value", text}}},
      {"Hyperlink.URL", QJsonObject{{"type", "string"}, {"value", url}}}})
      .toJson(QJsonDocument::Compact);
}
} // namespace lm

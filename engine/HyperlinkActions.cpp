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

QUrl externalHyperlinkTarget(const QByteArray &payload, QString *error) {
  const auto fail = [&](const QString &message) {
    if (error)
      *error = message;
    return QUrl();
  };
  if (payload.isEmpty())
    return fail("LibreOffice returned an empty hyperlink target");
  if (payload.size() > MaximumHyperlinkUrlBytes)
    return fail("LibreOffice hyperlink target exceeds the 8 KiB budget");
  const auto text = QString::fromUtf8(payload);
  if (text.toUtf8() != payload)
    return fail("LibreOffice returned a malformed UTF-8 hyperlink target");
  for (const auto character : text) {
    if (character.category() == QChar::Other_Control ||
        character.category() == QChar::Other_Surrogate)
      return fail("LibreOffice hyperlink target contains control characters");
  }
  const QUrl parsed(text, QUrl::StrictMode);
  const auto scheme = parsed.scheme().toLower();
  if (!parsed.isValid() || (scheme != "http" && scheme != "https") ||
      parsed.host().isEmpty() || !parsed.userInfo().isEmpty())
    return fail("Only complete http:// or https:// hyperlink targets are available");
  if (error)
    error->clear();
  return QUrl::fromEncoded(parsed.toEncoded(QUrl::FullyEncoded),
                           QUrl::StrictMode);
}
} // namespace lm

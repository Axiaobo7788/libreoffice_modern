#pragma once
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QStringList>
namespace lm {
// 25.8 getCommandValues(CharFontName), with SAL_LOK_OPTIONS=compact_fonts.
// Suggestions are document/native capability, never current selection state.
inline constexpr int MaximumFontCatalogueBytes = 1024 * 1024;
inline QStringList parseFontFamilies(const QByteArray &json, QString *error) {
  *error = "Native font catalogue unavailable or malformed";
  if (json.isEmpty() || json.size() > MaximumFontCatalogueBytes)
    return {};
  QJsonParseError parseError;
  const auto doc = QJsonDocument::fromJson(json, &parseError);
  const auto object = doc.object();
  if (parseError.error != QJsonParseError::NoError ||
      object.value("commandName") != ".uno:CharFontName" ||
      !object.value("FontNames").isArray())
    return {};
  const auto names = object.value("FontNames").toArray();
  if (names.isEmpty() || names.size() > 8192)
    return {};
  QStringList result;
  QSet<QString> seen;
  for (const auto &item : names) {
    if (!item.isString()) return {};
    const auto name = item.toString();
    if (name.isEmpty() || name.size() > 256 || name != name.trimmed()) return {};
    for (const auto ch : name)
      if (ch.category() == QChar::Other_Control) return {};
    if (!seen.contains(name)) {
      seen.insert(name);
      result.append(name);
    }
  }
  error->clear();
  return result;
}
} // namespace lm

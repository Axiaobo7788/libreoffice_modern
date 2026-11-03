#pragma once
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QStringList>
namespace lm {
// 25.8 getCommandValues(CharFontName), with SAL_LOK_OPTIONS=compact_fonts.
// Suggestions are document/native capability, never current selection state.
inline constexpr int MaximumFormattingCatalogueBytes = 1024 * 1024;
inline QStringList parseCatalogueNames(const QJsonArray &names, QString *error) {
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
inline QStringList parseFontFamilies(const QByteArray &json, QString *error) {
  *error = "Native font catalogue unavailable or malformed";
  if (json.isEmpty() || json.size() > MaximumFormattingCatalogueBytes) return {};
  QJsonParseError parseError;
  const auto object = QJsonDocument::fromJson(json, &parseError).object();
  if (parseError.error != QJsonParseError::NoError ||
      object.value("commandName") != ".uno:CharFontName" ||
      !object.value("FontNames").isArray()) return {};
  return parseCatalogueNames(object.value("FontNames").toArray(), error);
}
inline QStringList parseStyleFamily(const QByteArray &json,
                                    const QString &family,
                                    const QString &description,
                                    QString *error) {
  *error = QStringLiteral("Native %1 style catalogue unavailable or malformed")
               .arg(description);
  if (json.isEmpty() || json.size() > MaximumFormattingCatalogueBytes) return {};
  QJsonParseError parseError;
  const auto object = QJsonDocument::fromJson(json, &parseError).object();
  const auto values = object.value("commandValues").toObject();
  if (parseError.error != QJsonParseError::NoError ||
      object.value("commandName") != ".uno:StyleApply" ||
      !values.value(family).isArray()) return {};
  // Commands (e.g. Clear Formatting) and other style families are distinct.
  return parseCatalogueNames(values.value(family).toArray(), error);
}
inline QStringList parseParagraphStyles(const QByteArray &json, QString *error) {
  return parseStyleFamily(json, QStringLiteral("ParagraphStyles"),
                          QStringLiteral("paragraph"), error);
}
inline QStringList parseCharacterStyles(const QByteArray &json, QString *error) {
  return parseStyleFamily(json, QStringLiteral("CharacterStyles"),
                          QStringLiteral("character"), error);
}
} // namespace lm

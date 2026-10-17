#include "SectionActions.h"
#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>

namespace lm {
namespace {
QString sectionText(const char *source) {
  return QCoreApplication::translate("SectionActions", source);
}
} // namespace

QString sectionNameError(const QString &name) {
  if (name.isEmpty() || name != name.trimmed())
    return QCoreApplication::translate(
        "SectionActions",
        "Enter a section name without leading or trailing whitespace");
  if (name.toUtf8().size() > MaximumSectionNameBytes)
    return QCoreApplication::translate(
        "SectionActions", "Section name exceeds the 1024-byte input budget");
  for (const auto character : name) {
    const auto category = character.category();
    if (character.unicode() < 0x20 || character == QChar(0x7f) ||
        category == QChar::Other_Surrogate)
      return QCoreApplication::translate(
          "SectionActions", "Section names cannot contain control characters");
  }
  return {};
}

QString localizedSectionError(const QString &error) {
  if (error.isEmpty())
    return {};
  static constexpr const char *known[] = {
      QT_TRANSLATE_NOOP(
          "SectionActions",
          "Enter a section name without leading or trailing whitespace"),
      QT_TRANSLATE_NOOP(
          "SectionActions", "Section name exceeds the 1024-byte input budget"),
      QT_TRANSLATE_NOOP(
          "SectionActions", "Section names cannot contain control characters"),
      QT_TRANSLATE_NOOP(
          "SectionActions",
          "Section insertion is unavailable in the current native context"),
      QT_TRANSLATE_NOOP(
          "SectionActions",
          "Insertion requires an available text cursor without an object selection"),
      QT_TRANSLATE_NOOP(
          "SectionActions", "Insertion requires a verified writable document"),
      QT_TRANSLATE_NOOP(
          "SectionActions",
          "The text cursor changed before insertion; choose the action again"),
      QT_TRANSLATE_NOOP(
          "SectionActions",
          "LibreOffice did not confirm one inserted section; unsaved state remains protected"),
      QT_TRANSLATE_NOOP(
          "SectionActions", "Section insertion rejected before mutation"),
  };
  for (const auto *source : known)
    if (error == QLatin1StringView(source))
      return sectionText(source);
  return error;
}

QByteArray sectionArguments(const QString &name) {
  return QJsonDocument(QJsonObject{
      {"RegionName", QJsonObject{{"type", "string"}, {"value", name}}}})
      .toJson(QJsonDocument::Compact);
}
} // namespace lm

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
      QT_TRANSLATE_NOOP(
          "SectionActions", "Section rename rejected before mutation"),
      QT_TRANSLATE_NOOP(
          "SectionActions",
          "Section rename rejected before mutation: stale document"),
      QT_TRANSLATE_NOOP(
          "SectionActions",
          "The document changed before the section was renamed"),
      QT_TRANSLATE_NOOP(
          "SectionActions",
          "Section rename is unavailable in the current native context"),
      QT_TRANSLATE_NOOP(
          "SectionActions",
          "This bounded workflow can rename only a document with one ordinary section"),
      QT_TRANSLATE_NOOP("SectionActions", "Enter a different section name"),
      QT_TRANSLATE_NOOP(
          "SectionActions",
          "LibreOffice returned an unsupported section-management dialog contract"),
      QT_TRANSLATE_NOOP(
          "SectionActions",
          "LibreOffice rejected section rename without changing the document"),
      QT_TRANSLATE_NOOP("SectionActions",
                        "LibreOffice rejected section rename"),
      QT_TRANSLATE_NOOP(
          "SectionActions",
          "LibreOffice did not confirm section rename; unsaved state remains protected"),
      QT_TRANSLATE_NOOP(
          "SectionActions",
          "Section document context disappeared; unsaved state remains protected"),
      QT_TRANSLATE_NOOP(
          "SectionActions",
          "Section rename timed out; unsaved state remains protected"),
      QT_TRANSLATE_NOOP(
          "SectionActions", "Section removal rejected before mutation"),
      QT_TRANSLATE_NOOP(
          "SectionActions",
          "Section removal rejected before mutation: stale document"),
      QT_TRANSLATE_NOOP(
          "SectionActions",
          "The document changed before the section was removed"),
      QT_TRANSLATE_NOOP(
          "SectionActions",
          "Section removal is unavailable in the current native context"),
      QT_TRANSLATE_NOOP(
          "SectionActions",
          "LibreOffice returned an unsupported section-removal dialog contract"),
      QT_TRANSLATE_NOOP(
          "SectionActions",
          "This bounded workflow can remove only a document with one ordinary section"),
      QT_TRANSLATE_NOOP(
          "SectionActions",
          "LibreOffice rejected section removal without changing the document"),
      QT_TRANSLATE_NOOP(
          "SectionActions", "LibreOffice rejected section removal"),
      QT_TRANSLATE_NOOP(
          "SectionActions",
          "LibreOffice did not confirm section removal; unsaved state remains protected"),
      QT_TRANSLATE_NOOP(
          "SectionActions",
          "Section document context disappeared during removal; unsaved state remains protected"),
      QT_TRANSLATE_NOOP(
          "SectionActions",
          "Section removal timed out; unsaved state remains protected"),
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

bool sectionRemovalResultPayloadValid(const QVariantMap &payload) {
  return payload.value("intent").metaType() ==
          QMetaType::fromType<quint64>() &&
      payload.value("previousName").metaType() ==
          QMetaType::fromType<QString>() &&
      payload.value("removed").metaType() == QMetaType::fromType<bool>() &&
      payload.value("mutationStarted").metaType() ==
          QMetaType::fromType<bool>() &&
      payload.value("error").metaType() == QMetaType::fromType<QString>();
}
} // namespace lm

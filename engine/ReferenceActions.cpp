#include "ReferenceActions.h"
#include "BookmarkActions.h"
#include <QJsonDocument>
#include <QJsonObject>

namespace lm {
QString referenceTargetError(const QString &target) {
  if (const auto error = bookmarkNameError(target); !error.isEmpty())
    return target.isEmpty() ? QStringLiteral("Enter an existing bookmark name")
                            : error;
  return {};
}

QByteArray pageReferenceArguments(const QString &target) {
  return QJsonDocument(QJsonObject{
      {"Type", QJsonObject{{"type", "unsigned short"},
                            {"value", BookmarkReferenceFieldType}}},
      {"SubType", QJsonObject{{"type", "unsigned short"},
                               {"value", BookmarkReferenceSubtype}}},
      {"Name", QJsonObject{{"type", "string"}, {"value", target}}},
      {"Content", QJsonObject{{"type", "string"}, {"value", ""}}},
      // SfxUInt32Item is parsed by the pinned Core as uint32. The commonly
      // guessed "unsigned long" is ignored and silently selects a default.
      {"Format", QJsonObject{{"type", "uint32"},
                              {"value", PageReferenceFormat}}}})
      .toJson(QJsonDocument::Compact);
}
} // namespace lm

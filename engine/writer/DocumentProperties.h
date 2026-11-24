#pragma once

#include <QMetaType>
#include <QString>
#include <QVariantMap>

#include <array>

namespace lm {

inline constexpr std::array documentPropertyFields{"title", "subject", "keywords", "comments"};

inline int documentPropertyLimit(const QString &key) {
  return key == QStringLiteral("comments") ? 65536 : 8192;
}

inline bool validDocumentProperties(const QVariantMap &values) {
  if (values.size() != int(documentPropertyFields.size()))
    return false;
  for (const auto *name : documentPropertyFields) {
    const auto key = QString::fromLatin1(name);
    const auto value = values.value(key);
    if (value.metaType() != QMetaType::fromType<QString>())
      return false;
    const auto text = value.toString();
    if (text.size() > documentPropertyLimit(key) || text.contains(QChar::Null))
      return false;
  }
  return true;
}

inline bool validDocumentPropertiesUpdate(const QVariantMap &before,
                                          const QVariantMap &after) {
  if (before == after || !validDocumentProperties(before) || !validDocumentProperties(after))
    return false;
  for (const auto &key : {QStringLiteral("title"), QStringLiteral("subject")}) {
    if (after.value(key) != before.value(key)) {
      const auto text = after.value(key).toString();
      if (text.contains(u'\r') || text.contains(u'\n'))
        return false;
    }
  }
  return true;
}

} // namespace lm

#pragma once
#include <QByteArray>
#include <QString>
#include <QStringList>

namespace lm {
inline constexpr qsizetype MaximumBookmarkNameBytes = 1024;
inline constexpr qsizetype MaximumBookmarkCatalogueBytes = 1024 * 1024;

QString bookmarkNameError(const QString &name);
QByteArray bookmarkArguments(const QString &name);
QByteArray bookmarkCatalogueCommand(const QString &name = {});

struct BookmarkCatalogue {
  QStringList names;
  QString error;
};
BookmarkCatalogue parseBookmarkCatalogue(const QByteArray &payload);
} // namespace lm

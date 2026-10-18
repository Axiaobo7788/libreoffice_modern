#pragma once
#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace lm {
inline constexpr qsizetype MaximumBookmarkNameBytes = 1024;
inline constexpr qsizetype MaximumBookmarkCatalogueBytes = 1024 * 1024;

QString bookmarkNameError(const QString &name);
QString bookmarkIdentityError(const QString &name);
QByteArray bookmarkArguments(const QString &name);
QByteArray deleteBookmarkArguments(const QString &name);
QByteArray goToBookmarkArguments(const QString &name);
QByteArray bookmarkCatalogueCommand(const QString &name = {});
QByteArray currentBookmarkCommand(const QString &name = {});

struct BookmarkCatalogue {
  QStringList names;
  QString error;
};
BookmarkCatalogue parseBookmarkCatalogue(const QByteArray &payload);
bool bookmarkDeletionResultPayloadValid(const QVariantMap &payload);

struct BookmarkDeletionOutcome {
  bool deleted = false;
  bool unchanged = false;
};
BookmarkDeletionOutcome classifyBookmarkDeletion(
    const QStringList &before, const QStringList &after, const QString &name,
    int undoBefore, int redoBefore, int undoAfter, int redoAfter,
    bool receiptObserved);

struct CurrentBookmark {
  QString name;
  QString error;
};
CurrentBookmark parseCurrentBookmark(const QByteArray &payload);
} // namespace lm

#pragma once
#include <QByteArray>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QVariantList>

namespace lm {
inline constexpr qsizetype MaximumCommentCatalogueBytes = 4 * 1024 * 1024;
inline constexpr qsizetype MaximumComments = 4096;

struct CommentCatalogue {
  QVariantList comments;
  QString error;
};

CommentCatalogue parseCommentCatalogue(const QByteArray &json,
                                       const QSize &documentSize = {});
bool validCommentAnchorGeometry(const QRectF &anchor,
                                const QSize &documentSize);
bool sameCommentCatalogueContent(const QVariantList &first,
                                 const QVariantList &second);
bool validateCommentCatalogue(const QVariantList &comments,
                              const QSize &documentSize, QString *error);
QRectF commentNavigationTarget(const QVariantMap &comment);
} // namespace lm

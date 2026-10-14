#pragma once
#include <QByteArray>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QVariantList>

namespace lm {
inline constexpr qsizetype MaximumRedlineCatalogueBytes = 4 * 1024 * 1024;
inline constexpr qsizetype MaximumRedlines = 4096;

struct RedlineCatalogue {
  QVariantList redlines;
  QString error;
};

RedlineCatalogue parseRedlineCatalogue(const QByteArray &json,
                                       const QSize &documentSize = {});
bool validateRedlineCatalogue(const QVariantList &redlines,
                              const QSize &documentSize, QString *error);
QRectF redlineNavigationTarget(const QVariantMap &redline);
} // namespace lm

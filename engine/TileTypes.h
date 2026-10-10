#pragma once
#include <QImage>
#include <QList>
#include <QMetaType>
#include <QRect>
#include <QSize>
namespace lm {
inline constexpr qint64 TileBatchBytes = 4 * 1024 * 1024;
inline constexpr qint64 VisibleTileBytes = 256 * 1024 * 1024;
inline constexpr int MaximumVisibleTiles = 1024;
inline constexpr int MaximumBatchTiles = 64;
inline qint64 tileBytes(QSize pixels) {
  if (pixels.width() < 1 || pixels.height() < 1 || pixels.width() > 1024 ||
      pixels.height() > 1024)
    return -1;
  return qint64(pixels.width()) * pixels.height() * 4;
}
struct TileRequest {
  QString key;
  QRect twips;
  QSize pixels;
};
struct TileImage {
  QString key;
  QImage image;
};
using TileBatch = QList<TileImage>;
} // namespace lm
Q_DECLARE_METATYPE(lm::TileBatch)

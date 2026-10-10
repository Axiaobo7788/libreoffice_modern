#pragma once
#include <QImage>
#include <QList>
#include <QMetaType>
#include <QRect>
#include <QSize>
namespace lm {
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

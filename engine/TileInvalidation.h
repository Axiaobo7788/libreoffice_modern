#pragma once
#include <QByteArray>
#include <QRect>
#include <limits>
#include <optional>
namespace lm {
// Pinned LOK twip rectangle, optionally followed by part. This frontend owns
// one Writer view; unknown part/mode formats must invalidate everything.
inline std::optional<QRect> tileDirtyRegion(const QByteArray &payload) {
  const auto fields = payload.split(',');
  if (fields.size() != 4 && fields.size() != 5 && fields.size() != 6)
    return {};
  qint64 n[6]{};
  for (int i = 0; i < fields.size(); ++i) {
    bool ok = false;
    n[i] = fields[i].trimmed().toLongLong(&ok);
    if (!ok || n[i] < std::numeric_limits<int>::min() ||
        n[i] > std::numeric_limits<int>::max())
      return {};
  }
  if (fields.size() >= 5 && n[4] != -1 && n[4] != 0)
    return {};
  if (fields.size() == 6 && n[5] != 0)
    return {}; // Writer has no alternative part rendering mode.
  if (n[2] <= 0 || n[3] <= 0 || n[0] + n[2] > std::numeric_limits<int>::max() ||
      n[1] + n[3] > std::numeric_limits<int>::max())
    return {};
  return QRect(int(n[0]), int(n[1]), int(n[2]), int(n[3]));
}
} // namespace lm

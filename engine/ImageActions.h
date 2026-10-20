#pragma once
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <climits>
namespace lm {
// Writer25.8 direct SfxVoidItem slots; no parameters or native dialog.
inline bool isImageWrapCommand(const QString &uno) {
  return uno == ".uno:WrapOff" || uno == ".uno:WrapOn" ||
         uno == ".uno:WrapIdeal" || uno == ".uno:WrapLeft" ||
         uno == ".uno:WrapRight" || uno == ".uno:WrapThrough";
}
// Writer 25.8.3.2 anchor popup slots verified as argument-free mutations.
// Current checked state is not exposed by pinned LOK, so callers must present
// these as actions rather than a radio group.
inline bool isImageAnchorCommand(const QString &uno) {
  return uno == ".uno:SetAnchorToPara" || uno == ".uno:SetAnchorAtChar" ||
         uno == ".uno:SetAnchorToChar";
}
// GRAPHIC_SELECTION identifies a selected Writer image. IDs are opaque and
// document-local; clipboard selection type and SVG exports are not substitutes.
inline QString writerGraphicId(const QByteArray &payload) {
  if (payload.size() > 65536) return {};
  const int start = payload.indexOf('{');
  if (start < 0) return {};
  const auto coordinates = payload.left(start).split(',');
  if (coordinates.size() != 6 || !coordinates.last().trimmed().isEmpty()) return {};
  for (int i = 0; i < 5; ++i) {
    bool ok = false; const auto n = coordinates[i].trimmed().toLongLong(&ok);
    if (!ok || n < INT_MIN || n > INT_MAX || ((i == 2 || i == 3) && n <= 0)) return {};
  }
  const auto object = QJsonDocument::fromJson(payload.mid(start)).object();
  const auto id = object.value("id").toString();
  if (object.value("isWriterGraphic") != QJsonValue(true) || id.isEmpty() || id.size() > 64)
    return {};
  for (const auto c : id) if (c < u'0' || c > u'9') return {};
  return id;
}
}

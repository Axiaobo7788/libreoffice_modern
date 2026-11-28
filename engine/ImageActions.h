#pragma once
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPoint>
#include <QRect>
#include <QString>
#include <QtTranslation>
#include <array>
#include <climits>
namespace lm {
inline constexpr qsizetype embeddedImageFileLimit = 16 * 1024 * 1024;
inline constexpr qsizetype imageClipboardPngLimit = 2 * 1024 * 1024;

inline QByteArray embeddedImageFormat(const QString &suffix) {
  const auto lower = suffix.toLower();
  if (lower == QStringLiteral("png"))
    return QByteArrayLiteral("png");
  if (lower == QStringLiteral("jpg") || lower == QStringLiteral("jpeg"))
    return QByteArrayLiteral("jpeg");
  return {};
}

inline constexpr auto invalidEmbeddedImage = QT_TRANSLATE_NOOP(
    "ImageInsertion",
    "Choose a valid PNG or JPEG within the 16 MiB file and 64 MiB decoded image limits");
inline constexpr auto embeddedImageSnapshotFailed = QT_TRANSLATE_NOOP(
    "ImageInsertion", "Could not prepare a private copy of the image");
inline constexpr auto embeddedImagePending = QT_TRANSLATE_NOOP(
    "ImageInsertion", "Wait for the previous image operation to finish");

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
// Writer 25.8.3.2 selected-image stacking-order SfxVoidItem slots.
// Excludes SetObjectToForeground / SetObjectToBackground (wrap-layer toggles).
inline bool isImageArrangeCommand(const QString &uno) {
  return uno == ".uno:BringToFront" || uno == ".uno:ObjectForwardOne" ||
         uno == ".uno:ObjectBackOne" || uno == ".uno:SendToBack";
}
// Writer 25.8.3.2 selected-image Align Objects SfxVoidItem slots.
// Horizontal slots apply to floating anchors only (disabled on As Character);
// vertical slots apply to both floating and As Character anchors.
inline bool isImageHorizontalAlignCommand(const QString &uno) {
  return uno == ".uno:ObjectAlignLeft" || uno == ".uno:AlignCenter" ||
         uno == ".uno:ObjectAlignRight";
}
inline bool isImageVerticalAlignCommand(const QString &uno) {
  return uno == ".uno:AlignUp" || uno == ".uno:AlignMiddle" ||
         uno == ".uno:AlignDown";
}
inline bool isImageAlignCommand(const QString &uno) {
  return isImageHorizontalAlignCommand(uno) || isImageVerticalAlignCommand(uno);
}
// GRAPHIC_SELECTION identifies a selected Writer image. IDs are opaque and
// document-local; clipboard selection type and SVG exports are not substitutes.
// The eight native points are also the only verified hit targets for
// LibreOfficeKit::setGraphicSelection.  Do not synthesize them from a bounding
// box: rotated and future object selections may not use axis-aligned handles.
struct WriterGraphicSelection {
  QString id;
  QRect bounds;
  int rotation = 0;
  std::array<QPoint, 8> handles{};
  bool asChar = false;
  bool valid = false;
};

inline WriterGraphicSelection writerGraphicSelection(
    const QByteArray &payload) {
  WriterGraphicSelection selection;
  if (payload.size() > 65536) return {};
  const int start = payload.indexOf('{');
  if (start < 0) return {};
  const auto coordinates = payload.left(start).split(',');
  if (coordinates.size() != 6 || !coordinates.last().trimmed().isEmpty()) return {};
  std::array<int, 5> parsed{};
  for (int i = 0; i < 5; ++i) {
    bool ok = false; const auto n = coordinates[i].trimmed().toLongLong(&ok);
    if (!ok || n < INT_MIN || n > INT_MAX || ((i == 2 || i == 3) && n <= 0)) return {};
    parsed[i] = int(n);
  }
  const auto object = QJsonDocument::fromJson(payload.mid(start)).object();
  const auto id = object.value("id").toString();
  if (object.value("isWriterGraphic") != QJsonValue(true) || id.isEmpty() || id.size() > 64)
    return {};
  for (const auto c : id) if (c < u'0' || c > u'9') return {};
  const auto kinds = object.value("handles").toObject()
                             .value("kinds").toObject();
  const auto rectangle = kinds.value("rectangle").toObject();
  for (int kind = 1; kind <= 8; ++kind) {
    const auto entries = rectangle.value(QString::number(kind)).toArray();
    if (entries.size() != 1 || !entries.first().isObject()) return {};
    const auto entry = entries.first().toObject();
    if (entry.value("kind").toString() != QString::number(kind)) return {};
    const auto point = entry.value("point").toObject();
    bool xOk = false, yOk = false;
    const auto x = point.value("x").toVariant().toLongLong(&xOk);
    const auto y = point.value("y").toVariant().toLongLong(&yOk);
    if (!xOk || !yOk || x < INT_MIN || x > INT_MAX || y < INT_MIN ||
        y > INT_MAX)
      return {};
    selection.handles[size_t(kind - 1)] = QPoint(int(x), int(y));
  }
  const auto anchor = kinds.value("anchor");
  selection.id = id;
  selection.bounds = QRect(parsed[0], parsed[1], parsed[2], parsed[3]);
  selection.rotation = parsed[4];
  selection.asChar = anchor.isString() && anchor.toString().isEmpty();
  selection.valid = true;
  return selection;
}

inline QString writerGraphicId(const QByteArray &payload) {
  return writerGraphicSelection(payload).id;
}
}

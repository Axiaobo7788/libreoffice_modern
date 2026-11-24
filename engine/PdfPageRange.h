#pragma once

#include <QRegularExpression>
#include <QStringList>
#include <QStringView>

#include <optional>

namespace lm {

struct PdfPageSelection {
  QString range;
  int observedPageCount;
};

struct PdfExportOptions {
  std::optional<PdfPageSelection> pages;
  std::optional<bool> losslessImages;
  std::optional<int> jpegQuality;
  // Unset preserves the filter default, zero explicitly disables downsampling.
  std::optional<int> imageResolutionDpi;

  bool validImageCompression() const {
    return !jpegQuality || (losslessImages == false && *jpegQuality >= 1 &&
                            *jpegQuality <= 100);
  }

  bool validImageResolution() const {
    return !imageResolutionDpi || *imageResolutionDpi == 0 ||
           (*imageResolutionDpi >= 75 && *imageResolutionDpi <= 1200);
  }
};

inline QString canonicalPdfPageRange(QStringView input, int pageCount) {
  if (input.isEmpty() || input.size() > 256 || pageCount < 1 || pageCount > 65535)
    return {};

  // Core silently clips out-of-bounds endpoints and accepts partial input.
  // Validate each complete segment, retaining the requested order and repeats.
  static const QRegularExpression segment(QStringLiteral(
      R"(\A[ \t]*([0-9]{1,5})[ \t]*(?:-[ \t]*([0-9]{1,5})[ \t]*)?\z)"));
  QStringList result;
  for (const auto item : input.split(u',')) {
    const auto match = segment.matchView(item);
    if (!match.hasMatch())
      return {};

    const int first = match.capturedView(1).toInt();
    const bool hasEnd = match.hasCaptured(2);
    const int last = hasEnd ? match.capturedView(2).toInt() : first;
    if (first < 1 || first > pageCount || last < 1 || last > pageCount)
      return {};

    result.append(QString::number(first));
    if (hasEnd)
      result.last().append(u'-').append(QString::number(last));
  }
  return result.join(u',');
}

} // namespace lm

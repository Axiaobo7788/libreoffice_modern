#pragma once

#include <QString>

namespace lm {

inline bool isListStructureCommand(const QString &uno) {
  return uno == QStringLiteral(".uno:IncrementLevel") ||
      uno == QStringLiteral(".uno:DecrementLevel") ||
      uno == QStringLiteral(".uno:IncrementSubLevels") ||
      uno == QStringLiteral(".uno:DecrementSubLevels") ||
      uno == QStringLiteral(".uno:InsertNeutralParagraph");
}

inline bool isListPromoteStructureCommand(const QString &uno) {
  return uno == QStringLiteral(".uno:IncrementLevel") ||
      uno == QStringLiteral(".uno:IncrementSubLevels");
}

inline bool isListDemoteStructureCommand(const QString &uno) {
  return uno == QStringLiteral(".uno:DecrementLevel") ||
      uno == QStringLiteral(".uno:DecrementSubLevels");
}

} // namespace lm

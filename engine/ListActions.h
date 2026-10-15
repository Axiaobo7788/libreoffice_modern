#pragma once
#include <QString>

namespace lm {
inline bool isListActionCommand(const QString &uno) {
  return uno == ".uno:RemoveBullets" || uno == ".uno:NumberingStart" ||
         uno == ".uno:ContinueNumbering";
}
} // namespace lm

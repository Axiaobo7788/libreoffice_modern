#pragma once
#include <QString>
namespace lm {
// Writer25.8 SDI defines these direct operations without arguments. This is the
// bounded native allowlist, not another UI command registry.
inline bool isTableStructureCommand(const QString &uno) {
  return uno == ".uno:InsertRowsBefore" || uno == ".uno:InsertRowsAfter" ||
         uno == ".uno:InsertColumnsBefore" || uno == ".uno:InsertColumnsAfter" ||
         uno == ".uno:DeleteRows" || uno == ".uno:DeleteColumns" ||
         uno == ".uno:DeleteTable";
}
}

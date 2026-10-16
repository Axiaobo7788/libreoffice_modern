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
// Writer 25.8 _tabsh.sdi defines these direct selection operations without
// arguments. Availability comes from the guarded cell context, because all
// four slots use NoState and expose no reliable command-values getter.
inline bool isTableSelectionCommand(const QString &uno) {
  return uno == ".uno:EntireCell" || uno == ".uno:EntireRow" ||
         uno == ".uno:EntireColumn" || uno == ".uno:SelectTable";
}
inline bool isSplitTableCellCommand(const QString &uno) {
  return uno == ".uno:SplitCell";
}
inline bool isTableMutationStateCommand(const QString &uno) {
  return isTableStructureCommand(uno) || isSplitTableCellCommand(uno);
}
}

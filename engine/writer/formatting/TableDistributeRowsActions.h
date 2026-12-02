#pragma once

#include <QString>

namespace lm {

// Writer 25.8.3.2 swriter.sdi defines .uno:DistributeRows (FN_TABLE_BALANCE_ROWS)
// as an argument-free SfxVoidItem (FastCall=TRUE, ReadOnlyDoc=FALSE).
inline bool isTableDistributeRowsCommand(const QString &uno) {
  return uno == QStringLiteral(".uno:DistributeRows");
}

// PARKED: Writer 25.8.3.2 SwDoc::SetTabCols truncates USHRT_MAX column weights
// before SwUndoAttrTable (1.01-twip cumulative Undo drift) + single-column
// spurious Undo. Keep blocked from raw dispatch.
inline bool isTableDistributeColumnsCommand(const QString &uno) {
  return uno == QStringLiteral(".uno:DistributeColumns");
}

// PARKED: Writer 25.8.3.2 MergeTable has sync VCL modal MergeTableDialog hang
// on 3+ adjacent tables, missing bCallDone (success=false), SwUndoMergeTable
// header-row injection/border loss, and zero LOK CanMergeTable state.
inline bool isTableMergeCommand(const QString &uno) {
  return uno == QStringLiteral(".uno:MergeTable");
}

} // namespace lm

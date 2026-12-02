#include "TableDistributeRowsWorkerState.h"

#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QTimer>

#include <limits>

namespace lm {
namespace {
bool validSingleLevelCell(const QList<QSize> &tableStack, int row, int column) {
  if (tableStack.size() != 1)
    return false;
  const int rows = tableStack.constFirst().height();
  const int columns = tableStack.constFirst().width();
  return rows >= 1 && columns >= 1 && row >= 0 && row < rows && column >= 0 &&
      column < columns;
}
} // namespace

TableDistributeRowsWorkerState::TableDistributeRowsWorkerState(QObject *parent)
    : QObject(parent), deadline(new QTimer(this)) {
  deadline->setSingleShot(true);
}

void TableDistributeRowsWorkerState::observeTableContextUpdate(
    const QList<QSize> &tableStack, int row, int column, bool sameTable,
    int selectionType) {
  if (!validSingleLevelCell(tableStack, row, column)) {
    clearSelectionTracking();
    return;
  }
  const int rows = tableStack.constFirst().height();
  const int columns = tableStack.constFirst().width();
  if (selectionType == LOK_SELTYPE_NONE) {
    selectionSource = SelectionSource::None;
    anchorValid = true;
    anchorRow = row;
    currentRow = row;
    currentColumn = column;
    tableRows = rows;
    tableColumns = columns;
    return;
  }
  if (selectionType != LOK_SELTYPE_TEXT) {
    clearSelectionTracking();
    return;
  }
  if (!sameTable) {
    // Selection crossed a table boundary (e.g. dragged from outside into a cell).
    selectionSource = SelectionSource::None;
    anchorValid = false;
    anchorRow = -1;
    currentRow = row;
    currentColumn = column;
    tableRows = rows;
    tableColumns = columns;
    return;
  }
  if (rows < 2) {
    selectionSource = SelectionSource::None;
    anchorValid = false;
    anchorRow = -1;
    currentRow = row;
    currentColumn = column;
    tableRows = rows;
    tableColumns = columns;
    return;
  }
  if (selectionSource == SelectionSource::TypedTableSelection &&
      row == currentRow && column == currentColumn && rows == tableRows &&
      columns == tableColumns) {
    // Writer 25.8.3.2 re-emits A11Y_FOCUSED_CELL_CHANGED for the same cell
    // during/after .uno:DistributeRows while keeping the typed selection active.
    return;
  }
  if (anchorValid && rows == tableRows && columns == tableColumns &&
      anchorRow >= 0 && anchorRow < rows && anchorRow != row) {
    selectionSource = SelectionSource::MultiRowFocusSpan;
  } else {
    selectionSource = SelectionSource::None;
    if (rows != tableRows || columns != tableColumns) {
      anchorValid = false;
      anchorRow = -1;
    }
  }
  currentRow = row;
  currentColumn = column;
  tableRows = rows;
  tableColumns = columns;
}

void TableDistributeRowsWorkerState::observeTypedTableSelection(
    const QString &command, const QList<QSize> &tableStack, int row, int column,
    bool succeeded) {
  if (!succeeded || !validSingleLevelCell(tableStack, row, column)) {
    clearSelectionTracking();
    return;
  }
  const int rows = tableStack.constFirst().height();
  const int columns = tableStack.constFirst().width();
  if ((command == QStringLiteral(".uno:SelectTable") ||
       command == QStringLiteral(".uno:EntireColumn")) &&
      rows >= 2) {
    selectionSource = SelectionSource::TypedTableSelection;
    anchorValid = (command == QStringLiteral(".uno:SelectTable"));
    anchorRow = anchorValid ? 0 : -1;
  } else {
    selectionSource = SelectionSource::None;
    anchorValid = false;
    anchorRow = -1;
  }
  currentRow = row;
  currentColumn = column;
  tableRows = rows;
  tableColumns = columns;
}

void TableDistributeRowsWorkerState::observeSelectionState(
    int selectionType, const QList<QSize> &tableStack, int row, int column) {
  if (!validSingleLevelCell(tableStack, row, column)) {
    clearSelectionTracking();
    return;
  }
  const int rows = tableStack.constFirst().height();
  const int columns = tableStack.constFirst().width();
  if (selectionType == LOK_SELTYPE_NONE) {
    selectionSource = SelectionSource::None;
    anchorValid = true;
    anchorRow = row;
    currentRow = row;
    currentColumn = column;
    tableRows = rows;
    tableColumns = columns;
    return;
  }
  if (selectionType != LOK_SELTYPE_TEXT) {
    clearSelectionTracking();
    return;
  }
  if (rows < 2) {
    selectionSource = SelectionSource::None;
    anchorValid = false;
    anchorRow = -1;
    currentRow = row;
    currentColumn = column;
    tableRows = rows;
    tableColumns = columns;
    return;
  }
  if (selectionSource == SelectionSource::TypedTableSelection) {
    if (rows != tableRows || columns != tableColumns) {
      selectionSource = SelectionSource::None;
      anchorValid = false;
      anchorRow = -1;
    }
  } else if (anchorValid && rows == tableRows && columns == tableColumns &&
             anchorRow >= 0 && anchorRow < rows && anchorRow != row) {
    selectionSource = SelectionSource::MultiRowFocusSpan;
  } else {
    selectionSource = SelectionSource::None;
    if (rows != tableRows || columns != tableColumns) {
      anchorValid = false;
      anchorRow = -1;
    }
  }
  currentRow = row;
  currentColumn = column;
  tableRows = rows;
  tableColumns = columns;
}

void TableDistributeRowsWorkerState::onPointerPress(
    const QList<QSize> &tableStack, int row, int column) {
  if (!validSingleLevelCell(tableStack, row, column)) {
    clearSelectionTracking();
    return;
  }
  selectionSource = SelectionSource::None;
  anchorValid = true;
  anchorRow = row;
  currentRow = row;
  currentColumn = column;
  tableRows = tableStack.constFirst().height();
  tableColumns = tableStack.constFirst().width();
}

bool TableDistributeRowsWorkerState::multiRowSelectionActive(
    int selectionType, const QList<QSize> &tableStack, int row) const {
  if (selectionType != LOK_SELTYPE_TEXT || tableStack.size() != 1)
    return false;
  const int rows = tableStack.constFirst().height();
  const int columns = tableStack.constFirst().width();
  if (rows < 2 || columns < 1 || row < 0 || row >= rows)
    return false;
  if (selectionSource == SelectionSource::TypedTableSelection)
    return rows == tableRows && columns == tableColumns;
  if (selectionSource == SelectionSource::MultiRowFocusSpan)
    return anchorValid && rows == tableRows && columns == tableColumns &&
        anchorRow >= 0 && anchorRow < rows && anchorRow != row;
  return false;
}

void TableDistributeRowsWorkerState::clearSelectionTracking() {
  selectionSource = SelectionSource::None;
  anchorValid = false;
  anchorRow = -1;
  currentRow = -1;
  currentColumn = -1;
  tableRows = 0;
  tableColumns = 0;
}

void TableDistributeRowsWorkerState::begin(
    quint64 newIntent, quint64 newEpoch, quint64 newGeneration,
    int newUndoBefore, int newRedoBefore, int newCursorBefore,
    int newSelectionBefore, int newRowBefore, int newColumnBefore,
    int newRowsBefore, int newColumnsBefore,
    const QByteArray &newParagraphBefore) {
  deadline->stop();
  intent = newIntent;
  epoch = newEpoch;
  contextGeneration = newGeneration;
  undoBefore = newUndoBefore;
  redoBefore = newRedoBefore;
  cursorBefore = newCursorBefore;
  selectionBefore = newSelectionBefore;
  rowBefore = newRowBefore;
  columnBefore = newColumnBefore;
  rowsBefore = newRowsBefore;
  columnsBefore = newColumnsBefore;
  paragraphBefore = newParagraphBefore;
  receiptObserved = false;
  receiptSuccess = false;
  receiptWasModified = false;
}

void TableDistributeRowsWorkerState::clearTransaction() {
  deadline->stop();
  intent = 0;
  epoch = 0;
  contextGeneration = 0;
  undoBefore = -1;
  redoBefore = -1;
  cursorBefore = -1;
  selectionBefore = -1;
  rowBefore = -1;
  columnBefore = -1;
  rowsBefore = 0;
  columnsBefore = 0;
  paragraphBefore.clear();
  receiptObserved = false;
  receiptSuccess = false;
  receiptWasModified = false;
}

void TableDistributeRowsWorkerState::resetAll() {
  clearTransaction();
  clearSelectionTracking();
}

TableDistributeRowsDecision TableDistributeRowsWorkerState::resolve(
    bool documentAvailable, int undoAfter, int redoAfter,
    const QByteArray &paragraphAfter, int cursorAfter, int selectionAfter,
    int tableStackSizeAfter, int tableRowAfter, int tableColumnAfter,
    int tableRowsAfter, int tableColumnsAfter, quint64 tableGenerationAfter,
    const QString &failure) {
  TableDistributeRowsDecision decision;
  decision.error = failure;
  const bool deadlineExpired =
      failure.contains(QStringLiteral("timed out"));
  const bool validUndoBefore =
      undoBefore >= 0 && undoBefore < std::numeric_limits<int>::max();
  decision.applied = documentAvailable && failure.isEmpty() &&
      receiptObserved && receiptSuccess && validUndoBefore &&
      undoAfter == undoBefore + 1 && redoBefore >= 0 && redoAfter == 0 &&
      tableStackSizeAfter == 1 && tableGenerationAfter != 0 &&
      tableRowsAfter == rowsBefore && tableColumnsAfter == columnsBefore;
  if (decision.applied) {
    decision.mutationStarted = true;
    decision.error.clear();
  } else if (!documentAvailable) {
    decision.mutationStarted = true;
    if (decision.error.isEmpty()) {
      decision.error = QStringLiteral(
          "Distribute Rows Evenly document context disappeared; unsaved state remains protected");
    }
  } else {
    // Writer 25.8.3.2 .uno:DistributeRows has FastCall=TRUE (emitting
    // success=true on no-ops) and reports pre-command wasModified in
    // LOK_CALLBACK_UNO_COMMAND_RESULT. Never require !receiptWasModified for
    // unchanged, and allow same-cell tableGenerationAfter bumps while
    // requiring exact cell, dimension, history, cursor, selection, and
    // paragraph invariants.
    decision.unchanged = !deadlineExpired && failure.isEmpty() &&
        receiptObserved && validUndoBefore && undoAfter == undoBefore &&
        redoBefore >= 0 && redoAfter == redoBefore &&
        paragraphAfter == paragraphBefore && cursorAfter == cursorBefore &&
        selectionAfter == selectionBefore && tableStackSizeAfter == 1 &&
        tableGenerationAfter != 0 && tableRowAfter == rowBefore &&
        tableColumnAfter == columnBefore && tableRowsAfter == rowsBefore &&
        tableColumnsAfter == columnsBefore;
    if (decision.unchanged) {
      decision.mutationStarted = false;
      decision.error =
          QStringLiteral("LibreOffice left the table row heights unchanged");
    } else {
      decision.mutationStarted = true;
      if (decision.error.isEmpty()) {
        decision.error = QStringLiteral(
            "LibreOffice did not confirm Distribute Rows Evenly; unsaved state remains protected");
      }
    }
  }
  clearTransaction();
  return decision;
}

} // namespace lm

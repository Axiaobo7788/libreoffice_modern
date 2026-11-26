#include "TableSplitWorkerState.h"

#include "engine/TableActions.h"

#include <QTimer>

namespace lm {

TableSplitWorkerState::TableSplitWorkerState(QObject *parent)
    : QObject(parent), deadline(new QTimer(this)) {
  deadline->setSingleShot(true);
}

void TableSplitWorkerState::reset() {
  deadline->stop();
  intent = 0;
  contextGeneration = 0;
  mode = 0;
  undoBefore = -1;
  redoBefore = -1;
  cursorBefore = -1;
  selectionBefore = -1;
  contextNeedsParagraphBefore = false;
  paragraphBefore.clear();
  receiptObserved = false;
  receiptWasModified = false;
}

TableSplitDecision TableSplitWorkerState::resolve(
    bool documentAvailable, int undoAfter, int redoAfter,
    const QByteArray &paragraphAfter, int cursorAfter, int selectionAfter,
    int tableStackSizeAfter, quint64 tableGenerationAfter,
    const QString &failure) {
  TableSplitDecision decision;
  decision.error = failure;
  const bool deadlineExpired = failure == QStringLiteral(
      "Split Table timed out; reopen before retrying. Unsaved state remains protected");
  decision.applied = documentAvailable && failure.isEmpty() &&
      receiptObserved && isValidSplitTableMode(mode) && undoBefore >= 0 &&
      undoAfter == undoBefore + 1 && redoBefore >= 0 && redoAfter == 0 &&
      tableStackSizeAfter == 1 && tableGenerationAfter != 0;
  if (decision.applied) {
    decision.mutationStarted = true;
    decision.error.clear();
  } else if (!documentAvailable) {
    decision.mutationStarted = true;
    if (decision.error.isEmpty()) {
      decision.error = QStringLiteral(
          "Split Table document context disappeared; unsaved state remains protected");
    }
  } else {
    decision.unchanged = !deadlineExpired && failure.isEmpty() &&
        receiptObserved && !receiptWasModified && undoBefore >= 0 &&
        undoAfter == undoBefore && redoBefore >= 0 &&
        redoAfter == redoBefore && paragraphAfter == paragraphBefore &&
        cursorAfter == cursorBefore && selectionAfter == selectionBefore &&
        tableStackSizeAfter == 1 && tableGenerationAfter == contextGeneration;
    if (decision.unchanged) {
      decision.mutationStarted = false;
      decision.error =
          QStringLiteral("LibreOffice left the table unchanged");
    } else {
      decision.mutationStarted = true;
      if (decision.error.isEmpty()) {
        decision.error = QStringLiteral(
            "LibreOffice did not confirm Split Table; unsaved state remains protected");
      }
    }
  }
  reset();
  return decision;
}

} // namespace lm

#include "ReferenceWorkerState.h"

namespace lm {

void ReferenceWorkerState::begin(
    const QString &bookmarkTarget, quint64 generation, quint64 requestIntent,
    int undo, const QByteArray &paragraph, int cursor, int selection) {
  target = bookmarkTarget;
  contextGeneration = generation;
  intent = requestIntent;
  receiptPending = false;
  undoBefore = undo;
  paragraphBefore = paragraph;
  cursorBefore = cursor;
  selectionBefore = selection;
}

bool ReferenceWorkerState::matches(quint64 requestIntent) const {
  return requestIntent && requestIntent == intent;
}

ReferenceInsertionDecision ReferenceWorkerState::resolve(
    int undoAfter, const QByteArray &paragraphAfter, int cursorAfter,
    int selectionAfter) {
  ReferenceInsertionDecision decision;
  decision.inserted = undoBefore >= 0 && undoAfter > undoBefore;
  if (!decision.inserted) {
    decision.unchanged = undoAfter == undoBefore &&
        paragraphAfter == paragraphBefore && cursorAfter == cursorBefore &&
        selectionAfter == selectionBefore;
    decision.error = decision.unchanged
        ? QStringLiteral(
              "LibreOffice rejected cross-reference insertion without changing the document")
        : QStringLiteral(
              "LibreOffice did not confirm cross-reference insertion; unsaved state remains protected");
  }
  reset();
  return decision;
}

void ReferenceWorkerState::reset() {
  receiptPending = false;
  target.clear();
  intent = contextGeneration = 0;
  undoBefore = cursorBefore = selectionBefore = -1;
  paragraphBefore.clear();
}

} // namespace lm

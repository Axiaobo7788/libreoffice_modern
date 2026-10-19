#include "SectionWorkerState.h"

#include "engine/SectionActions.h"

#include <QTimer>

namespace lm {

SectionWorkerState::SectionWorkerState(QObject *parent) : QObject(parent) {
  renameDeadline = new QTimer(this);
  renameDeadline->setSingleShot(true);
  removalDeadline = new QTimer(this);
  removalDeadline->setSingleShot(true);
}

void SectionWorkerState::resetInsertion() {
  receiptPending = receiptSuccess = false;
  pendingName.clear();
  actualName.clear();
  intent = 0;
  undoBefore = redoBefore = cursorBefore = selectionBefore = -1;
  paragraphBefore.clear();
}

void SectionWorkerState::resetRename() {
  renameDeadline->stop();
  renamePreviousName.clear();
  renameRequestedName.clear();
  renameIntent = renameWindowId = 0;
  renameUndoBefore = renameRedoBefore = -1;
  renameCursorBefore = renameSelectionBefore = -1;
  renameParagraphBefore.clear();
  renameResponseSent = renameDialogClosed = renameFinishQueued = false;
}

void SectionWorkerState::resetRemoval() {
  removalDeadline->stop();
  removalPreviousName.clear();
  removalRejection.clear();
  removalIntent = removalWindowId = 0;
  removalUndoBefore = removalRedoBefore = -1;
  removalCursorBefore = removalSelectionBefore = -1;
  removalParagraphBefore.clear();
  removalRemoveSent = removalCancelSent = removalEmptyTreeObserved = false;
  removalOkSent = removalDialogClosed = removalNativeDisabledObserved = false;
  removalFinishQueued = removalPhaseAmbiguous = false;
}

void SectionWorkerState::resetAll() {
  resetInsertion();
  resetRename();
  resetRemoval();
  enabled = false;
  renameEnabled = false;
}

SectionInsertionDecision SectionWorkerState::resolveInsertion(
    int undoAfter, int redoAfter, const QByteArray &paragraphAfter,
    int cursorAfter, int selectionAfter) {
  SectionInsertionDecision decision;
  decision.inserted = receiptSuccess && sectionNameError(actualName).isEmpty() &&
      undoBefore >= 0 && undoAfter == undoBefore + 1 &&
      redoBefore >= 0 && redoAfter == 0;
  if (!decision.inserted)
    decision.error =
        "LibreOffice did not confirm one inserted section; unsaved state remains protected";
  decision.unchanged = !decision.inserted && undoBefore >= 0 &&
      undoAfter == undoBefore && redoBefore >= 0 && redoAfter == redoBefore &&
      paragraphAfter == paragraphBefore && cursorAfter == cursorBefore &&
      selectionAfter == selectionBefore;
  resetInsertion();
  return decision;
}

SectionRenameDecision SectionWorkerState::resolveRename(
    bool documentAvailable, int undoAfter, int redoAfter,
    const QByteArray &paragraphAfter, int cursorAfter, int selectionAfter,
    const QString &failure) {
  SectionRenameDecision decision;
  decision.error = failure;
  decision.renamed = documentAvailable && renameResponseSent &&
      renameDialogClosed && renameUndoBefore >= 0 &&
      undoAfter == renameUndoBefore + 1 && renameRedoBefore >= 0 &&
      redoAfter == 0;
  if (decision.renamed) {
    decision.error.clear();
  } else if (!documentAvailable && decision.error.isEmpty()) {
    decision.error =
        "Section document context disappeared; unsaved state remains protected";
  } else if (documentAvailable) {
    decision.unchanged = !renameResponseSent && renameUndoBefore >= 0 &&
        undoAfter == renameUndoBefore && renameRedoBefore >= 0 &&
        redoAfter == renameRedoBefore && paragraphAfter == renameParagraphBefore &&
        cursorAfter == renameCursorBefore && selectionAfter == renameSelectionBefore;
    if (decision.unchanged && decision.error.isEmpty())
      decision.error = "LibreOffice rejected section rename";
    else if (!decision.unchanged && decision.error.isEmpty())
      decision.error =
          "LibreOffice did not confirm section rename; unsaved state remains protected";
  }
  resetRename();
  return decision;
}

SectionRemovalDecision SectionWorkerState::resolveRemoval(
    bool documentAvailable, int undoAfter, int redoAfter,
    const QByteArray &paragraphAfter, int cursorAfter, int selectionAfter,
    const QString &failure) {
  SectionRemovalDecision decision;
  decision.error = failure;
  const bool deadlineExpired = failure == QStringLiteral(
      "Section removal timed out; unsaved state remains protected");
  decision.removed = documentAvailable && removalRemoveSent &&
      removalEmptyTreeObserved && removalOkSent && removalDialogClosed &&
      removalNativeDisabledObserved && removalUndoBefore >= 0 &&
      undoAfter == removalUndoBefore + 1 && removalRedoBefore >= 0 &&
      redoAfter == 0;
  decision.mutationStarted =
      removalRemoveSent || deadlineExpired || removalPhaseAmbiguous;
  if (decision.removed) {
    decision.error.clear();
  } else if (!documentAvailable) {
    decision.mutationStarted = true;
    if (decision.error.isEmpty())
      decision.error =
          "Section document context disappeared during removal; unsaved state remains protected";
  } else {
    decision.unchanged = !deadlineExpired && !removalPhaseAmbiguous &&
        !removalRemoveSent && (!removalCancelSent || removalDialogClosed) &&
        removalUndoBefore >= 0 && undoAfter == removalUndoBefore &&
        removalRedoBefore >= 0 && redoAfter == removalRedoBefore &&
        paragraphAfter == removalParagraphBefore &&
        cursorAfter == removalCursorBefore &&
        selectionAfter == removalSelectionBefore;
    if (decision.unchanged && decision.error.isEmpty())
      decision.error = "LibreOffice rejected section removal";
    else if (!decision.unchanged) {
      decision.mutationStarted = true;
      if (decision.error.isEmpty())
        decision.error =
            "LibreOffice did not confirm section removal; unsaved state remains protected";
    }
  }
  resetRemoval();
  return decision;
}

} // namespace lm

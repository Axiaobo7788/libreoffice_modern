#include "BookmarkWorkerState.h"

#include "engine/BookmarkActions.h"

#include <QTimer>

namespace lm {

BookmarkWorkerState::BookmarkWorkerState(QObject *parent) : QObject(parent) {
  navigationDeadline = new QTimer(this);
  navigationDeadline->setSingleShot(true);
  deletionDeadline = new QTimer(this);
  deletionDeadline->setSingleShot(true);
}

void BookmarkWorkerState::resetInsertion() {
  receiptPending = false;
  pendingName.clear();
  intent = 0;
  undoBefore = cursorBefore = selectionBefore = -1;
  paragraphBefore.clear();
}

void BookmarkWorkerState::resetNavigation() {
  navigationDeadline->stop();
  navigationTicket = navigationGeneration = 0;
  navigationName.clear();
  navigationParagraphBefore.clear();
  navigationCursorBefore = -1;
  navigationPageBefore = 0;
  navigationCaretBefore = {};
  navigationUndoBefore = navigationRedoBefore = -1;
  navigationReceiptObserved = false;
}

void BookmarkWorkerState::resetDeletion() {
  deletionDeadline->stop();
  deletionIntent = deletionGeneration = 0;
  deletionName.clear();
  deletionCatalogueBefore.clear();
  deletionUndoBefore = deletionRedoBefore = -1;
  deletionReceiptObserved = false;
}

void BookmarkWorkerState::resetAll() {
  resetInsertion();
  resetNavigation();
  resetDeletion();
  enabled = false;
  catalogue.clear();
  catalogueGeneration = 0;
  catalogueRefreshPending = false;
  catalogueRefreshAgain = false;
}

BookmarkInsertionDecision BookmarkWorkerState::resolveInsertion(
    const QStringList &currentCatalogue, const QString &catalogueError,
    int undoAfter, const QByteArray &paragraphAfter, int cursorAfter,
    int selectionAfter) {
  BookmarkInsertionDecision decision;
  decision.inserted = catalogueError.isEmpty() &&
      currentCatalogue.contains(pendingName);
  decision.error = catalogueError;
  if (!decision.inserted && decision.error.isEmpty())
    decision.error =
        "LibreOffice did not expose the inserted bookmark; unsaved state remains protected";
  decision.unchanged = !decision.inserted && undoBefore >= 0 &&
      undoAfter == undoBefore && paragraphAfter == paragraphBefore &&
      cursorAfter == cursorBefore && selectionAfter == selectionBefore;
  resetInsertion();
  return decision;
}

BookmarkDeletionDecision BookmarkWorkerState::resolveDeletion(
    const QStringList &currentCatalogue, const QString &catalogueError,
    int undoAfter, int redoAfter) {
  BookmarkDeletionDecision decision;
  if (catalogueError.isEmpty()) {
    const auto outcome = classifyBookmarkDeletion(
        deletionCatalogueBefore, currentCatalogue, deletionName,
        deletionUndoBefore, deletionRedoBefore, undoAfter, redoAfter,
        deletionReceiptObserved);
    decision.deleted = outcome.deleted;
    decision.unchanged = outcome.unchanged;
  }
  if (decision.deleted) {
    decision.error.clear();
  } else if (decision.unchanged) {
    decision.error = "LibreOffice did not delete this bookmark";
  } else {
    decision.error = QString(
        "LibreOffice did not confirm bookmark deletion; unsaved state remains protected "
        "(receipt=%1 target=%2 catalogue=%3 undo=%4->%5 redo=%6->%7)")
        .arg(deletionReceiptObserved)
        .arg(deletionName)
        .arg(catalogueError.isEmpty() ? QStringLiteral("changed")
                                      : catalogueError)
        .arg(deletionUndoBefore).arg(undoAfter)
        .arg(deletionRedoBefore).arg(redoAfter);
  }
  decision.mutationStarted = decision.deleted || !decision.unchanged;
  resetDeletion();
  return decision;
}

} // namespace lm

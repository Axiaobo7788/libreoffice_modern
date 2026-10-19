#include "BookmarkSessionState.h"

#include <QTimer>

namespace lm {

BookmarkSessionState::BookmarkSessionState(QObject *parent) : QObject(parent) {
  insertionDeadline = new QTimer(this);
  insertionDeadline->setSingleShot(true);
  deletionDeadline = new QTimer(this);
  deletionDeadline->setSingleShot(true);
  navigationDeadline = new QTimer(this);
  navigationDeadline->setSingleShot(true);
}

void BookmarkSessionState::resetInsertion() {
  insertionDeadline->stop();
  insertionPending = false;
  insertionIntent = 0;
  insertionName.clear();
}

bool BookmarkSessionState::matchesInsertion(quint64 candidateIntent,
                                            const QString &name) const {
  return candidateIntent && candidateIntent == insertionIntent &&
      name == insertionName;
}

void BookmarkSessionState::finishInsertion(const QString &error,
                                           bool blocked) {
  resetInsertion();
  insertionError = error;
  insertionBlocked = blocked;
}

void BookmarkSessionState::resetDeletion() {
  deletionDeadline->stop();
  deletionIntent = quarantinedDeletionIntent = deletionGeneration = 0;
  deletionName.clear();
  deletionWasDirty = deletionWasConfirmedDirty = false;
  deletionValidatedHistoryBoundary = false;
  deletionDirtyReason.clear();
}

void BookmarkSessionState::resetNavigation() {
  navigationDeadline->stop();
  navigationTicket = navigationGeneration = 0;
  navigationName.clear();
}

bool BookmarkSessionState::matchesDeletion(
    quint64 candidateIntent, quint64 generation, const QString &name,
    bool allowIdentityMismatch) const {
  return candidateIntent && candidateIntent == deletionIntent &&
      (allowIdentityMismatch ||
       (generation == deletionGeneration && name == deletionName));
}

bool BookmarkSessionState::matchesNavigation(
    quint64 ticket, quint64 generation, const QString &name) const {
  return ticket && ticket == navigationTicket &&
      generation == navigationGeneration && name == navigationName;
}

void BookmarkSessionState::failDisconnected(const QString &error) {
  const quint64 outstandingDeletion = deletionIntent;
  resetInsertion();
  resetDeletion();
  resetNavigation();
  if (outstandingDeletion)
    quarantinedDeletionIntent = outstandingDeletion;
  enabled = false;
  insertionBlocked = deletionBlocked = navigationBlocked = true;
  insertionError = deletionError = navigationError = catalogueError = error;
  catalogue.clear();
  catalogueGeneration = 0;
  navigationConfirmation.clear();
  navigationPage = 0;
  selectedName.clear();
}

void BookmarkSessionState::resetAll() {
  resetInsertion();
  resetDeletion();
  resetNavigation();
  enabled = insertionBlocked = deletionBlocked = navigationBlocked = false;
  insertionError.clear();
  catalogue.clear();
  catalogueGeneration = 0;
  catalogueError.clear();
  deletionError.clear();
  navigationError.clear();
  navigationConfirmation.clear();
  navigationPage = 0;
  selectedName.clear();
}

} // namespace lm

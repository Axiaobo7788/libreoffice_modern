#include "TableDistributeRowsSessionState.h"

#include <QTimer>

#include <limits>

namespace lm {

TableDistributeRowsSessionState::TableDistributeRowsSessionState(
    QObject *parent)
    : QObject(parent), deadline(new QTimer(this)) {
  deadline->setSingleShot(true);
}

void TableDistributeRowsSessionState::reserve(quint64 generation, bool dirty,
                                              bool confirmedDirty,
                                              bool validatedHistory,
                                              const QString &reason) {
  deadline->stop();
  intent = std::numeric_limits<quint64>::max();
  contextGeneration = generation;
  wasDirty = dirty;
  wasConfirmedDirty = confirmedDirty;
  hadValidatedHistory = validatedHistory;
  noMutationObserved = false;
  dirtyReason = reason;
}

void TableDistributeRowsSessionState::clearPending() {
  deadline->stop();
  intent = 0;
  contextGeneration = 0;
  wasDirty = false;
  wasConfirmedDirty = false;
  hadValidatedHistory = false;
  noMutationObserved = false;
  dirtyReason.clear();
}

void TableDistributeRowsSessionState::clearObservedState() {
  multiRowSelected = false;
}

void TableDistributeRowsSessionState::quarantine(quint64 candidateIntent,
                                                 const QString &problem) {
  if (candidateIntent != 0)
    quarantinedIntent = candidateIntent;
  clearPending();
  blocked = true;
  error = problem;
}

void TableDistributeRowsSessionState::failDisconnected(const QString &problem) {
  if (intent != 0)
    quarantinedIntent = intent;
  clearPending();
  clearObservedState();
  blocked = true;
  error = problem;
}

void TableDistributeRowsSessionState::resetAll() {
  clearPending();
  clearObservedState();
  quarantinedIntent = 0;
  blocked = false;
  error.clear();
}

} // namespace lm

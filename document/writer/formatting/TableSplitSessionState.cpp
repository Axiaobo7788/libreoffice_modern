#include "TableSplitSessionState.h"

#include <QTimer>

#include <limits>

namespace lm {

TableSplitSessionState::TableSplitSessionState(QObject *parent)
    : QObject(parent), deadline(new QTimer(this)) {
  deadline->setSingleShot(true);
}

void TableSplitSessionState::reserve(quint64 generation, int requestedMode,
                                     bool dirty, bool confirmedDirty,
                                     bool validatedHistory,
                                     const QString &reason) {
  intent = std::numeric_limits<quint64>::max();
  contextGeneration = generation;
  mode = requestedMode;
  wasDirty = dirty;
  wasConfirmedDirty = confirmedDirty;
  hadValidatedHistory = validatedHistory;
  noMutationObserved = false;
  dirtyReason = reason;
}

void TableSplitSessionState::clearPending() {
  deadline->stop();
  intent = 0;
  contextGeneration = 0;
  mode = 0;
  wasDirty = false;
  wasConfirmedDirty = false;
  hadValidatedHistory = false;
  noMutationObserved = false;
  dirtyReason.clear();
}

void TableSplitSessionState::quarantine(quint64 candidateIntent,
                                        const QString &problem) {
  if (candidateIntent != 0)
    quarantinedIntent = candidateIntent;
  clearPending();
  blocked = true;
  error = problem;
}

void TableSplitSessionState::failDisconnected(const QString &problem) {
  if (intent != 0)
    quarantinedIntent = intent;
  clearPending();
  blocked = true;
  error = problem;
}

void TableSplitSessionState::resetAll() {
  clearPending();
  quarantinedIntent = 0;
  blocked = false;
  error.clear();
}

} // namespace lm

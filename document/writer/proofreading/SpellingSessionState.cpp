#include "SpellingSessionState.h"

#include <QTimer>

namespace lm {

SpellingSessionState::SpellingSessionState(QObject *parent) : QObject(parent) {
  deadline = new QTimer(this);
  deadline->setSingleShot(true);
}

void SpellingSessionState::resetTransaction() {
  deadline->stop();
  ticket = contextGeneration = 0;
  intent = preparationTicket = pendingContextGeneration = 0;
  wasDirty = wasConfirmedDirty = validatedHistoryBoundary = false;
  dirtyReason.clear();
}

void SpellingSessionState::resetAll() {
  resetTransaction();
  preparedTicket = preparedContextGeneration = 0;
  preparedData.clear();
  error.clear();
  blocked = false;
}

} // namespace lm

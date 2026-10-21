#include "ThesaurusSessionState.h"

#include <QTimer>

namespace lm {

ThesaurusSessionState::ThesaurusSessionState(QObject *parent) : QObject(parent) {
  deadline = new QTimer(this);
  deadline->setSingleShot(true);
}

void ThesaurusSessionState::reset() {
  deadline->stop();
  ticket = contextGeneration = preparedTicket = preparedContextGeneration = 0;
  preparedData.clear();
  intent = preparationTicket = 0;
  wasDirty = wasConfirmedDirty = validatedHistoryBoundary = false;
  dirtyReason.clear();
  error.clear();
  blocked = false;
}

} // namespace lm

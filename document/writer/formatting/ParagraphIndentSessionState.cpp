#include "ParagraphIndentSessionState.h"

#include <QTimer>

namespace lm {

ParagraphIndentSessionState::ParagraphIndentSessionState(QObject *parent)
    : QObject(parent) {
  deadline = new QTimer(this);
  deadline->setSingleShot(true);
}

void ParagraphIndentSessionState::reset() {
  deadline->stop();
  ticket = contextGeneration = preparedTicket = preparedContextGeneration = 0;
  preparedData.clear();
  intent = preparationTicket = 0;
  targetData.clear();
  wasDirty = wasConfirmedDirty = validatedHistoryBoundary = false;
  dirtyReason.clear();
  error.clear();
  blocked = false;
}

} // namespace lm

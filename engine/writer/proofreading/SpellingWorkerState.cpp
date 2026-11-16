#include "SpellingWorkerState.h"

#include <QTimer>

namespace lm {

SpellingWorkerState::SpellingWorkerState(QObject *parent) : QObject(parent) {
  deadline = new QTimer(this);
  deadline->setSingleShot(true);
}

bool SpellingWorkerState::dialogReady() const {
  return windowId && !title.isEmpty() && !language.isEmpty() &&
      !suggestions.isEmpty() && !errorImage.isEmpty() &&
      !changeLabel.isEmpty() && !closeLabel.isEmpty();
}

void SpellingWorkerState::beginDialogAttempt() {
  windowId = 0;
  data.clear();
  title.clear();
  language.clear();
  suggestions.clear();
  errorImage.clear();
  changeLabel.clear();
  closeLabel.clear();
  responseSent = dialogClosed = finishQueued = false;
}

void SpellingWorkerState::reset() {
  deadline->stop();
  ticket = intent = contextGeneration = windowId = 0;
  undoBefore = redoBefore = -1;
  beginDialogAttempt();
  expectedIdentity.clear();
  expectedSuggestion.clear();
  expectedSuggestionIndex = -1;
  mutationStarted = false;
}

} // namespace lm

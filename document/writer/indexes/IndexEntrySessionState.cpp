#include "IndexEntrySessionState.h"

#include <QTimer>

namespace lm {

void IndexEntrySessionState::reset() {
  if (deadline)
    deadline->stop();
  enabled = blocked = false;
  intent = contextGeneration = 0;
  selectedText.clear();
  error.clear();
  wasDirty = wasConfirmedDirty = validatedHistoryBoundary = false;
  dirtyReason.clear();
}

} // namespace lm

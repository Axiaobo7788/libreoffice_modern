#include "IndexEntryWorkerState.h"

#include <QTimer>

namespace lm {

void IndexEntryWorkerState::reset() {
  if (deadline)
    deadline->stop();
  selectedText.clear();
  intent = contextGeneration = windowId = 0;
  undoBefore = redoBefore = cursorBefore = selectionBefore = -1;
  paragraphBefore.clear();
  insertSent = closeSent = dialogClosed = finishQueued = false;
}

} // namespace lm

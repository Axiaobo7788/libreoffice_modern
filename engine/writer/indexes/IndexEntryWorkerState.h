#pragma once

#include <QByteArray>
#include <QString>

class QTimer;

namespace lm {

// Owns the bounded native Insert Index Entry dialog transaction. The worker
// retains document/Core lifetime authority; this object owns feature-local
// request, dialog, history, and timeout state.
class IndexEntryWorkerState final {
public:
  void reset();

  bool enabled = false;
  QString selectedText;
  quint64 intent = 0;
  quint64 contextGeneration = 0;
  quint64 windowId = 0;
  int undoBefore = -1;
  int redoBefore = -1;
  int cursorBefore = -1;
  int selectionBefore = -1;
  QByteArray paragraphBefore;
  bool insertSent = false;
  bool closeSent = false;
  bool dialogClosed = false;
  bool finishQueued = false;
  QTimer *deadline = nullptr;
};

} // namespace lm

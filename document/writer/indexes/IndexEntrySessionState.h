#pragma once

#include <QString>

class QTimer;

namespace lm {

// Owns UI-process state for the selected-text Alphabetical Index Entry slice.
class IndexEntrySessionState final {
public:
  void reset();

  bool enabled = false;
  bool blocked = false;
  quint64 intent = 0;
  quint64 contextGeneration = 0;
  QString selectedText;
  QString error;
  bool wasDirty = false;
  bool wasConfirmedDirty = false;
  bool validatedHistoryBoundary = false;
  QString dirtyReason;
  QTimer *deadline = nullptr;
};

} // namespace lm

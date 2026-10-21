#pragma once

#include <QByteArray>
#include <QString>

namespace lm {

struct ReferenceInsertionDecision {
  bool inserted = false;
  bool unchanged = false;
  QString error;
};

// Owns the native cross-reference insertion transaction. LibreOfficeWorker
// retains shared document/Core lifetime and supplies native observations.
class ReferenceWorkerState final {
public:
  void begin(const QString &bookmarkTarget, quint64 generation,
             quint64 requestIntent, int undo, const QByteArray &paragraph,
             int cursor, int selection);
  bool matches(quint64 requestIntent) const;
  ReferenceInsertionDecision resolve(int undoAfter,
                                     const QByteArray &paragraphAfter,
                                     int cursorAfter, int selectionAfter);
  void reset();

  bool enabled = false;
  bool receiptPending = false;
  QString target;
  quint64 intent = 0;
  quint64 contextGeneration = 0;
  int undoBefore = -1;
  int cursorBefore = -1;
  int selectionBefore = -1;
  QByteArray paragraphBefore;
};

} // namespace lm

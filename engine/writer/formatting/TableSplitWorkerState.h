#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>

class QTimer;

namespace lm {

struct TableSplitDecision {
  bool applied = false;
  bool unchanged = false;
  bool mutationStarted = false;
  QString error;
};

// Owns Split Table worker transaction state and pure postcondition resolution.
class TableSplitWorkerState final : public QObject {
public:
  explicit TableSplitWorkerState(QObject *parent);

  bool pending() const { return intent != 0; }
  void reset();
  TableSplitDecision resolve(bool documentAvailable, int undoAfter,
                             int redoAfter, const QByteArray &paragraphAfter,
                             int cursorAfter, int selectionAfter,
                             int tableStackSizeAfter,
                             quint64 tableGenerationAfter,
                             const QString &failure);

  quint64 intent = 0;
  quint64 contextGeneration = 0;
  int mode = 0;
  int undoBefore = -1;
  int redoBefore = -1;
  int cursorBefore = -1;
  int selectionBefore = -1;
  bool contextNeedsParagraphBefore = false;
  QByteArray paragraphBefore;
  bool receiptObserved = false;
  bool receiptWasModified = false;
  QTimer *deadline = nullptr;
};

} // namespace lm

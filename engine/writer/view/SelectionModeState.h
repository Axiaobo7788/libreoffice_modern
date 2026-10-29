#pragma once

#include <QByteArray>
#include <QObject>

class QTimer;

namespace lm {

bool validSelectionMode(int mode);
QByteArray selectionModeArguments(int mode);

// Owns one view-only SelectionMode transaction in the helper. Core remains
// authoritative for the current mode; this state owns only the bounded
// ticket, callback/receipt fences, history invariant and reset lifecycle.
class SelectionModeWorkerState final : public QObject {
public:
  explicit SelectionModeWorkerState(QObject *parent);

  void observe(int observedMode);
  void begin(quint64 requestTicket, int requestedMode, int undoCount,
             int redoCount);
  void clearTransaction();
  void resetAll();

  quint64 ticket = 0;
  int target = -1;
  bool known = false;
  int mode = -1;
  bool targetObserved = false;
  bool receiptObserved = false;
  bool receiptModified = false;
  int undoBefore = -1;
  int redoBefore = -1;
  QTimer *deadline = nullptr;
};

} // namespace lm

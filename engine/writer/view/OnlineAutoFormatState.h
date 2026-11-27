#pragma once

#include <QByteArray>
#include <QObject>

class QTimer;

namespace lm {

QByteArray onlineAutoFormatArguments(bool enabled);

// Owns one option-toggle OnlineAutoFormat transaction in the helper. Core
// remains authoritative for SvxAutoCorrCfg::IsAutoFormatByInput(); this state
// owns only the bounded ticket, callback/receipt fences, history invariant,
// and reset lifecycle.
class OnlineAutoFormatWorkerState final : public QObject {
public:
  explicit OnlineAutoFormatWorkerState(QObject *parent);

  void observe(bool observedEnabled);
  void clearKnown();
  void begin(quint64 requestTicket, bool requestedEnabled, int undoCount,
             int redoCount);
  void clearTransaction();
  void resetAll();

  quint64 ticket = 0;
  bool target = false;
  bool known = false;
  bool enabled = false;
  bool targetObserved = false;
  bool receiptObserved = false;
  bool receiptSucceeded = false;
  bool receiptModified = false;
  int undoBefore = -1;
  int redoBefore = -1;
  QTimer *deadline = nullptr;
};

} // namespace lm

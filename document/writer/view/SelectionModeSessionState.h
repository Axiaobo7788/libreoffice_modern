#pragma once

#include <QObject>
#include <QString>

class QTimer;

namespace lm {

// Session-side owner for the bounded SelectionMode transaction. The facade
// retains document epoch/lifecycle authority while this object owns the
// feature-local ticket, native mode, quarantine and reset contract.
class SelectionModeSessionState final : public QObject {
public:
  explicit SelectionModeSessionState(QObject *parent);

  void observe(int observedMode);
  quint64 begin(int requestedMode);
  bool matches(quint64 candidateTicket, int candidateMode) const;
  void finish(int confirmedMode, const QString &problem, bool quarantine);
  void failDisconnected(const QString &problem);
  void resetAll();

  quint64 nextTicket = 0;
  quint64 ticket = 0;
  bool known = false;
  int mode = -1;
  int target = -1;
  bool blocked = false;
  QString error;
  QTimer *deadline = nullptr;
};

} // namespace lm

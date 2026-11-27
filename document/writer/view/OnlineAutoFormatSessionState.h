#pragma once

#include <QObject>
#include <QString>

class QTimer;

namespace lm {

// Session-side owner for the bounded OnlineAutoFormat transaction. The facade
// retains document epoch/lifecycle/context authority while this object owns
// the feature-local ticket, native boolean, quarantine, and reset contract.
class OnlineAutoFormatSessionState final : public QObject {
public:
  explicit OnlineAutoFormatSessionState(QObject *parent);

  void observe(bool observedEnabled);
  void clearKnown();
  quint64 begin(bool requestedEnabled);
  bool matches(quint64 candidateTicket, bool candidateEnabled) const;
  void finish(bool confirmedEnabled, const QString &problem, bool quarantine);
  void failDisconnected(const QString &problem);
  void resetAll();

  quint64 nextTicket = 0;
  quint64 ticket = 0;
  bool known = false;
  bool enabled = false;
  bool target = false;
  bool blocked = false;
  QString error;
  QTimer *deadline = nullptr;
};

} // namespace lm

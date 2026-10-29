#pragma once

#include <QObject>
#include <QString>

class QTimer;

namespace lm {

// Session-side owner for the bounded ViewLayout request. DocumentSession stays
// the shared epoch/render facade; this object owns layout-local tickets,
// known/target state, quarantine and reset lifecycle.
class ViewLayoutSessionState final : public QObject {
public:
  explicit ViewLayoutSessionState(QObject *parent);

  quint64 begin(const QString &requestedMode);
  bool matches(quint64 candidateTicket, const QString &candidateMode) const;
  void establishDefault();
  void finish(const QString &confirmedMode, const QString &problem,
              bool quarantine);
  void failDisconnected(const QString &problem);
  void resetAll();

  quint64 nextTicket = 0;
  quint64 ticket = 0;
  bool known = false;
  QString mode;
  QString target;
  bool blocked = false;
  QString error;
  QTimer *deadline = nullptr;
};

} // namespace lm

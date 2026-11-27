#include "OnlineAutoFormatSessionState.h"

#include <QTimer>

namespace lm {

OnlineAutoFormatSessionState::OnlineAutoFormatSessionState(QObject *parent)
    : QObject(parent) {
  deadline = new QTimer(this);
  deadline->setSingleShot(true);
}

void OnlineAutoFormatSessionState::observe(bool observedEnabled) {
  known = true;
  enabled = observedEnabled;
}

void OnlineAutoFormatSessionState::clearKnown() {
  known = false;
  enabled = false;
}

quint64 OnlineAutoFormatSessionState::begin(bool requestedEnabled) {
  ticket = ++nextTicket;
  target = requestedEnabled;
  error.clear();
  return ticket;
}

bool OnlineAutoFormatSessionState::matches(quint64 candidateTicket,
                                            bool candidateEnabled) const {
  return candidateTicket && candidateTicket == ticket &&
      candidateEnabled == target;
}

void OnlineAutoFormatSessionState::finish(bool confirmedEnabled,
                                          const QString &problem,
                                          bool quarantine) {
  deadline->stop();
  ticket = 0;
  target = false;
  error = problem;
  blocked = quarantine;
  if (problem.isEmpty()) {
    known = true;
    enabled = confirmedEnabled;
  }
}

void OnlineAutoFormatSessionState::failDisconnected(const QString &problem) {
  deadline->stop();
  ticket = 0;
  known = false;
  enabled = target = false;
  blocked = true;
  error = problem;
}

void OnlineAutoFormatSessionState::resetAll() {
  deadline->stop();
  ticket = 0;
  known = false;
  enabled = target = false;
  blocked = false;
  error.clear();
}

} // namespace lm

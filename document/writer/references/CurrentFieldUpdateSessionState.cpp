#include "CurrentFieldUpdateSessionState.h"

#include <QTimer>

namespace lm {

CurrentFieldUpdateSessionState::CurrentFieldUpdateSessionState(QObject *parent)
    : QObject(parent) {
  deadline = new QTimer(this);
  deadline->setSingleShot(true);
}

void CurrentFieldUpdateSessionState::observe(bool isAvailable,
                                             quint64 contextGeneration) {
  observedAvailable = isAvailable;
  observedGeneration = contextGeneration;
  if (!ticket && isAvailable) {
    blocked = false;
    error.clear();
  }
}

quint64 CurrentFieldUpdateSessionState::begin(quint64 contextGeneration) {
  ticket = ++nextTicket;
  if (!ticket)
    ticket = ++nextTicket;
  generation = contextGeneration;
  error.clear();
  return ticket;
}

bool CurrentFieldUpdateSessionState::matches(
    quint64 candidateTicket, quint64 candidateContextGeneration) const {
  return candidateTicket && candidateTicket == ticket &&
      candidateContextGeneration == generation;
}

void CurrentFieldUpdateSessionState::finish(const QString &problem,
                                            bool quarantine) {
  deadline->stop();
  ticket = generation = 0;
  error = problem;
  blocked = quarantine;
}

void CurrentFieldUpdateSessionState::failDisconnected(
    const QString &problem) {
  deadline->stop();
  ticket = generation = 0;
  observedGeneration = 0;
  observedAvailable = false;
  blocked = true;
  error = problem;
}

void CurrentFieldUpdateSessionState::resetAll() {
  deadline->stop();
  ticket = generation = 0;
  observedGeneration = 0;
  observedAvailable = false;
  blocked = false;
  error.clear();
}

} // namespace lm

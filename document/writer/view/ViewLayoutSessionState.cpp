#include "ViewLayoutSessionState.h"

#include <QTimer>

namespace lm {

ViewLayoutSessionState::ViewLayoutSessionState(QObject *parent)
    : QObject(parent) {
  deadline = new QTimer(this);
  deadline->setSingleShot(true);
}

quint64 ViewLayoutSessionState::begin(const QString &requestedMode) {
  ticket = ++nextTicket;
  target = requestedMode;
  error.clear();
  return ticket;
}

bool ViewLayoutSessionState::matches(quint64 candidateTicket,
                                     const QString &candidateMode) const {
  return candidateTicket && candidateTicket == ticket &&
      candidateMode == target;
}

void ViewLayoutSessionState::establishDefault() {
  known = true;
  mode = QStringLiteral("automatic");
  target.clear();
  blocked = false;
  error.clear();
}

void ViewLayoutSessionState::finish(const QString &confirmedMode,
                                    const QString &problem,
                                    bool quarantine) {
  deadline->stop();
  ticket = 0;
  target.clear();
  error = problem;
  blocked = quarantine;
  if (problem.isEmpty()) {
    known = true;
    mode = confirmedMode;
  }
}

void ViewLayoutSessionState::failDisconnected(const QString &problem) {
  deadline->stop();
  ticket = 0;
  known = false;
  mode.clear();
  target.clear();
  blocked = true;
  error = problem;
}

void ViewLayoutSessionState::resetAll() {
  deadline->stop();
  ticket = 0;
  known = false;
  mode.clear();
  target.clear();
  blocked = false;
  error.clear();
}

} // namespace lm

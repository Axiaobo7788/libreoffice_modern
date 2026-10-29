#include "SelectionModeSessionState.h"

#include "engine/writer/view/SelectionModeState.h"

#include <QTimer>

namespace lm {

SelectionModeSessionState::SelectionModeSessionState(QObject *parent)
    : QObject(parent) {
  deadline = new QTimer(this);
  deadline->setSingleShot(true);
}

void SelectionModeSessionState::observe(int observedMode) {
  if (!validSelectionMode(observedMode)) {
    known = false;
    mode = -1;
    return;
  }
  known = true;
  mode = observedMode;
}

quint64 SelectionModeSessionState::begin(int requestedMode) {
  ticket = ++nextTicket;
  target = requestedMode;
  error.clear();
  return ticket;
}

bool SelectionModeSessionState::matches(quint64 candidateTicket,
                                        int candidateMode) const {
  return candidateTicket && candidateTicket == ticket &&
      candidateMode == target;
}

void SelectionModeSessionState::finish(int confirmedMode,
                                       const QString &problem,
                                       bool quarantine) {
  deadline->stop();
  ticket = 0;
  target = -1;
  error = problem;
  blocked = quarantine;
  if (problem.isEmpty()) {
    known = true;
    mode = confirmedMode;
  }
}

void SelectionModeSessionState::failDisconnected(const QString &problem) {
  deadline->stop();
  ticket = 0;
  known = false;
  mode = target = -1;
  blocked = true;
  error = problem;
}

void SelectionModeSessionState::resetAll() {
  deadline->stop();
  ticket = 0;
  known = false;
  mode = target = -1;
  blocked = false;
  error.clear();
}

} // namespace lm

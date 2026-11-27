#include "RedlineDecisionSessionState.h"

#include <QTimer>

namespace lm {

RedlineDecisionSessionState::RedlineDecisionSessionState(QObject *parent)
    : QObject(parent), deadline(new QTimer(this)) {
  deadline->setSingleShot(true);
}

void RedlineDecisionSessionState::begin(quint64 newIntent,
                                        quint64 newGeneration,
                                        const QString &newId,
                                        RedlineDecisionAction newAction,
                                        bool isBulk, bool isMoveToNext) {
  intent = newIntent;
  generation = newGeneration;
  id = newId;
  action = newAction;
  bulk = isBulk;
  moveToNext = isMoveToNext;
  error.clear();
}

bool RedlineDecisionSessionState::matches(
    quint64 candidateIntent, quint64 candidateGeneration,
    const QString &candidateId, RedlineDecisionAction candidateAction) const {
  return candidateIntent != 0 && candidateIntent == intent &&
      candidateGeneration == generation && candidateId == id &&
      candidateId.isEmpty() == bulk && candidateAction == action;
}

void RedlineDecisionSessionState::finish(const QString &newError,
                                         bool isBlocked) {
  deadline->stop();
  intent = 0;
  generation = 0;
  id.clear();
  action = RedlineDecisionAction::Reject;
  bulk = false;
  moveToNext = false;
  error = newError;
  blocked = isBlocked;
}

void RedlineDecisionSessionState::failDisconnected(const QString &newError) {
  finish(newError, true);
}

void RedlineDecisionSessionState::resetAll() {
  finish(QString(), false);
}

} // namespace lm

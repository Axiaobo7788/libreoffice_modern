#include "ReferenceSessionState.h"

#include <QTimer>

namespace lm {

ReferenceSessionState::ReferenceSessionState(QObject *parent) : QObject(parent) {
  deadline = new QTimer(this);
  deadline->setSingleShot(true);
}

void ReferenceSessionState::begin(quint64 requestIntent, quint64 generation,
                                  const QString &bookmarkTarget) {
  pending = true;
  intent = requestIntent;
  contextGeneration = generation;
  target = bookmarkTarget;
  error.clear();
}

bool ReferenceSessionState::matches(quint64 requestIntent, quint64 generation,
                                    const QString &bookmarkTarget) const {
  return requestIntent && requestIntent == intent &&
      generation == contextGeneration && bookmarkTarget == target;
}

void ReferenceSessionState::finish(const QString &problem, bool block) {
  deadline->stop();
  pending = false;
  intent = contextGeneration = 0;
  target.clear();
  error = problem;
  blocked = block;
}

void ReferenceSessionState::failDisconnected(const QString &problem) {
  finish(problem, true);
  enabled = false;
}

void ReferenceSessionState::resetAll() {
  finish({}, false);
  enabled = false;
}

} // namespace lm

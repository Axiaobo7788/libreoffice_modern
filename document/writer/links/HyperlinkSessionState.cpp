#include "HyperlinkSessionState.h"

#include <QTimer>

namespace lm {

HyperlinkSessionState::HyperlinkSessionState(QObject *parent) : QObject(parent) {
  insertionDeadline = new QTimer(this);
  insertionDeadline->setSingleShot(true);
}

void HyperlinkSessionState::beginInsertion(
    quint64 requestIntent, quint64 generation, const QString &displayText,
    const QString &targetUrl) {
  insertionPending = true;
  insertionIntent = requestIntent;
  insertionContextGeneration = generation;
  insertionText = displayText;
  insertionUrl = targetUrl;
  insertionError.clear();
}

bool HyperlinkSessionState::matchesInsertion(
    quint64 requestIntent, quint64 generation, const QString &displayText,
    const QString &targetUrl) const {
  return requestIntent && requestIntent == insertionIntent &&
      generation == insertionContextGeneration &&
      displayText == insertionText && targetUrl == insertionUrl;
}

void HyperlinkSessionState::finishInsertion(const QString &problem,
                                            bool block) {
  insertionDeadline->stop();
  insertionPending = false;
  insertionIntent = insertionContextGeneration = 0;
  insertionText.clear();
  insertionUrl.clear();
  insertionError = problem;
  insertionBlocked = block;
}

quint64 HyperlinkSessionState::beginOpen(const QUrl &target) {
  if (++nextOpenRequestId == 0)
    ++nextOpenRequestId;
  openRequestId = nextOpenRequestId;
  openUrl = target;
  openError.clear();
  return openRequestId;
}

bool HyperlinkSessionState::matchesOpen(quint64 requestId,
                                        const QUrl &target) const {
  return requestId && requestId == openRequestId && !openUrl.isEmpty() &&
      (target.isEmpty() || target == openUrl);
}

void HyperlinkSessionState::resetOpen() {
  openRequestId = 0;
  openUrl.clear();
}

void HyperlinkSessionState::failDisconnected(const QString &problem,
                                             const QString &openProblem) {
  finishInsertion(problem, true);
  if (openRequestId)
    openError = openProblem;
  resetOpen();
  enabled = false;
}

void HyperlinkSessionState::resetAll() {
  finishInsertion({}, false);
  enabled = false;
  resetOpen();
  openError.clear();
}

} // namespace lm

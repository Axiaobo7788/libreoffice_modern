#include "SelectionModeState.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>

namespace lm {

bool validSelectionMode(int mode) { return mode >= 0 && mode <= 3; }

QByteArray selectionModeArguments(int mode) {
  if (!validSelectionMode(mode))
    return {};
  return QJsonDocument(QJsonObject{
      {"SelectionMode", QJsonObject{{"type", "unsigned short"},
                                     {"value", mode}}}})
      .toJson(QJsonDocument::Compact);
}

SelectionModeWorkerState::SelectionModeWorkerState(QObject *parent)
    : QObject(parent) {
  deadline = new QTimer(this);
  deadline->setSingleShot(true);
}

void SelectionModeWorkerState::observe(int observedMode) {
  if (!validSelectionMode(observedMode)) {
    known = false;
    mode = -1;
    return;
  }
  known = true;
  mode = observedMode;
  if (ticket && target == mode)
    targetObserved = true;
}

void SelectionModeWorkerState::begin(quint64 requestTicket,
                                     int requestedMode, int undoCount,
                                     int redoCount) {
  ticket = requestTicket;
  target = requestedMode;
  targetObserved = false;
  receiptObserved = false;
  receiptModified = false;
  undoBefore = undoCount;
  redoBefore = redoCount;
}

void SelectionModeWorkerState::clearTransaction() {
  deadline->stop();
  ticket = 0;
  target = -1;
  targetObserved = false;
  receiptObserved = false;
  receiptModified = false;
  undoBefore = redoBefore = -1;
}

void SelectionModeWorkerState::resetAll() {
  clearTransaction();
  known = false;
  mode = -1;
}

} // namespace lm

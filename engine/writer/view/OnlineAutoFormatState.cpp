#include "OnlineAutoFormatState.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>

namespace lm {

QByteArray onlineAutoFormatArguments(bool enabled) {
  return QJsonDocument(QJsonObject{
      {"OnlineAutoFormat",
       QJsonObject{{"type", "boolean"}, {"value", enabled}}}})
      .toJson(QJsonDocument::Compact);
}

OnlineAutoFormatWorkerState::OnlineAutoFormatWorkerState(QObject *parent)
    : QObject(parent) {
  deadline = new QTimer(this);
  deadline->setSingleShot(true);
}

void OnlineAutoFormatWorkerState::observe(bool observedEnabled) {
  known = true;
  enabled = observedEnabled;
  if (ticket && target == enabled)
    targetObserved = true;
}

void OnlineAutoFormatWorkerState::clearKnown() {
  known = false;
  enabled = false;
}

void OnlineAutoFormatWorkerState::begin(quint64 requestTicket,
                                        bool requestedEnabled, int undoCount,
                                        int redoCount) {
  ticket = requestTicket;
  target = requestedEnabled;
  targetObserved = false;
  receiptObserved = false;
  receiptSucceeded = false;
  receiptModified = false;
  undoBefore = undoCount;
  redoBefore = redoCount;
}

void OnlineAutoFormatWorkerState::clearTransaction() {
  deadline->stop();
  ticket = 0;
  target = false;
  targetObserved = false;
  receiptObserved = false;
  receiptSucceeded = false;
  receiptModified = false;
  undoBefore = redoBefore = -1;
}

void OnlineAutoFormatWorkerState::resetAll() {
  clearTransaction();
  clearKnown();
}

} // namespace lm

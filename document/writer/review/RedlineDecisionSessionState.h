#pragma once

#include "engine/RedlineActions.h"

#include <QObject>
#include <QString>

class QTimer;

namespace lm {

// Session-side tracked-change decision coordinator state. DocumentSession remains
// the QML facade and shared epoch/dirty/catalogue authority; request identity,
// deadline, quarantine/blocked state, and reset lifecycle live here.
class RedlineDecisionSessionState final : public QObject {
public:
  explicit RedlineDecisionSessionState(QObject *parent);

  bool pending() const { return intent != 0; }
  void begin(quint64 newIntent, quint64 newGeneration, const QString &newId,
             RedlineDecisionAction newAction, bool isBulk, bool isMoveToNext);
  bool matches(quint64 candidateIntent, quint64 candidateGeneration,
               const QString &candidateId,
               RedlineDecisionAction candidateAction) const;
  void finish(const QString &newError, bool isBlocked);
  void failDisconnected(const QString &newError);
  void resetAll();

  quint64 intent = 0;
  quint64 generation = 0;
  QString id;
  RedlineDecisionAction action = RedlineDecisionAction::Reject;
  bool bulk = false;
  bool moveToNext = false;
  bool blocked = false;
  QString error;
  QTimer *deadline = nullptr;
};

} // namespace lm

#pragma once

#include "engine/RedlineActions.h"

#include <QObject>
#include <QRectF>
#include <QString>
#include <QVariantList>

class QTimer;

namespace lm {

struct RedlineCatalogue;

struct RedlineDecisionOutcome {
  bool decided = false;
  bool unchanged = false;
  QString error;
  QString nextId;
  QRectF nextTarget;
};

// Owns the native tracked-change decision transaction state and pure outcome
// evaluation. LibreOfficeWorker retains the shared document/Core coordinator
// and supplies native catalogue/history/selection snapshots.
class RedlineDecisionWorkerState final : public QObject {
public:
  explicit RedlineDecisionWorkerState(QObject *parent);

  static bool isReinstateSupportedType(const QString &type);

  bool pending() const { return intent != 0; }
  void reset();
  QString unoCommand() const;
  QString unoArgumentName() const;
  RedlineDecisionOutcome evaluateOutcome(bool documentAvailable,
                                         const RedlineCatalogue &current,
                                         const QString &currentRedlineId,
                                         const QRectF &nativeTextSelection,
                                         int undoAfter, int redoAfter,
                                         const QString &failure) const;

  quint64 intent = 0;
  QString id;
  quint64 generation = 0;
  RedlineDecisionAction action = RedlineDecisionAction::Reject;
  bool bulk = false;
  bool moveToNext = false;
  QString targetTypeBefore;
  QString nextId;
  QString sizeCallbackAction;
  QString sizeCallbackId;
  QString modifiedCallbackAction;
  QString modifiedCallbackId;
  bool receiptObserved = false;
  bool receiptSucceeded = false;
  int undoBefore = -1;
  int redoBefore = -1;
  QVariantList catalogueBefore;
  QTimer *deadline = nullptr;
};

} // namespace lm

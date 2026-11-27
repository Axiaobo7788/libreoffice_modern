#include "RedlineDecisionWorkerState.h"

#include "engine/RedlineCatalogue.h"

#include <QSet>
#include <QTimer>
#include <QVariantMap>
#include <algorithm>

namespace lm {
namespace {

QVariantMap strippedRedlineEntry(QVariantMap entry) {
  entry.remove(QStringLiteral("ranges"));
  entry.remove(QStringLiteral("textRange"));
  return entry;
}

bool strippedEntriesEqual(const QVariantList &expected,
                          const QVariantList &actual) {
  if (expected.size() != actual.size())
    return false;
  for (qsizetype i = 0; i < expected.size(); ++i) {
    if (strippedRedlineEntry(expected.at(i).toMap()) !=
        strippedRedlineEntry(actual.at(i).toMap()))
      return false;
  }
  return true;
}

} // namespace

RedlineDecisionWorkerState::RedlineDecisionWorkerState(QObject *parent)
    : QObject(parent), deadline(new QTimer(this)) {
  deadline->setSingleShot(true);
}

bool RedlineDecisionWorkerState::isReinstateSupportedType(const QString &type) {
  return type == QStringLiteral("Insert") || type == QStringLiteral("Delete");
}

void RedlineDecisionWorkerState::reset() {
  deadline->stop();
  intent = 0;
  generation = 0;
  id.clear();
  action = RedlineDecisionAction::Reject;
  bulk = false;
  moveToNext = false;
  targetTypeBefore.clear();
  nextId.clear();
  sizeCallbackAction.clear();
  sizeCallbackId.clear();
  modifiedCallbackAction.clear();
  modifiedCallbackId.clear();
  receiptObserved = false;
  receiptSucceeded = false;
  undoBefore = -1;
  redoBefore = -1;
  catalogueBefore.clear();
}

QString RedlineDecisionWorkerState::unoCommand() const {
  switch (action) {
  case RedlineDecisionAction::Accept:
    return bulk ? QStringLiteral(".uno:AcceptAllTrackedChanges")
                : (moveToNext ? QStringLiteral(".uno:AcceptTrackedChangeToNext")
                              : QStringLiteral(".uno:AcceptTrackedChange"));
  case RedlineDecisionAction::Reject:
    return bulk ? QStringLiteral(".uno:RejectAllTrackedChanges")
                : (moveToNext ? QStringLiteral(".uno:RejectTrackedChangeToNext")
                              : QStringLiteral(".uno:RejectTrackedChange"));
  case RedlineDecisionAction::Reinstate:
    return QStringLiteral(".uno:ReinstateTrackedChange");
  }
  return {};
}

QString RedlineDecisionWorkerState::unoArgumentName() const {
  if (bulk)
    return {};
  switch (action) {
  case RedlineDecisionAction::Accept:
    return moveToNext ? QStringLiteral("AcceptTrackedChangeToNext")
                      : QStringLiteral("AcceptTrackedChange");
  case RedlineDecisionAction::Reject:
    return moveToNext ? QStringLiteral("RejectTrackedChangeToNext")
                      : QStringLiteral("RejectTrackedChange");
  case RedlineDecisionAction::Reinstate:
    return QStringLiteral("ReinstateTrackedChange");
  }
  return {};
}

RedlineDecisionOutcome RedlineDecisionWorkerState::evaluateOutcome(
    bool documentAvailable, const RedlineCatalogue &current,
    const QString &currentRedlineId, const QRectF &nativeTextSelection,
    int undoAfter, int redoAfter, const QString &failure) const {
  RedlineDecisionOutcome outcome;
  outcome.error = failure;
  if (!documentAvailable) {
    if (outcome.error.isEmpty()) {
      outcome.error = action == RedlineDecisionAction::Reinstate
          ? QStringLiteral(
                "LibreOffice did not confirm Reject but Track; unsaved state remains protected")
          : QStringLiteral(
                "LibreOffice did not confirm the tracked-change decision; unsaved state remains protected");
    }
    return outcome;
  }

  const bool historyValid =
      undoBefore >= 0 && undoAfter == undoBefore + 1 && redoAfter == 0;
  const bool catalogueValid = current.error.isEmpty();

  if (action == RedlineDecisionAction::Reinstate) {
    const bool completionBoundary = receiptObserved ||
        (modifiedCallbackAction == QStringLiteral("Modify") &&
         modifiedCallbackId == id) ||
        sizeCallbackAction == QStringLiteral("Add");
    bool mutationMatch = false;
    bool targetPreserved = false;
    bool peersUnchanged = false;
    bool addedInsert = false;

    if (catalogueValid && !bulk && !moveToNext) {
      if (targetTypeBefore == QStringLiteral("Insert")) {
        QVariantList peersBefore;
        QVariantList peersAfter;
        QVariantMap targetAfter;
        bool targetFound = false;
        for (const auto &value : catalogueBefore) {
          if (value.toMap().value(QStringLiteral("id")).toString() != id)
            peersBefore.append(value);
        }
        for (const auto &value : current.redlines) {
          const auto entry = value.toMap();
          if (entry.value(QStringLiteral("id")).toString() == id) {
            targetFound = true;
            targetAfter = entry;
          } else {
            peersAfter.append(value);
          }
        }
        targetPreserved = targetFound &&
            targetAfter.value(QStringLiteral("type")).toString() ==
                QStringLiteral("Delete");
        peersUnchanged = strippedEntriesEqual(peersBefore, peersAfter);
        mutationMatch = current.redlines.size() == catalogueBefore.size() &&
            targetPreserved && peersUnchanged;
      } else if (targetTypeBefore == QStringLiteral("Delete")) {
        QSet<QString> beforeIds;
        for (const auto &value : catalogueBefore)
          beforeIds.insert(value.toMap().value(QStringLiteral("id")).toString());
        QVariantList preservedAfter;
        QVariantList addedAfter;
        for (const auto &value : current.redlines) {
          const auto entryId =
              value.toMap().value(QStringLiteral("id")).toString();
          if (beforeIds.contains(entryId))
            preservedAfter.append(value);
          else
            addedAfter.append(value);
        }
        targetPreserved = strippedEntriesEqual(catalogueBefore, preservedAfter);
        peersUnchanged = targetPreserved;
        addedInsert = addedAfter.size() == 1 &&
            addedAfter.first().toMap().value(QStringLiteral("type")).toString() ==
                QStringLiteral("Insert");
        mutationMatch = current.redlines.size() == catalogueBefore.size() + 1 &&
            targetPreserved && addedInsert;
      }
    }

    outcome.decided = failure.isEmpty() && completionBoundary && historyValid &&
        mutationMatch;
    if (outcome.decided) {
      outcome.error.clear();
      return outcome;
    }

    outcome.unchanged = current.error.isEmpty() &&
        current.redlines == catalogueBefore && undoAfter == undoBefore &&
        redoAfter == redoBefore;
    if (outcome.unchanged) {
      if (outcome.error.isEmpty() ||
          outcome.error.contains(QStringLiteral("timed out"))) {
        outcome.error = QStringLiteral(
            "LibreOffice rejected the tracked-change decision without changing the document");
      }
    } else if (outcome.error.isEmpty() ||
               outcome.error.contains(QStringLiteral("timed out"))) {
      outcome.error = QString(
          "LibreOffice did not confirm Reject but Track; unsaved state remains protected "
          "(typeBefore=%1 size=%2->%3 sizeAction=%4 sizeId=%5 modAction=%6 modId=%7 "
          "receipt=%8 receiptSuccess=%9 expectedId=%10 preserved=%11 peersUnchanged=%12 "
          "addedInsert=%13 undo=%14->%15 redo=%16->%17 catalogue=%18)")
          .arg(targetTypeBefore)
          .arg(catalogueBefore.size())
          .arg(current.redlines.size())
          .arg(sizeCallbackAction, sizeCallbackId,
               modifiedCallbackAction, modifiedCallbackId)
          .arg(receiptObserved)
          .arg(receiptSucceeded)
          .arg(id)
          .arg(targetPreserved)
          .arg(peersUnchanged)
          .arg(addedInsert)
          .arg(undoBefore)
          .arg(undoAfter)
          .arg(redoBefore)
          .arg(redoAfter)
          .arg(current.error.isEmpty() ? QStringLiteral("valid")
                                       : current.error);
    }
    return outcome;
  }

  const bool callbackObserved =
      sizeCallbackAction == QStringLiteral("Remove") && sizeCallbackId == id;
  QVariantList expected;
  if (!bulk) {
    for (const auto &value : catalogueBefore) {
      if (value.toMap().value(QStringLiteral("id")).toString() != id)
        expected.append(value);
    }
  }
  const bool targetGone = catalogueValid &&
      (bulk ? current.redlines.isEmpty()
            : std::none_of(current.redlines.cbegin(), current.redlines.cend(),
                           [&](const QVariant &value) {
                             return value.toMap()
                                        .value(QStringLiteral("id"))
                                        .toString() == id;
                           }));
  const bool otherEntriesUnchanged =
      catalogueValid && strippedEntriesEqual(expected, current.redlines);

  // The pinned runtime returns success=false for a completed single decision.
  // The result callback is only a trailing boundary; native catalogue removal
  // and the exact history transition remain authoritative.
  const bool completionBoundary = (bulk || moveToNext)
      ? (receiptObserved && receiptSucceeded)
      : (callbackObserved || receiptObserved);
  const bool mutationConfirmed = completionBoundary && targetGone &&
      otherEntriesUnchanged && historyValid;

  bool navigationConfirmed = !moveToNext;
  if (moveToNext && mutationConfirmed) {
    if (nextId.isEmpty()) {
      navigationConfirmed = current.redlines.isEmpty();
    } else {
      const auto next = std::find_if(
          current.redlines.cbegin(), current.redlines.cend(),
          [&](const QVariant &value) {
            return value.toMap().value(QStringLiteral("id")).toString() ==
                nextId;
          });
      if (next != current.redlines.cend()) {
        outcome.nextId = nextId;
        outcome.nextTarget = redlineNavigationTarget(next->toMap());
        const auto near = outcome.nextTarget.adjusted(-1, -1, 1, 1);
        navigationConfirmed = outcome.nextTarget.height() > 0 &&
            currentRedlineId == nextId && nativeTextSelection.height() > 0 &&
            near.contains(nativeTextSelection.topLeft()) &&
            near.contains(nativeTextSelection.bottomRight());
      }
    }
  }

  outcome.decided = failure.isEmpty() && mutationConfirmed && navigationConfirmed;
  if (outcome.decided) {
    outcome.error.clear();
    return outcome;
  }

  outcome.unchanged = current.error.isEmpty() &&
      current.redlines == catalogueBefore && undoAfter == undoBefore &&
      redoAfter == redoBefore;
  if (outcome.unchanged) {
    if (outcome.error.isEmpty() ||
        outcome.error.contains(QStringLiteral("timed out"))) {
      outcome.error = QStringLiteral(
          "LibreOffice rejected the tracked-change decision without changing the document");
    }
  } else if (outcome.error.isEmpty() ||
             outcome.error.contains(QStringLiteral("timed out"))) {
    outcome.error = QString(
        "LibreOffice did not confirm the tracked-change decision; unsaved state remains protected "
        "(bulk=%1 moveToNext=%2 callback=%3 receipt=%4 receiptSuccess=%5 action=%6 callbackId=%7 "
        "expectedId=%8 nextId=%9 targetGone=%10 peersUnchanged=%11 navigation=%12 "
        "undo=%13->%14 redo=%15->%16 catalogue=%17)")
        .arg(bulk)
        .arg(moveToNext)
        .arg(callbackObserved)
        .arg(receiptObserved)
        .arg(receiptSucceeded)
        .arg(sizeCallbackAction, sizeCallbackId, id, nextId)
        .arg(targetGone)
        .arg(otherEntriesUnchanged)
        .arg(navigationConfirmed)
        .arg(undoBefore)
        .arg(undoAfter)
        .arg(redoBefore)
        .arg(redoAfter)
        .arg(current.error.isEmpty() ? QStringLiteral("valid") : current.error);
  }
  return outcome;
}

} // namespace lm

#include "ListStructureWorkerState.h"

#include "ListStructureActions.h"

#include <QTimer>

namespace lm {

ListStructureWorkerState::ListStructureWorkerState(QObject *parent)
    : QObject(parent), deadline(new QTimer(this)) {
  deadline->setSingleShot(true);
}

void ListStructureWorkerState::observeState(const QString &command,
                                            const QString &value) {
  if (command == QStringLiteral(".uno:DefaultBullet")) {
    const bool observed =
        value == QStringLiteral("true") || value == QStringLiteral("false");
    listBulletObserved = observed;
    listBullet = observed && value == QStringLiteral("true");
  } else if (command == QStringLiteral(".uno:DefaultNumbering")) {
    const bool observed =
        value == QStringLiteral("true") || value == QStringLiteral("false");
    listNumberingObserved = observed;
    listNumbering = observed && value == QStringLiteral("true");
  } else if (command == QStringLiteral(".uno:IncrementIndent")) {
    const bool observed = value == QStringLiteral("enabled") ||
        value == QStringLiteral("disabled");
    incrementIndentObserved = observed;
    incrementIndentEnabled = observed && value == QStringLiteral("enabled");
  } else if (command == QStringLiteral(".uno:DecrementIndent")) {
    const bool observed = value == QStringLiteral("enabled") ||
        value == QStringLiteral("disabled");
    decrementIndentObserved = observed;
    decrementIndentEnabled = observed && value == QStringLiteral("enabled");
  } else if (command == QStringLiteral(".uno:EditDoc")) {
    const bool observed = value == QStringLiteral("true") ||
        value == QStringLiteral("false") || value == QStringLiteral("disabled");
    editDocObserved = observed;
    editDocWritable = value == QStringLiteral("true");
  }
}

bool ListStructureWorkerState::commandAvailable(const QString &command) const {
  if (!isListStructureCommand(command) || !editDocObserved || !editDocWritable ||
      !inList())
    return false;
  if (isListPromoteStructureCommand(command))
    return decrementIndentObserved && decrementIndentEnabled;
  if (isListDemoteStructureCommand(command))
    return incrementIndentObserved && incrementIndentEnabled;
  return true;
}

void ListStructureWorkerState::begin(quint64 newIntent, quint64 newEpoch,
                                     quint64 newGeneration,
                                     const QString &newUno, int newUndoBefore,
                                     int newRedoBefore, int newCursorBefore,
                                     int newSelectionBefore,
                                     const QByteArray &newParagraphBefore) {
  intent = newIntent;
  epoch = newEpoch;
  contextGeneration = newGeneration;
  uno = newUno;
  undoBefore = newUndoBefore;
  redoBefore = newRedoBefore;
  cursorBefore = newCursorBefore;
  selectionBefore = newSelectionBefore;
  paragraphBefore = newParagraphBefore;
  receiptObserved = false;
  receiptWasModified = false;
}

void ListStructureWorkerState::clearTransaction() {
  deadline->stop();
  intent = 0;
  epoch = 0;
  contextGeneration = 0;
  uno.clear();
  undoBefore = -1;
  redoBefore = -1;
  cursorBefore = -1;
  selectionBefore = -1;
  paragraphBefore.clear();
  receiptObserved = false;
  receiptWasModified = false;
}

void ListStructureWorkerState::clearObservedState() {
  listBulletObserved = false;
  listBullet = false;
  listNumberingObserved = false;
  listNumbering = false;
  incrementIndentObserved = false;
  incrementIndentEnabled = false;
  decrementIndentObserved = false;
  decrementIndentEnabled = false;
  editDocObserved = false;
  editDocWritable = false;
}

void ListStructureWorkerState::resetAll() {
  clearTransaction();
  clearObservedState();
}

ListStructureDecision ListStructureWorkerState::resolve(
    bool documentAvailable, int undoAfter, int redoAfter,
    const QByteArray &paragraphAfter, int cursorAfter, int selectionAfter,
    const QString &failure) {
  ListStructureDecision decision;
  decision.error = failure;
  const bool deadlineExpired = failure.contains(QStringLiteral("timed out"));
  decision.applied = documentAvailable && failure.isEmpty() &&
      receiptObserved && isListStructureCommand(uno) && undoBefore >= 0 &&
      undoAfter == undoBefore + 1 && redoBefore >= 0 && redoAfter == 0;
  if (decision.applied) {
    decision.mutationStarted = true;
    decision.error.clear();
  } else if (!documentAvailable) {
    decision.mutationStarted = true;
    if (decision.error.isEmpty()) {
      decision.error = QStringLiteral(
          "List structure document context disappeared; unsaved state remains protected");
    }
  } else {
    decision.unchanged = !deadlineExpired && failure.isEmpty() &&
        receiptObserved && !receiptWasModified && undoBefore >= 0 &&
        undoAfter == undoBefore && redoBefore >= 0 &&
        redoAfter == redoBefore && paragraphAfter == paragraphBefore &&
        cursorAfter == cursorBefore && selectionAfter == selectionBefore;
    if (decision.unchanged) {
      decision.mutationStarted = false;
      decision.error = QStringLiteral(
          "LibreOffice left the list structure unchanged");
    } else {
      decision.mutationStarted = true;
      if (decision.error.isEmpty()) {
        decision.error = QStringLiteral(
            "LibreOffice did not confirm the list structure change; unsaved state remains protected");
      }
    }
  }
  clearTransaction();
  return decision;
}

} // namespace lm

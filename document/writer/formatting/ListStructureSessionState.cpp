#include "ListStructureSessionState.h"

#include "engine/writer/formatting/ListStructureActions.h"

#include <QTimer>

#include <limits>

namespace lm {

ListStructureSessionState::ListStructureSessionState(QObject *parent)
    : QObject(parent), deadline(new QTimer(this)) {
  deadline->setSingleShot(true);
}

bool ListStructureSessionState::observeState(const QString &command,
                                             const QString &value) {
  if (command == QStringLiteral(".uno:DefaultBullet")) {
    const bool observed =
        value == QStringLiteral("true") || value == QStringLiteral("false");
    const bool next = observed && value == QStringLiteral("true");
    if (listBulletObserved == observed && listBullet == next)
      return false;
    listBulletObserved = observed;
    listBullet = next;
    return true;
  }
  if (command == QStringLiteral(".uno:DefaultNumbering")) {
    const bool observed =
        value == QStringLiteral("true") || value == QStringLiteral("false");
    const bool next = observed && value == QStringLiteral("true");
    if (listNumberingObserved == observed && listNumbering == next)
      return false;
    listNumberingObserved = observed;
    listNumbering = next;
    return true;
  }
  if (command == QStringLiteral(".uno:IncrementIndent")) {
    const bool observed = value == QStringLiteral("enabled") ||
        value == QStringLiteral("disabled");
    const bool next = observed && value == QStringLiteral("enabled");
    if (incrementIndentObserved == observed && incrementIndentEnabled == next)
      return false;
    incrementIndentObserved = observed;
    incrementIndentEnabled = next;
    return true;
  }
  if (command == QStringLiteral(".uno:DecrementIndent")) {
    const bool observed = value == QStringLiteral("enabled") ||
        value == QStringLiteral("disabled");
    const bool next = observed && value == QStringLiteral("enabled");
    if (decrementIndentObserved == observed && decrementIndentEnabled == next)
      return false;
    decrementIndentObserved = observed;
    decrementIndentEnabled = next;
    return true;
  }
  if (command == QStringLiteral(".uno:EditDoc")) {
    const bool observed = value == QStringLiteral("true") ||
        value == QStringLiteral("false") || value == QStringLiteral("disabled");
    const bool next = value == QStringLiteral("true");
    if (editDocObserved == observed && editDocWritable == next)
      return false;
    editDocObserved = observed;
    editDocWritable = next;
    return true;
  }
  return false;
}

bool ListStructureSessionState::commandAvailable(const QString &command) const {
  if (!isListStructureCommand(command) || !editDocObserved || !editDocWritable ||
      !inList())
    return false;
  if (isListPromoteStructureCommand(command))
    return decrementIndentObserved && decrementIndentEnabled;
  if (isListDemoteStructureCommand(command))
    return incrementIndentObserved && incrementIndentEnabled;
  return true;
}

void ListStructureSessionState::reserve(quint64 newGeneration,
                                        const QString &newUno, bool dirty,
                                        bool confirmedDirty,
                                        bool validatedHistory,
                                        const QString &reason) {
  intent = std::numeric_limits<quint64>::max();
  contextGeneration = newGeneration;
  uno = newUno;
  wasDirty = dirty;
  wasConfirmedDirty = confirmedDirty;
  hadValidatedHistory = validatedHistory;
  previousDirtyReason = reason;
  noMutationObserved = false;
}

void ListStructureSessionState::begin(quint64 newIntent, quint64 newGeneration,
                                      const QString &newUno, bool dirty,
                                      bool confirmedDirty,
                                      bool validatedHistory,
                                      const QString &reason) {
  intent = newIntent;
  contextGeneration = newGeneration;
  uno = newUno;
  wasDirty = dirty;
  wasConfirmedDirty = confirmedDirty;
  hadValidatedHistory = validatedHistory;
  previousDirtyReason = reason;
  noMutationObserved = false;
  error.clear();
}

bool ListStructureSessionState::matches(quint64 candidateIntent,
                                        quint64 candidateGeneration,
                                        const QString &candidateUno) const {
  return candidateIntent != 0 && candidateIntent == intent &&
      candidateGeneration == contextGeneration && candidateUno == uno;
}

void ListStructureSessionState::clearPending() {
  deadline->stop();
  intent = 0;
  contextGeneration = 0;
  uno.clear();
  wasDirty = false;
  wasConfirmedDirty = false;
  hadValidatedHistory = false;
  previousDirtyReason.clear();
  noMutationObserved = false;
}

void ListStructureSessionState::clearObservedState() {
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

void ListStructureSessionState::quarantine(quint64 candidateIntent,
                                           const QString &problem) {
  if (candidateIntent != 0)
    quarantinedIntent = candidateIntent;
  clearPending();
  blocked = true;
  error = problem;
}

void ListStructureSessionState::failDisconnected(const QString &problem) {
  if (intent != 0)
    quarantinedIntent = intent;
  clearPending();
  clearObservedState();
  blocked = true;
  error = problem;
}

void ListStructureSessionState::resetAll() {
  clearPending();
  clearObservedState();
  quarantinedIntent = 0;
  blocked = false;
  error.clear();
}

} // namespace lm

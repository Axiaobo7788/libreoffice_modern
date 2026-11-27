#include "ImageArrangeSessionState.h"

#include "engine/ImageActions.h"

#include <QTimer>

#include <limits>

namespace lm {

ImageArrangeSessionState::ImageArrangeSessionState(QObject *parent)
    : QObject(parent), deadline(new QTimer(this)) {
  deadline->setSingleShot(true);
}

void ImageArrangeSessionState::observeState(const QString &command,
                                            const QString &value) {
  if (!isImageArrangeCommand(command))
    return;
  if (value == QStringLiteral("enabled"))
    enabledCommands.insert(command);
  else
    enabledCommands.remove(command);
}

void ImageArrangeSessionState::clearEnabled() { enabledCommands.clear(); }

void ImageArrangeSessionState::reserve(quint64 newGeneration,
                                       const QString &newId,
                                       const QString &newUno, bool dirty,
                                       bool confirmedDirty,
                                       bool validatedHistory,
                                       const QString &reason) {
  intent = std::numeric_limits<quint64>::max();
  generation = newGeneration;
  id = newId;
  uno = newUno;
  wasDirty = dirty;
  wasConfirmedDirty = confirmedDirty;
  hadValidatedHistory = validatedHistory;
  previousDirtyReason = reason;
  noMutationObserved = false;
}

void ImageArrangeSessionState::begin(quint64 newIntent, quint64 newGeneration,
                                     const QString &newId,
                                     const QString &newUno, bool dirty,
                                     bool confirmedDirty, bool validatedHistory,
                                     const QString &reason) {
  intent = newIntent;
  generation = newGeneration;
  id = newId;
  uno = newUno;
  wasDirty = dirty;
  wasConfirmedDirty = confirmedDirty;
  hadValidatedHistory = validatedHistory;
  previousDirtyReason = reason;
  noMutationObserved = false;
  error.clear();
}

bool ImageArrangeSessionState::matches(quint64 candidateIntent,
                                       quint64 candidateGeneration,
                                       const QString &candidateId,
                                       const QString &candidateUno) const {
  return candidateIntent != 0 && candidateIntent == intent &&
      candidateGeneration == generation && candidateId == id &&
      candidateUno == uno;
}

void ImageArrangeSessionState::clearPending() {
  deadline->stop();
  intent = 0;
  generation = 0;
  id.clear();
  uno.clear();
  wasDirty = false;
  wasConfirmedDirty = false;
  hadValidatedHistory = false;
  previousDirtyReason.clear();
  noMutationObserved = false;
}

void ImageArrangeSessionState::finish(const QString &newError, bool isBlocked) {
  if (isBlocked && intent != 0)
    quarantinedIntent = intent;
  clearPending();
  error = newError;
  blocked = isBlocked;
}

void ImageArrangeSessionState::quarantine(quint64 candidateIntent,
                                          const QString &problem) {
  if (candidateIntent != 0)
    quarantinedIntent = candidateIntent;
  clearPending();
  blocked = true;
  error = problem;
}

void ImageArrangeSessionState::failDisconnected(const QString &newError) {
  if (intent != 0)
    quarantinedIntent = intent;
  clearPending();
  clearEnabled();
  blocked = true;
  error = newError;
}

void ImageArrangeSessionState::resetAll() {
  clearPending();
  clearEnabled();
  quarantinedIntent = 0;
  blocked = false;
  error.clear();
}

} // namespace lm

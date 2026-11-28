#include "ImageAlignSessionState.h"

#include "engine/ImageActions.h"

#include <QTimer>

#include <limits>

namespace lm {

ImageAlignSessionState::ImageAlignSessionState(QObject *parent)
    : QObject(parent), deadline(new QTimer(this)) {
  deadline->setSingleShot(true);
}

void ImageAlignSessionState::observeState(const QString &command,
                                          const QString &value) {
  if (!isImageHorizontalAlignCommand(command))
    return;
  if (value == QStringLiteral("true"))
    checkedCommands.insert(command);
  else
    checkedCommands.remove(command);
}

bool ImageAlignSessionState::isChecked(const QString &command) const {
  return isImageHorizontalAlignCommand(command) &&
         checkedCommands.contains(command);
}

void ImageAlignSessionState::clearChecked() { checkedCommands.clear(); }

void ImageAlignSessionState::reserve(quint64 newGeneration,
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

void ImageAlignSessionState::begin(quint64 newIntent, quint64 newGeneration,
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

bool ImageAlignSessionState::matches(quint64 candidateIntent,
                                     quint64 candidateGeneration,
                                     const QString &candidateId,
                                     const QString &candidateUno) const {
  return candidateIntent != 0 && candidateIntent == intent &&
      candidateGeneration == generation && candidateId == id &&
      candidateUno == uno;
}

void ImageAlignSessionState::clearPending() {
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

void ImageAlignSessionState::finish(const QString &newError, bool isBlocked) {
  if (isBlocked && intent != 0)
    quarantinedIntent = intent;
  clearPending();
  error = newError;
  blocked = isBlocked;
}

void ImageAlignSessionState::quarantine(quint64 candidateIntent,
                                        const QString &problem) {
  if (candidateIntent != 0)
    quarantinedIntent = candidateIntent;
  clearPending();
  blocked = true;
  error = problem;
}

void ImageAlignSessionState::failDisconnected(const QString &newError) {
  if (intent != 0)
    quarantinedIntent = intent;
  clearPending();
  clearChecked();
  blocked = true;
  error = newError;
}

void ImageAlignSessionState::resetAll() {
  clearPending();
  clearChecked();
  quarantinedIntent = 0;
  blocked = false;
  error.clear();
}

} // namespace lm

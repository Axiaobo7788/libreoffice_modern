#include "SectionSessionState.h"

#include <QTimer>

namespace lm {

SectionSessionState::SectionSessionState(QObject *parent) : QObject(parent) {
  insertionDeadline = new QTimer(this);
  insertionDeadline->setSingleShot(true);
  renameDeadline = new QTimer(this);
  renameDeadline->setSingleShot(true);
  removalDeadline = new QTimer(this);
  removalDeadline->setSingleShot(true);
}

void SectionSessionState::resetInsertion() {
  insertionDeadline->stop();
  insertionPending = false;
  insertionIntent = 0;
  insertionName.clear();
}

bool SectionSessionState::matchesInsertion(quint64 candidateIntent,
                                           const QString &name) const {
  return candidateIntent && candidateIntent == insertionIntent &&
      name == insertionName;
}

void SectionSessionState::finishInsertion(const QString &error,
                                          bool blocked) {
  resetInsertion();
  insertionError = error;
  insertionBlocked = blocked;
}

void SectionSessionState::resetRename() {
  renameDeadline->stop();
  renameIntent = 0;
  renameName.clear();
}

void SectionSessionState::resetRemoval() {
  removalDeadline->stop();
  removalIntent = 0;
}

bool SectionSessionState::matchesRename(quint64 candidateIntent) const {
  return candidateIntent && candidateIntent == renameIntent;
}

bool SectionSessionState::matchesRemoval(quint64 candidateIntent) const {
  return candidateIntent && candidateIntent == removalIntent;
}

void SectionSessionState::failDisconnected(const QString &error) {
  resetInsertion();
  resetRename();
  resetRemoval();
  enabled = renameEnabled = false;
  insertionBlocked = renameBlocked = removalBlocked = true;
  insertionError = renameError = removalError = error;
}

void SectionSessionState::resetAll() {
  resetInsertion();
  resetRename();
  resetRemoval();
  enabled = insertionBlocked = renameEnabled = renameBlocked =
      removalBlocked = false;
  insertionError.clear();
  renameError.clear();
  removalError.clear();
}

} // namespace lm

#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>

class QTimer;

namespace lm {

struct SectionInsertionDecision {
  bool inserted = false;
  bool unchanged = false;
  QString error;
};

struct SectionRenameDecision {
  bool renamed = false;
  bool unchanged = false;
  QString error;
};

struct SectionRemovalDecision {
  bool removed = false;
  bool unchanged = false;
  bool mutationStarted = false;
  QString error;
};

// Owns section-local insertion and native dialog transaction state. Shared
// Core/document lifetime and dirty/history authority stay in LibreOfficeWorker.
class SectionWorkerState final : public QObject {
public:
  explicit SectionWorkerState(QObject *parent);

  void resetInsertion();
  void resetRename();
  void resetRemoval();
  void resetAll();

  SectionInsertionDecision resolveInsertion(
      int undoAfter, int redoAfter, const QByteArray &paragraphAfter,
      int cursorAfter, int selectionAfter);
  SectionRenameDecision resolveRename(
      bool documentAvailable, int undoAfter, int redoAfter,
      const QByteArray &paragraphAfter, int cursorAfter, int selectionAfter,
      const QString &failure);
  SectionRemovalDecision resolveRemoval(
      bool documentAvailable, int undoAfter, int redoAfter,
      const QByteArray &paragraphAfter, int cursorAfter, int selectionAfter,
      const QString &failure);

  bool enabled = false;
  bool receiptPending = false;
  bool receiptSuccess = false;
  QString pendingName;
  QString actualName;
  quint64 intent = 0;
  int undoBefore = -1;
  int redoBefore = -1;
  int cursorBefore = -1;
  int selectionBefore = -1;
  QByteArray paragraphBefore;

  bool renameEnabled = false;
  QString renamePreviousName;
  QString renameRequestedName;
  quint64 renameIntent = 0;
  quint64 renameWindowId = 0;
  int renameUndoBefore = -1;
  int renameRedoBefore = -1;
  int renameCursorBefore = -1;
  int renameSelectionBefore = -1;
  QByteArray renameParagraphBefore;
  bool renameResponseSent = false;
  bool renameDialogClosed = false;
  bool renameFinishQueued = false;
  QTimer *renameDeadline = nullptr;

  QString removalPreviousName;
  QString removalRejection;
  quint64 removalIntent = 0;
  quint64 removalWindowId = 0;
  int removalUndoBefore = -1;
  int removalRedoBefore = -1;
  int removalCursorBefore = -1;
  int removalSelectionBefore = -1;
  QByteArray removalParagraphBefore;
  bool removalRemoveSent = false;
  bool removalCancelSent = false;
  bool removalEmptyTreeObserved = false;
  bool removalOkSent = false;
  bool removalDialogClosed = false;
  bool removalNativeDisabledObserved = false;
  bool removalFinishQueued = false;
  bool removalPhaseAmbiguous = false;
  QTimer *removalDeadline = nullptr;
};

} // namespace lm

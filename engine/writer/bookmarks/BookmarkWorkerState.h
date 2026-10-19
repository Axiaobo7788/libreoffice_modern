#pragma once

#include <QByteArray>
#include <QObject>
#include <QRectF>
#include <QString>
#include <QStringList>

class QTimer;

namespace lm {

struct BookmarkInsertionDecision {
  bool inserted = false;
  bool unchanged = false;
  QString error;
};

struct BookmarkDeletionDecision {
  bool deleted = false;
  bool unchanged = false;
  bool mutationStarted = false;
  QString error;
};

// Owns the native bookmark operation state. LibreOfficeWorker remains the
// document/Core coordinator and supplies native observations, while this
// object owns bookmark-local request identity, history fences and deadlines.
class BookmarkWorkerState final : public QObject {
public:
  explicit BookmarkWorkerState(QObject *parent);

  void resetInsertion();
  void resetNavigation();
  void resetDeletion();
  void resetAll();

  BookmarkInsertionDecision resolveInsertion(
      const QStringList &currentCatalogue, const QString &catalogueError,
      int undoAfter, const QByteArray &paragraphAfter, int cursorAfter,
      int selectionAfter);
  BookmarkDeletionDecision resolveDeletion(
      const QStringList &currentCatalogue, const QString &catalogueError,
      int undoAfter, int redoAfter);

  bool enabled = false;
  bool receiptPending = false;
  QString pendingName;
  quint64 intent = 0;
  int undoBefore = -1;
  int cursorBefore = -1;
  int selectionBefore = -1;
  QByteArray paragraphBefore;

  QStringList catalogue;
  quint64 catalogueGeneration = 0;
  bool catalogueRefreshPending = false;
  bool catalogueRefreshAgain = false;

  quint64 navigationTicket = 0;
  QString navigationName;
  quint64 navigationGeneration = 0;
  QByteArray navigationParagraphBefore;
  int navigationCursorBefore = -1;
  int navigationPageBefore = 0;
  QRectF navigationCaretBefore;
  int navigationUndoBefore = -1;
  int navigationRedoBefore = -1;
  bool navigationReceiptObserved = false;
  QTimer *navigationDeadline = nullptr;

  quint64 deletionIntent = 0;
  QString deletionName;
  quint64 deletionGeneration = 0;
  QStringList deletionCatalogueBefore;
  int deletionUndoBefore = -1;
  int deletionRedoBefore = -1;
  bool deletionReceiptObserved = false;
  QTimer *deletionDeadline = nullptr;
};

} // namespace lm

#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>

class QTimer;

namespace lm {

struct ListStructureDecision {
  bool applied = false;
  bool unchanged = false;
  bool mutationStarted = false;
  QString error;
};

// Owns list-structure worker transaction state, observed native list/indent/edit
// STATE_CHANGED gates, and pure postcondition resolution while LibreOfficeWorker
// retains shared document, history, and text-context authority.
class ListStructureWorkerState final : public QObject {
public:
  explicit ListStructureWorkerState(QObject *parent);

  bool pending() const { return intent != 0; }
  void observeState(const QString &command, const QString &value);
  bool inList() const {
    return listBulletObserved && listNumberingObserved &&
        (listBullet || listNumbering);
  }
  bool commandAvailable(const QString &command) const;
  void begin(quint64 newIntent, quint64 newEpoch, quint64 newGeneration,
             const QString &newUno, int newUndoBefore, int newRedoBefore,
             int newCursorBefore, int newSelectionBefore,
             const QByteArray &newParagraphBefore);
  void clearTransaction();
  void clearObservedState();
  void resetAll();
  ListStructureDecision resolve(bool documentAvailable, int undoAfter,
                                int redoAfter, const QByteArray &paragraphAfter,
                                int cursorAfter, int selectionAfter,
                                const QString &failure);

  bool listBulletObserved = false;
  bool listBullet = false;
  bool listNumberingObserved = false;
  bool listNumbering = false;
  bool incrementIndentObserved = false;
  bool incrementIndentEnabled = false;
  bool decrementIndentObserved = false;
  bool decrementIndentEnabled = false;
  bool editDocObserved = false;
  bool editDocWritable = false;

  quint64 intent = 0;
  quint64 epoch = 0;
  quint64 contextGeneration = 0;
  QString uno;
  int undoBefore = -1;
  int redoBefore = -1;
  int cursorBefore = -1;
  int selectionBefore = -1;
  QByteArray paragraphBefore;
  bool receiptObserved = false;
  bool receiptWasModified = false;
  QTimer *deadline = nullptr;
};

} // namespace lm

#pragma once

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QSize>
#include <QString>

class QTimer;

namespace lm {

struct TableDistributeRowsDecision {
  bool applied = false;
  bool unchanged = false;
  bool mutationStarted = false;
  QString error;
};

// Owns Distribute Rows Evenly worker transaction state, bounded multi-row
// table-selection eligibility tracking, and pure postcondition resolution while
// LibreOfficeWorker retains shared document, history, and table-stack authority.
class TableDistributeRowsWorkerState final : public QObject {
public:
  enum class SelectionSource {
    None,
    TypedTableSelection, // Verified .uno:SelectTable or .uno:EntireColumn (rows >= 2)
    MultiRowFocusSpan,   // Same-table LOK_SELTYPE_TEXT with anchorRow != currentRow
  };

  explicit TableDistributeRowsWorkerState(QObject *parent);

  bool pending() const { return intent != 0; }

  // Multi-row table selection tracking (pure, deterministic, zero false positives):
  void observeTableContextUpdate(const QList<QSize> &tableStack, int row,
                                 int column, bool sameTable, int selectionType);
  void observeTypedTableSelection(const QString &command,
                                  const QList<QSize> &tableStack, int row,
                                  int column, bool succeeded);
  void observeSelectionState(int selectionType, const QList<QSize> &tableStack,
                             int row, int column);
  void onPointerPress(const QList<QSize> &tableStack, int row, int column);
  bool multiRowSelectionActive(int selectionType,
                               const QList<QSize> &tableStack, int row) const;
  void clearSelectionTracking();

  // Transaction lifecycle:
  void begin(quint64 newIntent, quint64 newEpoch, quint64 newGeneration,
             int newUndoBefore, int newRedoBefore, int newCursorBefore,
             int newSelectionBefore, int newRowBefore, int newColumnBefore,
             int newRowsBefore, int newColumnsBefore,
             const QByteArray &newParagraphBefore);
  void clearTransaction();
  void resetAll();

  // Challenge-1-compliant postcondition resolver:
  TableDistributeRowsDecision resolve(
      bool documentAvailable, int undoAfter, int redoAfter,
      const QByteArray &paragraphAfter, int cursorAfter, int selectionAfter,
      int tableStackSizeAfter, int tableRowAfter, int tableColumnAfter,
      int tableRowsAfter, int tableColumnsAfter, quint64 tableGenerationAfter,
      const QString &failure);

  // Selection eligibility state:
  SelectionSource selectionSource = SelectionSource::None;
  bool anchorValid = false;
  int anchorRow = -1;
  int currentRow = -1;
  int currentColumn = -1;
  int tableRows = 0;
  int tableColumns = 0;

  // Transaction state:
  quint64 intent = 0;
  quint64 epoch = 0;
  quint64 contextGeneration = 0;
  int undoBefore = -1;
  int redoBefore = -1;
  int cursorBefore = -1;
  int selectionBefore = -1;
  int rowBefore = -1;
  int columnBefore = -1;
  int rowsBefore = 0;
  int columnsBefore = 0;
  QByteArray paragraphBefore;
  bool receiptObserved = false;
  bool receiptSuccess = false;
  bool receiptWasModified = false;
  QTimer *deadline = nullptr;
};

} // namespace lm

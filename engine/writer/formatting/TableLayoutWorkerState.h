#pragma once

#include "TableLayoutCellContext.h"
#include "TableLayoutTransaction.h"

#include <QObject>
#include <QTimer>

namespace lm {

class TableLayoutWorkerState final : public QObject {
public:
  explicit TableLayoutWorkerState(QObject *parent)
      : QObject(parent), deadline(new QTimer(this)) {
    deadline->setSingleShot(true);
  }

  bool pending() const {
    return transaction.phase() != TableLayoutTransaction::Phase::Idle;
  }

  void reset() {
    deadline->stop();
    cell.reset();
    original.reset();
    transaction.reset();
    alignment = TableHorizontalAlignment::Automatic;
    width = column = undoBefore = redoBefore = -1;
    phaseStepPending = false;
    failure.clear();
  }

  TableLayoutTransaction transaction;
  std::optional<TableLayoutCellContext> cell;
  std::optional<TableLayoutSnapshot> original;
  TableHorizontalAlignment alignment = TableHorizontalAlignment::Automatic;
  int width = -1;
  int column = -1;
  int undoBefore = -1;
  int redoBefore = -1;
  bool phaseStepPending = false;
  QString failure;
  QTimer *deadline;
};

} // namespace lm

#pragma once

#include <QObject>
#include <QSet>
#include <QString>

class QTimer;

namespace lm {

// Owns selected-image Arrange (Z-order) worker transaction and native
// STATE_CHANGED availability state while LibreOfficeWorker retains shared
// document, history, and graphic-selection authority.
class ImageArrangeWorkerState final : public QObject {
public:
  explicit ImageArrangeWorkerState(QObject *parent);

  bool pending() const { return intent != 0; }
  void observeState(const QString &command, const QString &value);
  void clearEnabled();
  void begin(quint64 newIntent, quint64 newEpoch, quint64 newGeneration,
             const QString &newId, const QString &newUno, int undoCount,
             int redoCount);
  void clearTransaction();
  void resetAll();

  QSet<QString> enabledCommands;
  quint64 intent = 0;
  quint64 epoch = 0;
  quint64 generation = 0;
  QString id;
  QString uno;
  int undoBefore = -1;
  int redoBefore = -1;
  bool receiptObserved = false;
  QTimer *deadline = nullptr;
};

} // namespace lm

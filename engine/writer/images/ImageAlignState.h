#pragma once

#include <QObject>
#include <QSet>
#include <QString>

class QTimer;

namespace lm {

// Owns selected-image Align Objects worker transaction and horizontal
// STATE_CHANGED checked state while LibreOfficeWorker retains shared
// document, history, and graphic-selection authority.
class ImageAlignWorkerState final : public QObject {
public:
  explicit ImageAlignWorkerState(QObject *parent);

  bool pending() const { return intent != 0; }
  void observeState(const QString &command, const QString &value);
  bool isChecked(const QString &command) const;
  void clearChecked();
  void begin(quint64 newIntent, quint64 newEpoch, quint64 newGeneration,
             const QString &newId, const QString &newUno, int undoCount,
             int redoCount);
  void clearTransaction();
  void resetAll();

  QSet<QString> checkedCommands;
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

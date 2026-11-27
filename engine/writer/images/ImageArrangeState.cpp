#include "ImageArrangeState.h"

#include "engine/ImageActions.h"

#include <QTimer>

namespace lm {

ImageArrangeWorkerState::ImageArrangeWorkerState(QObject *parent)
    : QObject(parent), deadline(new QTimer(this)) {
  deadline->setSingleShot(true);
}

void ImageArrangeWorkerState::observeState(const QString &command,
                                           const QString &value) {
  if (!isImageArrangeCommand(command))
    return;
  if (value == QStringLiteral("enabled"))
    enabledCommands.insert(command);
  else
    enabledCommands.remove(command);
}

void ImageArrangeWorkerState::clearEnabled() { enabledCommands.clear(); }

void ImageArrangeWorkerState::begin(quint64 newIntent, quint64 newEpoch,
                                    quint64 newGeneration, const QString &newId,
                                    const QString &newUno, int undoCount,
                                    int redoCount) {
  intent = newIntent;
  epoch = newEpoch;
  generation = newGeneration;
  id = newId;
  uno = newUno;
  undoBefore = undoCount;
  redoBefore = redoCount;
  receiptObserved = false;
}

void ImageArrangeWorkerState::clearTransaction() {
  deadline->stop();
  intent = 0;
  epoch = 0;
  generation = 0;
  id.clear();
  uno.clear();
  undoBefore = -1;
  redoBefore = -1;
  receiptObserved = false;
}

void ImageArrangeWorkerState::resetAll() {
  clearTransaction();
  clearEnabled();
}

} // namespace lm

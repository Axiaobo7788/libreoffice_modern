#include "ImageAlignState.h"

#include "engine/ImageActions.h"

#include <QTimer>

namespace lm {

ImageAlignWorkerState::ImageAlignWorkerState(QObject *parent)
    : QObject(parent), deadline(new QTimer(this)) {
  deadline->setSingleShot(true);
}

void ImageAlignWorkerState::observeState(const QString &command,
                                         const QString &value) {
  if (!isImageHorizontalAlignCommand(command))
    return;
  if (value == QStringLiteral("true"))
    checkedCommands.insert(command);
  else
    checkedCommands.remove(command);
}

bool ImageAlignWorkerState::isChecked(const QString &command) const {
  return isImageHorizontalAlignCommand(command) &&
         checkedCommands.contains(command);
}

void ImageAlignWorkerState::clearChecked() { checkedCommands.clear(); }

void ImageAlignWorkerState::begin(quint64 newIntent, quint64 newEpoch,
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

void ImageAlignWorkerState::clearTransaction() {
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

void ImageAlignWorkerState::resetAll() {
  clearTransaction();
  clearChecked();
}

} // namespace lm

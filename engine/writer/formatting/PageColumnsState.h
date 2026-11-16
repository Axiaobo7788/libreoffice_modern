#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QVariantMap>

class QTimer;

namespace lm {

QVariantMap pageColumnsDialogData(const QJsonObject &dialog,
                                  QString *error = nullptr);
bool pageColumnsDataValid(const QVariantMap &data);
bool pageColumnsValuesEqual(const QVariantMap &left,
                            const QVariantMap &right);
QByteArray pageColumnsDialogAction(int count);

class PageColumnsWorkerState final : public QObject {
public:
  explicit PageColumnsWorkerState(QObject *parent);
  void reset();

  enum class Phase { None, Prepare, Mutate, Readback };

  quint64 ticket = 0;
  quint64 intent = 0;
  quint64 contextGeneration = 0;
  quint64 windowId = 0;
  QVariantMap data;
  QVariantMap expected;
  QVariantMap target;
  QByteArray paragraphBefore;
  int undoBefore = -1;
  int redoBefore = -1;
  int cursorBefore = -1;
  int selectionBefore = -1;
  bool mutationStarted = false;
  bool responseSent = false;
  bool dialogClosed = false;
  bool finishQueued = false;
  Phase phase = Phase::None;
  QTimer *deadline = nullptr;
};

} // namespace lm

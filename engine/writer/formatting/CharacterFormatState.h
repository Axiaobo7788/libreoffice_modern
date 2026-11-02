#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QVariantMap>

class QTimer;

namespace lm {

QVariantMap characterFormatDialogData(const QJsonObject &dialog,
                                      QString *error = nullptr);
bool characterFormatDataValid(const QVariantMap &data);
bool characterFormatCataloguesEqual(const QVariantMap &left,
                                    const QVariantMap &right);
bool characterFormatValuesEqual(const QVariantMap &left,
                                const QVariantMap &right);
QList<QByteArray> characterFormatDialogActions(const QVariantMap &expected,
                                                const QVariantMap &target);

class CharacterFormatWorkerState final : public QObject {
public:
  explicit CharacterFormatWorkerState(QObject *parent);
  void reset();

  enum class Phase { None, Prepare, Mutate, Readback };

  quint64 ticket = 0;
  quint64 intent = 0;
  quint64 contextGeneration = 0;
  quint64 windowId = 0;
  QVariantMap data;
  QVariantMap expected;
  QVariantMap target;
  QList<QByteArray> actions;
  QByteArray paragraphBefore;
  int actionIndex = 0;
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

#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QVariantMap>

class QTimer;

namespace lm {

QVariantMap paragraphIndentDialogData(const QJsonObject &dialog,
                                      QString *error = nullptr);
bool paragraphIndentDataValid(const QVariantMap &data);
bool paragraphIndentValuesEqual(const QVariantMap &left,
                                const QVariantMap &right);
QByteArray paragraphIndentArguments(const QVariantMap &data);

class ParagraphIndentWorkerState final : public QObject {
public:
  explicit ParagraphIndentWorkerState(QObject *parent);
  void reset();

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
  bool readback = false;
  bool responseSent = false;
  bool dialogClosed = false;
  bool finishQueued = false;
  QTimer *deadline = nullptr;
};

} // namespace lm

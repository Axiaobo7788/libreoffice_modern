#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QVariantList>
#include <QVariantMap>

class QTimer;

namespace lm {

QVariantMap thesaurusDialogData(const QJsonObject &dialog,
                                QString *error = nullptr);
bool thesaurusDialogDataValid(const QVariantMap &data);

class ThesaurusWorkerState final : public QObject {
public:
  explicit ThesaurusWorkerState(QObject *parent);
  void reset();

  quint64 ticket = 0;
  quint64 intent = 0;
  quint64 contextGeneration = 0;
  quint64 windowId = 0;
  QVariantMap data;
  QByteArray expectedIdentity;
  QString expectedAlternative;
  int expectedNativeRow = -1;
  int undoBefore = -1;
  int redoBefore = -1;
  bool responseSent = false;
  bool dialogClosed = false;
  bool mutationStarted = false;
  bool finishQueued = false;
  QTimer *deadline = nullptr;
};

} // namespace lm

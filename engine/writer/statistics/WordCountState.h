#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVariantMap>
#include <optional>

class QTimer;

namespace lm {

class WordCountUpdates {
public:
  WordCountUpdates(quint64 window, QVariantMap values);
  std::optional<QVariantMap> update(const QJsonObject &event);

private:
  quint64 m_window;
  QVariantMap m_values;
  QVariantMap m_pending;
  int m_received = 0;
};

// Owns one native child window and the transaction that opened it.
class WordCountWorkerState final : public QObject {
public:
  explicit WordCountWorkerState(QObject *parent);
  void reset();

  enum class Phase { Opening, Live, Closing };
  Phase phase = Phase::Opening;
  quint64 ticket = 0;
  quint64 contextGeneration = 0;
  quint64 windowId = 0;
  int snapshotView = -1;
  int undoBefore = -1;
  int redoBefore = -1;
  QVariantMap data;
  bool wantLive = false;
  bool responseSent = false;
  bool dialogClosed = false;
  bool finishQueued = false;
  std::optional<WordCountUpdates> updates;
  QTimer *deadline;
};

} // namespace lm

#pragma once

#include <QObject>
#include <QString>

class QTimer;

namespace lm {

// Owns only the bounded Update Selected Field observation and request
// lifecycle. DocumentSession retains epoch, document and rendering authority.
class CurrentFieldUpdateSessionState final : public QObject {
public:
  explicit CurrentFieldUpdateSessionState(QObject *parent);

  void observe(bool isAvailable, quint64 contextGeneration);
  quint64 begin(quint64 contextGeneration);
  bool matches(quint64 candidateTicket,
               quint64 candidateContextGeneration) const;
  void finish(const QString &problem, bool quarantine);
  void failDisconnected(const QString &problem);
  void resetAll();

  quint64 nextTicket = 0;
  quint64 ticket = 0;
  quint64 generation = 0;
  quint64 observedGeneration = 0;
  bool observedAvailable = false;
  bool blocked = false;
  QString error;
  QTimer *deadline = nullptr;
};

} // namespace lm

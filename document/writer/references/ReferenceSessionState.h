#pragma once

#include <QObject>
#include <QString>

class QTimer;

namespace lm {

// Session-side cross-reference coordinator state. Shared document lifecycle,
// edit authority and recovery remain in DocumentSession.
class ReferenceSessionState final : public QObject {
public:
  explicit ReferenceSessionState(QObject *parent);

  void begin(quint64 requestIntent, quint64 generation,
             const QString &bookmarkTarget);
  bool matches(quint64 requestIntent, quint64 generation,
               const QString &bookmarkTarget) const;
  void finish(const QString &problem, bool block);
  void failDisconnected(const QString &problem);
  void resetAll();

  bool enabled = false;
  bool pending = false;
  bool blocked = false;
  quint64 intent = 0;
  quint64 contextGeneration = 0;
  QString target;
  QString error;
  QTimer *deadline = nullptr;
};

} // namespace lm

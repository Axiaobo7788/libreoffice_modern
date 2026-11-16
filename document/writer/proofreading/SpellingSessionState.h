#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>

class QTimer;

namespace lm {

// Owns the session-side transaction state for the bounded spelling dialog.
// DocumentSession remains the document/epoch/dirty authority and supplies the
// shared lifecycle decisions; this object owns only spelling-local request,
// preparation, mutation and reset state.
class SpellingSessionState final : public QObject {
public:
  explicit SpellingSessionState(QObject *parent);

  bool pending() const { return ticket || intent; }
  void resetTransaction();
  void resetAll();

  quint64 nextTicket = 0;
  quint64 ticket = 0;
  quint64 contextGeneration = 0;
  quint64 preparedTicket = 0;
  quint64 preparedContextGeneration = 0;
  QVariantMap preparedData;
  quint64 intent = 0;
  quint64 preparationTicket = 0;
  quint64 pendingContextGeneration = 0;
  bool wasDirty = false;
  bool wasConfirmedDirty = false;
  bool validatedHistoryBoundary = false;
  QString dirtyReason;
  QString error;
  bool blocked = false;
  QTimer *deadline = nullptr;
};

} // namespace lm

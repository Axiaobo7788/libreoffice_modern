#pragma once

#include <QObject>
#include <QString>

class QTimer;

namespace lm {

// Owns Distribute Rows Evenly request, quarantine, dirty/history snapshot, and
// observed multi-row selection state for DocumentSession while the session
// retains shared lifecycle, dirty, history, and table context authority.
class TableDistributeRowsSessionState final : public QObject {
public:
  explicit TableDistributeRowsSessionState(QObject *parent);

  bool pending() const { return intent != 0; }
  bool isQuarantined(quint64 candidate) const {
    return quarantinedIntent != 0 && candidate == quarantinedIntent;
  }
  void reserve(quint64 generation, bool dirty, bool confirmedDirty,
               bool validatedHistory, const QString &reason);
  bool matches(quint64 candidateIntent, quint64 candidateGeneration) const {
    return candidateIntent != 0 && candidateIntent == intent &&
        candidateGeneration == contextGeneration;
  }
  void clearPending();
  void clearObservedState();
  void quarantine(quint64 candidateIntent, const QString &problem);
  void failDisconnected(const QString &problem);
  void resetAll();

  bool multiRowSelected = false;
  quint64 intent = 0;
  quint64 contextGeneration = 0;
  bool wasDirty = false;
  bool wasConfirmedDirty = false;
  bool hadValidatedHistory = false;
  bool noMutationObserved = false;
  QString dirtyReason;
  quint64 quarantinedIntent = 0;
  bool blocked = false;
  QString error;
  QTimer *deadline = nullptr;
};

} // namespace lm

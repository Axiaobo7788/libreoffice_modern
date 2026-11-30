#pragma once

#include <QObject>
#include <QString>

class QTimer;

namespace lm {

// Owns list-structure request, quarantine, dirty/history snapshot, and
// observed native STATE_CHANGED gates for DocumentSession while the session
// retains shared lifecycle, dirty, history, and text-context authority.
class ListStructureSessionState final : public QObject {
public:
  explicit ListStructureSessionState(QObject *parent);

  bool pending() const { return intent != 0; }
  bool isQuarantined(quint64 candidate) const {
    return quarantinedIntent != 0 && candidate == quarantinedIntent;
  }
  bool observeState(const QString &command, const QString &value);
  bool inList() const {
    return listBulletObserved && listNumberingObserved &&
        (listBullet || listNumbering);
  }
  bool commandAvailable(const QString &command) const;
  void reserve(quint64 newGeneration, const QString &newUno, bool dirty,
               bool confirmedDirty, bool validatedHistory,
               const QString &reason);
  void begin(quint64 newIntent, quint64 newGeneration, const QString &newUno,
             bool dirty = false, bool confirmedDirty = false,
             bool validatedHistory = false, const QString &reason = {});
  bool matches(quint64 candidateIntent, quint64 candidateGeneration,
               const QString &candidateUno) const;
  void clearPending();
  void clearObservedState();
  void quarantine(quint64 candidateIntent, const QString &problem);
  void failDisconnected(const QString &problem);
  void resetAll();

  bool listBulletObserved = false;
  bool listBullet = false;
  bool listNumberingObserved = false;
  bool listNumbering = false;
  bool incrementIndentObserved = false;
  bool incrementIndentEnabled = false;
  bool decrementIndentObserved = false;
  bool decrementIndentEnabled = false;
  bool editDocObserved = false;
  bool editDocWritable = false;

  quint64 intent = 0;
  quint64 contextGeneration = 0;
  QString uno;
  bool wasDirty = false;
  bool wasConfirmedDirty = false;
  bool hadValidatedHistory = false;
  QString previousDirtyReason;
  bool noMutationObserved = false;
  quint64 quarantinedIntent = 0;
  bool blocked = false;
  QString error;
  QTimer *deadline = nullptr;
};

} // namespace lm

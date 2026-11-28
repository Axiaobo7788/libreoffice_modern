#pragma once

#include <QObject>
#include <QSet>
#include <QString>

class QTimer;

namespace lm {

// Owns session-side selected-image Align Objects request state, horizontal
// STATE_CHANGED checked state, quarantine, and pre-dispatch dirty/history
// snapshot restoration while DocumentSession retains shared lifecycle and
// graphic-selection authority.
class ImageAlignSessionState final : public QObject {
public:
  explicit ImageAlignSessionState(QObject *parent);

  bool pending() const { return intent != 0; }
  bool isQuarantined(quint64 candidate) const {
    return quarantinedIntent != 0 && candidate == quarantinedIntent;
  }
  void observeState(const QString &command, const QString &value);
  bool isChecked(const QString &command) const;
  void clearChecked();
  void reserve(quint64 newGeneration, const QString &newId,
               const QString &newUno, bool dirty, bool confirmedDirty,
               bool validatedHistory, const QString &reason);
  void begin(quint64 newIntent, quint64 newGeneration, const QString &newId,
             const QString &newUno, bool dirty = false,
             bool confirmedDirty = false, bool validatedHistory = false,
             const QString &reason = {});
  bool matches(quint64 candidateIntent, quint64 candidateGeneration,
               const QString &candidateId, const QString &candidateUno) const;
  void clearPending();
  void finish(const QString &newError, bool isBlocked);
  void quarantine(quint64 candidateIntent, const QString &problem);
  void failDisconnected(const QString &newError);
  void resetAll();

  QSet<QString> checkedCommands;
  quint64 intent = 0;
  quint64 generation = 0;
  QString id;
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

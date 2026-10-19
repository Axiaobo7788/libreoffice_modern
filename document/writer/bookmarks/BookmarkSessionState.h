#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

class QTimer;

namespace lm {

// Session-side bookmark coordinator state. DocumentSession remains the QML
// facade and shared epoch/dirty authority; bookmark request identity,
// catalogue state, deadlines and reset lifecycle live here.
class BookmarkSessionState final : public QObject {
public:
  explicit BookmarkSessionState(QObject *parent);

  void resetInsertion();
  void resetDeletion();
  void resetNavigation();
  void resetAll();

  bool matchesInsertion(quint64 intent, const QString &name) const;
  void finishInsertion(const QString &error, bool blocked);
  bool matchesDeletion(quint64 intent, quint64 generation,
                       const QString &name, bool allowIdentityMismatch) const;
  bool matchesNavigation(quint64 ticket, quint64 generation,
                         const QString &name) const;
  void failDisconnected(const QString &error);

  bool enabled = false;
  bool insertionPending = false;
  bool insertionBlocked = false;
  quint64 insertionIntent = 0;
  QString insertionName;
  QString insertionError;
  QTimer *insertionDeadline = nullptr;

  QStringList catalogue;
  quint64 catalogueGeneration = 0;
  QString catalogueError;

  quint64 deletionIntent = 0;
  quint64 quarantinedDeletionIntent = 0;
  quint64 deletionGeneration = 0;
  QString deletionName;
  bool deletionBlocked = false;
  QString deletionError;
  bool deletionWasDirty = false;
  bool deletionWasConfirmedDirty = false;
  bool deletionValidatedHistoryBoundary = false;
  QString deletionDirtyReason;
  QTimer *deletionDeadline = nullptr;

  quint64 nextNavigationTicket = 0;
  quint64 navigationTicket = 0;
  quint64 navigationGeneration = 0;
  QString navigationName;
  bool navigationBlocked = false;
  QString navigationError;
  QString navigationConfirmation;
  int navigationPage = 0;
  QString selectedName;
  QTimer *navigationDeadline = nullptr;
};

} // namespace lm

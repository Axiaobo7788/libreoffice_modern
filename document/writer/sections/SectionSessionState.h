#pragma once

#include <QObject>
#include <QString>

class QTimer;

namespace lm {

// Session-side section coordinator state. Shared document lifecycle, edit
// authority and recovery remain in DocumentSession.
class SectionSessionState final : public QObject {
public:
  explicit SectionSessionState(QObject *parent);

  void resetInsertion();
  void resetRename();
  void resetRemoval();
  void resetAll();

  bool matchesInsertion(quint64 intent, const QString &name) const;
  void finishInsertion(const QString &error, bool blocked);
  bool matchesRename(quint64 intent) const;
  bool matchesRemoval(quint64 intent) const;
  void failDisconnected(const QString &error);

  bool enabled = false;
  bool insertionPending = false;
  bool insertionBlocked = false;
  quint64 insertionIntent = 0;
  QString insertionName;
  QString insertionError;
  QTimer *insertionDeadline = nullptr;

  bool renameEnabled = false;
  quint64 renameIntent = 0;
  QString renameName;
  QString renameError;
  bool renameBlocked = false;
  QTimer *renameDeadline = nullptr;

  quint64 removalIntent = 0;
  QString removalError;
  bool removalBlocked = false;
  QTimer *removalDeadline = nullptr;
};

} // namespace lm

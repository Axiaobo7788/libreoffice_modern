#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>

class QTimer;

namespace lm {

class CharacterFormatSessionState final : public QObject {
public:
  explicit CharacterFormatSessionState(QObject *parent);
  void reset();

  quint64 nextTicket = 0;
  quint64 ticket = 0;
  quint64 contextGeneration = 0;
  quint64 preparedTicket = 0;
  quint64 preparedContextGeneration = 0;
  QVariantMap preparedData;
  quint64 intent = 0;
  quint64 preparationTicket = 0;
  QVariantMap targetData;
  bool wasDirty = false;
  bool wasConfirmedDirty = false;
  bool validatedHistoryBoundary = false;
  QString dirtyReason;
  QString error;
  bool blocked = false;
  QTimer *deadline = nullptr;

  quint64 nextSelectionTicket = 0;
  quint64 selectionTicket = 0;
  quint64 selectionContextGeneration = 0;
  QVariantMap selectionData;
  QString selectionError;
  QTimer *selectionDeadline = nullptr;
};

} // namespace lm

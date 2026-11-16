#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

class QTimer;

namespace lm {

// Owns the helper-side transaction state for the bounded native spelling
// dialog. LibreOfficeWorker remains the Core/document coordinator and supplies
// native observations; this object owns spelling-local identities, result
// snapshots, history fences, deadline and reset lifecycle.
class SpellingWorkerState final : public QObject {
public:
  explicit SpellingWorkerState(QObject *parent);

  bool pending() const { return ticket || intent; }
  bool dialogReady() const;
  void beginDialogAttempt();
  void reset();

  quint64 ticket = 0;
  quint64 intent = 0;
  quint64 contextGeneration = 0;
  int undoBefore = -1;
  int redoBefore = -1;
  quint64 windowId = 0;
  QVariantMap data;
  QByteArray expectedIdentity;
  QString expectedSuggestion;
  int expectedSuggestionIndex = -1;
  QString title;
  QString language;
  QVariantList suggestions;
  QString errorImage;
  QString changeLabel;
  QString closeLabel;
  bool responseSent = false;
  bool dialogClosed = false;
  bool mutationStarted = false;
  bool finishQueued = false;
  QTimer *deadline = nullptr;
};

} // namespace lm

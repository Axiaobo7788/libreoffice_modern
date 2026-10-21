#pragma once

#include <QObject>
#include <QString>
#include <QUrl>

class QTimer;

namespace lm {

// Session-side hyperlink coordinator state. DocumentSession remains the QML
// facade and shared epoch/dirty authority; hyperlink request identity,
// deadlines, browser-confirmation state and reset lifecycle live here.
class HyperlinkSessionState final : public QObject {
public:
  explicit HyperlinkSessionState(QObject *parent);

  void beginInsertion(quint64 requestIntent, quint64 generation,
                      const QString &displayText, const QString &targetUrl);
  bool matchesInsertion(quint64 requestIntent, quint64 generation,
                        const QString &displayText,
                        const QString &targetUrl) const;
  void finishInsertion(const QString &problem, bool block);

  quint64 beginOpen(const QUrl &target);
  bool matchesOpen(quint64 requestId, const QUrl &target = {}) const;
  void resetOpen();
  void failDisconnected(const QString &problem,
                        const QString &openProblem);
  void resetAll();

  bool enabled = false;
  bool insertionPending = false;
  bool insertionBlocked = false;
  quint64 insertionIntent = 0;
  quint64 insertionContextGeneration = 0;
  QString insertionText;
  QString insertionUrl;
  QString insertionError;
  QTimer *insertionDeadline = nullptr;

  QUrl openUrl;
  quint64 openRequestId = 0;
  quint64 nextOpenRequestId = 0;
  QString openError;
};

} // namespace lm

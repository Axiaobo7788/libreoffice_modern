#pragma once

#include <QByteArray>
#include <QString>

namespace lm {

struct HyperlinkInsertionDecision {
  bool inserted = false;
  bool unchanged = false;
  QString error;
};

// Owns the native hyperlink insertion transaction. LibreOfficeWorker supplies
// current native observations and retains document/Core ownership.
class HyperlinkWorkerState final {
public:
  void begin(const QString &displayText, const QString &targetUrl,
             quint64 generation, quint64 requestIntent, int undo,
             const QByteArray &paragraph, int cursor, int selection);
  bool matches(quint64 requestIntent) const;
  HyperlinkInsertionDecision resolve(int undoAfter,
                                     const QByteArray &paragraphAfter,
                                     int cursorAfter, int selectionAfter);
  void reset();

  bool enabled = false;
  bool receiptPending = false;
  QString text;
  QString url;
  quint64 intent = 0;
  quint64 contextGeneration = 0;
  int undoBefore = -1;
  int cursorBefore = -1;
  int selectionBefore = -1;
  QByteArray paragraphBefore;
};

} // namespace lm

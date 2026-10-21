#include "HyperlinkWorkerState.h"

namespace lm {

void HyperlinkWorkerState::begin(
    const QString &displayText, const QString &targetUrl, quint64 generation,
    quint64 requestIntent, int undo, const QByteArray &paragraph, int cursor,
    int selection) {
  text = displayText;
  url = targetUrl;
  contextGeneration = generation;
  intent = requestIntent;
  receiptPending = false;
  undoBefore = undo;
  paragraphBefore = paragraph;
  cursorBefore = cursor;
  selectionBefore = selection;
}

bool HyperlinkWorkerState::matches(quint64 requestIntent) const {
  return requestIntent && requestIntent == intent;
}

HyperlinkInsertionDecision HyperlinkWorkerState::resolve(
    int undoAfter, const QByteArray &paragraphAfter, int cursorAfter,
    int selectionAfter) {
  HyperlinkInsertionDecision decision;
  decision.inserted = undoBefore >= 0 && undoAfter > undoBefore;
  if (!decision.inserted) {
    decision.unchanged = undoAfter == undoBefore &&
        paragraphAfter == paragraphBefore && cursorAfter == cursorBefore &&
        selectionAfter == selectionBefore;
    decision.error = decision.unchanged
        ? QStringLiteral(
              "LibreOffice rejected hyperlink insertion without changing the document")
        : QStringLiteral(
              "LibreOffice did not confirm hyperlink insertion; unsaved state remains protected");
  }
  reset();
  return decision;
}

void HyperlinkWorkerState::reset() {
  receiptPending = false;
  text.clear();
  url.clear();
  intent = contextGeneration = 0;
  undoBefore = cursorBefore = selectionBefore = -1;
  paragraphBefore.clear();
}

} // namespace lm

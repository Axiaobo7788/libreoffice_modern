#pragma once

#include "document/DocumentSession.h"
#include "engine/LibreOfficeEngine.h"

#include <QTimer>

namespace lm::test {

// Narrow white-box test bridge for lm::LibreOfficeEngine internals.
// Declared as a single friend in engine/LibreOfficeEngine.h so split test
// suites do not add per-suite friend declarations to production headers.
struct EngineTestAccess {
  static quint64 &epoch(lm::LibreOfficeEngine &engine) {
    return engine.m_epoch;
  }
  static quint64 epoch(const lm::LibreOfficeEngine &engine) {
    return engine.m_epoch;
  }
  static void start(lm::LibreOfficeEngine &engine) { engine.start(); }
  static void send(lm::LibreOfficeEngine &engine, lm::Message type,
                   QVariantMap payload = {}) {
    engine.send(type, std::move(payload));
  }
  static void receive(lm::LibreOfficeEngine &engine, lm::Message type,
                      const QVariantMap &payload) {
    engine.receive(type, payload);
  }
};

// Narrow white-box test bridge for lm::DocumentSession internals.
// Declared as a single friend in document/DocumentSession.h so split hardening
// and UI suites can exercise private session state transitions cleanly.
struct SessionTestAccess {
  // Private methods exercised by white-box hardening and UI suites.
  static void handleCallback(lm::DocumentSession &s, int type,
                             const QByteArray &payload) {
    s.handleCallback(type, payload);
  }
  static void invalidate(lm::DocumentSession &s,
                         const QByteArray &payload = {}) {
    s.invalidate(payload);
  }
  static void invalidateGraphicContext(lm::DocumentSession &s) {
    s.invalidateGraphicContext();
  }
  static quint64 markEdited(lm::DocumentSession &s) { return s.markEdited(); }
  static void resetDocument(lm::DocumentSession &s) { s.resetDocument(); }
  static QString currentTextSelection(const lm::DocumentSession &s) {
    return s.currentTextSelection();
  }

  // Core engine / lifecycle / dirty / history / identity members.
  static lm::LibreOfficeEngine *&engine(lm::DocumentSession &s) {
    return s.m_engine;
  }
  static lm::LibreOfficeEngine *engine(const lm::DocumentSession &s) {
    return s.m_engine;
  }
  static quint64 &epoch(lm::DocumentSession &s) { return s.m_epoch; }
  static bool &ready(lm::DocumentSession &s) { return s.m_ready; }
  static bool &readOnly(lm::DocumentSession &s) { return s.m_readOnly; }
  static bool &viewReadOnly(lm::DocumentSession &s) { return s.m_viewReadOnly; }
  static bool &dirty(lm::DocumentSession &s) { return s.m_dirty; }
  static bool &confirmedDirty(lm::DocumentSession &s) {
    return s.m_confirmedDirty;
  }
  static bool &recoveryRequired(lm::DocumentSession &s) {
    return s.m_recoveryRequired;
  }
  static bool &visualEditPending(lm::DocumentSession &s) {
    return s.m_visualEditPending;
  }
  static bool &validatedHistoryBoundary(lm::DocumentSession &s) {
    return s.m_validatedHistoryBoundary;
  }
  static bool &nativeEditStateKnown(lm::DocumentSession &s) {
    return s.m_nativeEditStateKnown;
  }
  static QSet<quint64> &unconfirmedEdits(lm::DocumentSession &s) {
    return s.m_unconfirmedEdits;
  }
  static QString &dirtyReason(lm::DocumentSession &s) { return s.m_dirtyReason; }
  static QString &error(lm::DocumentSession &s) { return s.m_error; }
  static QSize &size(lm::DocumentSession &s) { return s.m_size; }
  static quint64 &editGeneration(lm::DocumentSession &s) {
    return s.m_editGeneration;
  }
  static quint64 &saveGeneration(lm::DocumentSession &s) {
    return s.m_saveGeneration;
  }
  static quint64 &saveRequest(lm::DocumentSession &s) { return s.m_saveRequest; }
  static QString &savePath(lm::DocumentSession &s) { return s.m_savePath; }
  static quint64 &nextCopyRequest(lm::DocumentSession &s) {
    return s.m_nextCopyRequest;
  }
  static quint64 &copyRequest(lm::DocumentSession &s) { return s.m_copyRequest; }
  static QString &copyPath(lm::DocumentSession &s) { return s.m_copyPath; }
  static bool &copyOutputStateUnknown(lm::DocumentSession &s) {
    return s.m_copyOutputStateUnknown;
  }
  static QString &undoRedoHistoryError(lm::DocumentSession &s) {
    return s.m_undoRedoHistoryError;
  }

  // Context / selection / graphic members.
  static QString &contextText(lm::DocumentSession &s) { return s.m_contextText; }
  static int &contextCursor(lm::DocumentSession &s) { return s.m_contextCursor; }
  static int &contextAnchor(lm::DocumentSession &s) { return s.m_contextAnchor; }
  static bool &contextValid(lm::DocumentSession &s) { return s.m_contextValid; }
  static bool &contextNoSelection(lm::DocumentSession &s) {
    return s.m_contextNoSelection;
  }
  static bool &selectionValid(lm::DocumentSession &s) {
    return s.m_selectionValid;
  }
  static bool &nativeTextSelectionActive(lm::DocumentSession &s) {
    return s.m_nativeTextSelectionActive;
  }
  static quint64 &textContextGeneration(lm::DocumentSession &s) {
    return s.m_textContextGeneration;
  }
  static bool &graphicSelectionKnown(lm::DocumentSession &s) {
    return s.m_graphicSelectionKnown;
  }
  static bool &graphicSelectionActive(lm::DocumentSession &s) {
    return s.m_graphicSelectionActive;
  }
  static QString &writerGraphicId(lm::DocumentSession &s) {
    return s.m_writerGraphicId;
  }
  static QRectF &graphicBounds(lm::DocumentSession &s) {
    return s.m_graphicBounds;
  }
  static int &graphicRotation(lm::DocumentSession &s) {
    return s.m_graphicRotation;
  }
  static quint64 &graphicGeneration(lm::DocumentSession &s) {
    return s.m_graphicGeneration;
  }

  // Domain session-state owners.
  static lm::BookmarkSessionState *&bookmarkState(lm::DocumentSession &s) {
    return s.m_bookmarkState;
  }
  static lm::SectionSessionState *&sectionState(lm::DocumentSession &s) {
    return s.m_sectionState;
  }
  static lm::ViewLayoutSessionState *&viewLayoutState(lm::DocumentSession &s) {
    return s.m_viewLayoutState;
  }
  static lm::SelectionModeSessionState *&selectionModeState(
      lm::DocumentSession &s) {
    return s.m_selectionModeState;
  }
  static lm::RedlineDecisionSessionState *&redlineDecisionState(
      lm::DocumentSession &s) {
    return s.m_redlineDecisionState;
  }
  static lm::OnlineAutoFormatSessionState *&onlineAutoFormatState(
      lm::DocumentSession &s) {
    return s.m_onlineAutoFormatState;
  }
  static lm::ImageArrangeSessionState *&imageArrangeState(
      lm::DocumentSession &s) {
    return s.m_imageArrangeState;
  }
  static lm::ImageAlignSessionState *&imageAlignState(lm::DocumentSession &s) {
    return s.m_imageAlignState;
  }
  static lm::ListStructureSessionState *&listStructureState(
      lm::DocumentSession &s) {
    return s.m_listStructureState;
  }
  static lm::TableSplitSessionState *&tableSplitState(lm::DocumentSession &s) {
    return s.m_tableSplitState;
  }
  static lm::CharacterFormatSessionState *&characterFormatState(
      lm::DocumentSession &s) {
    return s.m_characterFormatState;
  }
  static lm::WordCountSessionState &wordCount(lm::DocumentSession &s) {
    return s.m_wordCount;
  }

  // Search / page / review / text-case / document-properties members.
  static quint64 &pageTicket(lm::DocumentSession &s) { return s.m_pageTicket; }
  static int &requestedPage(lm::DocumentSession &s) { return s.m_requestedPage; }
  static quint64 &viewportGeneration(lm::DocumentSession &s) {
    return s.m_viewportGeneration;
  }
  static const QList<TileRequest> &visibleTiles(const lm::DocumentSession &s) {
    return s.m_visible;
  }
  static quint64 &visiblePageGeometryGeneration(lm::DocumentSession &s) {
    return s.m_visiblePageGeometryGeneration;
  }
  static QRect &requestedVisibleArea(lm::DocumentSession &s) {
    return s.m_requestedVisibleArea;
  }
  static bool &visiblePageGeometryKnown(lm::DocumentSession &s) {
    return s.m_visiblePageGeometryKnown;
  }
  static QVariantList &visiblePhysicalPages(lm::DocumentSession &s) {
    return s.m_visiblePhysicalPages;
  }
  static QString &visiblePageGeometryError(lm::DocumentSession &s) {
    return s.m_visiblePageGeometryError;
  }
  static quint64 &findTicket(lm::DocumentSession &s) { return s.m_findTicket; }
  static quint64 &literalReplaceIntent(lm::DocumentSession &s) {
    return s.m_literalReplaceIntent;
  }
  static quint64 &literalReplaceSourceMatchTicket(lm::DocumentSession &s) {
    return s.m_literalReplaceSourceMatchTicket;
  }
  static QString &literalReplaceSearch(lm::DocumentSession &s) {
    return s.m_literalReplaceSearch;
  }
  static bool &literalReplaceMatchCase(lm::DocumentSession &s) {
    return s.m_literalReplaceMatchCase;
  }
  static bool &literalReplaceRegularExpression(lm::DocumentSession &s) {
    return s.m_literalReplaceRegularExpression;
  }
  static bool &literalReplaceAll(lm::DocumentSession &s) {
    return s.m_literalReplaceAll;
  }
  static quint64 &commentNavigationTicket(lm::DocumentSession &s) {
    return s.m_commentNavigationTicket;
  }
  static QVariantList &redlines(lm::DocumentSession &s) { return s.m_redlines; }
  static quint64 &redlineCatalogueGeneration(lm::DocumentSession &s) {
    return s.m_redlineCatalogueGeneration;
  }
  static QString &redlineCatalogueError(lm::DocumentSession &s) {
    return s.m_redlineCatalogueError;
  }
  static QString &selectedRedlineId(lm::DocumentSession &s) {
    return s.m_selectedRedlineId;
  }
  static quint64 &pendingTextCaseIntent(lm::DocumentSession &s) {
    return s.m_pendingTextCaseIntent;
  }
  static bool &textCaseBlocked(lm::DocumentSession &s) {
    return s.m_textCaseBlocked;
  }
  static QTimer *&textCaseDeadline(lm::DocumentSession &s) {
    return s.m_textCaseDeadline;
  }
  static quint64 &documentPropertiesTicket(lm::DocumentSession &s) {
    return s.m_documentPropertiesTicket;
  }
  static quint64 &documentPropertiesContextGeneration(lm::DocumentSession &s) {
    return s.m_documentPropertiesContextGeneration;
  }
  static QTimer *&documentPropertiesDeadline(lm::DocumentSession &s) {
    return s.m_documentPropertiesDeadline;
  }

  // Table / sort / table-to-text / text-to-table members.
  static bool &tableContextValid(lm::DocumentSession &s) {
    return s.m_tableContextValid;
  }
  static int &tableRow(lm::DocumentSession &s) { return s.m_tableRow; }
  static int &tableColumn(lm::DocumentSession &s) { return s.m_tableColumn; }
  static int &tableRows(lm::DocumentSession &s) { return s.m_tableRows; }
  static int &tableColumns(lm::DocumentSession &s) { return s.m_tableColumns; }
  static quint64 &tableContextGeneration(lm::DocumentSession &s) {
    return s.m_tableContextGeneration;
  }
  static QSet<QString> &tableCommandsEnabled(lm::DocumentSession &s) {
    return s.m_tableCommandsEnabled;
  }
  static quint64 &pendingTableToTextIntent(lm::DocumentSession &s) {
    return s.m_pendingTableToTextIntent;
  }
  static quint64 &pendingTableToTextContextGeneration(lm::DocumentSession &s) {
    return s.m_pendingTableToTextContextGeneration;
  }
  static quint64 &quarantinedTableToTextIntent(lm::DocumentSession &s) {
    return s.m_quarantinedTableToTextIntent;
  }
  static QString &pendingTableToTextDelimiter(lm::DocumentSession &s) {
    return s.m_pendingTableToTextDelimiter;
  }
  static bool &pendingTableToTextWasDirty(lm::DocumentSession &s) {
    return s.m_pendingTableToTextWasDirty;
  }
  static bool &pendingTableToTextWasConfirmedDirty(lm::DocumentSession &s) {
    return s.m_pendingTableToTextWasConfirmedDirty;
  }
  static bool &pendingTableToTextValidatedHistoryBoundary(
      lm::DocumentSession &s) {
    return s.m_pendingTableToTextValidatedHistoryBoundary;
  }
  static bool &pendingTableToTextNoMutationObserved(lm::DocumentSession &s) {
    return s.m_pendingTableToTextNoMutationObserved;
  }
  static QString &pendingTableToTextDirtyReason(lm::DocumentSession &s) {
    return s.m_pendingTableToTextDirtyReason;
  }
  static QString &tableToTextError(lm::DocumentSession &s) {
    return s.m_tableToTextError;
  }
  static QTimer *&tableToTextDeadline(lm::DocumentSession &s) {
    return s.m_tableToTextDeadline;
  }
  static quint64 &pendingTextToTableCaptureTicket(lm::DocumentSession &s) {
    return s.m_pendingTextToTableCaptureTicket;
  }
  static quint64 &pendingTextToTableCaptureGeneration(lm::DocumentSession &s) {
    return s.m_pendingTextToTableCaptureGeneration;
  }
  static quint64 &preparedTextToTableSelectionTicket(lm::DocumentSession &s) {
    return s.m_preparedTextToTableSelectionTicket;
  }
  static quint64 &preparedTextToTableContextGeneration(lm::DocumentSession &s) {
    return s.m_preparedTextToTableContextGeneration;
  }
  static QByteArray &preparedTextToTableSelectionSha256(
      lm::DocumentSession &s) {
    return s.m_preparedTextToTableSelectionSha256;
  }
  static int &preparedTextToTableSelectionUtf8Bytes(lm::DocumentSession &s) {
    return s.m_preparedTextToTableSelectionUtf8Bytes;
  }
  static quint64 &pendingTextToTableIntent(lm::DocumentSession &s) {
    return s.m_pendingTextToTableIntent;
  }
  static quint64 &pendingTextToTableContextGeneration(lm::DocumentSession &s) {
    return s.m_pendingTextToTableContextGeneration;
  }
  static quint64 &pendingTextToTableSelectionTicket(lm::DocumentSession &s) {
    return s.m_pendingTextToTableSelectionTicket;
  }
  static quint64 &quarantinedTextToTableIntent(lm::DocumentSession &s) {
    return s.m_quarantinedTextToTableIntent;
  }
  static bool &pendingTextToTableWasDirty(lm::DocumentSession &s) {
    return s.m_pendingTextToTableWasDirty;
  }
  static bool &pendingTextToTableWasConfirmedDirty(lm::DocumentSession &s) {
    return s.m_pendingTextToTableWasConfirmedDirty;
  }
  static bool &pendingTextToTableValidatedHistoryBoundary(
      lm::DocumentSession &s) {
    return s.m_pendingTextToTableValidatedHistoryBoundary;
  }
  static bool &pendingTextToTableNoMutationObserved(lm::DocumentSession &s) {
    return s.m_pendingTextToTableNoMutationObserved;
  }
  static QString &pendingTextToTableDirtyReason(lm::DocumentSession &s) {
    return s.m_pendingTextToTableDirtyReason;
  }
  static bool &textToTableBlocked(lm::DocumentSession &s) {
    return s.m_textToTableBlocked;
  }
  static QTimer *&textToTableCaptureDeadline(lm::DocumentSession &s) {
    return s.m_textToTableCaptureDeadline;
  }
  static QTimer *&textToTableDeadline(lm::DocumentSession &s) {
    return s.m_textToTableDeadline;
  }
  static quint64 &preparedSortSelectionTicket(lm::DocumentSession &s) {
    return s.m_preparedSortSelectionTicket;
  }
  static QByteArray &preparedSortSelectionSha256(lm::DocumentSession &s) {
    return s.m_preparedSortSelectionSha256;
  }
  static quint64 &pendingSortIntent(lm::DocumentSession &s) {
    return s.m_pendingSortIntent;
  }
  static quint64 &pendingSortContextGeneration(lm::DocumentSession &s) {
    return s.m_pendingSortContextGeneration;
  }
  static quint64 &pendingSortSelectionTicket(lm::DocumentSession &s) {
    return s.m_pendingSortSelectionTicket;
  }
  static QString &pendingSortMode(lm::DocumentSession &s) {
    return s.m_pendingSortMode;
  }
  static bool &pendingSortDescending(lm::DocumentSession &s) {
    return s.m_pendingSortDescending;
  }
  static quint64 &quarantinedSortIntent(lm::DocumentSession &s) {
    return s.m_quarantinedSortIntent;
  }
  static bool &pendingSortWasDirty(lm::DocumentSession &s) {
    return s.m_pendingSortWasDirty;
  }
  static bool &pendingSortWasConfirmedDirty(lm::DocumentSession &s) {
    return s.m_pendingSortWasConfirmedDirty;
  }
  static bool &pendingSortValidatedHistoryBoundary(lm::DocumentSession &s) {
    return s.m_pendingSortValidatedHistoryBoundary;
  }
  static bool &pendingSortNoMutationObserved(lm::DocumentSession &s) {
    return s.m_pendingSortNoMutationObserved;
  }
  static QString &pendingSortDirtyReason(lm::DocumentSession &s) {
    return s.m_pendingSortDirtyReason;
  }
  static QTimer *&sortDeadline(lm::DocumentSession &s) {
    return s.m_sortDeadline;
  }
};

} // namespace lm::test

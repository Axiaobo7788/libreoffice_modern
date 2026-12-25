#pragma once
#include "writer/statistics/WordCountSessionState.h"
#include "engine/LibreOfficeEngine.h"
#include "writer/bookmarks/BookmarkSessionState.h"
#include "writer/sections/SectionSessionState.h"
#include "writer/formatting/ParagraphIndentSessionState.h"
#include "writer/formatting/CharacterFormatSessionState.h"
#include "writer/formatting/TableLayoutSessionState.h"
#include "writer/formatting/TableSplitSessionState.h"
#include "writer/formatting/TableDistributeRowsSessionState.h"
#include "writer/formatting/ListStructureSessionState.h"
#include "writer/formatting/PageColumnsSessionState.h"
#include "writer/indexes/IndexEntrySessionState.h"
#include "writer/images/ImageAlignSessionState.h"
#include "writer/images/ImageArrangeSessionState.h"
#include "writer/images/ImageClipboardState.h"
#include "writer/links/HyperlinkSessionState.h"
#include "writer/references/ReferenceSessionState.h"
#include "writer/references/CurrentFieldUpdateSessionState.h"
#include "writer/proofreading/SpellingSessionState.h"
#include "writer/proofreading/ThesaurusSessionState.h"
#include "writer/ruler/HorizontalRulerState.h"
#include "writer/view/ViewLayoutSessionState.h"
#include "writer/view/SelectionModeSessionState.h"
#include "writer/view/OnlineAutoFormatSessionState.h"
#include "writer/review/RedlineDecisionSessionState.h"
#include <QCache>
#include <QElapsedTimer>
#include <QHash>
#include <QSet>
#include <QThread>
#include <QUrl>
#include <memory>
#include <optional>
class DesignLabTests;
class LogicHardeningTests;
class QTimer;
namespace lm::test {
struct SessionTestAccess;
}
namespace lm {
class DocumentSession : public QObject {
  Q_OBJECT
  Q_PROPERTY(qint64 engineProcessId READ engineProcessId NOTIFY changed)
  Q_PROPERTY(bool ready READ ready NOTIFY changed)
  Q_PROPERTY(bool readOnly READ readOnly NOTIFY changed)
  Q_PROPERTY(int currentPhysicalPage READ currentPhysicalPage NOTIFY changed)
  Q_PROPERTY(int physicalPageCount READ physicalPageCount NOTIFY changed)
  Q_PROPERTY(QRectF currentPhysicalPageExtent READ currentPhysicalPageExtent
                 NOTIFY changed)
  Q_PROPERTY(bool pageNavigationAvailable READ pageNavigationAvailable NOTIFY changed)
  Q_PROPERTY(bool pageNavigationPending READ pageNavigationPending NOTIFY changed)
  Q_PROPERTY(QString pageNavigationError READ pageNavigationError NOTIFY changed)
  Q_PROPERTY(bool findAvailable READ findAvailable NOTIFY changed)
  Q_PROPERTY(bool findPending READ findPending NOTIFY changed)
  Q_PROPERTY(bool wholeWordSearchSupported READ wholeWordSearchSupported NOTIFY changed)
  Q_PROPERTY(bool diacriticSearchSupported READ diacriticSearchSupported NOTIFY changed)
  Q_PROPERTY(bool regularExpressionSearchSupported READ regularExpressionSearchSupported NOTIFY changed)
  Q_PROPERTY(bool regularExpressionReplaceSupported READ regularExpressionReplaceSupported NOTIFY changed)
  Q_PROPERTY(bool scopedRegularExpressionSupported READ scopedRegularExpressionSupported NOTIFY changed)
  Q_PROPERTY(quint64 findTicket READ findTicket NOTIFY changed)
  Q_PROPERTY(quint64 findMatchTicket READ findMatchTicket NOTIFY changed)
  Q_PROPERTY(QString findError READ findError NOTIFY changed)
  Q_PROPERTY(bool literalReplaceAvailable READ literalReplaceAvailable NOTIFY changed)
  Q_PROPERTY(bool literalReplaceAllAvailable READ literalReplaceAllAvailable NOTIFY changed)
  Q_PROPERTY(bool literalScopedReplaceAvailable READ literalScopedReplaceAvailable NOTIFY changed)
  Q_PROPERTY(bool literalScopedFindAllAvailable READ literalScopedFindAllAvailable NOTIFY changed)
  Q_PROPERTY(bool literalReplacePending READ literalReplacePending NOTIFY changed)
  Q_PROPERTY(QString literalReplaceError READ literalReplaceError NOTIFY changed)
  Q_PROPERTY(bool textCaseAvailable READ textCaseAvailable NOTIFY changed)
  Q_PROPERTY(bool textCasePending READ textCasePending NOTIFY changed)
  Q_PROPERTY(QString textCaseError READ textCaseError NOTIFY changed)
  Q_PROPERTY(bool plainTextContentControlAvailable READ plainTextContentControlAvailable NOTIFY changed)
  Q_PROPERTY(bool indexEntryAvailable READ indexEntryAvailable NOTIFY changed)
  Q_PROPERTY(bool indexEntryPending READ indexEntryPending NOTIFY changed)
  Q_PROPERTY(QString indexEntryError READ indexEntryError NOTIFY changed)
  Q_PROPERTY(QString selectedText READ selectedText NOTIFY changed)
  Q_PROPERTY(QString languageStatus READ languageStatus NOTIFY changed)
  Q_PROPERTY(bool languageSelectionAvailable READ languageSelectionAvailable NOTIFY changed)
  Q_PROPERTY(bool languageSelectionPending READ languageSelectionPending NOTIFY changed)
  Q_PROPERTY(QString languageSelectionError READ languageSelectionError NOTIFY changed)
  Q_PROPERTY(bool splitTableCellAvailable READ splitTableCellAvailable NOTIFY changed)
  Q_PROPERTY(bool splitTableCellPending READ splitTableCellPending NOTIFY changed)
  Q_PROPERTY(QString splitTableCellError READ splitTableCellError NOTIFY changed)
  Q_PROPERTY(bool splitTableAvailable READ splitTableAvailable NOTIFY changed)
  Q_PROPERTY(bool splitTablePending READ splitTablePending NOTIFY changed)
  Q_PROPERTY(QString splitTableError READ splitTableError NOTIFY changed)
  Q_PROPERTY(bool tableDistributeRowsAvailable READ tableDistributeRowsAvailable NOTIFY changed)
  Q_PROPERTY(bool tableDistributeRowsPending READ tableDistributeRowsPending NOTIFY changed)
  Q_PROPERTY(QString tableDistributeRowsError READ tableDistributeRowsError NOTIFY changed)
  Q_PROPERTY(bool listStructurePending READ listStructurePending NOTIFY changed)
  Q_PROPERTY(QString listStructureError READ listStructureError NOTIFY changed)
  Q_PROPERTY(quint64 tableContextGeneration READ tableContextGeneration NOTIFY changed)
  Q_PROPERTY(bool tableBorderAvailable READ tableBorderAvailable NOTIFY changed)
  Q_PROPERTY(bool tableBorderPending READ tableBorderPending NOTIFY changed)
  Q_PROPERTY(QString tableBorderError READ tableBorderError NOTIFY changed)
  Q_PROPERTY(bool tableCellBackgroundAvailable READ tableCellBackgroundAvailable NOTIFY changed)
  Q_PROPERTY(bool tableCellBackgroundPending READ tableCellBackgroundPending NOTIFY changed)
  Q_PROPERTY(QString tableCellBackgroundError READ tableCellBackgroundError NOTIFY changed)
  Q_PROPERTY(bool tableCellVerticalAlignmentAvailable READ tableCellVerticalAlignmentAvailable NOTIFY changed)
  Q_PROPERTY(bool tableCellVerticalAlignmentPending READ tableCellVerticalAlignmentPending NOTIFY changed)
  Q_PROPERTY(QString tableCellVerticalAlignmentError READ tableCellVerticalAlignmentError NOTIFY changed)
  Q_PROPERTY(bool tableToTextAvailable READ tableToTextAvailable NOTIFY changed)
  Q_PROPERTY(bool tableToTextPending READ tableToTextPending NOTIFY changed)
  Q_PROPERTY(QString tableToTextError READ tableToTextError NOTIFY changed)
  Q_PROPERTY(bool textToTableAvailable READ textToTableAvailable NOTIFY changed)
  Q_PROPERTY(bool textToTablePending READ textToTablePending NOTIFY changed)
  Q_PROPERTY(QString textToTableError READ textToTableError NOTIFY changed)
  Q_PROPERTY(bool textSortAvailable READ textSortAvailable NOTIFY changed)
  Q_PROPERTY(bool tableSortAvailable READ tableSortAvailable NOTIFY changed)
  Q_PROPERTY(bool sortPending READ sortPending NOTIFY changed)
  Q_PROPERTY(QString sortError READ sortError NOTIFY changed)
  Q_PROPERTY(bool wordCountAvailable READ wordCountAvailable NOTIFY changed)
  Q_PROPERTY(bool wordCountPending READ wordCountPending NOTIFY changed)
  Q_PROPERTY(QString wordCountError READ wordCountError NOTIFY changed)
  Q_PROPERTY(bool spellingDialogAvailable READ spellingDialogAvailable NOTIFY changed)
  Q_PROPERTY(bool spellingDialogPending READ spellingDialogPending NOTIFY changed)
  Q_PROPERTY(QString spellingDialogError READ spellingDialogError NOTIFY changed)
  Q_PROPERTY(bool thesaurusAvailable READ thesaurusAvailable NOTIFY changed)
  Q_PROPERTY(bool thesaurusPending READ thesaurusPending NOTIFY changed)
  Q_PROPERTY(QString thesaurusError READ thesaurusError NOTIFY changed)
  Q_PROPERTY(bool documentPropertiesAvailable READ documentPropertiesAvailable NOTIFY changed)
  Q_PROPERTY(bool documentPropertiesPending READ documentPropertiesPending NOTIFY changed)
  Q_PROPERTY(QString documentPropertiesError READ documentPropertiesError NOTIFY changed)
  Q_PROPERTY(bool paragraphIndentsAvailable READ paragraphIndentsAvailable NOTIFY changed)
  Q_PROPERTY(bool paragraphIndentsPending READ paragraphIndentsPending NOTIFY changed)
  Q_PROPERTY(QString paragraphIndentsError READ paragraphIndentsError NOTIFY changed)
  Q_PROPERTY(bool tableLayoutAvailable READ tableLayoutAvailable NOTIFY changed)
  Q_PROPERTY(bool tableLayoutPending READ tableLayoutPending NOTIFY changed)
  Q_PROPERTY(QString tableLayoutError READ tableLayoutError NOTIFY changed)
  Q_PROPERTY(bool pageColumnsAvailable READ pageColumnsAvailable NOTIFY changed)
  Q_PROPERTY(bool pageColumnsPending READ pageColumnsPending NOTIFY changed)
  Q_PROPERTY(QString pageColumnsError READ pageColumnsError NOTIFY changed)
  Q_PROPERTY(bool characterFormatAvailable READ characterFormatAvailable NOTIFY changed)
  Q_PROPERTY(bool characterFormatPending READ characterFormatPending NOTIFY changed)
  Q_PROPERTY(QString characterFormatError READ characterFormatError NOTIFY changed)
  Q_PROPERTY(bool imageAnchorPending READ imageAnchorPending NOTIFY changed)
  Q_PROPERTY(QString imageAnchorError READ imageAnchorError NOTIFY changed)
  Q_PROPERTY(bool imageArrangePending READ imageArrangePending NOTIFY changed)
  Q_PROPERTY(QString imageArrangeError READ imageArrangeError NOTIFY changed)
  Q_PROPERTY(bool imageAlignPending READ imageAlignPending NOTIFY changed)
  Q_PROPERTY(QString imageAlignError READ imageAlignError NOTIFY changed)
  Q_PROPERTY(bool imageReplacementAvailable READ imageReplacementAvailable NOTIFY changed)
  Q_PROPERTY(bool imageReplacementPending READ imageReplacementPending NOTIFY changed)
  Q_PROPERTY(QString imageReplacementError READ imageReplacementError NOTIFY changed)
  Q_PROPERTY(bool specialCharacterAvailable READ specialCharacterAvailable NOTIFY changed)
  Q_PROPERTY(bool specialCharacterPending READ specialCharacterPending NOTIFY changed)
  Q_PROPERTY(QString specialCharacterError READ specialCharacterError NOTIFY changed)
  Q_PROPERTY(bool currentFieldUpdateAvailable READ currentFieldUpdateAvailable NOTIFY changed)
  Q_PROPERTY(bool currentFieldUpdatePending READ currentFieldUpdatePending NOTIFY changed)
  Q_PROPERTY(QString currentFieldUpdateError READ currentFieldUpdateError NOTIFY changed)
  Q_PROPERTY(bool tableOfContentsAvailable READ tableOfContentsAvailable NOTIFY changed)
  Q_PROPERTY(bool tableOfContentsPending READ tableOfContentsPending NOTIFY changed)
  Q_PROPERTY(QString tableOfContentsError READ tableOfContentsError NOTIFY changed)
  Q_PROPERTY(bool tableOfContentsUpdateAvailable READ tableOfContentsUpdateAvailable NOTIFY changed)
  Q_PROPERTY(bool tableOfContentsUpdatePending READ tableOfContentsUpdatePending NOTIFY changed)
  Q_PROPERTY(QString tableOfContentsUpdateError READ tableOfContentsUpdateError NOTIFY changed)
  Q_PROPERTY(bool fieldsUpdateAvailable READ fieldsUpdateAvailable NOTIFY changed)
  Q_PROPERTY(bool fieldsUpdatePending READ fieldsUpdatePending NOTIFY changed)
  Q_PROPERTY(QString fieldsUpdateError READ fieldsUpdateError NOTIFY changed)
  Q_PROPERTY(bool tableOfContentsRemovalAvailable READ tableOfContentsRemovalAvailable NOTIFY changed)
  Q_PROPERTY(bool tableOfContentsRemovalPending READ tableOfContentsRemovalPending NOTIFY changed)
  Q_PROPERTY(QString tableOfContentsRemovalError READ tableOfContentsRemovalError NOTIFY changed)
  Q_PROPERTY(bool tableOfContentsEditAvailable READ tableOfContentsEditAvailable NOTIFY changed)
  Q_PROPERTY(bool tableOfContentsEditPending READ tableOfContentsEditPending NOTIFY changed)
  Q_PROPERTY(QString tableOfContentsEditError READ tableOfContentsEditError NOTIFY changed)
  Q_PROPERTY(bool tableCaptionAvailable READ tableCaptionAvailable NOTIFY changed)
  Q_PROPERTY(bool tableCaptionPending READ tableCaptionPending NOTIFY changed)
  Q_PROPERTY(QString tableCaptionError READ tableCaptionError NOTIFY changed)
  Q_PROPERTY(bool imageCaptionAvailable READ imageCaptionAvailable NOTIFY changed)
  Q_PROPERTY(bool imageCaptionPending READ imageCaptionPending NOTIFY changed)
  Q_PROPERTY(QString imageCaptionError READ imageCaptionError NOTIFY changed)
  Q_PROPERTY(QString captionTarget READ captionTarget NOTIFY changed)
  Q_PROPERTY(QString graphicSelectionId READ graphicSelectionId NOTIFY changed)
  Q_PROPERTY(quint64 graphicSelectionGeneration READ graphicSelectionGeneration NOTIFY changed)
  Q_PROPERTY(QRectF graphicSelectionBounds READ graphicSelectionBounds NOTIFY changed)
  Q_PROPERTY(bool graphicSelectionSizeAvailable READ graphicSelectionSizeAvailable NOTIFY changed)
  Q_PROPERTY(QVariantList graphicSelectionHandles READ graphicSelectionHandles NOTIFY changed)
  Q_PROPERTY(bool graphicSelectionAsChar READ graphicSelectionAsChar NOTIFY changed)
  Q_PROPERTY(bool imageCopyAvailable READ imageCopyAvailable NOTIFY changed)
  Q_PROPERTY(bool imageResizeAvailable READ imageResizeAvailable NOTIFY changed)
  Q_PROPERTY(bool imageResizePending READ imageResizePending NOTIFY changed)
  Q_PROPERTY(QString imageResizeError READ imageResizeError NOTIFY changed)
  Q_PROPERTY(bool formulaObjectAvailable READ formulaObjectAvailable NOTIFY changed)
  Q_PROPERTY(bool formulaObjectPending READ formulaObjectPending NOTIFY changed)
  Q_PROPERTY(QString formulaObjectError READ formulaObjectError NOTIFY changed)
  Q_PROPERTY(bool tableInsertionAvailable READ tableInsertionAvailable NOTIFY changed)
  Q_PROPERTY(bool tableSelectionAvailable READ tableSelectionAvailable NOTIFY changed)
  Q_PROPERTY(bool tableSelectionPending READ tableSelectionPending NOTIFY changed)
  Q_PROPERTY(QString tableSelectionError READ tableSelectionError NOTIFY changed)
  Q_PROPERTY(bool imageInsertionAvailable READ imageInsertionAvailable NOTIFY changed)
  Q_PROPERTY(bool documentInsertionAvailable READ documentInsertionAvailable NOTIFY changed)
  Q_PROPERTY(bool documentInsertionPending READ documentInsertionPending NOTIFY changed)
  Q_PROPERTY(QString documentInsertionError READ documentInsertionError NOTIFY changed)
  Q_PROPERTY(bool bookmarkInsertionAvailable READ bookmarkInsertionAvailable NOTIFY changed)
  Q_PROPERTY(bool bookmarkInsertionPending READ bookmarkInsertionPending NOTIFY changed)
  Q_PROPERTY(QString bookmarkInsertionError READ bookmarkInsertionError NOTIFY changed)
  Q_PROPERTY(bool bookmarkDeletionAvailable READ bookmarkDeletionAvailable NOTIFY changed)
  Q_PROPERTY(bool bookmarkDeletionPending READ bookmarkDeletionPending NOTIFY changed)
  Q_PROPERTY(QString bookmarkDeletionError READ bookmarkDeletionError NOTIFY changed)
  Q_PROPERTY(QStringList bookmarks READ bookmarks NOTIFY changed)
  Q_PROPERTY(quint64 bookmarkCatalogueGeneration READ bookmarkCatalogueGeneration NOTIFY changed)
  Q_PROPERTY(QString bookmarkCatalogueError READ bookmarkCatalogueError NOTIFY changed)
  Q_PROPERTY(bool bookmarkNavigationAvailable READ bookmarkNavigationAvailable NOTIFY changed)
  Q_PROPERTY(bool bookmarkNavigationPending READ bookmarkNavigationPending NOTIFY changed)
  Q_PROPERTY(QString bookmarkNavigationError READ bookmarkNavigationError NOTIFY changed)
  Q_PROPERTY(QString bookmarkNavigationConfirmation READ bookmarkNavigationConfirmation NOTIFY changed)
  Q_PROPERTY(int bookmarkNavigationPage READ bookmarkNavigationPage NOTIFY changed)
  Q_PROPERTY(QString selectedBookmarkName READ selectedBookmarkName NOTIFY changed)
  Q_PROPERTY(bool sectionInsertionAvailable READ sectionInsertionAvailable NOTIFY changed)
  Q_PROPERTY(bool sectionInsertionPending READ sectionInsertionPending NOTIFY changed)
  Q_PROPERTY(QString sectionInsertionError READ sectionInsertionError NOTIFY changed)
  Q_PROPERTY(bool sectionRenameAvailable READ sectionRenameAvailable NOTIFY changed)
  Q_PROPERTY(bool sectionRenamePending READ sectionRenamePending NOTIFY changed)
  Q_PROPERTY(QString sectionRenameError READ sectionRenameError NOTIFY changed)
  Q_PROPERTY(bool sectionRemovalAvailable READ sectionRemovalAvailable NOTIFY changed)
  Q_PROPERTY(bool sectionRemovalPending READ sectionRemovalPending NOTIFY changed)
  Q_PROPERTY(QString sectionRemovalError READ sectionRemovalError NOTIFY changed)
  Q_PROPERTY(bool hyperlinkInsertionAvailable READ hyperlinkInsertionAvailable NOTIFY changed)
  Q_PROPERTY(bool hyperlinkInsertionPending READ hyperlinkInsertionPending NOTIFY changed)
  Q_PROPERTY(QString hyperlinkInsertionError READ hyperlinkInsertionError NOTIFY changed)
  Q_PROPERTY(bool hyperlinkOpenPending READ hyperlinkOpenPending NOTIFY changed)
  Q_PROPERTY(QUrl hyperlinkOpenUrl READ hyperlinkOpenUrl NOTIFY changed)
  Q_PROPERTY(quint64 hyperlinkOpenRequestId READ hyperlinkOpenRequestId NOTIFY changed)
  Q_PROPERTY(QString hyperlinkOpenError READ hyperlinkOpenError NOTIFY changed)
  Q_PROPERTY(bool referenceInsertionAvailable READ referenceInsertionAvailable NOTIFY changed)
  Q_PROPERTY(bool referenceInsertionPending READ referenceInsertionPending NOTIFY changed)
  Q_PROPERTY(QString referenceInsertionError READ referenceInsertionError NOTIFY changed)
  Q_PROPERTY(bool commentInsertionAvailable READ commentInsertionAvailable NOTIFY changed)
  Q_PROPERTY(bool commentInsertionPending READ commentInsertionPending NOTIFY changed)
  Q_PROPERTY(QString commentInsertionError READ commentInsertionError NOTIFY changed)
  Q_PROPERTY(QVariantList comments READ comments NOTIFY changed)
  Q_PROPERTY(quint64 commentCatalogueGeneration READ commentCatalogueGeneration NOTIFY changed)
  Q_PROPERTY(QString commentCatalogueError READ commentCatalogueError NOTIFY changed)
  Q_PROPERTY(bool commentNavigationAvailable READ commentNavigationAvailable NOTIFY changed)
  Q_PROPERTY(bool commentNavigationPending READ commentNavigationPending NOTIFY changed)
  Q_PROPERTY(QString commentNavigationError READ commentNavigationError NOTIFY changed)
  Q_PROPERTY(QString selectedCommentId READ selectedCommentId NOTIFY changed)
  Q_PROPERTY(bool commentDeletionContextAvailable READ commentDeletionContextAvailable NOTIFY changed)
  Q_PROPERTY(bool commentDeletionAvailable READ commentDeletionAvailable NOTIFY changed)
  Q_PROPERTY(bool commentDeletionPending READ commentDeletionPending NOTIFY changed)
  Q_PROPERTY(QString commentDeletionError READ commentDeletionError NOTIFY changed)
  Q_PROPERTY(QVariantList redlines READ redlines NOTIFY changed)
  Q_PROPERTY(quint64 redlineCatalogueGeneration READ redlineCatalogueGeneration NOTIFY changed)
  Q_PROPERTY(QString redlineCatalogueError READ redlineCatalogueError NOTIFY changed)
  Q_PROPERTY(bool redlineNavigationAvailable READ redlineNavigationAvailable NOTIFY changed)
  Q_PROPERTY(bool redlineNavigationPending READ redlineNavigationPending NOTIFY changed)
  Q_PROPERTY(QString redlineNavigationError READ redlineNavigationError NOTIFY changed)
  Q_PROPERTY(QString selectedRedlineId READ selectedRedlineId NOTIFY changed)
  Q_PROPERTY(bool redlineDecisionAvailable READ redlineDecisionAvailable NOTIFY changed)
  Q_PROPERTY(bool redlineDecisionToNextAvailable READ redlineDecisionToNextAvailable NOTIFY changed)
  Q_PROPERTY(bool redlineBulkDecisionAvailable READ redlineBulkDecisionAvailable NOTIFY changed)
  Q_PROPERTY(bool redlineReinstateAvailable READ redlineReinstateAvailable NOTIFY changed)
  Q_PROPERTY(bool redlineDecisionPending READ redlineDecisionPending NOTIFY changed)
  Q_PROPERTY(QString redlineDecisionError READ redlineDecisionError NOTIFY changed)
  Q_PROPERTY(bool trackedChangesVisibilityKnown READ trackedChangesVisibilityKnown NOTIFY changed)
  Q_PROPERTY(bool trackedChangesVisible READ trackedChangesVisible NOTIFY changed)
  Q_PROPERTY(bool trackedChangesVisibilityAvailable READ trackedChangesVisibilityAvailable NOTIFY changed)
  Q_PROPERTY(bool trackedChangesVisibilityPending READ trackedChangesVisibilityPending NOTIFY changed)
  Q_PROPERTY(QString trackedChangesVisibilityError READ trackedChangesVisibilityError NOTIFY changed)
  Q_PROPERTY(bool formattingMarksKnown READ formattingMarksKnown NOTIFY changed)
  Q_PROPERTY(bool formattingMarksVisible READ formattingMarksVisible NOTIFY changed)
  Q_PROPERTY(bool formattingMarksAvailable READ formattingMarksAvailable NOTIFY changed)
  Q_PROPERTY(bool formattingMarksPending READ formattingMarksPending NOTIFY changed)
  Q_PROPERTY(QString formattingMarksError READ formattingMarksError NOTIFY changed)
  Q_PROPERTY(bool viewLayoutKnown READ viewLayoutKnown NOTIFY changed)
  Q_PROPERTY(QString viewLayoutMode READ viewLayoutMode NOTIFY changed)
  Q_PROPERTY(bool viewLayoutAvailable READ viewLayoutAvailable NOTIFY changed)
  Q_PROPERTY(bool viewLayoutPending READ viewLayoutPending NOTIFY changed)
  Q_PROPERTY(QString viewLayoutError READ viewLayoutError NOTIFY changed)
  Q_PROPERTY(bool selectionModeKnown READ selectionModeKnown NOTIFY changed)
  Q_PROPERTY(int selectionMode READ selectionMode NOTIFY changed)
  Q_PROPERTY(bool selectionModeAvailable READ selectionModeAvailable NOTIFY changed)
  Q_PROPERTY(bool selectionModePending READ selectionModePending NOTIFY changed)
  Q_PROPERTY(QString selectionModeError READ selectionModeError NOTIFY changed)
  Q_PROPERTY(bool spellcheckDictionaryAvailable READ spellcheckDictionaryAvailable NOTIFY changed)
  Q_PROPERTY(bool spellcheckKnown READ spellcheckKnown NOTIFY changed)
  Q_PROPERTY(bool spellcheckEnabled READ spellcheckEnabled NOTIFY changed)
  Q_PROPERTY(bool spellcheckAvailable READ spellcheckAvailable NOTIFY changed)
  Q_PROPERTY(bool spellcheckPending READ spellcheckPending NOTIFY changed)
  Q_PROPERTY(QString spellcheckError READ spellcheckError NOTIFY changed)
  Q_PROPERTY(bool onlineAutoFormatKnown READ onlineAutoFormatKnown NOTIFY changed)
  Q_PROPERTY(bool onlineAutoFormatEnabled READ onlineAutoFormatEnabled NOTIFY changed)
  Q_PROPERTY(bool onlineAutoFormatAvailable READ onlineAutoFormatAvailable NOTIFY changed)
  Q_PROPERTY(bool onlineAutoFormatPending READ onlineAutoFormatPending NOTIFY changed)
  Q_PROPERTY(QString onlineAutoFormatError READ onlineAutoFormatError NOTIFY changed)
  Q_PROPERTY(bool formatPaintbrushKnown READ formatPaintbrushKnown NOTIFY changed)
  Q_PROPERTY(bool formatPaintbrushActive READ formatPaintbrushActive NOTIFY changed)
  Q_PROPERTY(bool formatPaintbrushAvailable READ formatPaintbrushAvailable NOTIFY changed)
  Q_PROPERTY(bool formatPaintbrushPending READ formatPaintbrushPending NOTIFY changed)
  Q_PROPERTY(QString formatPaintbrushError READ formatPaintbrushError NOTIFY changed)
  Q_PROPERTY(QString hyperlinkSelectionText READ hyperlinkSelectionText NOTIFY textContextChanged)
  Q_PROPERTY(quint64 textContextGeneration READ textContextGeneration NOTIFY textContextChanged)
  Q_PROPERTY(QStringList fontFamilies READ fontFamilies NOTIFY changed)
  Q_PROPERTY(QString fontCatalogueError READ fontCatalogueError NOTIFY changed)
  Q_PROPERTY(bool increaseFontSizeAvailable READ increaseFontSizeAvailable NOTIFY changed)
  Q_PROPERTY(bool decreaseFontSizeAvailable READ decreaseFontSizeAvailable NOTIFY changed)
  Q_PROPERTY(bool fontSizeStepPending READ fontSizeStepPending NOTIFY changed)
  Q_PROPERTY(QString fontSizeStepError READ fontSizeStepError NOTIFY changed)
  Q_PROPERTY(QStringList paragraphStyles READ paragraphStyles NOTIFY changed)
  Q_PROPERTY(QString styleCatalogueError READ styleCatalogueError NOTIFY changed)
  Q_PROPERTY(QStringList characterStyles READ characterStyles NOTIFY changed)
  Q_PROPERTY(QString characterStyleCatalogueError READ characterStyleCatalogueError NOTIFY changed)
  Q_PROPERTY(bool characterStyleApplicationAvailable READ characterStyleApplicationAvailable NOTIFY changed)
  Q_PROPERTY(quint64 paragraphStyleCatalogueGeneration READ paragraphStyleCatalogueGeneration NOTIFY changed)
  Q_PROPERTY(bool undoRedoHistoryKnown READ undoRedoHistoryKnown NOTIFY changed)
  Q_PROPERTY(QStringList undoHistory READ undoHistory NOTIFY changed)
  Q_PROPERTY(QStringList redoHistory READ redoHistory NOTIFY changed)
  Q_PROPERTY(quint64 undoRedoHistoryGeneration READ undoRedoHistoryGeneration NOTIFY changed)
  Q_PROPERTY(QString undoRedoHistoryError READ undoRedoHistoryError NOTIFY changed)
  Q_PROPERTY(bool paragraphStyleCreationAvailable READ paragraphStyleCreationAvailable NOTIFY changed)
  Q_PROPERTY(bool paragraphStyleCreationPending READ paragraphStyleCreationPending NOTIFY changed)
  Q_PROPERTY(QString paragraphStyleCreationError READ paragraphStyleCreationError NOTIFY changed)
  Q_PROPERTY(bool paragraphStyleDeletionAvailable READ paragraphStyleDeletionAvailable NOTIFY changed)
  Q_PROPERTY(bool paragraphStyleDeletionPending READ paragraphStyleDeletionPending NOTIFY changed)
  Q_PROPERTY(QString paragraphStyleDeletionError READ paragraphStyleDeletionError NOTIFY changed)
  Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
  Q_PROPERTY(bool dirtyStateUnknown READ dirtyStateUnknown NOTIFY changed)
  Q_PROPERTY(QString dirtyStateReason READ dirtyStateReason NOTIFY changed)
  Q_PROPERTY(bool savePending READ savePending NOTIFY changed)
  Q_PROPERTY(bool copyPending READ copyPending NOTIFY changed)
  Q_PROPERTY(bool exportPending READ exportPending NOTIFY changed)
  Q_PROPERTY(bool recoveryRequired READ recoveryRequired NOTIFY changed)
  Q_PROPERTY(Lifecycle lifecycle READ lifecycle NOTIFY changed)
  Q_PROPERTY(
      QString surroundingText READ surroundingText NOTIFY textContextChanged)
  Q_PROPERTY(int cursorPosition READ cursorPosition NOTIFY textContextChanged)
  Q_PROPERTY(int anchorPosition READ anchorPosition NOTIFY textContextChanged)
  Q_PROPERTY(
      bool textContextValid READ textContextValid NOTIFY textContextChanged)
  Q_PROPERTY(QString error READ error NOTIFY changed)
  Q_PROPERTY(QString errorSeverity READ errorSeverity NOTIFY changed)
  Q_PROPERTY(QString title READ title NOTIFY changed)
  Q_PROPERTY(QUrl documentUrl READ documentUrl NOTIFY changed)
  Q_PROPERTY(quint64 documentEpoch READ documentEpoch NOTIFY changed)
  Q_PROPERTY(QString runtimeVersion READ runtimeVersion NOTIFY changed)
  Q_PROPERTY(QString pageStatus READ pageStatus NOTIFY changed)
  Q_PROPERTY(QString wordCountStatus READ wordCountStatus NOTIFY changed)
  Q_PROPERTY(QString pageStyleName READ pageStyleName NOTIFY changed)
  Q_PROPERTY(QString objectStatusText READ objectStatusText NOTIFY changed)
  Q_PROPERTY(bool pageStyleNameObserved READ pageStyleNameObserved NOTIFY changed)
  Q_PROPERTY(QSize documentSize READ documentSize NOTIFY changed)
  Q_PROPERTY(bool horizontalRulerAvailable READ horizontalRulerAvailable NOTIFY changed)
  Q_PROPERTY(int horizontalRulerMargin1Mm100 READ horizontalRulerMargin1Mm100 NOTIFY changed)
  Q_PROPERTY(int horizontalRulerMargin2Mm100 READ horizontalRulerMargin2Mm100 NOTIFY changed)
  Q_PROPERTY(int horizontalRulerLeftOffsetMm100 READ horizontalRulerLeftOffsetMm100 NOTIFY changed)
  Q_PROPERTY(int horizontalRulerPageOffsetMm100 READ horizontalRulerPageOffsetMm100 NOTIFY changed)
  Q_PROPERTY(int horizontalRulerPageWidthMm100 READ horizontalRulerPageWidthMm100 NOTIFY changed)
  Q_PROPERTY(QString horizontalRulerUnit READ horizontalRulerUnit NOTIFY changed)
  Q_PROPERTY(QVariantList horizontalRulerTabs READ horizontalRulerTabs NOTIFY changed)
  Q_PROPERTY(QVariantMap verticalRulerGeometry READ verticalRulerGeometry NOTIFY changed)
  Q_PROPERTY(QRectF caret READ caret NOTIFY caretChanged)
  Q_PROPERTY(bool currentWordMisspelled READ currentWordMisspelled NOTIFY changed)
  Q_PROPERTY(int cacheKiB READ cacheKiB NOTIFY tilesChanged)
  Q_PROPERTY(quint64 revision READ revision NOTIFY invalidated)
  Q_PROPERTY(double openMs READ openMs NOTIFY changed)
  Q_PROPERTY(double readyMs READ readyMs NOTIFY changed)
  Q_PROPERTY(double firstTileMs READ firstTileMs NOTIFY tilesChanged)
public:
  enum Lifecycle {
    Stopped,
    Starting,
    Ready,
    DocumentOpen,
    Editing,
    Saving,
    Closing,
    Crashed,
    TimedOut,
    Recovering
  };
  Q_ENUM(Lifecycle)
  explicit DocumentSession(RuntimeConfig config, QObject *parent = nullptr);
  ~DocumentSession() override;
  qint64 engineProcessId() const { return m_processId; }
  bool ready() const { return m_ready; }
  bool readOnly() const { return m_readOnly; }
  int currentPhysicalPage() const {
    return m_ready ? (m_visiblePageGeometryKnown
                          ? m_visiblePhysicalPage
                          : m_currentPhysicalPage)
                   : 0;
  }
  int physicalPageCount() const {
    return m_ready ? (m_visiblePageGeometryKnown
                          ? m_visiblePhysicalPageCount
                          : m_physicalPageCount)
                   : 0;
  }
  QRectF currentPhysicalPageExtent() const {
    return m_ready ? (m_visiblePageGeometryKnown
                          ? m_visiblePhysicalPageExtent
                          : m_currentPhysicalPageExtent)
                   : QRectF();
  }
  bool pageNavigationPending() const { return m_pageTicket != 0; }
  QString pageNavigationError() const { return m_pageError; }
  bool pageNavigationAvailable() const { return m_ready && !m_recoveryRequired && !m_pageBlocked &&
      !pageNavigationPending() && !findPending() && !literalReplacePending() && !exclusiveDocumentOperationPending() &&
      !savePending() && !exportPending() &&
      textContextValid() && (m_contextNoSelection || textSelectionValid()) && !m_graphicSelectionActive &&
      physicalPageCount() > 0 && currentPhysicalPage() > 0 && m_caret.height() > 0; }
  bool findPending() const { return m_findTicket != 0; }
  bool diacriticSearchSupported() const {
    return m_ready && m_diacriticSearchEpoch && m_diacriticSearchEpoch == m_epoch;
  }
  bool regularExpressionSearchSupported() const {
    return m_ready && m_regularExpressionSearchEpoch && m_regularExpressionSearchEpoch == m_epoch;
  }
  bool regularExpressionReplaceSupported() const {
    return m_ready && m_regularExpressionReplaceEpoch && m_regularExpressionReplaceEpoch == m_epoch;
  }
  bool scopedRegularExpressionSupported() const {
    return m_ready && m_scopedRegularExpressionEpoch && m_scopedRegularExpressionEpoch == m_epoch;
  }
  bool wholeWordSearchSupported() const {
    return m_ready && m_wholeWordSearchEpoch && m_wholeWordSearchEpoch == m_epoch;
  }
  quint64 findTicket() const { return m_findTicket; }
  quint64 findMatchTicket() const { return m_findMatchTicket; }
  bool findAvailable() const { return m_ready && !m_recoveryRequired && !m_findBlocked &&
      !findPending() && !literalReplacePending() && !pageNavigationPending() && !exclusiveDocumentOperationPending() &&
      !savePending() && !exportPending() && documentSearchContextAvailable(); }
  QString findError() const { return m_findError; }
  bool literalReplacePending() const { return m_literalReplaceIntent != 0; }
  bool literalReplaceAvailable() const;
  bool literalReplaceAllAvailable() const;
  bool literalScopedReplaceAvailable() const;
  bool literalScopedFindAllAvailable() const;
  QString literalReplaceError() const { return m_literalReplaceError; }
  bool textMutationContextAvailable() const {
    return m_ready && m_nativeEditStateKnown && !m_readOnly &&
        !m_viewReadOnly && !m_recoveryRequired &&
        !textCasePending() && !specialCharacterPending() &&
        !findPending() &&
        !literalReplacePending() && !pageNavigationPending() &&
        !tableSelectionPending() && !exclusiveDocumentOperationPending() &&
        !savePending() && !exportPending() && m_graphicSelectionKnown &&
        !m_graphicSelectionActive && textContextValid() &&
        (m_contextNoSelection || textSelectionValid());
  }
  bool textCaseAvailable() const {
    return textMutationContextAvailable() && !m_textCaseBlocked;
  }
  bool textCasePending() const { return m_pendingTextCaseIntent != 0; }
  QString textCaseError() const { return m_textCaseError; }
  QString languageStatus() const { return m_ready ? m_languageStatus : QString(); }
  bool languageSelectionAvailable() const {
    return textMutationContextAvailable() && !m_languageStatus.isEmpty() &&
        !languageSelectionPending() && !m_languageSelectionBlocked;
  }
  bool languageSelectionPending() const {
    return m_pendingLanguageIntent != 0;
  }
  QString languageSelectionError() const { return m_languageSelectionError; }
  bool listActionAvailable() const {
    return textMutationContextAvailable() && !listActionPending() &&
        !m_listActionBlocked;
  }
  bool listActionPending() const { return m_pendingListActionIntent != 0; }
  QString listActionError() const { return m_listActionError; }
  Q_INVOKABLE bool listStructureAvailable(const QString &uno) const;
  bool listStructurePending() const { return m_listStructureState->pending(); }
  QString listStructureError() const { return m_listStructureState->error; }
  bool paragraphStyleUpdateAvailable() const {
    return textMutationContextAvailable() && !paragraphStyleUpdatePending() &&
        !paragraphStyleCreationPending() && !m_paragraphStyleUpdateBlocked &&
        m_contextNoSelection;
  }
  bool paragraphStyleUpdatePending() const {
    return m_pendingParagraphStyleIntent != 0;
  }
  QString paragraphStyleUpdateError() const {
    return m_paragraphStyleUpdateError;
  }
  bool paragraphStyleCreationAvailable() const {
    return paragraphStyleUpdateAvailable() &&
        !paragraphStyleCreationPending() && !m_paragraphStyleCreationBlocked;
  }
  bool paragraphStyleCreationPending() const {
    return m_pendingParagraphStyleCreationIntent != 0;
  }
  QString paragraphStyleCreationError() const {
    return m_paragraphStyleCreationError;
  }
  quint64 paragraphStyleCatalogueGeneration() const {
    return m_ready ? m_paragraphStyleCatalogueGeneration : 0;
  }
  bool paragraphStyleDeletionAvailable() const {
    return m_ready && m_nativeEditStateKnown && !m_readOnly &&
        !m_viewReadOnly && !m_recoveryRequired &&
        !paragraphStyleDeletionPending() && !m_paragraphStyleDeletionBlocked &&
        !exclusiveDocumentOperationPending() && !savePending() &&
        !exportPending() && m_paragraphStyleCatalogueGeneration &&
        m_styleCatalogueError.isEmpty() && !m_paragraphStyles.isEmpty();
  }
  bool paragraphStyleDeletionPending() const {
    return m_pendingParagraphStyleDeletionIntent != 0;
  }
  QString paragraphStyleDeletionError() const {
    return m_paragraphStyleDeletionError;
  }
  bool specialCharacterAvailable() const {
    return textCaseAvailable() && !specialCharacterPending() &&
        m_pendingTextCaseIntent == 0 && !tableOfContentsPending() &&
        !m_specialCharacterBlocked;
  }
  bool specialCharacterPending() const {
    return m_pendingSpecialCharacterIntent != 0;
  }
  QString specialCharacterError() const { return m_specialCharacterError; }
  bool currentFieldUpdateAvailable() const {
    return m_ready && m_nativeEditStateKnown && !m_readOnly &&
        !m_viewReadOnly && !m_recoveryRequired && m_contextValid &&
        m_contextNoSelection && !m_graphicSelectionActive &&
        !currentFieldUpdatePending() && !m_currentFieldUpdateState->blocked &&
        m_currentFieldUpdateState->observedAvailable &&
        m_currentFieldUpdateState->observedGeneration ==
            m_textContextGeneration &&
        !exclusiveDocumentOperationPending() && !savePending() &&
        !exportPending();
  }
  bool currentFieldUpdatePending() const {
    return m_currentFieldUpdateState->ticket != 0;
  }
  QString currentFieldUpdateError() const {
    return m_currentFieldUpdateState->error;
  }
  bool tableOfContentsAvailable() const {
    return m_ready && m_nativeEditStateKnown && !m_readOnly &&
        !m_viewReadOnly && !m_recoveryRequired && m_tableOfContentsEnabled &&
        !m_tableOfContentsBlocked && !tableOfContentsPending() &&
        !tableOfContentsUpdatePending() && !tableOfContentsRemovalPending() &&
        !tableOfContentsEditPending() &&
        !formulaObjectPending() && !textCasePending() &&
        !specialCharacterPending() && !findPending() &&
        !literalReplacePending() && !pageNavigationPending() &&
        !tableSelectionPending() && !reviewOperationPending() &&
        !exclusiveDocumentOperationPending() &&
        !savePending() && !exportPending() && m_graphicSelectionKnown &&
        !m_graphicSelectionActive && m_contextNoSelection &&
        textContextValid();
  }
  bool tableOfContentsPending() const {
    return m_pendingTableOfContentsIntent != 0;
  }
  QString tableOfContentsError() const { return m_tableOfContentsError; }
  bool tableOfContentsUpdateAvailable() const {
    return m_ready && m_nativeEditStateKnown && !m_readOnly &&
        !m_viewReadOnly && !m_recoveryRequired &&
        m_tableOfContentsUpdateEnabled && !m_tableOfContentsUpdateBlocked &&
        !tableOfContentsUpdatePending() && !tableOfContentsRemovalPending() &&
        !tableOfContentsEditPending() &&
        !tableOfContentsPending() &&
        !formulaObjectPending() && !textCasePending() &&
        !specialCharacterPending() && !findPending() &&
        !literalReplacePending() && !pageNavigationPending() &&
        !tableSelectionPending() && !reviewOperationPending() &&
        !exclusiveDocumentOperationPending() &&
        !savePending() && !exportPending() && m_graphicSelectionKnown &&
        !m_graphicSelectionActive && m_contextNoSelection &&
        textContextValid();
  }
  bool tableOfContentsUpdatePending() const {
    return m_pendingTableOfContentsUpdateIntent != 0;
  }
  QString tableOfContentsUpdateError() const {
    return m_tableOfContentsUpdateError;
  }
  bool fieldsUpdateAvailable() const {
    return m_ready && m_nativeEditStateKnown && !m_readOnly &&
        !m_viewReadOnly && !m_recoveryRequired && !m_fieldsUpdateBlocked &&
        !fieldsUpdatePending() && !exclusiveDocumentOperationPending() &&
        !savePending() && !exportPending();
  }
  bool fieldsUpdatePending() const { return m_pendingFieldsUpdateIntent != 0; }
  QString fieldsUpdateError() const { return m_fieldsUpdateError; }
  bool tableOfContentsRemovalAvailable() const {
    return m_ready && m_nativeEditStateKnown && !m_readOnly &&
        !m_viewReadOnly && !m_recoveryRequired &&
        m_tableOfContentsUpdateEnabled && !m_tableOfContentsRemovalBlocked &&
        !tableOfContentsRemovalPending() && !tableOfContentsUpdatePending() &&
        !tableOfContentsEditPending() &&
        !tableOfContentsPending() && !formulaObjectPending() &&
        !textCasePending() && !specialCharacterPending() && !findPending() &&
        !literalReplacePending() && !pageNavigationPending() &&
        !tableSelectionPending() && !reviewOperationPending() &&
        !exclusiveDocumentOperationPending() &&
        !savePending() && !exportPending() && m_graphicSelectionKnown &&
        !m_graphicSelectionActive && m_contextNoSelection &&
        textContextValid();
  }
  bool tableOfContentsRemovalPending() const {
    return m_pendingTableOfContentsRemovalIntent != 0;
  }
  QString tableOfContentsRemovalError() const {
    return m_tableOfContentsRemovalError;
  }
  bool tableOfContentsEditAvailable() const {
    return m_ready && m_nativeEditStateKnown && !m_readOnly &&
        !m_viewReadOnly && !m_recoveryRequired &&
        m_tableOfContentsUpdateEnabled && !m_tableOfContentsEditBlocked &&
        !tableOfContentsEditPending() && !tableOfContentsRemovalPending() &&
        !tableOfContentsUpdatePending() && !tableOfContentsPending() &&
        !formulaObjectPending() && !textCasePending() &&
        !specialCharacterPending() && !findPending() &&
        !literalReplacePending() && !pageNavigationPending() &&
        !tableSelectionPending() && !reviewOperationPending() &&
        !exclusiveDocumentOperationPending() &&
        !savePending() && !exportPending() && m_graphicSelectionKnown &&
        !m_graphicSelectionActive && m_contextNoSelection &&
        textContextValid();
  }
  bool tableOfContentsEditPending() const {
    return m_pendingTableOfContentsEditIntent != 0;
  }
  QString tableOfContentsEditError() const {
    return m_tableOfContentsEditError;
  }
  bool tableCaptionAvailable() const {
    return m_ready && m_nativeEditStateKnown && !m_readOnly &&
        !m_viewReadOnly && !m_recoveryRequired && m_tableCaptionEnabled &&
        !m_tableCaptionBlocked && !tableCaptionPending() &&
        !imageCaptionPending() &&
        !exclusiveDocumentOperationPending() && !savePending() &&
        !exportPending() && m_graphicSelectionKnown &&
        !m_graphicSelectionActive && m_contextNoSelection &&
        textContextValid() && m_tableContextValid &&
        m_tableContextGeneration && m_tableRows > 0 && m_tableColumns > 0 &&
        m_tableRow >= 0 && m_tableRow < m_tableRows &&
        m_tableColumn >= 0 && m_tableColumn < m_tableColumns;
  }
  bool tableCaptionPending() const {
    return m_pendingTableCaptionIntent != 0;
  }
  QString tableCaptionError() const { return m_tableCaptionError; }
  bool imageCaptionAvailable() const {
    return m_ready && m_nativeEditStateKnown && !m_readOnly &&
        !m_viewReadOnly && !m_recoveryRequired && m_tableCaptionEnabled &&
        !m_imageCaptionBlocked && !imageCaptionPending() &&
        !tableCaptionPending() && !exclusiveDocumentOperationPending() &&
        !savePending() && !exportPending() && m_graphicSelectionKnown &&
        m_graphicSelectionActive && !m_writerGraphicId.isEmpty() &&
        m_graphicGeneration != 0;
  }
  bool imageCaptionPending() const {
    return m_pendingImageCaptionIntent != 0;
  }
  QString imageCaptionError() const { return m_imageCaptionError; }
  QString captionTarget() const {
    if (tableCaptionAvailable())
      return QStringLiteral("table");
    if (imageCaptionAvailable())
      return QStringLiteral("image");
    return {};
  }
  QString graphicSelectionId() const { return m_writerGraphicId; }
  quint64 graphicSelectionGeneration() const { return m_graphicGeneration; }
  QRectF graphicSelectionBounds() const { return m_graphicBounds; }
  bool graphicSelectionSizeAvailable() const {
    return m_ready && m_graphicSelectionKnown && m_graphicSelectionActive &&
        !m_writerGraphicId.isEmpty() && m_graphicGeneration != 0 &&
        m_graphicBounds.isValid() && m_graphicRotation == 0;
  }
  QVariantList graphicSelectionHandles() const { return m_graphicHandles; }
  bool graphicSelectionAsChar() const { return m_graphicAnchorAsChar; }
  bool imageCopyAvailable() const;
  bool imageResizeAvailable() const {
    return m_ready && m_nativeEditStateKnown && !m_readOnly &&
        !m_viewReadOnly && !m_recoveryRequired && !imageResizePending() &&
        !m_imageResizeBlocked &&
        !exclusiveDocumentOperationPending() && !savePending() &&
        !exportPending() && m_graphicSelectionKnown &&
        m_graphicSelectionActive && !m_writerGraphicId.isEmpty() &&
        m_graphicGeneration != 0 && m_graphicBounds.isValid() &&
        m_graphicHandles.size() == 8 && m_graphicRotation == 0;
  }
  bool imageResizePending() const { return m_pendingImageResizeIntent != 0; }
  QString imageResizeError() const { return m_imageResizeError; }
  bool formulaObjectAvailable() const {
    return m_ready && m_nativeEditStateKnown && !m_readOnly &&
        !m_viewReadOnly && !m_recoveryRequired && !m_formulaObjectBlocked &&
        !formulaObjectPending() && !textCasePending() &&
        !specialCharacterPending() && !tableOfContentsPending() &&
        !tableOfContentsUpdatePending() && !tableOfContentsRemovalPending() &&
        !tableOfContentsEditPending() &&
        !findPending() && !literalReplacePending() &&
        !pageNavigationPending() && !tableSelectionPending() &&
        !reviewOperationPending() && !exclusiveDocumentOperationPending() &&
        !savePending() && !exportPending() &&
        m_graphicSelectionKnown && !m_graphicSelectionActive &&
        m_contextNoSelection && textContextValid();
  }
  bool formulaObjectPending() const {
    return m_pendingFormulaObjectIntent != 0;
  }
  QString formulaObjectError() const { return m_formulaObjectError; }
  QStringList fontFamilies() const { return m_ready ? m_fontFamilies : QStringList(); }
  QString fontCatalogueError() const { return m_ready ? m_fontCatalogueError : QString(); }
  bool increaseFontSizeAvailable() const {
    return fontSizeStepAvailable(true);
  }
  bool decreaseFontSizeAvailable() const {
    return fontSizeStepAvailable(false);
  }
  bool fontSizeStepPending() const {
    return m_pendingFontSizeStepIntent != 0;
  }
  QString fontSizeStepError() const { return m_fontSizeStepError; }
  QStringList paragraphStyles() const { return m_ready ? m_paragraphStyles : QStringList(); }
  QString styleCatalogueError() const { return m_ready ? m_styleCatalogueError : QString(); }
  QStringList characterStyles() const {
    return m_ready ? m_characterStyles : QStringList();
  }
  QString characterStyleCatalogueError() const {
    return m_ready ? m_characterStyleCatalogueError : QString();
  }
  bool characterStyleApplicationAvailable() const {
    return textMutationContextAvailable() &&
        m_characterStyleCatalogueError.isEmpty() && !m_characterStyles.isEmpty();
  }
  bool undoRedoHistoryKnown() const {
    return m_ready && m_undoRedoHistoryGeneration && !m_historyInputPending &&
        m_undoRedoHistoryError.isEmpty();
  }
  QStringList undoHistory() const {
    return undoRedoHistoryKnown() ? m_undoHistory : QStringList();
  }
  QStringList redoHistory() const {
    return undoRedoHistoryKnown() ? m_redoHistory : QStringList();
  }
  quint64 undoRedoHistoryGeneration() const {
    return m_ready ? m_undoRedoHistoryGeneration : 0;
  }
  QString undoRedoHistoryError() const {
    return m_ready ? m_undoRedoHistoryError : QString();
  }
  bool dirty() const { return m_dirty; }
  bool dirtyStateUnknown() const { return m_dirty && !m_confirmedDirty; }
  QString dirtyStateReason() const { return m_dirtyReason; }
  enum CommandSemantics { ReadOnly, Navigation, Mutating, Conditional };
  static CommandSemantics commandSemantics(const QString &uno);
  bool savePending() const { return m_saveRequest != 0; }
  bool copyPending() const { return m_copyRequest != 0; }
  bool exportPending() const { return m_exportRequest != 0; }
  bool recoveryRequired() const { return m_recoveryRequired; }
  Lifecycle lifecycle() const { return m_lifecycle; }
  QString surroundingText() const { return m_contextText; }
  int cursorPosition() const { return m_contextCursor; }
  int anchorPosition() const { return m_contextAnchor; }
  bool textContextValid() const { return m_contextValid && m_ready; }
  bool documentSearchContextAvailable() const {
    return m_ready && !m_graphicSelectionActive &&
           (m_contextValid || m_searchCaretAvailable);
  }
  bool textSelectionValid() const {
    return textContextValid() && m_selectionValid;
  }
  bool replaceTextContext(const QString &expectedText, int expectedCursor,
                          int from, int length, const QString &commit);
  void setSelectionHandle(bool start, QPoint twips);
  QString error() const { return m_error; }
  QString errorSeverity() const { return "error"; }
  QString title() const { return m_title; }
  QUrl documentUrl() const { return m_path.isEmpty() ? QUrl() : QUrl::fromLocalFile(m_path); }
  quint64 documentEpoch() const { return m_epoch; }
  QString runtimeVersion() const { return m_version; }
  QString pageStatus() const {
    return m_ready ? (m_visiblePageGeometryKnown ? m_visiblePageStatus
                                                 : m_pageStatus)
                   : QString();
  }
  QString wordCountStatus() const { return m_ready ? m_wordCountStatus : QString(); }
  QString pageStyleName() const {
    return pageStyleNameObserved() ? m_pageStyleName : QString();
  }
  bool pageStyleNameObserved() const {
    return m_ready && m_pageStyleNameObserved;
  }
  QString objectStatusText() const {
    return m_ready && !m_graphicSelectionActive ? m_objectStatusText : QString();
  }
  QSize documentSize() const { return m_size; }
  QVariantMap verticalRulerGeometry() const;
  bool horizontalRulerAvailable() const {
    return m_ready && m_horizontalRuler.valid;
  }
  int horizontalRulerMargin1Mm100() const {
    return m_horizontalRuler.margin1Mm100;
  }
  int horizontalRulerMargin2Mm100() const {
    return m_horizontalRuler.margin2Mm100;
  }
  int horizontalRulerLeftOffsetMm100() const {
    return m_horizontalRuler.leftOffsetMm100;
  }
  int horizontalRulerPageOffsetMm100() const {
    return m_horizontalRuler.pageOffsetMm100;
  }
  int horizontalRulerPageWidthMm100() const {
    return m_horizontalRuler.pageWidthMm100;
  }
  QString horizontalRulerUnit() const { return m_horizontalRuler.unit; }
  QVariantList horizontalRulerTabs() const {
    QVariantList tabs;
    if (!horizontalRulerAvailable())
      return tabs;
    tabs.reserve(m_horizontalRuler.tabs.size());
    for (const auto &tab : m_horizontalRuler.tabs)
      tabs.append(QVariantMap{{QStringLiteral("positionMm100"),
                               tab.positionMm100},
                              {QStringLiteral("style"), tab.style}});
    return tabs;
  }
  QRectF caret() const { return m_caret; }
  bool currentWordMisspelled() const {
    return m_ready && m_currentWordMisspelled;
  }
  int cacheKiB() const {
    qint64 bytes = 0;
    for (const auto &image : m_visibleImages)
      bytes += image.sizeInBytes();
    return m_cache.totalCost() + int(bytes / 1024);
  }
  quint64 revision() const { return m_revision; }
  double openMs() const { return m_openMs; }
  double readyMs() const { return m_readyMs; }
  double firstTileMs() const { return m_firstTileMs; }
  QImage tile(const QString &key) const;
  void requestTiles(const QList<TileRequest> &requests);
  void setVisibleTiles(const QList<TileRequest> &requests);
  int pendingTileCount() const { return m_flight.size(); }
  quint64 paintRequests() const { return m_paintRequests; }
  quint64 paintedTiles() const { return m_paintedTiles; }
  quint64 cacheHits() const { return m_cacheHits; }
  quint64 cacheMisses() const { return m_cacheMisses; }
  void setViewport(QRect area, QSize pixels, QSize twips);
  void key(int type, int character, int code, quint64 navigationTicket = 0);
  void mouse(int type, QPoint twips, int count, int buttons, int modifiers);
  bool requestPointerMenu(QPoint twips, quint64 ticket);
  void composition(int type, const QString &text);
  Q_INVOKABLE bool canOpenDroppedWriterDocument(const QUrl &url) const;
  Q_INVOKABLE void open(const QUrl &url, bool discardChanges = false);
  Q_INVOKABLE void createWriter(bool discardChanges = false);
  Q_INVOKABLE void close(bool discardChanges = false);
  Q_INVOKABLE void stop(bool discardChanges = false);
  Q_INVOKABLE void save(const QUrl &url = {});
  Q_INVOKABLE void saveAs(const QUrl &url, const QString &format, quint64 expectedEpoch);
  Q_INVOKABLE void saveCopy(const QUrl &url, quint64 expectedEpoch);
  Q_INVOKABLE void saveCopyWithFormat(const QUrl &url, const QString &format,
                                      quint64 expectedEpoch);
  Q_INVOKABLE void exportPdf(const QUrl &url, quint64 expectedEpoch);
  Q_INVOKABLE bool pdfPageRangeValid(const QString &range,
                                    int observedPageCount) const;
  Q_INVOKABLE void exportPdfPages(const QUrl &url, const QString &range,
                                  int observedPageCount, quint64 expectedEpoch);
  Q_INVOKABLE void exportPdfWithOptions(
      const QUrl &url, const QString &range, int observedPageCount,
      bool losslessImages, quint64 expectedEpoch);
  Q_INVOKABLE void exportPdfWithOptions(
      const QUrl &url, const QString &range, int observedPageCount,
      bool losslessImages, int jpegQuality, quint64 expectedEpoch,
      int imageResolutionDpi = -1, bool viewAfterExport = false);
  Q_INVOKABLE void exportEpub(const QUrl &url, quint64 expectedEpoch);
  Q_INVOKABLE void exportHtml(const QUrl &url, quint64 expectedEpoch);
  // true means queued edit intent; actual mutation is observed in native callbacks.
  Q_INVOKABLE bool insertPageBreak(quint64 expectedEpoch);
  Q_INVOKABLE bool insertLineBreak(quint64 expectedEpoch);
  Q_INVOKABLE bool insertColumnBreak(quint64 expectedEpoch);
  Q_INVOKABLE bool insertNonBreakingSpace(quint64 expectedEpoch);
  Q_INVOKABLE bool insertNonBreakingHyphen(quint64 expectedEpoch);
  Q_INVOKABLE bool insertSoftHyphen(quint64 expectedEpoch);
  Q_INVOKABLE bool insertPageNumberField(quint64 expectedEpoch);
  Q_INVOKABLE bool insertPageCountField(quint64 expectedEpoch);
  Q_INVOKABLE bool insertFixedDateField(quint64 expectedEpoch);
  Q_INVOKABLE bool insertTitleField(quint64 expectedEpoch);
  Q_INVOKABLE bool insertFootnote(quint64 expectedEpoch);
  Q_INVOKABLE bool insertEndnote(quint64 expectedEpoch);
  Q_INVOKABLE bool insertPlainTextContentControl(
      quint64 expectedEpoch, quint64 expectedContextGeneration);
  Q_INVOKABLE bool insertBookmark(const QString &name, quint64 expectedEpoch);
  Q_INVOKABLE bool deleteBookmark(const QString &name,
                                  quint64 expectedCatalogueGeneration,
                                  quint64 expectedEpoch);
  Q_INVOKABLE bool goToBookmark(const QString &name,
                                quint64 expectedCatalogueGeneration,
                                quint64 expectedEpoch);
  Q_INVOKABLE bool insertSection(const QString &name, quint64 expectedEpoch);
  Q_INVOKABLE bool renameOnlySection(const QString &name,
                                     quint64 expectedEpoch);
  Q_INVOKABLE bool removeOnlySection(quint64 expectedEpoch);
  Q_INVOKABLE bool insertHyperlink(const QString &text, const QString &url,
                                   quint64 expectedEpoch,
                                   quint64 expectedContextGeneration);
  Q_INVOKABLE bool confirmHyperlinkOpen(quint64 expectedEpoch,
                                       quint64 expectedRequestId);
  Q_INVOKABLE bool cancelHyperlinkOpen(quint64 expectedEpoch,
                                      quint64 expectedRequestId);
  Q_INVOKABLE bool requestHyperlinkOpenAtCursor(quint64 expectedEpoch);
  Q_INVOKABLE bool insertSpecialCharacter(
      const QString &symbols, const QString &fontName, quint64 expectedEpoch,
      quint64 expectedContextGeneration);
  Q_INVOKABLE bool insertTableOfContents(
      quint64 expectedEpoch, quint64 expectedContextGeneration);
  Q_INVOKABLE bool insertIndexEntry(
      quint64 expectedEpoch, quint64 expectedContextGeneration);
  Q_INVOKABLE bool updateTableOfContents(
      quint64 expectedEpoch, quint64 expectedContextGeneration);
  Q_INVOKABLE bool updateFields(quint64 expectedEpoch);
  Q_INVOKABLE bool updateCurrentField(
      quint64 expectedEpoch, quint64 expectedContextGeneration);
  Q_INVOKABLE bool removeTableOfContents(
      quint64 expectedEpoch, quint64 expectedContextGeneration);
  Q_INVOKABLE bool editTableOfContents(
      const QString &title, quint64 expectedEpoch,
      quint64 expectedContextGeneration);
  Q_INVOKABLE bool insertTableCaption(
      const QString &caption, quint64 expectedEpoch,
      quint64 expectedContextGeneration,
      quint64 expectedTableContextGeneration);
  Q_INVOKABLE bool insertImageCaption(
      const QString &caption, quint64 expectedEpoch,
      const QString &expectedGraphicId,
      quint64 expectedGraphicGeneration);
  Q_INVOKABLE bool insertFormulaObject(
      quint64 expectedEpoch, quint64 expectedContextGeneration);
  Q_INVOKABLE bool insertReference(const QString &target,
                                   quint64 expectedEpoch,
                                   quint64 expectedContextGeneration);
  Q_INVOKABLE bool insertComment(const QString &text, const QString &author,
                                 quint64 expectedEpoch,
                                 quint64 expectedContextGeneration);
  Q_INVOKABLE bool goToComment(const QString &id,
                               quint64 expectedCatalogueGeneration,
                               quint64 expectedEpoch);
  Q_INVOKABLE bool deleteComment(const QString &id,
                                 quint64 expectedCatalogueGeneration,
                                 quint64 expectedEpoch);
  Q_INVOKABLE bool goToRedline(const QString &id,
                               quint64 expectedCatalogueGeneration,
                               quint64 expectedEpoch);
  Q_INVOKABLE bool decideRedline(const QString &id, bool accept,
                                 quint64 expectedCatalogueGeneration,
                                 quint64 expectedEpoch);
  Q_INVOKABLE bool decideRedlineAndMoveToNext(
      const QString &id, bool accept, quint64 expectedCatalogueGeneration,
      quint64 expectedEpoch);
  Q_INVOKABLE bool decideAllRedlines(bool accept,
                                     quint64 expectedCatalogueGeneration,
                                     quint64 expectedEpoch);
  Q_INVOKABLE bool reinstateRedline(const QString &id,
                                    quint64 expectedCatalogueGeneration,
                                    quint64 expectedEpoch);
  Q_INVOKABLE bool setTrackedChangesVisible(bool visible,
                                            quint64 expectedEpoch);
  Q_INVOKABLE bool setFormattingMarksVisible(bool visible,
                                             quint64 expectedEpoch);
  Q_INVOKABLE bool setViewLayoutMode(const QString &mode,
                                     quint64 expectedEpoch);
  Q_INVOKABLE bool setSelectionMode(int mode, quint64 expectedEpoch);
  Q_INVOKABLE bool applyUndoRedoHistory(const QString &commandId, int steps,
                                        quint64 expectedEpoch,
                                        quint64 expectedGeneration);
  Q_INVOKABLE bool setSpellcheckEnabled(bool enabled,
                                        quint64 expectedEpoch);
  Q_INVOKABLE bool setOnlineAutoFormatEnabled(bool enabled,
                                              quint64 expectedEpoch);
  Q_INVOKABLE bool setFormatPaintbrushActive(bool active, bool persistent,
                                             quint64 expectedEpoch);
  Q_INVOKABLE bool goToPage(int physicalPage, quint64 expectedEpoch);
  Q_INVOKABLE bool findLiteral(const QString &text, bool backward, bool matchCase,
                               quint64 expectedEpoch, bool wholeWords = false,
                               bool matchDiacritics = false);
  Q_INVOKABLE bool findRegularExpression(const QString &pattern, bool backward,
                                         bool matchCase, quint64 expectedEpoch,
                                         bool matchDiacritics = false);
  Q_INVOKABLE bool findAllRegularExpression(
      const QString &pattern, bool matchCase, quint64 expectedEpoch,
      bool matchDiacritics = false, bool selectionOnly = false,
      quint64 expectedSelectionGeneration = 0, QRectF scopeCaret = {});
  Q_INVOKABLE bool findAllLiteral(const QString &text, bool matchCase,
                                  quint64 expectedEpoch, bool wholeWords = false,
                                  bool selectionOnly = false,
                                  quint64 expectedSelectionGeneration = 0,
                                  QRectF scopeCaret = {},
                                  bool matchDiacritics = false);
  Q_INVOKABLE bool replaceCurrentLiteral(
      const QString &text, const QString &replacement, bool matchCase,
      quint64 expectedEpoch, quint64 expectedFindMatchTicket,
      quint64 expectedContextGeneration, bool wholeWords = false,
      bool matchDiacritics = false);
  Q_INVOKABLE bool replaceCurrentRegularExpression(
      const QString &pattern, const QString &replacement, bool matchCase,
      quint64 expectedEpoch, quint64 expectedFindMatchTicket,
      quint64 expectedContextGeneration, bool matchDiacritics = false);
  Q_INVOKABLE bool replaceAllLiteral(
      const QString &text, const QString &replacement, bool matchCase,
      quint64 expectedEpoch, quint64 expectedContextGeneration,
      bool wholeWords = false, bool selectionOnly = false, QRectF scopeCaret = {},
      bool matchDiacritics = false);
  Q_INVOKABLE bool replaceAllRegularExpression(
      const QString &pattern, const QString &replacement, bool matchCase,
      quint64 expectedEpoch, quint64 expectedContextGeneration,
      bool matchDiacritics = false, bool selectionOnly = false,
      QRectF scopeCaret = {});
  Q_INVOKABLE bool changeTextCase(const QString &uno, quint64 expectedEpoch,
                                  quint64 expectedContextGeneration);
  Q_INVOKABLE bool applyListAction(const QString &uno, quint64 expectedEpoch,
                                   quint64 expectedContextGeneration);
  Q_INVOKABLE bool applyListStructure(const QString &uno, quint64 expectedEpoch,
                                      quint64 expectedContextGeneration);
  Q_INVOKABLE bool applyCharacterStyle(
      const QString &styleName, quint64 expectedEpoch,
      quint64 expectedContextGeneration);
  Q_INVOKABLE bool updateParagraphStyle(
      const QString &styleName, quint64 expectedEpoch,
      quint64 expectedContextGeneration);
  Q_INVOKABLE bool createParagraphStyle(
      const QString &styleName, quint64 expectedEpoch,
      quint64 expectedContextGeneration);
  Q_INVOKABLE bool deleteParagraphStyle(
      const QString &styleName, quint64 expectedCatalogueGeneration,
      quint64 expectedEpoch);
  Q_INVOKABLE bool setLanguage(const QString &scope, const QString &language,
                               quint64 expectedEpoch,
                               quint64 expectedContextGeneration);
  bool pageBreakAvailable() const { return m_pageBreakEnabled && !m_pageBreakPending && imageInsertionAvailable(); }
  // Writer 25.8.3.2 LOK does not publish an InsertLinebreak state callback.
  // The typed worker therefore revalidates the native writable A11y cursor,
  // selection and history boundary before dispatch.
  bool lineBreakAvailable() const { return !m_notePending && imageInsertionAvailable(); }
  bool nonBreakingSpaceAvailable() const { return !m_notePending && imageInsertionAvailable(); }
  bool nonBreakingHyphenAvailable() const { return !m_notePending && imageInsertionAvailable(); }
  bool softHyphenAvailable() const { return !m_notePending && imageInsertionAvailable(); }
  bool columnBreakAvailable() const { return m_columnBreakEnabled && !m_notePending && imageInsertionAvailable(); }
  bool pageNumberFieldAvailable() const { return m_pageNumberFieldEnabled && !m_notePending && imageInsertionAvailable(); }
  bool pageCountFieldAvailable() const { return m_pageCountFieldEnabled && !m_notePending && imageInsertionAvailable(); }
  bool fixedDateFieldAvailable() const { return m_fixedDateFieldEnabled && !m_notePending && imageInsertionAvailable(); }
  bool titleFieldAvailable() const { return m_titleFieldEnabled && !m_notePending && imageInsertionAvailable(); }
  bool footnoteAvailable() const { return m_footnoteEnabled && !m_notePending && imageInsertionAvailable(); }
  bool endnoteAvailable() const { return m_endnoteEnabled && !m_notePending && imageInsertionAvailable(); }
  bool plainTextContentControlAvailable() const {
    return m_plainTextContentControlEnabled && !m_notePending &&
           textMutationContextAvailable() && textSelectionValid() &&
           m_nativeTextSelectionActive && !m_tableContextValid;
  }
  bool indexEntryAvailable() const {
    return m_indexEntryState->enabled && !m_indexEntryState->blocked &&
        !indexEntryPending() && textMutationContextAvailable() &&
        textSelectionValid() && m_nativeTextSelectionActive &&
        !m_tableContextValid && currentTextSelection().size() > 0 &&
        currentTextSelection().size() <= 4096;
  }
  bool indexEntryPending() const { return m_indexEntryState->intent != 0; }
  QString indexEntryError() const { return m_indexEntryState->error; }
  QString selectedText() const { return currentTextSelection(); }
  bool bookmarkInsertionAvailable() const {
    return m_bookmarkState->enabled && !m_bookmarkState->insertionPending &&
           !m_bookmarkState->insertionBlocked &&
           imageInsertionAvailable();
  }
  bool bookmarkInsertionPending() const {
    return m_bookmarkState->insertionPending;
  }
  QString bookmarkInsertionError() const {
    return m_bookmarkState->insertionError;
  }
  bool bookmarkDeletionAvailable() const;
  bool bookmarkDeletionPending() const {
    return m_bookmarkState->deletionIntent != 0;
  }
  QString bookmarkDeletionError() const {
    return m_bookmarkState->deletionError;
  }
  QStringList bookmarks() const {
    return m_ready ? m_bookmarkState->catalogue : QStringList();
  }
  quint64 bookmarkCatalogueGeneration() const {
    return m_ready ? m_bookmarkState->catalogueGeneration : 0;
  }
  QString bookmarkCatalogueError() const {
    return m_ready ? m_bookmarkState->catalogueError : QString();
  }
  bool bookmarkNavigationAvailable() const {
    return m_ready && !m_recoveryRequired && !savePending() &&
        !exportPending() && !pageNavigationPending() && !findPending() &&
        !literalReplacePending() && !tableSelectionPending() &&
        !commentNavigationPending() && !redlineNavigationPending() &&
        !bookmarkNavigationPending() && !m_bookmarkState->navigationBlocked &&
        !exclusiveDocumentOperationPending() &&
        !bookmarkNavigationConflictPending() &&
        m_bookmarkState->catalogueError.isEmpty() &&
        m_bookmarkState->catalogueGeneration &&
        !m_bookmarkState->catalogue.isEmpty();
  }
  bool bookmarkNavigationPending() const {
    return m_bookmarkState->navigationTicket != 0;
  }
  QString bookmarkNavigationError() const {
    return m_bookmarkState->navigationError;
  }
  QString bookmarkNavigationConfirmation() const {
    return m_ready ? m_bookmarkState->navigationConfirmation : QString();
  }
  int bookmarkNavigationPage() const {
    return m_ready ? m_bookmarkState->navigationPage : 0;
  }
  QString selectedBookmarkName() const {
    return m_ready ? m_bookmarkState->selectedName : QString();
  }
  bool sectionInsertionAvailable() const {
    return m_sectionState->enabled && !m_sectionState->insertionPending &&
           !m_sectionState->insertionBlocked &&
           imageInsertionAvailable();
  }
  bool sectionInsertionPending() const {
    return m_sectionState->insertionPending;
  }
  QString sectionInsertionError() const {
    return m_sectionState->insertionError;
  }
  bool sectionRenameAvailable() const {
    return m_ready && m_nativeEditStateKnown && !m_readOnly &&
        !m_viewReadOnly && !m_recoveryRequired && m_sectionState->renameEnabled &&
        !m_sectionState->renameBlocked && !sectionRenamePending() &&
        !exclusiveDocumentOperationPending() && !savePending() &&
        !exportPending();
  }
  bool sectionRenamePending() const { return m_sectionState->renameIntent != 0; }
  QString sectionRenameError() const { return m_sectionState->renameError; }
  bool sectionRemovalAvailable() const {
    return m_ready && m_nativeEditStateKnown && !m_readOnly &&
        !m_viewReadOnly && !m_recoveryRequired && m_sectionState->renameEnabled &&
        !m_sectionState->removalBlocked && !sectionRemovalPending() &&
        m_unconfirmedEdits.isEmpty() && !pageNavigationPending() &&
        !findPending() && !literalReplacePending() &&
        !tableSelectionPending() && !commentNavigationPending() &&
        !redlineNavigationPending() && !exclusiveDocumentOperationPending() &&
        !savePending() && !exportPending();
  }
  bool sectionRemovalPending() const {
    return m_sectionState->removalIntent != 0;
  }
  QString sectionRemovalError() const { return m_sectionState->removalError; }
  bool hyperlinkInsertionAvailable() const {
    return m_hyperlinkState->enabled && !m_hyperlinkState->insertionPending &&
           !m_hyperlinkState->insertionBlocked &&
           !tableOfContentsPending() && !tableOfContentsUpdatePending() &&
           !tableOfContentsRemovalPending() && !tableOfContentsEditPending() &&
           !formulaObjectPending() && !exclusiveDocumentOperationPending() &&
           m_ready && !m_readOnly &&
           !m_recoveryRequired && !savePending() &&
           !exportPending() && m_graphicSelectionKnown &&
           !m_graphicSelectionActive && textContextValid() &&
           (m_contextNoSelection || textSelectionValid());
  }
  bool hyperlinkInsertionPending() const {
    return m_hyperlinkState->insertionPending;
  }
  QString hyperlinkInsertionError() const {
    return m_hyperlinkState->insertionError;
  }
  bool hyperlinkOpenPending() const { return !m_hyperlinkState->openUrl.isEmpty(); }
  QUrl hyperlinkOpenUrl() const { return m_hyperlinkState->openUrl; }
  quint64 hyperlinkOpenRequestId() const {
    return m_hyperlinkState->openRequestId;
  }
  QString hyperlinkOpenError() const { return m_hyperlinkState->openError; }
  bool referenceInsertionAvailable() const {
    return m_referenceState->enabled && !m_referenceState->pending &&
           !m_referenceState->blocked &&
           imageInsertionAvailable();
  }
  bool referenceInsertionPending() const { return m_referenceState->pending; }
  QString referenceInsertionError() const { return m_referenceState->error; }
  bool commentInsertionAvailable() const {
    return m_commentEnabled && !m_commentPending && !m_commentBlocked &&
           !exclusiveDocumentOperationPending() &&
           m_ready && !m_readOnly && !m_recoveryRequired && !savePending() &&
           !exportPending() && m_graphicSelectionKnown &&
           !m_graphicSelectionActive && textContextValid() &&
           (m_contextNoSelection || textSelectionValid());
  }
  bool commentInsertionPending() const { return m_commentPending; }
  QString commentInsertionError() const { return m_commentError; }
  QVariantList comments() const { return m_ready ? m_comments : QVariantList(); }
  quint64 commentCatalogueGeneration() const {
    return m_ready ? m_commentCatalogueGeneration : 0;
  }
  QString commentCatalogueError() const {
    return m_ready ? m_commentCatalogueError : QString();
  }
  bool commentNavigationAvailable() const {
    return m_ready && !m_recoveryRequired && !savePending() &&
        !exportPending() && !pageNavigationPending() && !findPending() &&
        !literalReplacePending() && !tableSelectionPending() &&
        !commentNavigationPending() && !redlineNavigationPending() &&
        !exclusiveDocumentOperationPending() &&
        !bookmarkNavigationConflictPending() &&
        !m_commentNavigationBlocked && m_commentCatalogueError.isEmpty() &&
        m_commentCatalogueGeneration && !m_comments.isEmpty();
  }
  bool commentNavigationPending() const { return m_commentNavigationTicket != 0; }
  QString commentNavigationError() const { return m_commentNavigationError; }
  QString selectedCommentId() const { return m_ready ? m_selectedCommentId : QString(); }
  bool commentDeletionContextAvailable() const;
  bool commentDeletionAvailable() const;
  bool commentDeletionPending() const { return m_pendingCommentDeletionIntent != 0; }
  QString commentDeletionError() const { return m_commentDeletionError; }
  QVariantList redlines() const { return m_ready ? m_redlines : QVariantList(); }
  quint64 redlineCatalogueGeneration() const {
    return m_ready ? m_redlineCatalogueGeneration : 0;
  }
  QString redlineCatalogueError() const {
    return m_ready ? m_redlineCatalogueError : QString();
  }
  bool redlineNavigationPending() const { return m_redlineNavigationTicket != 0; }
  bool redlineNavigationAvailable() const {
    return m_ready && !m_recoveryRequired && !savePending() &&
        !exportPending() && !pageNavigationPending() && !findPending() &&
        !literalReplacePending() &&
        !tableSelectionPending() && !commentNavigationPending() &&
        !exclusiveDocumentOperationPending() && !redlineNavigationPending() &&
        !m_redlineNavigationBlocked && m_redlineCatalogueError.isEmpty() &&
        m_redlineCatalogueGeneration && !m_redlines.isEmpty();
  }
  QString redlineNavigationError() const { return m_redlineNavigationError; }
  QString selectedRedlineId() const { return m_ready ? m_selectedRedlineId : QString(); }
  bool redlineDecisionAvailable() const;
  bool redlineDecisionToNextAvailable() const {
    return redlineDecisionAvailable();
  }
  bool redlineBulkDecisionAvailable() const;
  bool redlineReinstateAvailable() const;
  bool redlineDecisionPending() const { return m_redlineDecisionState->pending(); }
  QString redlineDecisionError() const { return m_redlineDecisionState->error; }
  bool trackedChangesVisibilityKnown() const {
    return m_ready && m_trackedChangesVisibilityKnown;
  }
  bool trackedChangesVisible() const {
    return trackedChangesVisibilityKnown() && m_trackedChangesVisible;
  }
  bool trackedChangesVisibilityPending() const {
    return m_trackedChangesVisibilityTicket != 0;
  }
  bool trackedChangesVisibilityAvailable() const {
    return m_ready && !m_recoveryRequired &&
        m_trackedChangesVisibilityKnown &&
        !m_trackedChangesVisibilityBlocked &&
        !trackedChangesVisibilityPending() && !savePending() &&
        !exportPending() && !pageNavigationPending() && !findPending() &&
        !literalReplacePending() && !tableSelectionPending() &&
        !commentNavigationPending() && !redlineNavigationPending() &&
        !exclusiveDocumentOperationPending();
  }
  QString trackedChangesVisibilityError() const {
    return m_trackedChangesVisibilityError;
  }
  bool formattingMarksKnown() const {
    return m_ready && m_formattingMarksKnown;
  }
  bool formattingMarksVisible() const {
    return formattingMarksKnown() && m_formattingMarksVisible;
  }
  bool formattingMarksPending() const { return m_formattingMarksTicket != 0; }
  bool formattingMarksAvailable() const {
    return m_ready && !m_readOnly && !m_viewReadOnly &&
        !m_recoveryRequired && m_formattingMarksKnown &&
        !m_formattingMarksBlocked && !formattingMarksPending() &&
        !savePending() && !exportPending() && !pageNavigationPending() &&
        !findPending() && !literalReplacePending() &&
        !tableSelectionPending() && !commentNavigationPending() &&
        !redlineNavigationPending() && !exclusiveDocumentOperationPending();
  }
  QString formattingMarksError() const { return m_formattingMarksError; }
  bool viewLayoutKnown() const {
    return m_ready && m_viewLayoutState->known;
  }
  QString viewLayoutMode() const {
    return viewLayoutKnown() ? m_viewLayoutState->mode : QString();
  }
  bool viewLayoutPending() const { return m_viewLayoutState->ticket != 0; }
  bool viewLayoutAvailable() const {
    return m_ready && !m_recoveryRequired && m_viewLayoutState->known &&
        !m_viewLayoutState->blocked && !viewLayoutPending() &&
        !savePending() && !exportPending() && !pageNavigationPending() &&
        !findPending() && !literalReplacePending() &&
        !tableSelectionPending() && !commentNavigationPending() &&
        !redlineNavigationPending() && !exclusiveDocumentOperationPending();
  }
  QString viewLayoutError() const { return m_viewLayoutState->error; }
  bool selectionModeKnown() const {
    return m_ready && m_selectionModeState->known;
  }
  int selectionMode() const {
    return selectionModeKnown() ? m_selectionModeState->mode : -1;
  }
  bool selectionModePending() const {
    return m_selectionModeState->ticket != 0;
  }
  bool selectionModeAvailable() const {
    return m_ready && !m_recoveryRequired &&
        m_selectionModeState->known && !m_selectionModeState->blocked &&
        !selectionModePending() && !savePending() && !exportPending() &&
        !pageNavigationPending() && !findPending() &&
        !literalReplacePending() && !tableSelectionPending() &&
        !commentNavigationPending() && !redlineNavigationPending() &&
        !exclusiveDocumentOperationPending();
  }
  QString selectionModeError() const {
    return m_selectionModeState->error;
  }
  bool spellcheckDictionaryAvailable() const {
    return m_ready && m_spellcheckDictionaryAvailable;
  }
  bool spellcheckKnown() const {
    return m_ready && m_spellcheckDictionaryAvailable && m_spellcheckKnown;
  }
  bool spellcheckEnabled() const {
    return spellcheckKnown() && m_spellcheckEnabled;
  }
  bool spellcheckPending() const { return m_spellcheckTicket != 0; }
  bool spellcheckAvailable() const {
    return m_ready && m_spellcheckDictionaryAvailable && !m_recoveryRequired &&
        m_spellcheckKnown && !m_spellcheckBlocked && !spellcheckPending() &&
        !savePending() && !exportPending() && !pageNavigationPending() &&
        !findPending() && !literalReplacePending() &&
        !tableSelectionPending() && !commentNavigationPending() &&
        !redlineNavigationPending() && !exclusiveDocumentOperationPending();
  }
  QString spellcheckError() const { return m_spellcheckError; }
  bool onlineAutoFormatKnown() const {
    return m_ready && m_onlineAutoFormatState->known;
  }
  bool onlineAutoFormatEnabled() const {
    return onlineAutoFormatKnown() && m_onlineAutoFormatState->enabled;
  }
  bool onlineAutoFormatPending() const {
    return m_onlineAutoFormatState->ticket != 0;
  }
  bool onlineAutoFormatAvailable() const {
    return m_ready && m_nativeEditStateKnown && !m_readOnly &&
        !m_viewReadOnly && !m_recoveryRequired && textContextValid() &&
        !m_graphicSelectionActive && m_onlineAutoFormatState->known &&
        !m_onlineAutoFormatState->blocked && !onlineAutoFormatPending() &&
        !savePending() && !exportPending() && !pageNavigationPending() &&
        !findPending() && !literalReplacePending() &&
        !tableSelectionPending() && !commentNavigationPending() &&
        !redlineNavigationPending() && !exclusiveDocumentOperationPending();
  }
  QString onlineAutoFormatError() const {
    return m_onlineAutoFormatState->error;
  }
  bool formatPaintbrushKnown() const {
    return m_ready && m_formatPaintbrushKnown;
  }
  bool formatPaintbrushActive() const {
    return formatPaintbrushKnown() && m_formatPaintbrushActive;
  }
  bool formatPaintbrushPending() const {
    return m_formatPaintbrushTicket != 0 || m_formatPaintbrushMouseIntent != 0;
  }
  bool formatPaintbrushAvailable() const {
    return m_ready && !m_readOnly && !m_viewReadOnly && !m_recoveryRequired &&
        m_formatPaintbrushKnown && !m_formatPaintbrushBlocked &&
        !formatPaintbrushPending() && !m_formatPaintbrushMouseIntent &&
        !savePending() && !exportPending() && !pageNavigationPending() &&
        !findPending() && !literalReplacePending() &&
        !tableSelectionPending() && !commentNavigationPending() &&
        !redlineNavigationPending() && !exclusiveDocumentOperationPending();
  }
  QString formatPaintbrushError() const { return m_formatPaintbrushError; }
  bool reviewOperationPending() const {
    return commentDeletionPending() || redlineDecisionPending() ||
        trackedChangesVisibilityPending() || formattingMarksPending() ||
        spellcheckPending();
  }
  bool exclusiveDocumentOperationPending() const {
    return bookmarkNavigationPending() || bookmarkDeletionPending() ||
        reviewOperationPending() ||
        tableOfContentsPending() ||
        tableOfContentsUpdatePending() || fieldsUpdatePending() ||
        tableOfContentsRemovalPending() || tableOfContentsEditPending() ||
        tableCaptionPending() || indexEntryPending() ||
        sectionRenamePending() ||
        sectionRemovalPending() ||
        formulaObjectPending() || documentInsertionPending() ||
        listActionPending() ||
        listStructurePending() ||
        paragraphStyleUpdatePending() || paragraphStyleCreationPending() ||
        paragraphStyleDeletionPending() ||
        languageSelectionPending() ||
        splitTableCellPending() ||
        splitTablePending() ||
        tableDistributeRowsPending() ||
        tableLayoutPending() ||
        tableBorderPending() || tableCellBackgroundPending() ||
        tableCellVerticalAlignmentPending() || tableToTextPending() ||
        textToTablePending() || sortPending() || wordCountPending() ||
        spellingDialogPending() || thesaurusPending() ||
        documentPropertiesPending() ||
        paragraphIndentsPending() ||
        pageColumnsPending() ||
        characterFormatPending() ||
        imageAnchorPending() || imageArrangePending() ||
        imageAlignPending() ||
        imageReplacementPending() ||
        imageResizePending() ||
        copyPending() ||
        formatPaintbrushPending() || fontSizeStepPending() ||
        selectionModePending() || onlineAutoFormatPending();
  }
  QString hyperlinkSelectionText() const {
    return textSelectionValid()
        ? m_contextText.mid(qMin(m_contextAnchor, m_contextCursor),
                            qAbs(m_contextAnchor - m_contextCursor))
        : QString();
  }
  quint64 textContextGeneration() const { return m_textContextGeneration; }
  Q_INVOKABLE bool increaseFontSize(quint64 expectedEpoch,
                                    quint64 expectedContextGeneration);
  Q_INVOKABLE bool decreaseFontSize(quint64 expectedEpoch,
                                    quint64 expectedContextGeneration);
  Q_INVOKABLE bool insertTable(int rows, int columns, quint64 expectedEpoch);
  Q_INVOKABLE bool insertTableWithOptions(int rows, int columns, bool heading,
                                          bool dontSplit,
                                          quint64 expectedEpoch);
  Q_INVOKABLE bool tableStructure(const QString &uno, quint64 expectedEpoch);
  bool tableStructureAvailable(const QString &uno) const;
  Q_INVOKABLE bool splitTableCell(int amount, bool horizontal,
                                  bool proportional, quint64 expectedEpoch,
                                  quint64 expectedContextGeneration);
  bool splitTableCellAvailable() const;
  bool splitTableCellPending() const { return m_pendingSplitCellIntent != 0; }
  QString splitTableCellError() const { return m_splitTableCellError; }
  Q_INVOKABLE bool splitTable(int mode, quint64 expectedEpoch,
                              quint64 expectedTableGeneration);
  bool splitTableAvailable() const;
  bool splitTablePending() const { return m_tableSplitState->pending(); }
  QString splitTableError() const { return m_tableSplitState->error; }
  Q_INVOKABLE bool distributeTableRows(quint64 expectedEpoch,
                                       quint64 expectedTableGeneration);
  bool tableDistributeRowsAvailable() const;
  bool tableDistributeRowsPending() const {
    return m_tableDistributeRowsState->pending();
  }
  QString tableDistributeRowsError() const {
    return m_tableDistributeRowsState->error;
  }
  quint64 tableContextGeneration() const {
    return m_tableContextValid ? m_tableContextGeneration : 0;
  }
  Q_INVOKABLE bool setTableBorder(const QString &preset,
                                  quint64 expectedEpoch,
                                  quint64 expectedContextGeneration);
  bool tableBorderAvailable() const;
  bool tableBorderPending() const { return m_pendingTableBorderIntent != 0; }
  QString tableBorderError() const { return m_tableBorderError; }
  Q_INVOKABLE bool setTableCellBackground(
      const QString &color, quint64 expectedEpoch,
      quint64 expectedContextGeneration);
  bool tableCellBackgroundAvailable() const;
  bool tableCellBackgroundPending() const {
    return m_pendingTableCellBackgroundIntent != 0;
  }
  QString tableCellBackgroundError() const {
    return m_tableCellBackgroundError;
  }
  Q_INVOKABLE bool setTableCellVerticalAlignment(
      const QString &alignment, quint64 expectedEpoch,
      quint64 expectedContextGeneration);
  bool tableCellVerticalAlignmentAvailable() const;
  bool tableCellVerticalAlignmentPending() const {
    return m_pendingTableCellVerticalAlignmentIntent != 0;
  }
  QString tableCellVerticalAlignmentError() const {
    return m_tableCellVerticalAlignmentError;
  }
  Q_INVOKABLE bool convertTableToText(
      const QString &delimiter, quint64 expectedEpoch,
      quint64 expectedTableGeneration);
  bool tableToTextAvailable() const;
  bool tableToTextPending() const { return m_pendingTableToTextIntent != 0; }
  QString tableToTextError() const { return m_tableToTextError; }
  Q_INVOKABLE bool prepareTextToTable(
      quint64 expectedEpoch, quint64 expectedContextGeneration);
  Q_INVOKABLE bool convertTextToTable(
      quint64 expectedEpoch, quint64 expectedContextGeneration,
      quint64 expectedSelectionTicket);
  bool textToTableAvailable() const;
  bool textToTablePending() const {
    return m_pendingTextToTableCaptureTicket != 0 ||
        m_pendingTextToTableIntent != 0;
  }
  QString textToTableError() const { return m_textToTableError; }
  Q_INVOKABLE bool prepareSortSelection(
      const QString &mode, quint64 expectedEpoch,
      quint64 expectedContextGeneration);
  Q_INVOKABLE bool sortSelection(
      const QString &mode, bool descending, quint64 expectedEpoch,
      quint64 expectedContextGeneration, quint64 expectedSelectionTicket);
  bool sortAvailable(const QString &mode) const;
  bool textSortAvailable() const { return sortAvailable("text"); }
  bool tableSortAvailable() const { return sortAvailable("table"); }
  bool sortPending() const {
    return m_pendingSortCaptureTicket != 0 || m_pendingSortIntent != 0;
  }
  QString sortError() const { return m_sortError; }
  Q_INVOKABLE bool requestWordCount(quint64 expectedEpoch,
                                    quint64 expectedContextGeneration,
                                    bool live = false);
  Q_INVOKABLE void closeLiveWordCount(quint64 expectedEpoch, quint64 ticket);
  bool wordCountAvailable() const;
  bool wordCountPending() const { return m_wordCount.ticket != 0; }
  QString wordCountError() const { return m_wordCount.error; }
  Q_INVOKABLE bool requestSpellingDialog(
      quint64 expectedEpoch, quint64 expectedContextGeneration);
  Q_INVOKABLE bool applySpellingSuggestion(
      const QString &suggestion, int suggestionIndex, quint64 expectedEpoch,
      quint64 expectedContextGeneration, quint64 expectedPreparationTicket);
  bool spellingDialogAvailable() const;
  bool spellingDialogPending() const { return m_spellingState->pending(); }
  QString spellingDialogError() const { return m_spellingState->error; }
  Q_INVOKABLE bool requestThesaurusDialog(
      quint64 expectedEpoch, quint64 expectedContextGeneration);
  Q_INVOKABLE bool applyThesaurusAlternative(
      int candidateIndex, quint64 expectedEpoch,
      quint64 expectedContextGeneration, quint64 expectedPreparationTicket);
  bool thesaurusAvailable() const;
  bool thesaurusPending() const {
    return m_thesaurusState->ticket || m_thesaurusState->intent;
  }
  QString thesaurusError() const { return m_thesaurusState->error; }
  Q_INVOKABLE bool requestDocumentProperties(
      quint64 expectedEpoch, quint64 expectedContextGeneration);
  Q_INVOKABLE bool updateDocumentProperties(
      const QString &title, const QString &subject, const QString &keywords,
      const QString &comments, quint64 expectedEpoch,
      quint64 expectedContextGeneration, quint64 expectedPreparationTicket);
  bool documentPropertiesAvailable() const;
  bool documentPropertiesPending() const {
    return m_documentPropertiesTicket != 0 ||
        m_pendingDocumentPropertiesIntent != 0;
  }
  QString documentPropertiesError() const {
    return m_documentPropertiesError;
  }
  Q_INVOKABLE bool requestParagraphIndents(
      quint64 expectedEpoch, quint64 expectedContextGeneration);
  Q_INVOKABLE bool updateParagraphIndents(
      double beforeText, double afterText, double firstLine,
      quint64 expectedEpoch, quint64 expectedContextGeneration,
      quint64 expectedPreparationTicket);
  Q_INVOKABLE bool updateParagraphIndentsAndSpacing(
      double beforeText, double afterText, double firstLine,
      double aboveParagraph, double belowParagraph, int lineSpacingIndex,
      int alignmentIndex, bool hyphenateAutomatically, bool breakEnabled,
      int breakTypeIndex, int breakPositionIndex, bool allowSplitParagraph,
      bool keepWithNextParagraph, bool orphanControl, bool widowControl,
      quint64 expectedEpoch, quint64 expectedContextGeneration,
      quint64 expectedPreparationTicket, int lineSpacingPercentage = 0,
      int lineSpacingHundredths = -1);
  Q_INVOKABLE bool addParagraphTabStop(
      int positionHundredths, quint64 expectedEpoch,
      quint64 expectedContextGeneration, quint64 expectedPreparationTicket);
  Q_INVOKABLE bool removeParagraphTabStop(
      int positionHundredths, quint64 expectedEpoch,
      quint64 expectedContextGeneration, quint64 expectedPreparationTicket);
  bool paragraphIndentsAvailable() const;
  bool paragraphIndentsPending() const {
    return m_paragraphIndentState->ticket || m_paragraphIndentState->intent;
  }
  QString paragraphIndentsError() const {
    return m_paragraphIndentState->error;
  }
  Q_INVOKABLE bool requestTableLayout(quint64 epoch, quint64 cellGeneration);
  Q_INVOKABLE bool resizeTableColumn(int column, int widthHundredths,
                                    quint64 epoch, quint64 generation,
                                    quint64 preparationTicket);
  Q_INVOKABLE bool updateTableLayout(int alignment, int widthHundredths,
                                       quint64 epoch, quint64 cellGeneration,
                                       quint64 preparationTicket);
  bool tableLayoutAvailable() const;
  bool tableLayoutPending() const { return m_tableLayoutState->pending(); }
  QString tableLayoutError() const { return m_tableLayoutState->error; }
  Q_INVOKABLE bool requestPageColumns(
      quint64 expectedEpoch, quint64 expectedContextGeneration);
  Q_INVOKABLE bool updatePageColumns(
      int count, quint64 expectedEpoch, quint64 expectedContextGeneration,
      quint64 expectedPreparationTicket);
  bool pageColumnsAvailable() const;
  bool pageColumnsPending() const {
    return m_pageColumnsState->ticket || m_pageColumnsState->intent;
  }
  QString pageColumnsError() const { return m_pageColumnsState->error; }
  Q_INVOKABLE bool requestCharacterFormat(
      quint64 expectedEpoch, quint64 expectedContextGeneration);
  Q_INVOKABLE bool updateCharacterFormat(
      int fontNameIndex, int fontStyleIndex, int fontSizeIndex,
      quint64 expectedEpoch, quint64 expectedContextGeneration,
      quint64 expectedPreparationTicket);
  Q_INVOKABLE bool updateCharacterFormatWithEffects(
      int fontNameIndex, int fontStyleIndex, int fontSizeIndex,
      int caseEffectIndex, int reliefIndex, int overlineIndex,
      int strikeoutIndex, int underlineIndex, bool outline, bool shadow,
      bool hidden, bool individualWords, quint64 expectedEpoch,
      quint64 expectedContextGeneration, quint64 expectedPreparationTicket);
  Q_INVOKABLE bool updateCharacterFormatWithPosition(
      int fontNameIndex, int fontStyleIndex, int fontSizeIndex,
      int caseEffectIndex, int reliefIndex, int overlineIndex,
      int strikeoutIndex, int underlineIndex, bool outline, bool shadow,
      bool hidden, bool individualWords, int positionModeIndex,
      int rotationIndex, bool pairKerning, bool noHyphenation,
      quint64 expectedEpoch, quint64 expectedContextGeneration,
      quint64 expectedPreparationTicket);
  Q_INVOKABLE bool updateCharacterFormatWithAsianLayout(
      int fontNameIndex, int fontStyleIndex, int fontSizeIndex,
      int caseEffectIndex, int reliefIndex, int overlineIndex,
      int strikeoutIndex, int underlineIndex, bool outline, bool shadow,
      bool hidden, bool individualWords, int positionModeIndex,
      int rotationIndex, bool pairKerning, bool noHyphenation, bool twoLines,
      int startBracketIndex, int endBracketIndex, quint64 expectedEpoch,
      quint64 expectedContextGeneration, quint64 expectedPreparationTicket,
      int typedFontSizeTenths = 0);
  bool characterFormatAvailable() const;
  bool characterFormatPending() const {
    return m_characterFormatState->ticket || m_characterFormatState->intent;
  }
  QString characterFormatError() const {
    return m_characterFormatState->error;
  }
  Q_INVOKABLE bool selectTableSelection(const QString &uno, quint64 expectedEpoch);
  bool selectTable(quint64 expectedEpoch) {
    return selectTableSelection(".uno:SelectTable", expectedEpoch);
  }
  bool tableSelectionAvailable() const;
  bool tableSelectionPending() const { return m_tableSelectionTicket != 0; }
  QString tableSelectionError() const { return m_tableSelectionError; }
  bool tableInsertionAvailable() const { return imageInsertionAvailable(); }
  Q_INVOKABLE bool insertImage(const QUrl &url, quint64 expectedEpoch);
  Q_INVOKABLE bool replaceImage(const QUrl &url, quint64 expectedEpoch,
                                quint64 expectedGraphicGeneration);
  Q_INVOKABLE bool insertDocument(const QUrl &url, quint64 expectedEpoch);
  bool documentInsertionAvailable() const {
    return !m_documentInsertionBlocked && !documentInsertionPending() &&
        imageInsertionAvailable();
  }
  bool documentInsertionPending() const {
    return m_pendingDocumentInsertionIntent != 0;
  }
  QString documentInsertionError() const {
    return m_documentInsertionError;
  }
  Q_INVOKABLE bool imageWrap(const QString &uno, quint64 expectedEpoch);
  bool imageWrapAvailable(const QString &uno) const;
  Q_INVOKABLE bool imageAnchor(const QString &uno, quint64 expectedEpoch,
                               quint64 expectedGraphicGeneration);
  Q_INVOKABLE bool resizeImage(int handle, QPoint start, QPoint end,
                               quint64 expectedEpoch,
                               quint64 expectedGraphicGeneration,
                               const QString &expectedGraphicId);
  bool imageAnchorAvailable(const QString &uno) const;
  bool imageAnchorPending() const { return m_pendingImageAnchorIntent != 0; }
  QString imageAnchorError() const { return m_imageAnchorError; }
  Q_INVOKABLE bool imageArrangeAvailable(const QString &uno) const;
  Q_INVOKABLE bool imageArrange(const QString &uno, quint64 expectedEpoch,
                                quint64 expectedGraphicGeneration);
  bool imageArrangePending() const { return m_imageArrangeState->pending(); }
  QString imageArrangeError() const { return m_imageArrangeState->error; }
  Q_INVOKABLE bool imageAlignAvailable(const QString &uno) const;
  Q_INVOKABLE bool imageAlignChecked(const QString &uno) const;
  Q_INVOKABLE bool imageAlign(const QString &uno, quint64 expectedEpoch,
                              quint64 expectedGraphicGeneration);
  bool imageAlignPending() const { return m_imageAlignState->pending(); }
  QString imageAlignError() const { return m_imageAlignState->error; }
  bool imageReplacementAvailable() const {
    return m_ready && m_nativeEditStateKnown && !m_readOnly &&
        !m_viewReadOnly && !m_recoveryRequired &&
        !m_imageReplacementBlocked && !imageReplacementPending() &&
        !exclusiveDocumentOperationPending() && !savePending() &&
        !exportPending() && m_graphicSelectionKnown &&
        m_graphicSelectionActive && !m_writerGraphicId.isEmpty() &&
        m_graphicGeneration != 0;
  }
  bool imageReplacementPending() const {
    return m_pendingImageReplacementIntent != 0;
  }
  QString imageReplacementError() const { return m_imageReplacementError; }
  bool imageInsertionAvailable() const {
    return m_ready && !m_readOnly && !m_recoveryRequired &&
           !literalReplacePending() && !exclusiveDocumentOperationPending() &&
           !savePending() && !exportPending() &&
           m_graphicSelectionKnown && !m_graphicSelectionActive && m_contextNoSelection && textContextValid();
  }
  void command(const QString &uno, const QByteArray &args = {});
  void paste(const QString &text);
  void pasteClipboard();
  bool imageClipboardPasteAvailable() const {
    return imageInsertionAvailable() && !m_viewReadOnly && !m_tableContextValid &&
           m_caret.height() > 0;
  }
  Q_INVOKABLE bool pasteImageClipboard(quint64 expectedEpoch);
  bool plainTextPasteAvailable() const {
    return m_ready && !m_readOnly && !m_recoveryRequired &&
           !literalReplacePending() && !exclusiveDocumentOperationPending() &&
           !savePending() && !exportPending() && textContextValid();
  }
  Q_INVOKABLE bool pastePlainClipboard(quint64 expectedEpoch);
  void copy(bool cut);
  void requestSelection();
signals:
  void changed();
  void caretChanged();
  void invalidated();
  void tilesChanged();
  void commandState(QString uno, QString state);
  void commandResult(QByteArray payload);
  void selectionReady(QString text);
  void navigationKeyHandled(quint64 epoch, quint64 ticket);
  void saved(bool success);
  void savedCopy(bool success, QUrl target);
  void exportedPdf(bool success, QUrl target);
  void exportedEpub(bool success, QUrl target);
  void exportedHtml(bool success, QUrl target);
  void contextMenuRequested();
  void pointerMenuReady(quint64 ticket, bool image);
  void selectionGeometry(QByteArray payload);
  void protectedAction(QString action, QUrl target);
  void saveAsRequired(quint64 epoch);
  void textContextChanged();
  void replacementRejected(QString error);
  void imageInsertionRejected(QString error);
  void documentInsertionFinished(quint64 epoch, QString sourceName,
                                 bool inserted, QString error);
  void tableInsertionRejected(QString error);
  void tableStructureRejected(QString error);
  void splitTableCellFinished(quint64 epoch, quint64 contextGeneration,
                              int amount, bool horizontal, bool proportional,
                              bool applied, QString error);
  void splitTableFinished(quint64 epoch, quint64 tableContextGeneration,
                          int mode, bool applied, QString error);
  void tableDistributeRowsFinished(quint64 epoch,
                                   quint64 tableContextGeneration,
                                   bool applied, bool unchanged, QString error);
  void tableBorderFinished(quint64 epoch, quint64 contextGeneration,
                           QString preset, bool applied, QString error);
  void tableCellBackgroundFinished(quint64 epoch,
                                   quint64 contextGeneration, QString color,
                                   bool applied, QString error);
  void tableCellVerticalAlignmentFinished(
      quint64 epoch, quint64 contextGeneration, QString alignment,
      bool applied, QString error);
  void tableToTextFinished(quint64 epoch, quint64 contextGeneration,
                           QString delimiter, bool converted,
                           QString error);
  void textToTablePrepared(quint64 epoch, quint64 contextGeneration,
                           quint64 selectionTicket, bool prepared,
                           QString error);
  void textToTableFinished(quint64 epoch, quint64 contextGeneration,
                           quint64 selectionTicket, bool converted,
                           QString error);
  void sortSelectionPrepared(quint64 epoch, quint64 contextGeneration,
                             quint64 selectionTicket, QString mode,
                             bool prepared, QString error);
  void sortSelectionFinished(quint64 epoch, quint64 contextGeneration,
                             quint64 selectionTicket, QString mode,
                             bool descending, bool sorted, QString error);
  void wordCountFinished(quint64 epoch, quint64 contextGeneration,
                         quint64 ticket, QVariantMap data, bool success,
                         QString error);
  void wordCountLiveChanged(quint64 epoch, quint64 ticket, QVariantMap data);
  void spellingDialogPrepared(quint64 epoch, quint64 contextGeneration,
                              quint64 ticket, QVariantMap data, bool success,
                              QString error);
  void spellingSuggestionApplied(quint64 epoch,
                                 quint64 contextGeneration,
                                 quint64 preparationTicket, bool changed,
                                 QString error);
  void thesaurusPrepared(quint64 epoch, quint64 contextGeneration,
                         quint64 ticket, QVariantMap data, bool success,
                         QString error);
  void thesaurusAlternativeApplied(quint64 epoch,
                                   quint64 contextGeneration,
                                   quint64 preparationTicket, bool changed,
                                   QString error);
  void documentPropertiesPrepared(quint64 epoch,
                                  quint64 contextGeneration,
                                  quint64 ticket, QVariantMap data,
                                  bool success, QString error);
  void documentPropertiesUpdated(quint64 epoch,
                                 quint64 contextGeneration,
                                 quint64 preparationTicket,
                                 QVariantMap data, bool updated,
                                 QString error);
  void paragraphIndentsPrepared(quint64 epoch, quint64 contextGeneration,
                                quint64 ticket, QVariantMap data,
                                bool success, QString error);
  void paragraphIndentsUpdated(quint64 epoch, quint64 contextGeneration,
                               quint64 preparationTicket, QVariantMap data,
                               bool updated, QString error);
  void tableLayoutPrepared(quint64 epoch, quint64 generation, quint64 ticket,
                           QVariantMap values, bool ok, QString error);
  void tableLayoutUpdated(quint64 epoch, quint64 generation, quint64 ticket,
                          QVariantMap values, bool ok, QString error);
  void pageColumnsPrepared(quint64 epoch, quint64 contextGeneration,
                           quint64 ticket, QVariantMap data, bool success,
                           QString error);
  void pageColumnsUpdated(quint64 epoch, quint64 contextGeneration,
                          quint64 preparationTicket, QVariantMap data,
                          bool updated, QString error);
  void characterFormatPrepared(quint64 epoch, quint64 contextGeneration,
                               quint64 ticket, QVariantMap data,
                               bool success, QString error);
  void characterFormatUpdated(quint64 epoch, quint64 contextGeneration,
                              quint64 preparationTicket, QVariantMap data,
                              bool updated, QString error);
  void tableSelectionFinished(quint64 epoch, quint64 ticket, bool selected,
                              QString error);
  void bookmarkInsertionFinished(quint64 epoch, QString name, bool inserted,
                                 QString error);
  void bookmarkDeletionFinished(quint64 epoch, quint64 catalogueGeneration,
                                QString name, bool deleted, QString error);
  void bookmarkNavigationFinished(quint64 epoch, quint64 ticket,
                                  QString name, quint64 catalogueGeneration,
                                  QString confirmation, int physicalPage,
                                  QRectF caret, QString error);
  void sectionInsertionFinished(quint64 epoch, QString requestedName,
                                QString actualName, bool inserted,
                                QString error);
  void sectionRenameFinished(quint64 epoch, QString previousName,
                             QString requestedName, bool renamed,
                             QString error);
  void sectionRemovalFinished(quint64 epoch, bool removed, QString error);
  void hyperlinkInsertionFinished(quint64 epoch, quint64 contextGeneration,
                                  QString text, QString url, bool inserted,
                                  QString error);
  void plainTextContentControlFinished(quint64 epoch,
                                       quint64 contextGeneration,
                                       bool inserted, QString error);
  void hyperlinkOpenRequested(quint64 epoch, quint64 requestId, QUrl url);
  void hyperlinkOpenFinished(quint64 epoch, quint64 requestId, QUrl url,
                             bool opened, QString error);
  void referenceInsertionFinished(quint64 epoch, quint64 contextGeneration,
                                  QString target, bool inserted, QString error);
  void commentInsertionFinished(quint64 epoch, quint64 contextGeneration,
                                QString text, QString author, bool inserted,
                                QString error);
  void commentNavigationFinished(quint64 epoch, quint64 ticket, QString id,
                                 QRectF target, QString error);
  void commentDeletionFinished(quint64 epoch, quint64 catalogueGeneration,
                               QString id, bool deleted, QString error);
  void redlineNavigationFinished(quint64 epoch, quint64 ticket, QString id,
                                 QRectF target, QString error);
  void redlineDecisionFinished(quint64 epoch, quint64 catalogueGeneration,
                               QString id, bool accept, bool decided,
                               QString error, QString nextId = {},
                               QRectF nextTarget = {});
  void redlineReinstateFinished(quint64 epoch, quint64 catalogueGeneration,
                                QString id, bool reinstated, QString error);
  void trackedChangesVisibilityFinished(quint64 epoch, quint64 ticket,
                                        bool visible, QString error);
  void formattingMarksFinished(quint64 epoch, quint64 ticket, bool visible,
                               QString error);
  void viewLayoutFinished(quint64 epoch, quint64 ticket, QString mode,
                          bool applied, QString error);
  void selectionModeFinished(quint64 epoch, quint64 ticket, int mode,
                             bool applied, QString error);
  void spellcheckFinished(quint64 epoch, quint64 ticket, bool enabled,
                          QString error);
  void onlineAutoFormatFinished(quint64 epoch, quint64 ticket, bool enabled,
                                QString error);
  void formatPaintbrushStateFinished(quint64 epoch, quint64 ticket,
                                     bool active, QString error);
  void formatPaintbrushApplyFinished(quint64 epoch, bool applied,
                                     QString error);
  void imageWrapRejected(QString error);
  void imageWrapFinished(quint64 epoch, QString uno, bool applied,
                         bool unchanged, QString error);
  void imageAnchorFinished(quint64 epoch, quint64 graphicGeneration,
                           QString graphicId, QString uno, bool applied,
                           QString error);
  void imageArrangeFinished(quint64 epoch, quint64 graphicGeneration,
                            QString graphicId, QString uno, bool applied,
                            bool unchanged, QString error);
  void imageAlignFinished(quint64 epoch, quint64 graphicGeneration,
                          QString graphicId, QString uno, bool applied,
                          bool unchanged, QString error);
  void imageResizeFinished(quint64 epoch, quint64 graphicGeneration,
                           QString graphicId, QRectF bounds, bool resized,
                           QString error);
  void imageReplacementFinished(quint64 epoch, quint64 graphicGeneration,
                                QString graphicId, bool replaced,
                                QString error);
  void pageNavigationFinished(quint64 epoch, quint64 ticket, int page, QRectF caret, QString error);
  void findFinished(quint64 epoch, quint64 ticket, bool found, QString selected, QRectF rectangle, QString error);
  void findAllFinished(quint64 epoch, quint64 ticket, int count,
                       QRectF bounds, QString error);
  void literalReplaceFinished(quint64 epoch, quint64 matchTicket,
                              bool replaced, bool foundNext,
                              QString selected, QRectF rectangle,
                              QString error);
  void literalReplaceAllFinished(quint64 epoch, bool replaced, QString error);
  void textCaseFinished(quint64 epoch, quint64 contextGeneration, QString uno,
                        bool applied, QString error);
  void listActionFinished(quint64 epoch, quint64 contextGeneration, QString uno,
                          bool applied, QString error);
  void listStructureFinished(quint64 epoch, quint64 contextGeneration,
                             QString uno, bool applied, bool unchanged,
                             QString error);
  void fontSizeStepFinished(quint64 epoch, quint64 contextGeneration,
                            QString uno, double points, bool applied,
                            QString error);
  void paragraphStyleUpdateFinished(quint64 epoch,
                                    quint64 contextGeneration,
                                    QString styleName, bool applied,
                                    QString error);
  void paragraphStyleCreationFinished(quint64 epoch,
                                      quint64 contextGeneration,
                                      QString styleName, bool created,
                                      QString error);
  void paragraphStyleDeletionFinished(quint64 epoch,
                                      quint64 catalogueGeneration,
                                      QString styleName, bool deleted,
                                      QString error);
  void languageSelectionFinished(quint64 epoch, quint64 contextGeneration,
                                 QString scope, QString language, bool applied,
                                 QString error);
  void specialCharacterFinished(quint64 epoch, quint64 contextGeneration,
                                QString symbols, QString fontName,
                                bool inserted, QString error);
  void tableOfContentsFinished(quint64 epoch, quint64 contextGeneration,
                               bool inserted, QString error);
  void indexEntryFinished(quint64 epoch, quint64 contextGeneration,
                          QString selectedText, bool inserted, QString error);
  void tableOfContentsUpdateFinished(quint64 epoch,
                                     quint64 contextGeneration,
                                     bool updated, QString error);
  void fieldsUpdateFinished(quint64 epoch, bool refreshed, QString error);
  void currentFieldUpdateFinished(quint64 epoch,
                                  quint64 contextGeneration, bool updated,
                                  bool unchanged, QString error);
  void tableOfContentsRemovalFinished(quint64 epoch,
                                      quint64 contextGeneration,
                                      bool removed, QString error);
  void tableOfContentsEditFinished(quint64 epoch,
                                   quint64 contextGeneration, QString title,
                                   bool edited, QString error);
  void tableCaptionFinished(quint64 epoch, quint64 contextGeneration,
                            quint64 tableContextGeneration, QString caption,
                            bool inserted, QString error);
  void imageCaptionFinished(quint64 epoch, quint64 graphicGeneration,
                            QString graphicId, QString caption,
                            bool inserted, QString error);
  void formulaObjectFinished(quint64 epoch, quint64 contextGeneration,
                             bool inserted, QString error);
  void selectionHandleGeometry(bool start, QByteArray payload);
  void tileInvalidationObserved(QByteArray payload, bool partial, int evicted);

private:
  void restoreUnsentTableLayout();
  bool applyTableLayoutChange(std::optional<TableHorizontalAlignment> alignment,
                              int widthHundredths, int column, quint64 epoch,
                              quint64 generation, quint64 preparationTicket);
  void failTableLayout(const QString &error);
  enum class PortableExportKind { None, Pdf, Epub, Html };
  void exportPortable(const QUrl &url, quint64 expectedEpoch,
                      PortableExportKind kind,
                      PdfExportOptions options = {},
                      bool viewAfterExport = false);
  bool paragraphIndentPreparationCurrent(quint64 epoch, quint64 generation,
                                         quint64 ticket) const;
  bool beginParagraphIndentUpdate(const QVariantMap &target,
                                  quint64 preparationTicket);
  void requestCharacterSelectionState();
  void publishCharacterSelectionState(const QVariantMap &data);
  void clearCharacterSelectionState();
  friend class ::DesignLabTests;
  friend class ::LogicHardeningTests;
  friend struct ::lm::test::SessionTestAccess;
  quint64 m_nextPageTicket = 0, m_pageTicket = 0;
  int m_requestedPage = 0, m_physicalPageCount = 0, m_currentPhysicalPage = 0;
  QRectF m_currentPhysicalPageExtent;
  quint64 m_nextViewportGeneration = 0, m_viewportGeneration = 0;
  quint64 m_visiblePageGeometryGeneration = 0;
  QRect m_requestedVisibleArea;
  bool m_visiblePageGeometryKnown = false;
  int m_visiblePhysicalPageCount = 0, m_visiblePhysicalPage = 0;
  QRectF m_visiblePhysicalPageExtent;
  QVariantList m_visiblePhysicalPages;
  QString m_visiblePageStatus;
  QString m_visiblePageGeometryError;
  bool m_pageBlocked = false;
  QString m_pageError;
  QTimer *m_pageDeadline = nullptr;
  quint64 m_nextFindTicket = 0, m_findTicket = 0;
  quint64 m_wholeWordSearchEpoch = 0;
  quint64 m_diacriticSearchEpoch = 0;
  quint64 m_regularExpressionSearchEpoch = 0;
  quint64 m_regularExpressionReplaceEpoch = 0;
  quint64 m_scopedReplaceEpoch = 0;
  quint64 m_scopedFindAllEpoch = 0;
  quint64 m_scopedRegularExpressionEpoch = 0;
  QString m_pendingFindText;
  bool m_pendingFindBackward = false, m_pendingFindCase = false;
  bool m_pendingFindWholeWords = false;
  bool m_pendingFindMatchDiacritics = false;
  bool m_pendingFindRegularExpression = false;
  bool m_pendingFindAll = false;
  bool startTextFind(const QString &text, bool backward, bool matchCase,
                     quint64 expectedEpoch, bool wholeWords,
                     bool matchDiacritics, bool regularExpression);
  bool startTextFindAll(const QString &text, bool matchCase, quint64 expectedEpoch,
                        bool wholeWords, bool selectionOnly,
                        quint64 expectedSelectionGeneration, QRectF scopeCaret,
                        bool matchDiacritics, bool regularExpression);
  bool startTextReplaceCurrent(
      const QString &text, const QString &replacement, bool matchCase,
      quint64 expectedEpoch, quint64 expectedFindMatchTicket,
      quint64 expectedContextGeneration, bool wholeWords,
      bool matchDiacritics, bool regularExpression);
  bool startTextReplaceAll(
      const QString &text, const QString &replacement, bool matchCase,
      quint64 expectedEpoch, quint64 expectedContextGeneration, bool wholeWords,
      bool selectionOnly, QRectF scopeCaret, bool matchDiacritics,
      bool regularExpression);
  quint64 m_findMatchTicket = 0;
  quint64 m_findMatchContextGeneration = 0;
  QString m_findMatchText, m_findMatchSelected;
  bool m_findMatchBackward = false, m_findMatchCase = false;
  bool m_findMatchWholeWords = false;
  bool m_findMatchDiacritics = false;
  bool m_findMatchRegularExpression = false;
  bool m_findMatchAwaitingContext = false;
  bool m_findBlocked = false;
  QString m_findError;
  QTimer *m_findDeadline = nullptr;
  quint64 m_literalReplaceIntent = 0, m_literalReplaceSourceMatchTicket = 0;
  QString m_literalReplaceSearch, m_literalReplacement, m_literalReplaceError;
  bool m_literalReplaceBackward = false, m_literalReplaceMatchCase = false;
  bool m_literalReplaceWholeWords = false;
  bool m_literalReplaceMatchDiacritics = false;
  bool m_literalReplaceRegularExpression = false;
  bool m_literalReplaceBlocked = false, m_literalReplaceAll = false;
  QTimer *m_literalReplaceDeadline = nullptr;
  quint64 m_pendingTextCaseIntent = 0;
  quint64 m_pendingTextCaseContextGeneration = 0;
  QString m_pendingTextCaseCommand, m_textCaseError;
  bool m_textCaseBlocked = false;
  QTimer *m_textCaseDeadline = nullptr;
  quint64 m_pendingListActionIntent = 0;
  quint64 m_pendingListActionContextGeneration = 0;
  QString m_pendingListActionCommand, m_listActionError;
  bool m_listActionBlocked = false;
  QTimer *m_listActionDeadline = nullptr;
  ListStructureSessionState *m_listStructureState = nullptr;
  bool m_fontHeightKnown = false;
  double m_fontHeightPoints = 0.0;
  quint64 m_fontHeightContextGeneration = 0;
  quint64 m_pendingFontSizeStepIntent = 0;
  quint64 m_pendingFontSizeStepContextGeneration = 0;
  QString m_pendingFontSizeStepCommand;
  double m_pendingFontSizeStepTarget = 0.0;
  bool m_fontSizeStepResultConfirmed = false;
  bool m_fontSizeStepTargetObserved = false;
  bool m_fontSizeStepBlocked = false;
  QString m_fontSizeStepError;
  QTimer *m_fontSizeStepDeadline = nullptr;
  quint64 m_pendingParagraphStyleIntent = 0;
  quint64 m_pendingParagraphStyleContextGeneration = 0;
  QString m_pendingParagraphStyle, m_paragraphStyleUpdateError;
  bool m_paragraphStyleUpdateBlocked = false;
  QTimer *m_paragraphStyleDeadline = nullptr;
  quint64 m_pendingParagraphStyleCreationIntent = 0;
  quint64 m_pendingParagraphStyleCreationContextGeneration = 0;
  QString m_pendingParagraphStyleCreation, m_paragraphStyleCreationError;
  bool m_paragraphStyleCreationBlocked = false;
  QTimer *m_paragraphStyleCreationDeadline = nullptr;
  quint64 m_pendingParagraphStyleDeletionIntent = 0;
  quint64 m_pendingParagraphStyleDeletionCatalogueGeneration = 0;
  QString m_pendingParagraphStyleDeletion, m_paragraphStyleDeletionError;
  bool m_paragraphStyleDeletionBlocked = false;
  QTimer *m_paragraphStyleDeletionDeadline = nullptr;
  quint64 m_pendingLanguageIntent = 0;
  quint64 m_pendingLanguageContextGeneration = 0;
  QString m_pendingLanguageScope, m_pendingLanguageName;
  QString m_languageSelectionError;
  bool m_languageSelectionBlocked = false;
  QTimer *m_languageDeadline = nullptr;
  quint64 m_pendingSpecialCharacterIntent = 0;
  quint64 m_pendingSpecialCharacterContextGeneration = 0;
  QString m_pendingSpecialCharacterSymbols, m_pendingSpecialCharacterFontName;
  QString m_specialCharacterError;
  bool m_specialCharacterBlocked = false;
  QTimer *m_specialCharacterDeadline = nullptr;
  bool m_tableOfContentsEnabled = false;
  quint64 m_pendingTableOfContentsIntent = 0;
  quint64 m_pendingTableOfContentsContextGeneration = 0;
  QString m_tableOfContentsError;
  bool m_tableOfContentsBlocked = false;
  QTimer *m_tableOfContentsDeadline = nullptr;
  std::unique_ptr<IndexEntrySessionState> m_indexEntryState;
  bool m_tableOfContentsUpdateEnabled = false;
  quint64 m_pendingTableOfContentsUpdateIntent = 0;
  quint64 m_pendingTableOfContentsUpdateContextGeneration = 0;
  QString m_tableOfContentsUpdateError;
  bool m_tableOfContentsUpdateBlocked = false;
  QTimer *m_tableOfContentsUpdateDeadline = nullptr;
  quint64 m_pendingFieldsUpdateIntent = 0;
  QString m_fieldsUpdateError;
  bool m_fieldsUpdateBlocked = false;
  QTimer *m_fieldsUpdateDeadline = nullptr;
  quint64 m_pendingTableOfContentsRemovalIntent = 0;
  quint64 m_pendingTableOfContentsRemovalContextGeneration = 0;
  QString m_tableOfContentsRemovalError;
  bool m_tableOfContentsRemovalBlocked = false;
  QTimer *m_tableOfContentsRemovalDeadline = nullptr;
  quint64 m_pendingTableOfContentsEditIntent = 0;
  quint64 m_pendingTableOfContentsEditContextGeneration = 0;
  QString m_pendingTableOfContentsEditTitle;
  QString m_tableOfContentsEditError;
  bool m_tableOfContentsEditBlocked = false;
  QTimer *m_tableOfContentsEditDeadline = nullptr;
  bool m_tableCaptionEnabled = false;
  quint64 m_pendingTableCaptionIntent = 0;
  quint64 m_pendingTableCaptionContextGeneration = 0;
  quint64 m_pendingTableCaptionTableContextGeneration = 0;
  QString m_pendingTableCaptionText;
  QString m_tableCaptionError;
  bool m_tableCaptionBlocked = false;
  QTimer *m_tableCaptionDeadline = nullptr;
  quint64 m_pendingImageCaptionIntent = 0;
  quint64 m_pendingImageCaptionGraphicGeneration = 0;
  QString m_pendingImageCaptionGraphicId;
  QString m_pendingImageCaptionText;
  QString m_imageCaptionError;
  bool m_imageCaptionBlocked = false;
  QTimer *m_imageCaptionDeadline = nullptr;
  SectionSessionState *m_sectionState = nullptr;
  quint64 m_pendingFormulaObjectIntent = 0;
  quint64 m_pendingFormulaObjectContextGeneration = 0;
  QString m_formulaObjectError;
  bool m_formulaObjectBlocked = false;
  QTimer *m_formulaObjectDeadline = nullptr;
  quint64 m_nextTableSelectionTicket = 0, m_tableSelectionTicket = 0;
  QString m_tableSelectionCommand;
  bool m_tableSelectionBlocked = false;
  QString m_tableSelectionError;
  QTimer *m_tableSelectionDeadline = nullptr;
  quint64 m_nextCommentNavigationTicket = 0;
  quint64 m_commentNavigationTicket = 0;
  quint64 m_pendingCommentNavigationGeneration = 0;
  QString m_pendingCommentNavigationId;
  bool m_commentNavigationBlocked = false;
  QString m_commentNavigationError;
  QTimer *m_commentNavigationDeadline = nullptr;
  QString m_selectedCommentId;
  BookmarkSessionState *m_bookmarkState = nullptr;
  ViewLayoutSessionState *m_viewLayoutState = nullptr;
  SelectionModeSessionState *m_selectionModeState = nullptr;
  quint64 m_pendingCommentDeletionIntent = 0;
  quint64 m_pendingCommentDeletionGeneration = 0;
  QString m_pendingCommentDeletionId;
  bool m_commentDeletionBlocked = false;
  QString m_commentDeletionError;
  bool m_validatedHistoryBoundary = false;
  quint64 m_nextRedlineNavigationTicket = 0;
  quint64 m_redlineNavigationTicket = 0;
  quint64 m_pendingRedlineNavigationGeneration = 0;
  QString m_pendingRedlineNavigationId;
  bool m_redlineNavigationBlocked = false;
  QString m_redlineNavigationError;
  QTimer *m_redlineNavigationDeadline = nullptr;
  QString m_selectedRedlineId;
  RedlineDecisionSessionState *m_redlineDecisionState = nullptr;
  quint64 m_nextTrackedChangesVisibilityTicket = 0;
  quint64 m_trackedChangesVisibilityTicket = 0;
  bool m_trackedChangesVisibilityKnown = false;
  bool m_trackedChangesVisible = false;
  bool m_trackedChangesVisibilityTarget = false;
  bool m_trackedChangesVisibilityBlocked = false;
  QString m_trackedChangesVisibilityError;
  QTimer *m_trackedChangesVisibilityDeadline = nullptr;
  quint64 m_nextFormattingMarksTicket = 0;
  quint64 m_formattingMarksTicket = 0;
  bool m_formattingMarksKnown = false;
  bool m_formattingMarksVisible = false;
  bool m_formattingMarksTarget = false;
  bool m_formattingMarksBlocked = false;
  QString m_formattingMarksError;
  QTimer *m_formattingMarksDeadline = nullptr;
  quint64 m_nextSpellcheckTicket = 0;
  quint64 m_spellcheckTicket = 0;
  bool m_spellcheckDictionaryAvailable = false;
  bool m_spellcheckKnown = false;
  bool m_spellcheckEnabled = false;
  bool m_spellcheckTarget = false;
  bool m_spellcheckBlocked = false;
  QString m_spellcheckError;
  QTimer *m_spellcheckDeadline = nullptr;
  OnlineAutoFormatSessionState *m_onlineAutoFormatState = nullptr;
  quint64 m_nextFormatPaintbrushTicket = 0;
  quint64 m_formatPaintbrushTicket = 0;
  quint64 m_formatPaintbrushMouseIntent = 0;
  bool m_formatPaintbrushKnown = false;
  bool m_formatPaintbrushActive = false;
  bool m_formatPaintbrushTarget = false;
  bool m_formatPaintbrushBlocked = false;
  QString m_formatPaintbrushError;
  QTimer *m_formatPaintbrushDeadline = nullptr;
  bool startRedlineDecision(const QString &id, RedlineDecisionAction action,
                            bool bulk, bool moveToNext,
                            quint64 expectedCatalogueGeneration,
                            quint64 expectedEpoch);
  bool m_nativeEditStateKnown = false;
  void handleCallback(int type, const QByteArray &payload);
  void invalidate(const QByteArray &payload = {});
  void cancelRendering();
  void pumpTiles();
  bool m_tilePumpScheduled = false;
  quint64 markEdited();
  std::optional<quint64> reserveInput(quint64 epoch, bool mutating);
  bool rejectSaveDuringEditPublication(const QUrl *copyTarget = nullptr);
  bool m_publishingEdit = false;
  bool m_reportingEarlySave = false;
  bool pastePngClipboard(quint64 expectedEpoch, bool useWriterDefaultAnchor);
  bool fontSizeStepAvailable(bool increase) const;
  bool stepFontSize(bool increase, quint64 expectedEpoch,
                    quint64 expectedContextGeneration);
  void finishFontSizeStep(bool applied, const QString &error,
                          bool requireRecovery = false);
  QString currentTextSelection() const;
  bool literalSelectionReady() const;
  QString localizedFormatPaintbrushError(const QString &message) const;
  QString localizedImageResizeError(const QString &message) const;
  QString localizedSortError(const QString &message) const;
  QString localizedTableOfContentsUpdateError(const QString &message) const;
  QString localizedFieldsUpdateError(const QString &message) const;
  QString localizedTableOfContentsRemovalError(const QString &message) const;
  QString localizedTableOfContentsEditError(const QString &message) const;
  QString localizedBookmarkDeletionError(const QString &message) const;
  QString localizedBookmarkNavigationError(const QString &message) const;
  QString localizedSectionRenameError(const QString &message) const;
  QString localizedSectionRemovalError(const QString &message) const;
  QString localizedRedlineDecisionError(const QString &message) const;
  QString localizedImageArrangeError(const QString &message) const;
  QString localizedImageAlignError(const QString &message) const;
  QString localizedTableDistributeRowsError(const QString &message) const;
  void invalidateFindMatch();
  void invalidateBookmarkNavigationSelection();
  void quarantineBookmarkNavigation(const QString &problem);
  bool bookmarkNavigationConflictPending() const;
  void clearTextToTablePreparation();
  void clearTextToTableConversion();
  void invalidateTextToTablePreparation(const QString &reason);
  void clearSortPreparation();
  void clearSortOperation();
  void invalidateSortPreparation(const QString &reason);
  bool sortContextCurrent(const QString &mode,
                          quint64 contextGeneration) const;
  bool insertAutomaticContent(const QString &uno, quint64 expectedEpoch);
  void resetDocument();
  QString insertionUnavailableReason(quint64 expectedEpoch) const;
  void invalidateGraphicContext();
  void cancelImageCopy();
  ImageClipboardState m_imageClipboardState;
  QString m_writerGraphicId, m_pendingWrapCommand;
  QRectF m_graphicBounds;
  QVariantList m_graphicHandles;
  int m_graphicRotation = 0;
  quint64 m_graphicGeneration = 0, m_pendingWrapIntent = 0;
  QSet<QString> m_imageWrapEnabled;
  quint64 m_pendingImageAnchorIntent = 0;
  quint64 m_pendingImageAnchorGraphicGeneration = 0;
  QString m_pendingImageAnchorGraphicId, m_pendingImageAnchorCommand;
  QString m_imageAnchorError;
  bool m_imageAnchorBlocked = false;
  QTimer *m_imageAnchorDeadline = nullptr;
  ImageArrangeSessionState *m_imageArrangeState = nullptr;
  ImageAlignSessionState *m_imageAlignState = nullptr;
  quint64 m_pendingImageResizeIntent = 0;
  quint64 m_pendingImageResizeGraphicGeneration = 0;
  QString m_pendingImageResizeGraphicId;
  int m_pendingImageResizeHandle = 0;
  QPoint m_pendingImageResizeStart, m_pendingImageResizeEnd;
  QString m_imageResizeError;
  bool m_imageResizeBlocked = false;
  quint64 m_pendingImageReplacementIntent = 0;
  quint64 m_pendingImageReplacementGraphicGeneration = 0;
  QString m_pendingImageReplacementGraphicId;
  QString m_imageReplacementError;
  bool m_imageReplacementBlocked = false;
  QTimer *m_imageReplacementDeadline = nullptr;
  quint64 m_pendingDocumentInsertionIntent = 0;
  QString m_pendingDocumentInsertionName;
  QString m_documentInsertionError;
  bool m_documentInsertionBlocked = false;
  bool m_pageBreakEnabled = false, m_pageBreakPending = false;
  quint64 m_pendingPageBreakIntent = 0;
  bool m_columnBreakEnabled = false, m_pageNumberFieldEnabled = false,
       m_pageCountFieldEnabled = false,
       m_fixedDateFieldEnabled = false,
       m_titleFieldEnabled = false,
       m_footnoteEnabled = false,
       m_endnoteEnabled = false,
       m_plainTextContentControlEnabled = false, m_notePending = false;
  quint64 m_pendingNoteIntent = 0;
  quint64 m_pendingNoteContextGeneration = 0;
  QString m_pendingNoteCommand;
  HyperlinkSessionState *m_hyperlinkState = nullptr;
  ReferenceSessionState *m_referenceState = nullptr;
  CurrentFieldUpdateSessionState *m_currentFieldUpdateState = nullptr;
  bool m_commentEnabled = false, m_commentPending = false;
  bool m_commentBlocked = false;
  quint64 m_pendingCommentIntent = 0;
  quint64 m_pendingCommentContextGeneration = 0;
  QString m_pendingCommentText, m_pendingCommentAuthor, m_commentError;
  QVariantList m_comments;
  quint64 m_commentCatalogueGeneration = 0;
  QString m_commentCatalogueError;
  QVariantList m_redlines;
  quint64 m_redlineCatalogueGeneration = 0;
  QString m_redlineCatalogueError;
  QThread m_thread;
  LibreOfficeEngine *m_engine;
  std::shared_ptr<std::atomic<quint64>> m_latest;
  struct CachedTile {
    QImage image;
    QRect twips;
  };
  mutable QCache<QString, CachedTile> m_cache{48 * 1024};
  QHash<QString, QImage> m_visibleImages;
  QList<TileRequest> m_visible, m_flight;
  quint64 m_flightTicket = 0;
  qint64 m_visibleBytes = 0;
  quint64 m_paintRequests = 0, m_paintedTiles = 0;
  mutable quint64 m_cacheHits = 0, m_cacheMisses = 0;
  qint64 m_processId = 0;
  bool m_ready = false, m_readOnly = false;
  bool m_loadReadOnly = false, m_viewReadOnly = false;
  bool m_dirty = false, m_recoveryRequired = false, m_explicitStop = false;
  bool m_confirmedDirty = false;
  bool m_visualEditPending = false;
  QSet<quint64> m_unconfirmedEdits;
  QSet<QString> m_tableCommandsEnabled;
  QString m_pendingTableCommand;
  quint64 m_pendingTableIntent = 0;
  quint64 m_pendingSplitCellIntent = 0;
  quint64 m_pendingSplitCellContextGeneration = 0;
  int m_pendingSplitCellAmount = 0;
  bool m_pendingSplitCellHorizontal = true;
  bool m_pendingSplitCellProportional = false;
  QString m_splitTableCellError;
  bool m_splitTableCellBlocked = false;
  QTimer *m_splitTableCellDeadline = nullptr;
  quint64 m_pendingTableBorderIntent = 0;
  quint64 m_pendingTableBorderContextGeneration = 0;
  QString m_pendingTableBorderPreset;
  QString m_tableBorderError;
  bool m_tableBorderBlocked = false;
  QTimer *m_tableBorderDeadline = nullptr;
  quint64 m_pendingTableCellBackgroundIntent = 0;
  quint64 m_pendingTableCellBackgroundContextGeneration = 0;
  QString m_pendingTableCellBackgroundColor;
  QString m_tableCellBackgroundError;
  bool m_tableCellBackgroundBlocked = false;
  QTimer *m_tableCellBackgroundDeadline = nullptr;
  quint64 m_pendingTableCellVerticalAlignmentIntent = 0;
  quint64 m_pendingTableCellVerticalAlignmentContextGeneration = 0;
  QString m_pendingTableCellVerticalAlignment;
  QString m_tableCellVerticalAlignmentError;
  bool m_tableCellVerticalAlignmentBlocked = false;
  QTimer *m_tableCellVerticalAlignmentDeadline = nullptr;
  quint64 m_pendingTableToTextIntent = 0;
  quint64 m_pendingTableToTextContextGeneration = 0;
  quint64 m_quarantinedTableToTextIntent = 0;
  QString m_pendingTableToTextDelimiter;
  bool m_pendingTableToTextWasDirty = false;
  bool m_pendingTableToTextWasConfirmedDirty = false;
  bool m_pendingTableToTextValidatedHistoryBoundary = false;
  bool m_pendingTableToTextNoMutationObserved = false;
  QString m_pendingTableToTextDirtyReason;
  QString m_tableToTextError;
  bool m_tableToTextBlocked = false;
  QTimer *m_tableToTextDeadline = nullptr;
  quint64 m_nextTextToTableCaptureTicket = 0;
  quint64 m_pendingTextToTableCaptureTicket = 0;
  quint64 m_pendingTextToTableCaptureGeneration = 0;
  quint64 m_preparedTextToTableSelectionTicket = 0;
  quint64 m_preparedTextToTableContextGeneration = 0;
  QByteArray m_preparedTextToTableSelectionSha256;
  int m_preparedTextToTableSelectionUtf8Bytes = 0;
  quint64 m_pendingTextToTableIntent = 0;
  quint64 m_pendingTextToTableContextGeneration = 0;
  quint64 m_pendingTextToTableSelectionTicket = 0;
  quint64 m_quarantinedTextToTableIntent = 0;
  bool m_pendingTextToTableWasDirty = false;
  bool m_pendingTextToTableWasConfirmedDirty = false;
  bool m_pendingTextToTableValidatedHistoryBoundary = false;
  bool m_pendingTextToTableNoMutationObserved = false;
  QString m_pendingTextToTableDirtyReason;
  QString m_textToTableError;
  bool m_textToTableBlocked = false;
  QTimer *m_textToTableCaptureDeadline = nullptr;
  QTimer *m_textToTableDeadline = nullptr;
  quint64 m_nextSortCaptureTicket = 0;
  quint64 m_pendingSortCaptureTicket = 0;
  quint64 m_pendingSortCaptureGeneration = 0;
  QString m_pendingSortCaptureMode;
  quint64 m_preparedSortSelectionTicket = 0;
  quint64 m_preparedSortContextGeneration = 0;
  QString m_preparedSortMode;
  QByteArray m_preparedSortSelectionSha256;
  int m_preparedSortSelectionUtf8Bytes = 0;
  quint64 m_pendingSortIntent = 0;
  quint64 m_pendingSortContextGeneration = 0;
  quint64 m_pendingSortSelectionTicket = 0;
  QString m_pendingSortMode;
  bool m_pendingSortDescending = false;
  quint64 m_quarantinedSortIntent = 0;
  bool m_pendingSortWasDirty = false;
  bool m_pendingSortWasConfirmedDirty = false;
  bool m_pendingSortValidatedHistoryBoundary = false;
  bool m_pendingSortNoMutationObserved = false;
  QString m_pendingSortDirtyReason;
  QString m_sortError;
  bool m_sortBlocked = false;
  QTimer *m_sortCaptureDeadline = nullptr;
  QTimer *m_sortDeadline = nullptr;
  WordCountSessionState m_wordCount;
  SpellingSessionState *m_spellingState = nullptr;
  quint64 m_nextDocumentPropertiesTicket = 0;
  quint64 m_documentPropertiesTicket = 0;
  quint64 m_documentPropertiesContextGeneration = 0;
  quint64 m_preparedDocumentPropertiesTicket = 0;
  quint64 m_preparedDocumentPropertiesContextGeneration = 0;
  QVariantMap m_preparedDocumentPropertiesData;
  quint64 m_pendingDocumentPropertiesIntent = 0;
  quint64 m_pendingDocumentPropertiesPreparationTicket = 0;
  quint64 m_pendingDocumentPropertiesContextGeneration = 0;
  QVariantMap m_pendingDocumentPropertiesData;
  bool m_pendingDocumentPropertiesWasDirty = false;
  bool m_pendingDocumentPropertiesWasConfirmedDirty = false;
  bool m_pendingDocumentPropertiesValidatedHistoryBoundary = false;
  QString m_pendingDocumentPropertiesDirtyReason;
  QString m_documentPropertiesError;
  bool m_documentPropertiesBlocked = false;
  QTimer *m_documentPropertiesDeadline = nullptr;
  ParagraphIndentSessionState *m_paragraphIndentState = nullptr;
  TableLayoutSessionState *m_tableLayoutState = nullptr;
  TableSplitSessionState *m_tableSplitState = nullptr;
  TableDistributeRowsSessionState *m_tableDistributeRowsState = nullptr;
  PageColumnsSessionState *m_pageColumnsState = nullptr;
  CharacterFormatSessionState *m_characterFormatState = nullptr;
  ThesaurusSessionState *m_thesaurusState = nullptr;
  QString m_dirtyReason;
  bool m_engineInitialized = false;
  Lifecycle m_lifecycle = Stopped;
  quint64 m_editGeneration = 0, m_saveGeneration = 0;
  quint64 m_nextSaveRequest = 0, m_saveRequest = 0;
  QString m_savePath;
  quint64 m_nextCopyRequest = 0, m_copyRequest = 0;
  QString m_copyPath;
  bool m_copyOutputStateUnknown = false;
  quint64 m_nextExportRequest = 0, m_exportRequest = 0;
  QString m_exportPath;
  bool m_exportViewPdf = false;
  PortableExportKind m_exportKind = PortableExportKind::None;
  QUrl m_restartAfterStop;
  bool m_restartCreateWriter = false;
  QString m_contextText;
  int m_contextCursor = -1, m_contextAnchor = -1;
  bool m_contextValid = false;
  bool m_searchCaretAvailable = false;
  bool m_selectionValid = false;
  bool m_contextNoSelection = false;
  bool m_nativeTextSelectionActive = false;
  bool m_tableContextValid = false;
  int m_tableRow = -1, m_tableColumn = -1;
  int m_tableRows = 0, m_tableColumns = 0;
  quint64 m_tableContextGeneration = 0;
  quint64 m_textContextGeneration = 0;
  bool m_graphicSelectionKnown = false, m_graphicSelectionActive = false;
  bool m_graphicAnchorAsChar = false;
  QString m_error, m_title, m_path, m_version;
  QString m_pageStatus, m_wordCountStatus, m_pageStyleName, m_languageStatus;
  QString m_objectStatusText;
  bool m_pageStyleNameObserved = false;
  QStringList m_fontFamilies;
  QString m_fontCatalogueError;
  QStringList m_paragraphStyles;
  QString m_styleCatalogueError;
  QStringList m_characterStyles;
  QString m_characterStyleCatalogueError;
  quint64 m_paragraphStyleCatalogueGeneration = 0;
  QStringList m_undoHistory, m_redoHistory;
  quint64 m_undoRedoHistoryGeneration = 0;
  quint64 m_historyInput = 0;
  bool m_historyInputPending = false;
  void expectHistoryAfter(quint64 intent);
  QString m_undoRedoHistoryError;
  QSize m_size;
  // The public callback uses the same geometry keys for each axis.
  HorizontalRulerState m_horizontalRuler, m_verticalRuler;
  QRectF m_caret;
  bool m_currentWordMisspelled = false;
  quint64 m_epoch = 0, m_revision = 0;
  double m_openMs = 0, m_readyMs = -1, m_firstTileMs = -1;
  QElapsedTimer m_openClock;
};
} // namespace lm

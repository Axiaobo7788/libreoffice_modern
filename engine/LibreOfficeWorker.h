#pragma once
#include "LiteralSearch.h"
#include "PdfPageRange.h"
#include "RedlineActions.h"
#include "RuntimeConfig.h"
#include "TileTypes.h"
#include <QImage>
#include <QObject>
#include <QRect>
#include <QSize>
#include <QStringList>
#include <QSet>
#include <QVariantMap>
#include <atomic>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <vector>
#include <LibreOfficeKit/LibreOfficeKit.h>
class QTimer;
class QTemporaryFile;
namespace lm {
struct TableLayoutCellContext;
struct TableLayoutSnapshot;
enum class TableHorizontalAlignment;
class BookmarkWorkerState;
class SectionWorkerState;
class HyperlinkWorkerState;
class ReferenceWorkerState;
class ParagraphIndentWorkerState;
class TableLayoutWorkerState;
class TableSplitWorkerState;
class TableDistributeRowsWorkerState;
class ListStructureWorkerState;
class PageColumnsWorkerState;
class CharacterFormatWorkerState;
class SpellingWorkerState;
class ThesaurusWorkerState;
class WordCountWorkerState;
class IndexEntryWorkerState;
class ViewLayoutWorkerState;
class SelectionModeWorkerState;
class OnlineAutoFormatWorkerState;
class RedlineDecisionWorkerState;
class ImageArrangeWorkerState;
class ImageAlignWorkerState;
class LibreOfficeWorker : public QObject {
  Q_OBJECT
public:
  explicit LibreOfficeWorker(RuntimeConfig config,
                             std::shared_ptr<std::atomic<quint64>> latest);
  ~LibreOfficeWorker() override;
  void open(const QString &path, quint64 epoch, bool createWriter = false);
  void close();
  void closeAfterEmbeddedEditor(std::function<void()> completion);
  void shutdown();
  void paint(const QList<TileRequest> &requests, quint64 epoch, quint64 ticket,
             quint64 revision);
  void command(const QString &uno, const QByteArray &args, quint64 intent = 0,
               bool validatedPageBreak = false,
               bool validatedAutomaticContent = false,
               const QString &text = {}, int cursor = -1,
               bool validatedFieldsUpdate = false, int anchor = -1,
               quint64 contextGeneration = 0,
               bool validatedPlainTextContentControl = false);
  void requestTableLayout(const TableLayoutCellContext &cell, quint64 epoch,
                          quint64 ticket);
  void updateTableLayout(const TableLayoutCellContext &cell,
                         const TableLayoutSnapshot &expected,
                         TableHorizontalAlignment alignment, int widthHundredths,
                         int column, quint64 epoch, quint64 intent);
  void requestPageColumns(const QString &expectedText, int cursor, int anchor,
                          quint64 contextGeneration, quint64 epoch,
                          quint64 ticket);
  void updatePageColumns(const QVariantMap &expected, int count,
                         const QString &expectedText, int cursor, int anchor,
                         quint64 contextGeneration, quint64 epoch,
                         quint64 intent);
  void updateFields(quint64 epoch, quint64 intent);
  void insertBookmark(const QString &name, const QString &expectedText, int cursor,
                      quint64 epoch, quint64 intent);
  void goToBookmark(const QString &name, quint64 catalogueGeneration,
                    quint64 epoch, quint64 ticket);
  void deleteBookmark(const QString &name, quint64 catalogueGeneration,
                      quint64 epoch, quint64 intent);
  void insertSection(const QString &name, const QString &expectedText,
                     int cursor, quint64 epoch, quint64 intent);
  void renameOnlySection(const QString &name, quint64 epoch, quint64 intent);
  void removeOnlySection(quint64 epoch, quint64 intent);
  void insertHyperlink(const QString &text, const QString &url,
                       const QString &expectedText, int cursor, int anchor,
                       quint64 contextGeneration, quint64 epoch,
                       quint64 intent);
  void changeTextCase(const QString &uno, const QString &expectedText,
                      int cursor, int anchor, quint64 contextGeneration,
                      quint64 epoch, quint64 intent);
  void applyListAction(const QString &uno, const QString &expectedText,
                       int cursor, int anchor, quint64 contextGeneration,
                       quint64 epoch, quint64 intent);
  void applyListStructure(const QString &uno, const QString &expectedText,
                          int cursor, int anchor, quint64 contextGeneration,
                          quint64 epoch, quint64 intent);
  void updateParagraphStyle(const QString &styleName,
                            const QString &expectedText, int cursor,
                            int anchor, quint64 contextGeneration,
                            quint64 epoch, quint64 intent);
  void createParagraphStyle(const QString &styleName,
                            const QString &expectedText, int cursor,
                            int anchor, quint64 contextGeneration,
                            quint64 epoch, quint64 intent);
  void deleteParagraphStyle(const QString &styleName,
                            quint64 catalogueGeneration, quint64 epoch,
                            quint64 intent);
  void setLanguage(const QString &scope, const QString &language,
                   const QString &expectedText, int cursor, int anchor,
                   quint64 contextGeneration, quint64 epoch, quint64 intent);
  void insertSpecialCharacter(const QString &symbols, const QString &fontName,
                              const QString &expectedText, int cursor,
                              int anchor, quint64 contextGeneration,
                              quint64 epoch, quint64 intent);
  void insertTableOfContents(const QString &expectedText, int cursor,
                             quint64 contextGeneration, quint64 epoch,
                             quint64 intent);
  void insertIndexEntry(const QString &selectedText,
                        const QString &expectedText, int cursor, int anchor,
                        quint64 contextGeneration, quint64 epoch,
                        quint64 intent);
  void insertTableCaption(const QString &caption, const QString &expectedText,
                          int cursor, int row, int column, int rows,
                          int columns, quint64 contextGeneration,
                          quint64 tableContextGeneration, quint64 epoch,
                          quint64 intent);
  void insertImageCaption(const QString &caption, const QString &graphicId,
                          quint64 graphicGeneration, quint64 epoch,
                          quint64 intent);
  void updateTableOfContents(const QString &expectedText, int cursor,
                             quint64 contextGeneration, quint64 epoch,
                             quint64 intent);
  void removeTableOfContents(const QString &expectedText, int cursor,
                             quint64 contextGeneration, quint64 epoch,
                             quint64 intent);
  void editTableOfContents(const QString &title, const QString &expectedText,
                           int cursor, quint64 contextGeneration,
                           quint64 epoch, quint64 intent);
  void insertFormulaObject(const QString &expectedText, int cursor,
                           quint64 contextGeneration, quint64 epoch,
                           quint64 intent);
  void insertReference(const QString &target, const QString &expectedText,
                       int cursor, quint64 contextGeneration, quint64 epoch,
                       quint64 intent);
  void insertComment(const QString &text, const QString &author,
                     const QString &expectedText, int cursor, int anchor,
                     quint64 contextGeneration, quint64 epoch, quint64 intent);
  void goToComment(const QString &id, quint64 catalogueGeneration,
                   quint64 epoch, quint64 ticket);
  void deleteComment(const QString &id, quint64 catalogueGeneration,
                     quint64 epoch, quint64 intent);
  void goToRedline(const QString &id, quint64 catalogueGeneration,
                   quint64 epoch, quint64 ticket);
  void decideRedline(const QString &id, quint64 catalogueGeneration,
                     RedlineDecisionAction action, bool bulk, bool moveToNext,
                     quint64 epoch, quint64 intent);
  void decideRedline(const QString &id, quint64 catalogueGeneration,
                     bool accept, bool bulk, bool moveToNext,
                     quint64 epoch, quint64 intent) {
    decideRedline(id, catalogueGeneration,
                  accept ? RedlineDecisionAction::Accept
                         : RedlineDecisionAction::Reject,
                  bulk, moveToNext, epoch, intent);
  }
  void setTrackedChangesVisible(bool visible, quint64 epoch, quint64 ticket);
  void setFormattingMarks(bool visible, quint64 epoch, quint64 ticket);
  void setViewLayout(const QString &mode, quint64 epoch, quint64 ticket);
  void setSelectionMode(int mode, quint64 epoch, quint64 ticket);
  void setSpellOnline(bool enabled, quint64 epoch, quint64 ticket);
  void setOnlineAutoFormat(bool enabled, quint64 epoch, quint64 ticket);
  void setFormatPaintbrush(bool active, bool persistent, quint64 epoch,
                           quint64 ticket);
  void insertTable(int rows, int columns, const QString &expectedText, int cursor,
                   quint64 epoch, quint64 intent, bool heading = false,
                   bool dontSplit = false);
  void goToPage(int page, const QString &text, int cursor, QRectF caret, quint64 epoch, quint64 ticket, int anchor = -1);
  void findLiteral(const QString &text, bool backward, bool matchCase,
                   quint64 epoch, quint64 ticket, bool wholeWords = false,
                   bool matchDiacritics = false, bool regularExpression = false);
  void findAllLiteral(const QString &text, bool matchCase, quint64 epoch,
                      quint64 ticket, bool wholeWords = false,
                      std::optional<LiteralSearchRange> range = std::nullopt,
                      bool matchDiacritics = false,
                      bool regularExpression = false);
  void replaceCurrentLiteral(const QString &text, const QString &replacement,
                             bool backward, bool matchCase,
                             const QString &expectedText, int cursor,
                             int anchor, const QString &expectedSelection,
                             quint64 epoch, quint64 intent,
                             quint64 matchTicket, bool wholeWords = false,
                             bool matchDiacritics = false,
                             bool regularExpression = false);
  void replaceAllLiteral(const QString &text, const QString &replacement,
                         bool matchCase, const QString &expectedText,
                         int cursor, int anchor, quint64 contextGeneration,
                         quint64 epoch, quint64 intent, bool wholeWords = false,
                         bool selectionOnly = false, QRectF scopeCaret = {},
                         bool matchDiacritics = false,
                         bool regularExpression = false);
  void tableStructure(const QString &uno, const QString &expectedText, int cursor,
                      quint64 epoch, quint64 intent);
  void splitTableCell(int amount, bool horizontal, bool proportional,
                      const QString &expectedText, int cursor, int row,
                      int column, int rows, int columns,
                      quint64 contextGeneration, quint64 epoch,
                      quint64 intent);
  void splitTable(int mode, const QString &expectedText, int cursor, int row,
                  int column, int rows, int columns, quint64 contextGeneration,
                  quint64 epoch, quint64 intent);
  void distributeTableRows(const QString &expectedText, int cursor, int row,
                           int column, int rows, int columns,
                           quint64 contextGeneration, quint64 epoch,
                           quint64 intent);
  void setTableBorder(const QString &preset, const QString &expectedText,
                      int cursor, int row, int column, int rows, int columns,
                      quint64 contextGeneration, quint64 epoch,
                      quint64 intent);
  void setTableCellBackground(
      const QString &color, const QString &expectedText, int cursor, int row,
      int column, int rows, int columns, quint64 contextGeneration,
      quint64 epoch, quint64 intent);
  void setTableCellVerticalAlignment(
      const QString &alignment, const QString &expectedText, int cursor,
      int row, int column, int rows, int columns,
      quint64 contextGeneration, quint64 epoch, quint64 intent);
  void convertTableToText(
      const QString &delimiter, const QString &expectedText, int cursor,
      int row, int column, int rows, int columns,
      quint64 contextGeneration, quint64 epoch, quint64 intent);
  void captureTextSelectionIdentity(
      const QString &expectedText, int cursor, int anchor,
      quint64 contextGeneration, quint64 epoch, quint64 ticket);
  void convertTextToTable(
      const QByteArray &selectionSha256, int selectionUtf8Bytes,
      const QString &expectedText, int cursor, int anchor,
      quint64 contextGeneration, quint64 epoch, quint64 intent);
  void captureSortSelectionIdentity(
      const QString &mode, const QString &expectedText, int cursor, int anchor,
      int row, int column, int rows, int columns,
      quint64 contextGeneration, quint64 tableContextGeneration,
      quint64 epoch, quint64 ticket);
  void sortSelection(
      const QString &mode, bool descending,
      const QByteArray &selectionSha256, int selectionUtf8Bytes,
      const QString &expectedText, int cursor, int anchor,
      int row, int column, int rows, int columns,
      quint64 contextGeneration, quint64 tableContextGeneration,
      quint64 epoch, quint64 intent);
  void requestWordCount(quint64 contextGeneration, quint64 epoch,
                        quint64 ticket, bool live = false);
  void closeLiveWordCount(quint64 epoch, quint64 ticket);
  void requestSpellingDialog(quint64 contextGeneration, quint64 epoch,
                             quint64 ticket);
  void applySpellingSuggestion(const QByteArray &identity,
                               const QString &suggestion, int suggestionIndex,
                               quint64 contextGeneration, quint64 epoch,
                               quint64 intent);
  void requestThesaurusDialog(quint64 contextGeneration, quint64 epoch,
                              quint64 ticket);
  void applyThesaurusAlternative(const QByteArray &identity,
                                 const QString &alternative, int nativeRow,
                                 quint64 contextGeneration, quint64 epoch,
                                 quint64 intent);
  void requestDocumentProperties(quint64 contextGeneration, quint64 epoch,
                                 quint64 ticket);
  void updateDocumentProperties(const QVariantMap &expected,
                                const QVariantMap &values,
                                quint64 contextGeneration, quint64 epoch,
                                quint64 intent);
  void requestParagraphIndents(const QString &expectedText, int cursor,
                               int anchor, quint64 contextGeneration,
                               quint64 epoch, quint64 ticket);
  void updateParagraphIndents(const QVariantMap &expected,
                              const QVariantMap &target,
                              const QString &expectedText, int cursor,
                              int anchor, quint64 contextGeneration,
                              quint64 epoch, quint64 intent);
  void requestCharacterFormat(const QString &expectedText, int cursor,
                              int anchor, quint64 contextGeneration,
                              quint64 epoch, quint64 ticket);
  void requestCharacterSelectionState(const QString &expectedText, int cursor,
                                      int anchor, quint64 contextGeneration,
                                      quint64 epoch, quint64 ticket);
  void updateCharacterFormat(const QVariantMap &expected,
                             const QVariantMap &target,
                             const QString &expectedText, int cursor,
                             int anchor, quint64 contextGeneration,
                             quint64 epoch, quint64 intent);
  void updateCurrentField(const QString &expectedText, int cursor, int anchor,
                          quint64 contextGeneration, quint64 epoch,
                          quint64 ticket);
  void selectTable(const QString &uno, const QString &expectedText, int cursor, int row, int column,
                   int rows, int columns, quint64 contextGeneration,
                   quint64 epoch, quint64 ticket);
  void insertImage(const QString &path, const QString &expectedText, int cursor,
                   quint64 epoch, quint64 intent);
  void replaceImage(const QString &path, const QString &graphicId,
                    quint64 graphicGeneration, quint64 epoch,
                    quint64 intent);
  void insertDocument(const QString &path, const QString &sourceName,
                      const QByteArray &expectedSha256,
                      const QString &expectedText, int cursor,
                      quint64 epoch, quint64 intent);
  void imageWrap(const QString &uno, const QString &id, quint64 generation,
                 quint64 epoch, quint64 intent);
  void imageAnchor(const QString &uno, const QString &id, quint64 generation,
                   quint64 epoch, quint64 intent);
  void imageArrange(const QString &uno, const QString &id, quint64 generation,
                    quint64 epoch, quint64 intent);
  void imageAlign(const QString &uno, const QString &id, quint64 generation,
                  quint64 epoch, quint64 intent);
  void resizeImage(const QString &id, quint64 generation, int handle,
                   QPoint start, QPoint end, quint64 epoch, quint64 intent);
  void key(int type, int character, int code, quint64 intent = 0,
           quint64 navigationTicket = 0, quint64 expectedEpoch = 0);
  void mouse(int type, int x, int y, int count, int buttons, int modifiers,
             quint64 formatPaintbrushIntent = 0);
  void requestPointerMenu(QPoint position, quint64 epoch, quint64 ticket);
  void composition(int type, const QString &text);
  void paste(const QByteArray &bytes, const QByteArray &mime, quint64 intent);
  void pasteImage(const QByteArray &png, const QString &paragraph, int cursor,
                  const QRectF &caret, quint64 epoch, quint64 intent,
                  bool useWriterDefaultAnchor);
  void copy(bool cut, quint64 intent = 0);
  void copyImage(const QString &id, quint64 generation, quint64 epoch, quint64 ticket);
  void cutImage(const QString &id, quint64 generation, quint64 epoch, quint64 intent);
  void selection();
  void save(const QString &path, quint64 request);
  void exportPdf(const QString &path, quint64 epoch, quint64 request,
                 const PdfExportOptions &options = {});
  void exportEpub(const QString &path, quint64 epoch, quint64 request);
  void exportHtml(const QString &path, quint64 epoch, quint64 request);
  void saveCopy(const QString &path, quint64 epoch, quint64 request,
                const QString &format = QStringLiteral("odt"));
  void viewport(QRect twips, QSize pixels, QSize tileTwips,
                quint64 epoch, quint64 generation);
  void refreshTextContext();
  void replaceTextContext(const QString &expected, int cursor, int from,
                          int length, const QString &commit,
                          quint64 intent = 0);
  void setSelectionHandle(bool start, QPoint twips);
  void enqueue(std::function<void()> operation);
signals:
  void opened(quint64 epoch, QSize size, int parts, double milliseconds,
              QString version, bool readOnly, QStringList fontFamilies,
              QString fontCatalogueError, QStringList paragraphStyles,
              QString styleCatalogueError, QStringList characterStyles,
              QString characterStyleCatalogueError,
              bool dictionaryAvailable);
  void failed(quint64 epoch, QString message);
  void callback(quint64 epoch, int type, QByteArray payload);
  void tiles(quint64 epoch, quint64 ticket, quint64 revision,
             lm::TileBatch batch, double milliseconds);
  void selectionReady(quint64 epoch, QString text);
  void navigationKeyHandled(quint64 epoch, quint64 ticket);
  void clipboardReady(quint64 epoch, QByteArray plain, QByteArray html);
  void imageClipboardReady(quint64 epoch, quint64 ticket, QByteArray png);
  void imageCutResult(quint64 epoch, quint64 intent, bool cut, bool unconfirmed);
  void saved(quint64 epoch, quint64 request, bool success);
  void exportedPdf(quint64 epoch, quint64 request, bool success);
  void exportedEpub(quint64 epoch, quint64 request, bool success);
  void exportedHtml(quint64 epoch, quint64 request, bool success);
  void savedCopy(quint64 epoch, quint64 request, bool success);
  void stopped();
  void textContext(quint64 epoch, QByteArray paragraph, int cursor);
  void replacementResult(quint64 epoch, QString error);
  void initialized(quint64 epoch);
  void editUnchanged(quint64 epoch, quint64 intent, QString reason);
  void pasteResult(quint64 epoch, quint64 intent, bool accepted,
                   QString error, bool unconfirmed);
  void imageInsertionRejected(quint64 epoch, QString reason);
  void documentInsertionResult(quint64 epoch, quint64 intent,
                               QString sourceName, bool inserted,
                               QString errorCode);
  void tableInsertionRejected(quint64 epoch, QString reason);
  void tableStructureRejected(quint64 epoch, quint64 intent, QString reason);
  void splitTableCellResult(quint64 epoch, quint64 intent,
                            quint64 contextGeneration, int amount,
                            bool horizontal, bool proportional, bool applied,
                            QString error);
  void splitTableResult(quint64 epoch, quint64 intent,
                        quint64 contextGeneration, int mode, bool applied,
                        bool mutationStarted, QString error);
  void tableDistributeRowsResult(quint64 epoch, quint64 intent,
                                 quint64 contextGeneration, bool applied,
                                 bool unchanged, bool mutationStarted,
                                 QString error);
  void tableBorderResult(quint64 epoch, quint64 intent,
                         quint64 contextGeneration, QString preset,
                         bool applied, QString error);
  void tableCellBackgroundResult(quint64 epoch, quint64 intent,
                                 quint64 contextGeneration, QString color,
                                 bool applied, QString error);
  void tableCellVerticalAlignmentResult(
      quint64 epoch, quint64 intent, quint64 contextGeneration,
      QString alignment, bool applied, QString error);
  void tableToTextResult(quint64 epoch, quint64 intent,
                         quint64 contextGeneration, QString delimiter,
                         bool converted, bool mutationStarted,
                         QString error);
  void textSelectionIdentityResult(
      quint64 epoch, quint64 ticket, quint64 contextGeneration,
      QByteArray sha256, int utf8Bytes, QString error);
  void textToTableResult(quint64 epoch, quint64 intent,
                         quint64 contextGeneration, bool converted,
                         bool unchanged, bool mutationStarted,
                         QString error);
  void sortSelectionIdentityResult(
      quint64 epoch, quint64 ticket, quint64 contextGeneration,
      QString mode, QByteArray sha256, int utf8Bytes, QString error);
  void sortSelectionResult(
      quint64 epoch, quint64 intent, quint64 contextGeneration,
      QString mode, bool descending, bool sorted, bool unchanged,
      bool mutationStarted, QString error);
  void wordCountResult(quint64 epoch, quint64 ticket,
                       quint64 contextGeneration, QVariantMap data,
                       bool success, bool mutationObserved, QString error);
  void wordCountLiveResult(quint64 epoch, quint64 ticket, QVariantMap data,
                           QString error);
  void spellingDialogResult(quint64 epoch, quint64 ticket,
                            quint64 contextGeneration, QVariantMap data,
                            bool success, bool mutationObserved,
                            QString error);
  void spellingSuggestionResult(
      quint64 epoch, quint64 intent, quint64 contextGeneration,
      QVariantMap data, bool changed, bool unchanged,
      bool mutationStarted, QString error);
  void thesaurusDialogResult(quint64 epoch, quint64 ticket,
                             quint64 contextGeneration, QVariantMap data,
                             bool success, bool mutationObserved,
                             QString error);
  void thesaurusAlternativeResult(
      quint64 epoch, quint64 intent, quint64 contextGeneration,
      QVariantMap data, bool changed, bool unchanged,
      bool mutationStarted, QString error);
  void documentPropertiesResult(quint64 epoch, quint64 ticket,
                                quint64 contextGeneration, QVariantMap data,
                                bool success, bool mutationObserved,
                                QString error);
  void documentPropertiesUpdateResult(
      quint64 epoch, quint64 intent, quint64 contextGeneration,
      QVariantMap data, bool updated, bool unchanged, bool mutationStarted,
      QString error);
  void paragraphIndentsResult(quint64 epoch, quint64 ticket,
                              quint64 contextGeneration, QVariantMap data,
                              bool success, bool mutationObserved,
                              QString error);
  void paragraphIndentsUpdateResult(
      quint64 epoch, quint64 intent, quint64 contextGeneration,
      QVariantMap data, bool updated, bool unchanged, bool mutationStarted,
      QString error);
  void tableLayoutResult(quint64 epoch, quint64 ticket, quint64 generation,
                         QVariantMap data, bool success,
                         bool mutationObserved, QString error);
  void tableLayoutUpdateResult(quint64 epoch, quint64 intent, quint64 generation,
                               QVariantMap data, bool updated, bool unchanged,
                               bool mutationStarted, QString error);
  void pageColumnsResult(quint64 epoch, quint64 ticket,
                         quint64 contextGeneration, QVariantMap data,
                         bool success, bool mutationObserved, QString error);
  void pageColumnsUpdateResult(
      quint64 epoch, quint64 intent, quint64 contextGeneration,
      QVariantMap data, bool updated, bool unchanged, bool mutationStarted,
      QString error);
  void characterFormatResult(quint64 epoch, quint64 ticket,
                             quint64 contextGeneration, QVariantMap data,
                             bool success, bool mutationObserved,
                             QString error);
  void characterSelectionStateResult(quint64 epoch, quint64 ticket,
                                     quint64 contextGeneration,
                                     QVariantMap data, bool success,
                                     QString error);
  void characterFormatUpdateResult(
      quint64 epoch, quint64 intent, quint64 contextGeneration,
      QVariantMap data, bool updated, bool unchanged, bool mutationStarted,
      QString error);
  void currentFieldUpdateResult(quint64 epoch, quint64 ticket,
                                quint64 contextGeneration, bool updated,
                                bool unchanged, QString error);
  void tableSelectionResult(quint64 epoch, quint64 ticket, bool selected,
                            QString error);
  void bookmarkInsertionResult(quint64 epoch, quint64 intent, QString name,
                               bool inserted, QString error);
  void bookmarkCatalogue(quint64 epoch, quint64 generation,
                         QStringList names, QString error);
  void undoRedoHistory(quint64 epoch, quint64 generation,
                       QStringList undo, QStringList redo, QString error,
                       quint64 afterInput);
  void bookmarkNavigationResult(quint64 epoch, quint64 ticket, QString name,
                                quint64 generation, QString confirmation,
                                int physicalPage, QRectF caret, QString error);
  void bookmarkDeletionResult(quint64 epoch, quint64 intent, QString name,
                              quint64 generation, bool deleted,
                              bool mutationStarted, QString error);
  void sectionInsertionResult(quint64 epoch, quint64 intent,
                              QString requestedName, QString actualName,
                              bool inserted, QString error);
  void sectionRenameResult(quint64 epoch, quint64 intent,
                           QString previousName, QString requestedName,
                           bool renamed, QString error);
  void sectionRemovalResult(quint64 epoch, quint64 intent,
                            QString previousName, bool removed,
                            bool mutationStarted, QString error);
  void hyperlinkInsertionResult(quint64 epoch, quint64 intent,
                                quint64 contextGeneration, QString text,
                                QString url, bool inserted, QString error);
  void textCaseResult(quint64 epoch, quint64 intent,
                      quint64 contextGeneration, QString uno, bool applied,
                      QString error);
  void listActionResult(quint64 epoch, quint64 intent,
                        quint64 contextGeneration, QString uno, bool applied,
                        QString error);
  void listStructureResult(quint64 epoch, quint64 intent,
                           quint64 contextGeneration, QString uno, bool applied,
                           bool unchanged, QString error);
  void paragraphStyleUpdateResult(quint64 epoch, quint64 intent,
                                  quint64 contextGeneration,
                                  QString styleName, bool applied,
                                  QString error);
  void paragraphStyleCreationResult(
      quint64 epoch, quint64 intent, quint64 contextGeneration,
      QString styleName, bool created, QStringList paragraphStyles,
      QString error);
  void paragraphStyleDeletionResult(
      quint64 epoch, quint64 intent, quint64 catalogueGeneration,
      QString styleName, bool deleted, QStringList paragraphStyles,
      QString error);
  void paragraphStyleCatalogueChanged(quint64 epoch,
                                      QStringList paragraphStyles,
                                      QString error);
  void languageSelectionResult(quint64 epoch, quint64 intent,
                               quint64 contextGeneration, QString scope,
                               QString language, bool applied, QString error);
  void specialCharacterResult(quint64 epoch, quint64 intent,
                              quint64 contextGeneration, QString symbols,
                              QString fontName, bool inserted, QString error);
  void tableOfContentsResult(quint64 epoch, quint64 intent,
                             quint64 contextGeneration, bool inserted,
                             QString error);
  void indexEntryResult(quint64 epoch, quint64 intent,
                        quint64 contextGeneration, QString selectedText,
                        bool inserted, QString error);
  void tableCaptionResult(quint64 epoch, quint64 intent,
                          quint64 contextGeneration,
                          quint64 tableContextGeneration, QString caption,
                          bool inserted, QString error);
  void imageCaptionResult(quint64 epoch, quint64 intent,
                          quint64 graphicGeneration, QString graphicId,
                          QString caption, bool inserted, QString error);
  void tableOfContentsUpdateResult(quint64 epoch, quint64 intent,
                                   quint64 contextGeneration, bool updated,
                                   QString error);
  void fieldsUpdateResult(quint64 epoch, quint64 intent, bool refreshed,
                          QString error);
  void tableOfContentsRemovalResult(quint64 epoch, quint64 intent,
                                    quint64 contextGeneration, bool removed,
                                    QString error);
  void tableOfContentsEditResult(quint64 epoch, quint64 intent,
                                 quint64 contextGeneration, QString title,
                                 bool edited, QString error);
  void formulaObjectResult(quint64 epoch, quint64 intent,
                           quint64 contextGeneration, bool inserted,
                           QString error);
  void referenceInsertionResult(quint64 epoch, quint64 intent,
                                quint64 contextGeneration, QString target,
                                bool inserted, QString error);
  void commentInsertionResult(quint64 epoch, quint64 intent,
                              quint64 contextGeneration, QString text,
                              QString author, bool inserted, QString error);
  void commentCatalogue(quint64 epoch, quint64 generation,
                        QVariantList comments, QString error);
  void commentNavigationResult(quint64 epoch, quint64 ticket, QString id,
                               quint64 generation, QRectF target,
                               QString error);
  void commentDeletionResult(quint64 epoch, quint64 intent, QString id,
                             quint64 generation, bool deleted, QString error);
  void redlineCatalogue(quint64 epoch, quint64 generation,
                        QVariantList redlines, QString error);
  void redlineNavigationResult(quint64 epoch, quint64 ticket, QString id,
                               quint64 generation, QRectF target,
                               QString error);
  void redlineDecisionResult(quint64 epoch, quint64 intent, QString id,
                             quint64 generation, lm::RedlineDecisionAction action,
                             bool decided, QString error, QString nextId,
                             QRectF nextTarget);
  void trackedChangesVisibilityResult(quint64 epoch, quint64 ticket,
                                      bool visible, QString error);
  void formattingMarksResult(quint64 epoch, quint64 ticket, bool visible,
                             QString error);
  void viewLayoutResult(quint64 epoch, quint64 ticket, QString mode,
                        QSize documentSize, QString error);
  void selectionModeResult(quint64 epoch, quint64 ticket, int mode,
                           QString error);
  void spellOnlineResult(quint64 epoch, quint64 ticket, bool enabled,
                         QString error);
  void onlineAutoFormatResult(quint64 epoch, quint64 ticket, bool enabled,
                              QString error);
  void formatPaintbrushStateResult(quint64 epoch, quint64 ticket, bool active,
                                   QString error);
  void formatPaintbrushApplyResult(quint64 epoch, quint64 intent, bool applied,
                                   bool unchanged, QString error);
  void graphicContext(quint64 epoch, quint64 generation, QString id,
                      QRectF bounds, QVariantList handles, int rotation,
                      bool asChar = false);
  void pointerMenuResult(quint64 epoch, quint64 ticket, quint64 graphicGeneration);
  void imageWrapRejected(quint64 epoch, quint64 intent, QString reason);
  void imageWrapResult(quint64 epoch, quint64 intent, QString uno,
                       bool applied, bool unchanged, QString error);
  void imageAnchorResult(quint64 epoch, quint64 intent, quint64 generation,
                         QString id, QString uno, bool applied,
                         QString error);
  void imageArrangeResult(quint64 epoch, quint64 intent, quint64 generation,
                          QString id, QString uno, bool applied,
                          bool unchanged, QString error);
  void imageAlignResult(quint64 epoch, quint64 intent, quint64 generation,
                        QString id, QString uno, bool applied,
                        bool unchanged, QString error);
  void imageReplacementResult(quint64 epoch, quint64 intent,
                              quint64 generation, QString id,
                              bool replaced, QString error);
  void imageResizeResult(quint64 epoch, quint64 intent,
                         quint64 generation, QString id, QRectF bounds,
                         bool resized, QString error);
  void physicalPageCountChanged(quint64 epoch, int count, int current,
                                QRectF extent);
  void visiblePageGeometry(quint64 epoch, quint64 generation, int viewId,
                           int count, QString pageStatus, QRectF visible,
                           QVariantList pages, QString error);
  void pageNavigationResult(quint64 epoch, quint64 ticket, int page, int count, QRectF caret, QRectF extent, QString error);
  void literalSearchResult(quint64 epoch, quint64 ticket, bool found, QString selected, QRectF rectangle, QString error);
  void literalFindAllResult(quint64 epoch, quint64 ticket, int count,
                            QRectF bounds, QString error,
                            bool rejectedBeforeSearch = false);
  void literalReplaceResult(quint64 epoch, quint64 intent,
                            quint64 matchTicket, bool replaced, bool foundNext,
                            QString selected, QRectF rectangle, QString error);

private:
  void publishInitialRulerState();
  bool m_initialRulerStatePending = false;
  void finishPageNavigation(const QString &error = {});
  quint64 m_pageTicket = 0;
  int m_targetPage = 0, m_physicalPages = 0, m_currentPage = 0;
  QRectF m_currentPageExtent;
  QRectF m_nativeCaret, m_targetExtent;
  bool m_pageBlocked = false;
  QTimer *m_pageDeadline = nullptr;
  void finishLiteralSearch(const QString &error = {});
  quint64 m_searchTicket = 0;
  QString m_searchText;
  QString m_searchSelected;
  QByteArray m_searchPayload;
  bool m_searchAll = false;
  bool m_searchReceipt = false, m_searchNotFound = false,
       m_searchBlocked = false;
  QTimer *m_searchDeadline = nullptr;
  void finishLiteralReplace(const QString &error = {});
  QString literalSelectionContextError(const QString &expected, int cursor,
                                       int anchor, const QString &expectedSelection,
                                       quint64 epoch) const;
  bool literalSearchRangeCurrent(const LiteralSearchRange &range, quint64 epoch) const;
  QString literalReplaceContextError(const QString &expected, int cursor,
                                     int anchor,
                                     const QString &expectedSelection,
                                     quint64 epoch) const;
  QString literalReplaceAllContextError(const QString &expected, int cursor,
                                        int anchor, quint64 epoch) const;
  quint64 m_literalReplaceIntent = 0, m_literalReplaceMatchTicket = 0;
  QString m_literalReplaceText;
  QString m_literalReplaceSelected, m_literalReplaceExpectedSelection;
  QByteArray m_literalReplaceParagraphBefore;
  QRectF m_literalReplaceRectangle;
  int m_literalReplaceUndoBefore = -1, m_literalReplaceRedoBefore = -1;
  bool m_literalReplaceReceipt = false, m_literalReplaceReceiptSuccess = false;
  bool m_literalReplaceNotFound = false, m_literalReplaceMatchCase = false;
  bool m_literalReplaceMatchDiacritics = false;
  bool m_literalReplaceRegularExpression = false;
  bool m_literalReplaceBlocked = false, m_literalReplaceAll = false;
  bool m_literalReplaceFinishQueued = false;
  QTimer *m_literalReplaceDeadline = nullptr;
  void finishBookmarkInsertion();
  void scheduleBookmarkCatalogueRefresh();
  void refreshBookmarkCatalogue();
  void finishBookmarkNavigation(const QString &error = {});
  void finishBookmarkDeletion(const QString &error = {});
  bool bookmarkNavigationConflictPending() const;
  BookmarkWorkerState *m_bookmarkState = nullptr;
  ViewLayoutWorkerState *m_viewLayoutState = nullptr;
  void finishViewLayout(const QString &error = {});
  SelectionModeWorkerState *m_selectionModeState = nullptr;
  void finishSelectionMode(const QString &error = {});
  OnlineAutoFormatWorkerState *m_onlineAutoFormatState = nullptr;
  void finishOnlineAutoFormat(const QString &failure = {});
  void finishSectionInsertion();
  void finishSectionRename(const QString &error = {});
  void cancelSectionRenameDialog();
  void finishSectionRemoval(const QString &error = {});
  void cancelSectionRemovalDialog();
  SectionWorkerState *m_sectionState = nullptr;
  void finishHyperlinkInsertion();
  QString hyperlinkContextError(const QString &expected, int cursor, int anchor,
                                quint64 epoch) const;
  std::unique_ptr<HyperlinkWorkerState> m_hyperlinkState;
  void finishTextCase(const QString &error = {});
  void finishPlainTextContentControl(const QString &error = {});
  QString textCaseContextError(const QString &expected, int cursor, int anchor,
                               quint64 epoch) const;
  QString m_textCaseCommand;
  quint64 m_textCaseIntent = 0, m_textCaseContextGeneration = 0;
  int m_textCaseUndoBefore = -1, m_textCaseCursorBefore = -1;
  int m_textCaseSelectionBefore = -1;
  QByteArray m_textCaseParagraphBefore;
  QTimer *m_textCaseDeadline = nullptr;
  void finishListAction(const QString &error = {});
  QString m_listActionCommand;
  quint64 m_listActionIntent = 0, m_listActionContextGeneration = 0;
  int m_listActionUndoBefore = -1, m_listActionCursorBefore = -1;
  int m_listActionSelectionBefore = -1;
  QByteArray m_listActionParagraphBefore;
  bool m_listBulletObserved = false, m_listNumberingObserved = false;
  bool m_listBullet = false, m_listNumbering = false;
  QTimer *m_listActionDeadline = nullptr;
  void finishListStructure(const QString &failure = {});
  ListStructureWorkerState *m_listStructureState = nullptr;
  void finishParagraphStyleUpdate(const QString &error = {});
  QString m_nativeParagraphStyle, m_pendingParagraphStyle;
  bool m_nativeParagraphStyleObserved = false;
  quint64 m_paragraphStyleIntent = 0;
  quint64 m_paragraphStyleContextGeneration = 0;
  int m_paragraphStyleUndoBefore = -1;
  int m_paragraphStyleCursorBefore = -1;
  int m_paragraphStyleSelectionBefore = -1;
  QByteArray m_paragraphStyleParagraphBefore;
  QTimer *m_paragraphStyleDeadline = nullptr;
  void finishParagraphStyleCreation(const QString &error = {});
  void refreshParagraphStyleCatalogue();
  QString m_pendingParagraphStyleCreation;
  quint64 m_paragraphStyleCreationIntent = 0;
  quint64 m_paragraphStyleCreationContextGeneration = 0;
  int m_paragraphStyleCreationUndoBefore = -1;
  int m_paragraphStyleCreationRedoBefore = -1;
  int m_paragraphStyleCreationCursorBefore = -1;
  int m_paragraphStyleCreationSelectionBefore = -1;
  QByteArray m_paragraphStyleCreationParagraphBefore;
  QTimer *m_paragraphStyleCreationDeadline = nullptr;
  void finishParagraphStyleDeletion(const QString &error = {});
  QString m_pendingParagraphStyleDeletion;
  quint64 m_paragraphStyleDeletionIntent = 0;
  quint64 m_paragraphStyleDeletionCatalogueGeneration = 0;
  int m_paragraphStyleDeletionUndoBefore = -1;
  int m_paragraphStyleDeletionRedoBefore = -1;
  QTimer *m_paragraphStyleDeletionDeadline = nullptr;
  void finishLanguageSelection(const QString &error = {});
  QString m_languageScope, m_languageName, m_nativeLanguageStatus;
  quint64 m_languageIntent = 0, m_languageContextGeneration = 0;
  int m_languageUndoBefore = -1, m_languageCursorBefore = -1;
  int m_languageSelectionBefore = -1;
  QByteArray m_languageParagraphBefore;
  bool m_languageStatusObserved = false;
  QTimer *m_languageDeadline = nullptr;
  void finishSplitTableCell(const QString &error = {});
  int m_splitCellAmount = 0;
  bool m_splitCellHorizontal = true, m_splitCellProportional = false;
  quint64 m_splitCellIntent = 0, m_splitCellContextGeneration = 0;
  int m_splitCellUndoBefore = -1, m_splitCellRedoBefore = -1;
  int m_splitCellCursorBefore = -1;
  int m_splitCellSelectionBefore = -1;
  QByteArray m_splitCellParagraphBefore;
  QTimer *m_splitCellDeadline = nullptr;
  void finishSplitTable(const QString &error = {});
  TableSplitWorkerState *m_tableSplitState = nullptr;
  void finishTableDistributeRows(const QString &failure = {});
  TableDistributeRowsWorkerState *m_tableDistributeRowsState = nullptr;
  void finishTableBorder(const QString &error = {});
  QString m_tableBorderPreset;
  quint64 m_tableBorderIntent = 0, m_tableBorderContextGeneration = 0;
  int m_tableBorderUndoBefore = -1, m_tableBorderRedoBefore = -1;
  int m_tableBorderCursorBefore = -1, m_tableBorderSelectionBefore = -1;
  QByteArray m_tableBorderParagraphBefore;
  QTimer *m_tableBorderDeadline = nullptr;
  void finishTableCellBackground(const QString &error = {});
  QString m_tableCellBackgroundColor;
  quint64 m_tableCellBackgroundIntent = 0;
  quint64 m_tableCellBackgroundContextGeneration = 0;
  int m_tableCellBackgroundUndoBefore = -1;
  int m_tableCellBackgroundRedoBefore = -1;
  int m_tableCellBackgroundCursorBefore = -1;
  int m_tableCellBackgroundSelectionBefore = -1;
  QByteArray m_tableCellBackgroundParagraphBefore;
  QTimer *m_tableCellBackgroundDeadline = nullptr;
  void finishTableCellVerticalAlignment(const QString &error = {});
  QString m_tableCellVerticalAlignment;
  quint64 m_tableCellVerticalAlignmentIntent = 0;
  quint64 m_tableCellVerticalAlignmentContextGeneration = 0;
  int m_tableCellVerticalAlignmentUndoBefore = -1;
  int m_tableCellVerticalAlignmentRedoBefore = -1;
  int m_tableCellVerticalAlignmentCursorBefore = -1;
  int m_tableCellVerticalAlignmentSelectionBefore = -1;
  QByteArray m_tableCellVerticalAlignmentParagraphBefore;
  QTimer *m_tableCellVerticalAlignmentDeadline = nullptr;
  void finishTableToText(const QString &error = {});
  QString m_tableToTextDelimiter;
  quint64 m_tableToTextIntent = 0;
  quint64 m_tableToTextContextGeneration = 0;
  int m_tableToTextUndoBefore = -1;
  int m_tableToTextRedoBefore = -1;
  bool m_tableToTextReceiptObserved = false;
  QTimer *m_tableToTextDeadline = nullptr;
  void finishTextToTable(const QString &error = {});
  bool textToTableConflictPending() const;
  QString textToTableSelectionIdentity(
      const QString &expectedText, int cursor, int anchor, quint64 epoch,
      QByteArray *sha256, int *utf8Bytes) const;
  QByteArray m_textToTableSelectionSha256;
  int m_textToTableSelectionUtf8Bytes = -1;
  quint64 m_textToTableIntent = 0;
  quint64 m_textToTableContextGeneration = 0;
  int m_textToTableUndoBefore = -1;
  int m_textToTableRedoBefore = -1;
  QByteArray m_textToTableParagraphBefore;
  bool m_textToTableReceiptObserved = false;
  QTimer *m_textToTableDeadline = nullptr;
  void finishSortSelection(const QString &error = {});
  void cancelSortDialog();
  bool sortConflictPending() const;
  QString sortSelectionIdentity(
      const QString &mode, const QString &expectedText, int cursor, int anchor,
      int row, int column, int rows, int columns,
      quint64 tableContextGeneration, quint64 epoch,
      QByteArray *sha256, int *utf8Bytes) const;
  QString m_sortMode;
  bool m_sortDescending = false;
  QByteArray m_sortSelectionSha256;
  int m_sortSelectionUtf8Bytes = -1;
  quint64 m_sortIntent = 0;
  quint64 m_sortContextGeneration = 0;
  int m_sortUndoBefore = -1;
  int m_sortRedoBefore = -1;
  QByteArray m_sortParagraphBefore;
  quint64 m_sortWindowId = 0;
  bool m_sortResponseSent = false;
  bool m_sortDialogClosed = false;
  bool m_sortConfigurationSent = false;
  bool m_sortDirectionObserved = false;
  bool m_sortFinishQueued = false;
  QTimer *m_sortDeadline = nullptr;
  void scheduleCountSnapshot();
  void receiveWordCountDialog(const QByteArray &payload);
  void finishWordCount(const QString &error = {});
  void cancelWordCountDialog();
  void finishLiveWordCount(const QString &error = {});
  WordCountWorkerState *m_wordCount = nullptr;
  void beginSpellingDialog();
  void cancelSpellingDialog();
  void finishSpellingDialog(const QString &error = {});
  bool spellingDialogReady() const;
  SpellingWorkerState *m_spellingState = nullptr;
  void beginThesaurusDialog();
  void cancelThesaurusDialog();
  void finishThesaurusDialog(const QString &error = {});
  ThesaurusWorkerState *m_thesaurusState = nullptr;
  void beginDocumentPropertiesReadback();
  void sendDocumentPropertiesResponse(const QList<QByteArray> &edits);
  void cancelDocumentPropertiesDialog();
  void finishDocumentProperties(const QString &error = {});
  quint64 m_documentPropertiesTicket = 0;
  quint64 m_documentPropertiesIntent = 0;
  quint64 m_documentPropertiesContextGeneration = 0;
  int m_documentPropertiesUndoBefore = -1;
  int m_documentPropertiesRedoBefore = -1;
  quint64 m_documentPropertiesWindowId = 0;
  QVariantMap m_documentPropertiesData;
  QVariantMap m_documentPropertiesExpected;
  QVariantMap m_documentPropertiesValues;
  bool m_documentPropertiesReadingBack = false;
  bool m_documentPropertiesMutationStarted = false;
  bool m_documentPropertiesResponseSent = false;
  bool m_documentPropertiesDialogClosed = false;
  bool m_documentPropertiesFinishQueued = false;
  QTimer *m_documentPropertiesDeadline = nullptr;
  void beginParagraphIndentDialog();
  void cancelParagraphIndentDialog();
  void sendNextParagraphIndentAction();
  void finishParagraphIndents(const QString &error = {});
  QString paragraphIndentContextError(const QString &expectedText,
                                      int cursor, int anchor,
                                      quint64 epoch) const;
  ParagraphIndentWorkerState *m_paragraphIndentState = nullptr;
  QString tableLayoutContextError(const TableLayoutCellContext &cell,
                                  quint64 epoch) const;
  void beginTableLayoutDialog();
  void handleTableLayoutDialog(const QJsonObject &event, quint64 epoch);
  void sendNextTableLayoutAction();
  void scheduleTableLayoutStep(bool close, const QString &error = {});
  void finishTableLayout(const QString &error = {});
  void beginPageColumnsDialog();
  void cancelPageColumnsDialog();
  void finishPageColumns(const QString &error = {});
  QString pageColumnsContextError(const QString &expectedText, int cursor,
                                  int anchor, quint64 epoch) const;
  TableLayoutWorkerState *m_tableLayoutState = nullptr;
  PageColumnsWorkerState *m_pageColumnsState = nullptr;
  void beginCharacterFormatDialog();
  void cancelCharacterFormatDialog();
  void sendNextCharacterFormatAction();
  void finishCharacterFormat(const QString &error = {});
  QString characterFormatContextError(const QString &expectedText,
                                      int cursor, int anchor,
                                      quint64 epoch) const;
  CharacterFormatWorkerState *m_characterFormatState = nullptr;
  void finishSpecialCharacter(const QString &error = {});
  QString specialCharacterContextError(const QString &expected, int cursor,
                                       int anchor, quint64 epoch) const;
  QString m_specialCharacterSymbols, m_specialCharacterFontName;
  QString m_specialCharacterExpectedAfter;
  quint64 m_specialCharacterIntent = 0;
  quint64 m_specialCharacterContextGeneration = 0;
  int m_specialCharacterUndoBefore = -1, m_specialCharacterCursorBefore = -1;
  int m_specialCharacterSelectionBefore = -1;
  QByteArray m_specialCharacterParagraphBefore;
  bool m_specialCharacterFinishQueued = false;
  QTimer *m_specialCharacterDeadline = nullptr;
  void finishDocumentInsertion(const QString &errorCode = {});
  QString m_insertDocumentSourceName;
  quint64 m_insertDocumentIntent = 0;
  int m_insertDocumentUndoBefore = -1;
  int m_insertDocumentRedoBefore = -1;
  int m_insertDocumentCursorBefore = -1;
  int m_insertDocumentSelectionBefore = -1;
  QByteArray m_insertDocumentParagraphBefore;
  bool m_insertDocumentFinishQueued = false;
  std::unique_ptr<QTemporaryFile> m_insertDocumentSnapshot;
  QTimer *m_insertDocumentDeadline = nullptr;
  void finishTableOfContents(const QString &error = {});
  void cancelTableOfContentsDialog();
  bool m_tableOfContentsEnabled = false;
  quint64 m_tableOfContentsIntent = 0;
  quint64 m_tableOfContentsContextGeneration = 0;
  quint64 m_tableOfContentsWindowId = 0;
  int m_tableOfContentsUndoBefore = -1;
  int m_tableOfContentsCursorBefore = -1;
  int m_tableOfContentsSelectionBefore = -1;
  QByteArray m_tableOfContentsParagraphBefore;
  bool m_tableOfContentsResponseSent = false;
  bool m_tableOfContentsDialogClosed = false;
  bool m_tableOfContentsFinishQueued = false;
  QTimer *m_tableOfContentsDeadline = nullptr;
  void finishIndexEntry(const QString &error = {});
  void closeIndexEntryDialog();
  QString indexEntryContextError(const QString &selectedText,
                                 const QString &expectedText, int cursor,
                                 int anchor, quint64 epoch) const;
  std::unique_ptr<IndexEntryWorkerState> m_indexEntryState;
  void finishTableCaption(const QString &error = {});
  void cancelTableCaptionDialog();
  bool m_tableCaptionEnabled = false;
  QString m_tableCaptionText;
  QString m_tableCaptionGraphicId;
  quint64 m_tableCaptionIntent = 0;
  quint64 m_tableCaptionContextGeneration = 0;
  quint64 m_tableCaptionTableContextGeneration = 0;
  quint64 m_tableCaptionGraphicGeneration = 0;
  bool m_tableCaptionImageTarget = false;
  quint64 m_tableCaptionWindowId = 0;
  int m_tableCaptionUndoBefore = -1;
  int m_tableCaptionRedoBefore = -1;
  int m_tableCaptionCursorBefore = -1;
  int m_tableCaptionSelectionBefore = -1;
  QByteArray m_tableCaptionParagraphBefore;
  bool m_tableCaptionResponseSent = false;
  bool m_tableCaptionDialogClosed = false;
  bool m_tableCaptionFinishQueued = false;
  QTimer *m_tableCaptionDeadline = nullptr;
  void finishTableOfContentsUpdate(const QString &error = {});
  QString tableOfContentsUpdateContextError(const QString &expected,
                                            int cursor,
                                            quint64 epoch) const;
  bool m_tableOfContentsUpdateEnabled = false;
  quint64 m_tableOfContentsUpdateIntent = 0;
  quint64 m_tableOfContentsUpdateContextGeneration = 0;
  int m_tableOfContentsUpdateUndoBefore = -1;
  int m_tableOfContentsUpdateCursorBefore = -1;
  int m_tableOfContentsUpdateSelectionBefore = -1;
  QByteArray m_tableOfContentsUpdateParagraphBefore;
  bool m_tableOfContentsUpdateFinishQueued = false;
  QTimer *m_tableOfContentsUpdateDeadline = nullptr;
  void finishFieldsUpdate(const QString &error = {});
  quint64 m_fieldsUpdateIntent = 0;
  int m_fieldsUpdateUndoBefore = -1;
  int m_fieldsUpdateRedoBefore = -1;
  bool m_fieldsUpdateFinishQueued = false;
  QTimer *m_fieldsUpdateDeadline = nullptr;
  void finishTableOfContentsRemoval(const QString &error = {});
  quint64 m_tableOfContentsRemovalIntent = 0;
  quint64 m_tableOfContentsRemovalContextGeneration = 0;
  int m_tableOfContentsRemovalUndoBefore = -1;
  int m_tableOfContentsRemovalCursorBefore = -1;
  int m_tableOfContentsRemovalSelectionBefore = -1;
  QByteArray m_tableOfContentsRemovalParagraphBefore;
  bool m_tableOfContentsRemovalFinishQueued = false;
  QTimer *m_tableOfContentsRemovalDeadline = nullptr;
  void finishTableOfContentsEdit(const QString &error = {});
  void cancelTableOfContentsEditDialog();
  QString m_tableOfContentsEditTitle;
  quint64 m_tableOfContentsEditIntent = 0;
  quint64 m_tableOfContentsEditContextGeneration = 0;
  quint64 m_tableOfContentsEditWindowId = 0;
  int m_tableOfContentsEditUndoBefore = -1;
  int m_tableOfContentsEditCursorBefore = -1;
  int m_tableOfContentsEditSelectionBefore = -1;
  QByteArray m_tableOfContentsEditParagraphBefore;
  bool m_tableOfContentsEditResponseSent = false;
  bool m_tableOfContentsEditDialogClosed = false;
  bool m_tableOfContentsEditFinishQueued = false;
  QTimer *m_tableOfContentsEditDeadline = nullptr;
  void finishFormulaObject(const QString &error = {});
  quint64 m_formulaObjectIntent = 0;
  quint64 m_formulaObjectContextGeneration = 0;
  int m_formulaObjectUndoBefore = -1;
  int m_formulaObjectCursorBefore = -1;
  int m_formulaObjectSelectionBefore = -1;
  QByteArray m_formulaObjectParagraphBefore;
  bool m_formulaObjectFinishQueued = false;
  bool m_formulaObjectEditorActive = false;
  QTimer *m_formulaObjectDeadline = nullptr;
  void finishReferenceInsertion();
  std::unique_ptr<ReferenceWorkerState> m_referenceState;
  void finishCommentInsertion(bool inserted, const QString &error = {});
  void scheduleCommentCatalogueRefresh();
  void refreshCommentCatalogue();
  void finishCommentNavigation(const QString &error = {});
  QString commentContextError(const QString &expected, int cursor, int anchor,
                              quint64 epoch) const;
  bool m_commentEnabled = false;
  QString m_pendingCommentText, m_pendingCommentAuthor;
  quint64 m_commentIntent = 0, m_commentContextGeneration = 0;
  int m_commentUndoBefore = -1, m_commentCursorBefore = -1;
  int m_commentSelectionBefore = -1;
  QByteArray m_commentParagraphBefore;
  QTimer *m_commentDeadline = nullptr;
  QVariantList m_commentCatalogue;
  quint64 m_commentCatalogueGeneration = 0;
  QString m_commentCatalogueError;
  bool m_commentCatalogueRefreshPending = false;
  bool m_commentCatalogueRefreshAgain = false;
  quint64 m_commentNavigationTicket = 0;
  QString m_commentNavigationId;
  quint64 m_commentNavigationGeneration = 0;
  QRectF m_commentNavigationTarget;
  int m_commentNavigationUndoBefore = -1, m_commentNavigationRedoBefore = -1;
  QTimer *m_commentNavigationDeadline = nullptr;
  void finishCommentDeletion(const QString &error = {});
  quint64 m_commentDeletionIntent = 0;
  QString m_commentDeletionId;
  quint64 m_commentDeletionGeneration = 0;
  QString m_commentDeletionCallbackAction, m_commentDeletionCallbackId;
  bool m_commentDeletionReceiptObserved = false;
  int m_commentDeletionUndoBefore = -1, m_commentDeletionRedoBefore = -1;
  QVariantList m_commentDeletionCatalogueBefore;
  QTimer *m_commentDeletionDeadline = nullptr;
  void scheduleRedlineCatalogueRefresh();
  void refreshRedlineCatalogue();
  void finishRedlineNavigation(const QString &error = {});
  void finishRedlineDecision(const QString &error = {});
  QVariantList m_redlineCatalogue;
  quint64 m_redlineCatalogueGeneration = 0;
  bool m_redlineCatalogueRefreshPending = false;
  bool m_redlineCatalogueRefreshAgain = false;
  quint64 m_redlineNavigationTicket = 0;
  QString m_redlineNavigationId;
  quint64 m_redlineNavigationGeneration = 0;
  QRectF m_redlineNavigationTarget;
  QRectF m_nativeTextSelection;
  QString m_currentRedlineId;
  int m_redlineNavigationUndoBefore = -1, m_redlineNavigationRedoBefore = -1;
  QTimer *m_redlineNavigationDeadline = nullptr;
  RedlineDecisionWorkerState *m_redlineDecisionState = nullptr;
  void finishTrackedChangesVisibility(const QString &error = {});
  quint64 m_trackedChangesVisibilityTicket = 0;
  bool m_trackedChangesVisibilityKnown = false;
  bool m_trackedChangesVisible = false;
  bool m_trackedChangesVisibilityTarget = false;
  int m_trackedChangesVisibilityUndoBefore = -1;
  int m_trackedChangesVisibilityRedoBefore = -1;
  QVariantList m_trackedChangesVisibilityCatalogueBefore;
  QTimer *m_trackedChangesVisibilityDeadline = nullptr;
  void finishFormattingMarks(const QString &error = {});
  quint64 m_formattingMarksTicket = 0;
  bool m_formattingMarksKnown = false;
  bool m_formattingMarksVisible = false;
  bool m_formattingMarksTarget = false;
  int m_formattingMarksUndoBefore = -1;
  int m_formattingMarksRedoBefore = -1;
  QTimer *m_formattingMarksDeadline = nullptr;
  void finishSpellOnline(const QString &error = {});
  quint64 m_spellOnlineTicket = 0;
  bool m_spellOnlineKnown = false;
  bool m_spellOnlineEnabled = false;
  bool m_spellOnlineTarget = false;
  int m_spellOnlineUndoBefore = -1;
  int m_spellOnlineRedoBefore = -1;
  QTimer *m_spellOnlineDeadline = nullptr;
  void finishFormatPaintbrushState(const QString &error = {});
  void finishFormatPaintbrushApply(const QString &error = {},
                                   bool deadline = false);
  quint64 m_formatPaintbrushTicket = 0;
  quint64 m_formatPaintbrushIntent = 0;
  bool m_formatPaintbrushKnown = false;
  bool m_formatPaintbrushActive = false;
  bool m_formatPaintbrushTarget = false;
  bool m_formatPaintbrushMouseReleased = false;
  int m_formatPaintbrushUndoBefore = -1;
  int m_formatPaintbrushRedoBefore = -1;
  QTimer *m_formatPaintbrushStateDeadline = nullptr;
  QTimer *m_formatPaintbrushApplyDeadline = nullptr;
  void updateTableContext(const QByteArray &payload);
  void finishTableSelection(const QString &error = {});
  quint64 m_tableSelectionTicket = 0;
  QString m_tableSelectionCommand;
  bool m_tableSelectionReceipt = false;
  QTimer *m_tableSelectionDeadline = nullptr;
  QList<QSize> m_tableStack;
  int m_tableRow = -1, m_tableColumn = -1;
  quint64 m_tableContextGeneration = 0;
  void invalidateGraphicContext();
  void finishImageWrap(const QString &error = {});
  void finishImageAnchor(const QString &error = {});
  void finishImageArrange(const QString &error = {});
  void finishImageAlign(const QString &error = {});
  void finishImageReplacement(const QString &error = {});
  void finishImageResize(const QString &error = {});
  ImageArrangeWorkerState *m_imageArrangeState = nullptr;
  ImageAlignWorkerState *m_imageAlignState = nullptr;
  QString m_writerGraphicId;
  QRect m_writerGraphicBounds;
  QVariantList m_writerGraphicHandles;
  int m_writerGraphicRotation = 0;
  bool m_writerGraphicAsChar = false;
  quint64 m_graphicGeneration = 0;
  QSet<QString> m_imageWrapEnabled;
  QString m_imageWrapCommand, m_imageWrapId;
  quint64 m_imageWrapIntent = 0, m_imageWrapGeneration = 0,
          m_imageWrapEpoch = 0;
  int m_imageWrapUndoBefore = -1, m_imageWrapRedoBefore = -1;
  QTimer *m_imageWrapDeadline = nullptr;
  QString m_imageAnchorCommand, m_imageAnchorId;
  quint64 m_imageAnchorIntent = 0, m_imageAnchorGeneration = 0,
          m_imageAnchorEpoch = 0;
  int m_imageAnchorUndoBefore = -1, m_imageAnchorRedoBefore = -1;
  int m_imageAnchorCaretBefore = -1, m_imageAnchorSelectionBefore = -1;
  QByteArray m_imageAnchorParagraphBefore;
  QTimer *m_imageAnchorDeadline = nullptr;
  QString m_imageReplacementId;
  quint64 m_imageReplacementIntent = 0;
  quint64 m_imageReplacementGeneration = 0;
  quint64 m_imageReplacementEpoch = 0;
  int m_imageReplacementUndoBefore = -1;
  int m_imageReplacementRedoBefore = -1;
  int m_imageReplacementCaretBefore = -1;
  int m_imageReplacementSelectionBefore = -1;
  QByteArray m_imageReplacementParagraphBefore;
  bool m_imageReplacementReceipt = false;
  std::unique_ptr<QTemporaryFile> m_insertGraphicSnapshot;
  QTimer *m_imageReplacementDeadline = nullptr;
  QString m_imageResizeId;
  quint64 m_imageResizeIntent = 0;
  quint64 m_imageResizeGeneration = 0;
  quint64 m_imageResizeEpoch = 0;
  int m_imageResizeHandle = 0;
  QPoint m_imageResizeStart, m_imageResizeEnd;
  QRect m_imageResizeBoundsBefore;
  int m_imageResizeUndoBefore = -1;
  int m_imageResizeRedoBefore = -1;
  QTimer *m_imageResizeDeadline = nullptr;
  bool m_documentReadOnly = false;
  bool m_dictionaryAvailable = false;
  bool m_imageViewWritable = false, m_imageViewWritableKnown = false;
  bool m_pageBreakEnabled = false;
  QSet<QString> m_noteCommandsEnabled;
  QString m_pendingNoteCommand;
  quint64 m_noteIntent = 0, m_noteContextGeneration = 0;
  int m_noteUndoBefore = -1, m_noteCursorBefore = -1;
  int m_noteSelectionBefore = -1;
  QByteArray m_noteParagraphBefore;
  QByteArray m_noteSelectionSha256;
  int m_noteSelectionUtf8Bytes = 0;
  bool m_noteReceipt = false;
  struct OfficeDelete {
    void operator()(LibreOfficeKit *) const;
  };
  struct DocumentDelete {
    void operator()(LibreOfficeKitDocument *) const;
  };
  struct CallbackContext {
    LibreOfficeWorker *engine;
    quint64 epoch;
  };
  static void onCallback(int type, const char *payload, void *context);
  int historyCount(bool redo = false) const;
  void scheduleUndoRedoHistoryRefresh();
  void refreshUndoRedoHistory();
  QByteArray paragraphSnapshot() const;
  void finishInlineInsertion();
  QString insertionContextError(const QString &expected, int cursor, quint64 epoch) const;
  int currentSearchCaretPosition() const;
  void invalidateTableTextContext(int retainedSearchCaret = -1,
                                  bool preserveSelectionAnchor = false);
  void runLoop();
  static int poll(void *context, int timeoutUs);
  static void wake(void *context);
  RuntimeConfig m_config;
  std::unique_ptr<LibreOfficeKit, OfficeDelete> m_office;
  std::unique_ptr<LibreOfficeKitDocument, DocumentDelete> m_document;
  QString m_documentPath;
  std::vector<std::unique_ptr<CallbackContext>> m_contexts;
  std::shared_ptr<std::atomic<quint64>> m_latest;
  quint64 m_epoch = 0;
  bool m_loopRunning = false;
  bool m_stopping = false;
  bool m_executingOperation = false;
  bool m_contextRefreshPending = false;
  bool m_undoRedoHistoryRefreshPending = false;
  quint64 m_undoRedoHistoryGeneration = 0;
  quint64 m_historyInput = 0;
  void finishHistoryInput(quint64 intent);
  bool m_composing = false;
  bool m_nonTextContext = false;
  bool m_graphicSelectionKnown = false, m_graphicSelectionActive = false;
  struct PointerMenu {
    quint64 ticket;
    int callbackCount = 0;
    bool graphic = false;
  };
  std::optional<PointerMenu> m_pointerMenu;
  bool m_textContextKnown = false;
  quint64 m_lastCurrentFieldUpdateTicket = 0;
  bool m_tableFocusObserved = false;
  QSet<QString> m_tableCommandsEnabled;
  bool m_contextNeedsParagraph = false;
  int m_searchCaretPosition = -1;
  std::deque<std::function<void()>> m_operations;
};
} // namespace lm

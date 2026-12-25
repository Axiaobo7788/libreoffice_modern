#pragma once
#include "EngineProtocol.h"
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
#include <atomic>
#include <memory>
#include <optional>
#include <vector>
class QLocalServer;
class QLocalSocket;
class QProcess;
class QTemporaryDir;
class QTemporaryFile;
class LogicHardeningTests;
namespace lm::test {
struct EngineTestAccess;
}
namespace lm {
struct TableLayoutCellContext;
struct TableLayoutSnapshot;
enum class TableHorizontalAlignment;
bool splitTableResultPayloadValid(const QVariantMap &payload);
bool tableDistributeRowsResultPayloadValid(const QVariantMap &payload);
bool tableToTextResultPayloadValid(const QVariantMap &payload);
bool textSelectionIdentityResultPayloadValid(const QVariantMap &payload);
bool textToTableResultPayloadValid(const QVariantMap &payload);
bool sortSelectionIdentityResultPayloadValid(const QVariantMap &payload);
bool sortSelectionResultPayloadValid(const QVariantMap &payload);
bool wordCountResultPayloadValid(const QVariantMap &payload);
bool wordCountLiveResultPayloadValid(const QVariantMap &payload);
bool spellingDialogResultPayloadValid(const QVariantMap &payload);
bool spellingSuggestionResultPayloadValid(const QVariantMap &payload);
bool thesaurusDialogResultPayloadValid(const QVariantMap &payload);
bool thesaurusAlternativeResultPayloadValid(const QVariantMap &payload);
bool documentPropertiesResultPayloadValid(const QVariantMap &payload);
bool documentPropertiesUpdateResultPayloadValid(const QVariantMap &payload);
bool paragraphIndentsResultPayloadValid(const QVariantMap &payload);
bool paragraphIndentsUpdateResultPayloadValid(const QVariantMap &payload);
bool pageColumnsResultPayloadValid(const QVariantMap &payload);
bool pageColumnsUpdateResultPayloadValid(const QVariantMap &payload);
bool characterFormatResultPayloadValid(const QVariantMap &payload);
bool characterFormatUpdateResultPayloadValid(const QVariantMap &payload);
bool characterSelectionStateResultPayloadValid(const QVariantMap &payload);
class LibreOfficeEngine : public QObject {
  Q_OBJECT
public:
  explicit LibreOfficeEngine(RuntimeConfig config,
                             std::shared_ptr<std::atomic<quint64>> latest);
  ~LibreOfficeEngine() override;
  void open(const QString &path, quint64 epoch);
  void createWriter(quint64 epoch);
  void close(quint64 epoch);
  void shutdown(bool cleanRestart = false);
  void paint(const QList<TileRequest> &requests, quint64 epoch, quint64 ticket,
             quint64 revision);
  void cancelPaint(quint64 ticket);
  void command(const QString &uno, const QByteArray &args, quint64 intent = 0);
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
  void insertPageBreak(const QString &text, int cursor, quint64 epoch, quint64 intent);
  void insertAutomaticContent(const QString &uno, const QString &text,
                              int cursor, quint64 epoch, quint64 intent);
  void insertPlainTextContentControl(const QString &text, int cursor,
                                     int anchor,
                                     quint64 contextGeneration,
                                     quint64 epoch, quint64 intent);
  void insertBookmark(const QString &name, const QString &text, int cursor,
                      quint64 epoch, quint64 intent);
  void goToBookmark(const QString &name, quint64 catalogueGeneration,
                    quint64 epoch, quint64 ticket);
  void deleteBookmark(const QString &name, quint64 catalogueGeneration,
                      quint64 epoch, quint64 intent);
  void insertSection(const QString &name, const QString &text, int cursor,
                     quint64 epoch, quint64 intent);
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
  void updateFields(quint64 epoch, quint64 intent);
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
  void insertTable(int rows, int columns, const QString &expectedText, int cursor,
                   quint64 epoch, quint64 intent, bool heading = false,
                   bool dontSplit = false);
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
  void replaceImage(const QByteArray &bytes, const QByteArray &format,
                    const QString &graphicId,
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
  void resizeImage(const QString &id, quint64 graphicGeneration, int handle,
                   QPoint start, QPoint end, quint64 epoch, quint64 intent);
  void key(int type, int character, int code, quint64 intent = 0,
           quint64 navigationTicket = 0, quint64 expectedEpoch = 0);
  void mouse(int type, int x, int y, int count, int buttons, int modifiers,
             quint64 expectedEpoch = 0, quint64 formatPaintbrushIntent = 0);
  void requestPointerMenu(QPoint position, quint64 epoch, quint64 ticket);
  void composition(int type, const QString &text);
  void paste(const QByteArray &bytes, const QByteArray &mime,
             quint64 expectedEpoch, quint64 intent = 0);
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
  void replaceTextContext(const QString &expected, int cursor, int from,
                          int length, const QString &commit,
                          quint64 intent = 0);
  void setSelectionHandle(bool start, QPoint twips);
signals:
  void processStarted(qint64 pid);
  void opened(quint64 epoch, QSize size, int parts, double milliseconds,
              QString version, bool readOnly, QStringList fontFamilies,
              QString fontCatalogueError, QStringList paragraphStyles,
              QString styleCatalogueError, QStringList characterStyles,
              QString characterStyleCatalogueError,
              bool dictionaryAvailable);
  void literalSearchCapabilities(quint64 epoch, bool wholeWords,
                                 bool scopedReplace, bool scopedFindAll,
                                 bool matchDiacritics, bool regularExpression,
                                 bool regularExpressionReplace,
                                 bool scopedRegularExpression);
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
  void closed(quint64 epoch);
  void shutdownComplete(bool acknowledged);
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
                       quint64 afterInput = 0);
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
  void imageResizeResult(quint64 epoch, quint64 intent, quint64 generation,
                         QString id, QRectF bounds, bool resized,
                         QString error);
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
  friend class ::LogicHardeningTests;
  friend struct ::lm::test::EngineTestAccess;
  void start();
  void send(Message type, QVariantMap payload = {});
  void receive(Message type, const QVariantMap &payload);
  RuntimeConfig m_config;
  std::shared_ptr<std::atomic<quint64>> m_latest;
  QLocalServer *m_server = nullptr;
  QLocalSocket *m_socket = nullptr;
  QProcess *m_process = nullptr;
  EngineChannel *m_channel = nullptr;
  QList<QPair<Message, QVariantMap>> m_pending;
  quint64 m_epoch = 0;
  quint64 m_wholeWordSearchEpoch = 0;
  quint64 m_diacriticSearchEpoch = 0;
  quint64 m_regularExpressionSearchEpoch = 0;
  quint64 m_regularExpressionReplaceEpoch = 0;
  quint64 m_scopedReplaceEpoch = 0;
  quint64 m_scopedFindAllEpoch = 0;
  quint64 m_scopedRegularExpressionEpoch = 0;
  bool m_stopping = false, m_stopped = false, m_openPending = false;
  bool m_shutdownInProgress = false;
  std::unique_ptr<QTemporaryDir> m_profile;
  std::unique_ptr<QTemporaryFile> m_imageReplacementSnapshot;
};
} // namespace lm

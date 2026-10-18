#pragma once
#include <QIODevice>
#include <QObject>
#include <QVariantMap>
namespace lm {
enum class Message : quint16 {
  Open,
  Close,
  Paint,
  Command,
  Key,
  Mouse,
  Composition,
  Paste,
  Copy,
  Selection,
  Save,
  Viewport,
  Shutdown,
  Hello,
  Opened,
  Failed,
  Callback,
  Tiles,
  SelectionReady,
  ClipboardReady,
  Saved,
  Stopped,
  Closed,
  TextContext,
  ReplaceContext,
  ReplacementResult,
  SelectionHandle,
  Initialized,
  CancelPaint,
  EditUnchanged,
  ExportPdf,
  ExportedPdf,
  InsertImage,
  ImageInsertionRejected,
  InsertTable,
  TableInsertionRejected,
  TableStructure,
  TableStructureRejected,
  GraphicContext,
  ImageWrap,
  ImageWrapRejected,
  LiteralSearch,
  LiteralSearchResult,
  LiteralReplace,
  LiteralReplaceResult,
  NavigationKeyHandled,
  GoToPage,
  PageNavigationResult,
  PhysicalPageCount,
  SelectTable,
  TableSelectionResult,
  InsertBookmark,
  BookmarkInsertionResult,
  InsertHyperlink,
  HyperlinkInsertionResult,
  InsertReference,
  ReferenceInsertionResult,
  InsertComment,
  CommentInsertionResult,
  GoToComment,
  DeleteComment,
  CommentDeletionResult,
  CommentCatalogue,
  CommentNavigationResult,
  RedlineCatalogue,
  GoToRedline,
  RedlineNavigationResult,
  DecideRedline,
  RedlineDecisionResult,
  SetTrackedChangesVisibility,
  TrackedChangesVisibilityResult,
  ApplyListAction,
  ListActionResult,
  SetLanguage,
  LanguageSelectionResult,
  ChangeTextCase,
  TextCaseResult,
  InsertSpecialCharacter,
  SpecialCharacterResult,
  InsertTableOfContents,
  TableOfContentsResult,
  InsertFormulaObject,
  FormulaObjectResult,
  // Append protocol messages so existing wire identifiers stay stable.
  SplitTableCell,
  SplitTableCellResult,
  SetTableBorder,
  SetTableBorderResult,
  SetTableCellBackground,
  SetTableCellBackgroundResult,
  SetTableCellVerticalAlignment,
  SetTableCellVerticalAlignmentResult,
  UpdateParagraphStyle,
  ParagraphStyleUpdateResult,
  CreateParagraphStyle,
  ParagraphStyleCreationResult,
  ParagraphStyleCatalogue,
  DeleteParagraphStyle,
  ParagraphStyleDeletionResult,
  SetFormattingMarks,
  FormattingMarksResult,
  PasteResult,
  SetFormatPaintbrush,
  FormatPaintbrushStateResult,
  FormatPaintbrushApplyResult,
  InsertDocument,
  InsertDocumentResult,
  UpdateTableOfContents,
  TableOfContentsUpdateResult,
  RemoveTableOfContents,
  TableOfContentsRemovalResult,
  EditTableOfContents,
  TableOfContentsEditResult,
  InsertSection,
  SectionInsertionResult,
  RenameOnlySection,
  SectionRenameResult,
  RemoveOnlySection,
  SectionRemovalResult,
  BookmarkCatalogue,
  GoToBookmark,
  BookmarkNavigationResult,
  DeleteBookmark,
  BookmarkDeletionResult,
  ConvertTableToText,
  TableToTextResult,
  ProtocolMessageCount
};
class EngineChannel : public QObject {
  Q_OBJECT
public:
  explicit EngineChannel(QIODevice *device, QObject *parent = nullptr);
  static constexpr qint64 MaximumFrameBytes = 64 * 1024 * 1024;
  static constexpr qint64 MaximumQueuedBytes = 8 * 1024 * 1024;
  bool send(Message type, const QVariantMap &payload = {});
  qint64 maximumSentFrame() const { return m_maximumSentFrame; }
signals:
  void received(lm::Message type, QVariantMap payload);
  void protocolError(QString message);

private:
  void read();
  QIODevice *m_device;
  QByteArray m_buffer;
  qint64 m_maximumSentFrame = 0;
  bool m_failed = false;
  void fail(const QString &message);
};
} // namespace lm
Q_DECLARE_METATYPE(lm::Message)

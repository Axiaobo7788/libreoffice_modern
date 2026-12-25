#include "CommandRegistry.h"
#include <QClipboard>
#include <QGuiApplication>
#include <QKeySequence>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QRegularExpression>
#include <cmath>
namespace lm {
CommandRegistry::CommandRegistry(DocumentSession *session, QObject *parent)
    : QAbstractListModel(parent), m_session(session) {
  m_applicationShortcuts.insert(QKeySequence("Ctrl+O")[0].toCombined(),
                                "application.open");
  m_applicationShortcuts.insert(QKeySequence("Ctrl+Shift+P")[0].toCombined(),
                                "application.palette");
  struct Spec {
    const char *id, *label, *icon, *uno, *shortcut, *category;
    bool checkable = false;
  };
  const Spec specs[] = {
      {"writer.bold", QT_TRANSLATE_NOOP("CommandLabels", "Bold"), "bold", ".uno:Bold", "Ctrl+B", "Character", true},
      {"writer.italic", QT_TRANSLATE_NOOP("CommandLabels", "Italic"), "italic", ".uno:Italic", "Ctrl+I",
       "Character", true},
      {"writer.underline", QT_TRANSLATE_NOOP("CommandLabels", "Underline"), "underline", ".uno:Underline", "Ctrl+U",
       "Character", true},
      {"writer.strikeout", QT_TRANSLATE_NOOP("CommandLabels", "Strikethrough"), "strikeout", ".uno:Strikeout", "", "Character", true},
      {"writer.superscript", QT_TRANSLATE_NOOP("CommandLabels", "Superscript"), "superscript", ".uno:SuperScript", "", "Character", true},
      {"writer.subscript", QT_TRANSLATE_NOOP("CommandLabels", "Subscript"), "subscript", ".uno:SubScript", "", "Character", true},
      {"writer.shadow", QT_TRANSLATE_NOOP("CommandLabels", "Shadow"), "", ".uno:Shadowed", "", "Character", true},
      {"writer.outlineFont", QT_TRANSLATE_NOOP("CommandLabels", "Outline Font Effect"), "", ".uno:OutlineFont", "", "Character", true},
      {"writer.clearDirectFormatting", QT_TRANSLATE_NOOP("CommandLabels", "Clear Direct Formatting"), "clear-format", ".uno:ResetAttributes", "Ctrl+M", "Character"},
      {"writer.formatPaintbrush", QT_TRANSLATE_NOOP("CommandLabels", "Clone Formatting"), "formatpaintbrush",
       ".uno:FormatPaintbrush", "", "Character", true},
      {"writer.fontName", QT_TRANSLATE_NOOP("CommandLabels", "Font family"), "font", ".uno:CharFontName", "", "Character"},
      {"writer.fontSize", QT_TRANSLATE_NOOP("CommandLabels", "Font size"), "font", ".uno:FontHeight", "", "Character"},
      {"writer.increaseFontSize", QT_TRANSLATE_NOOP("CommandLabels", "Increase Font Size"), "font", ".uno:Grow", "", "Character"},
      {"writer.decreaseFontSize", QT_TRANSLATE_NOOP("CommandLabels", "Decrease Font Size"), "font", ".uno:Shrink", "", "Character"},
      {"writer.fontColor", QT_TRANSLATE_NOOP("CommandLabels", "Font Color"), "color", ".uno:Color", "", "Character"},
      {"writer.changeCaseUpper", QT_TRANSLATE_NOOP("CommandLabels", "UPPERCASE"), "", ".uno:ChangeCaseToUpper", "", "Character"},
      {"writer.changeCaseLower", QT_TRANSLATE_NOOP("CommandLabels", "lowercase"), "", ".uno:ChangeCaseToLower", "", "Character"},
      {"writer.changeCaseCycle", QT_TRANSLATE_NOOP("CommandLabels", "Cycle Case"), "", ".uno:ChangeCaseRotateCase", "Shift+F3", "Character"},
      {"writer.changeCaseSentence", QT_TRANSLATE_NOOP("CommandLabels", "Sentence case"), "", ".uno:ChangeCaseToSentenceCase", "", "Character"},
      {"writer.changeCaseTitle", QT_TRANSLATE_NOOP("CommandLabels", "Capitalize Every Word"), "", ".uno:ChangeCaseToTitleCase", "", "Character"},
      {"writer.changeCaseToggle", QT_TRANSLATE_NOOP("CommandLabels", "tOGGLE cASE"), "", ".uno:ChangeCaseToToggleCase", "", "Character"},
      {"writer.paragraphStyle", QT_TRANSLATE_NOOP("CommandLabels", "Paragraph style"), "style", ".uno:StyleApply", "", "Styles"},
      {"writer.characterStyle", QT_TRANSLATE_NOOP("CommandLabels", "Character style"), "style", ".uno:StyleApply", "", "Styles"},
      {"writer.updateParagraphStyle", QT_TRANSLATE_NOOP("CommandLabels", "Update Style"), "styleupdatebyexample",
       ".uno:StyleUpdateByExample", "", "Styles"},
      {"writer.createParagraphStyle", QT_TRANSLATE_NOOP("CommandLabels", "New Style"), "stylenewbyexample",
       ".uno:StyleNewByExample", "", "Styles"},
      {"writer.bullets", QT_TRANSLATE_NOOP("CommandLabels", "Bullets"), "bullets", ".uno:DefaultBullet", "", "Paragraph", true},
      {"writer.numbering", QT_TRANSLATE_NOOP("CommandLabels", "Numbering"), "numbering", ".uno:DefaultNumbering", "", "Paragraph", true},
      {"writer.removeList", QT_TRANSLATE_NOOP("CommandLabels", "No List"), "", ".uno:RemoveBullets", "", "Paragraph", true},
      {"writer.restartNumbering", QT_TRANSLATE_NOOP("CommandLabels", "Restart Numbering"), "", ".uno:NumberingStart", "", "Paragraph"},
      {"writer.continueNumbering", QT_TRANSLATE_NOOP("CommandLabels", "Add to List"), "", ".uno:ContinueNumbering", "", "Paragraph"},
      {"writer.listPromote", QT_TRANSLATE_NOOP("CommandLabels", "Promote Outline Level"), "", ".uno:IncrementLevel", "", "Paragraph"},
      {"writer.listDemote", QT_TRANSLATE_NOOP("CommandLabels", "Demote Outline Level"), "", ".uno:DecrementLevel", "", "Paragraph"},
      {"writer.listPromoteSubLevels", QT_TRANSLATE_NOOP("CommandLabels", "Promote Outline Level with Subpoints"), "", ".uno:IncrementSubLevels", "", "Paragraph"},
      {"writer.listDemoteSubLevels", QT_TRANSLATE_NOOP("CommandLabels", "Demote Outline Level with Subpoints"), "", ".uno:DecrementSubLevels", "", "Paragraph"},
      {"writer.listInsertUnnumbered", QT_TRANSLATE_NOOP("CommandLabels", "Insert Unnumbered Entry"), "", ".uno:InsertNeutralParagraph", "", "Paragraph"},
      {"writer.lineSpacing1", QT_TRANSLATE_NOOP("CommandLabels", "Line Spacing: 1"), "paragraph", ".uno:SpacePara1", "", "Paragraph", true},
      {"writer.lineSpacing15", QT_TRANSLATE_NOOP("CommandLabels", "Line Spacing: 1.5"), "paragraph", ".uno:SpacePara15", "", "Paragraph", true},
      {"writer.lineSpacing2", QT_TRANSLATE_NOOP("CommandLabels", "Line Spacing: 2"), "paragraph", ".uno:SpacePara2", "", "Paragraph", true},
      {"writer.paragraphSpacingIncrease", QT_TRANSLATE_NOOP("CommandLabels", "Increase Paragraph Spacing"), "paragraph", ".uno:ParaspaceIncrease", "", "Paragraph"},
      {"writer.paragraphSpacingDecrease", QT_TRANSLATE_NOOP("CommandLabels", "Decrease Paragraph Spacing"), "paragraph", ".uno:ParaspaceDecrease", "", "Paragraph"},
      {"writer.indentIncrease", QT_TRANSLATE_NOOP("CommandLabels", "Increase Indent"), "paragraph", ".uno:IncrementIndent", "", "Paragraph"},
      {"writer.indentDecrease", QT_TRANSLATE_NOOP("CommandLabels", "Decrease Indent"), "paragraph", ".uno:DecrementIndent", "", "Paragraph"},
      {"writer.paragraphDialog", QT_TRANSLATE_NOOP("CommandLabels", "Paragraph..."), "paragraph", ".uno:ParagraphDialog", "", "Paragraph"},
      {"writer.pageColumns", QT_TRANSLATE_NOOP("CommandLabels", "Columns..."), "", ".uno:FormatColumns", "", "Format"},
      {"writer.characterDialog", QT_TRANSLATE_NOOP("CommandLabels", "Character..."), "font", ".uno:FontDialog", "", "Character"},
      {"edit.undo", QT_TRANSLATE_NOOP("CommandLabels", "Undo"), "undo", ".uno:Undo", "Ctrl+Z", "Edit"},
      {"edit.redo", QT_TRANSLATE_NOOP("CommandLabels", "Redo"), "redo", ".uno:Redo", "Ctrl+Shift+Z", "Edit"},
      {"file.save", QT_TRANSLATE_NOOP("CommandLabels", "Save"), "save", ".uno:Save", "Ctrl+S", "File"},
      {"file.saveAs", QT_TRANSLATE_NOOP("CommandLabels", "Save As..."), "save", ".uno:SaveAs", "Ctrl+Shift+S", "File"},
      {"file.saveCopy", QT_TRANSLATE_NOOP("CommandLabels", "Save a Copy..."), "save", ".uno:SaveACopy", "", "File"},
      {"file.documentProperties", QT_TRANSLATE_NOOP("CommandLabels", "Properties..."), "",
       ".uno:SetDocumentProperties", "", "File"},
      {"writer.imageWrapNone", QT_TRANSLATE_NOOP("CommandLabels", "None"), "image", ".uno:WrapOff", "", "Image"},
      {"writer.imageWrapParallel", QT_TRANSLATE_NOOP("CommandLabels", "Parallel"), "image", ".uno:WrapOn", "", "Image"},
      {"writer.imageWrapOptimal", QT_TRANSLATE_NOOP("CommandLabels", "Optimal"), "image", ".uno:WrapIdeal", "", "Image"},
      {"writer.imageWrapBefore", QT_TRANSLATE_NOOP("CommandLabels", "Before"), "image", ".uno:WrapLeft", "", "Image"},
      {"writer.imageWrapAfter", QT_TRANSLATE_NOOP("CommandLabels", "After"), "image", ".uno:WrapRight", "", "Image"},
      {"writer.imageWrapThrough", QT_TRANSLATE_NOOP("CommandLabels", "Through"), "image", ".uno:WrapThrough", "", "Image"},
      {"writer.imageAnchorParagraph", QT_TRANSLATE_NOOP("CommandLabels", "To Paragraph"), "image", ".uno:SetAnchorToPara", "", "Image"},
      {"writer.imageAnchorCharacter", QT_TRANSLATE_NOOP("CommandLabels", "To Character"), "image", ".uno:SetAnchorAtChar", "", "Image"},
      {"writer.imageAnchorAsCharacter", QT_TRANSLATE_NOOP("CommandLabels", "As Character"), "image", ".uno:SetAnchorToChar", "", "Image"},
      {"writer.imageArrangeBringToFront", QT_TRANSLATE_NOOP("CommandLabels", "Bring to Front"), "bringtofront", ".uno:BringToFront", "", "Image"},
      {"writer.imageArrangeForwardOne", QT_TRANSLATE_NOOP("CommandLabels", "Forward One"), "objectforwardone", ".uno:ObjectForwardOne", "", "Image"},
      {"writer.imageArrangeBackOne", QT_TRANSLATE_NOOP("CommandLabels", "Back One"), "objectbackone", ".uno:ObjectBackOne", "", "Image"},
      {"writer.imageArrangeSendToBack", QT_TRANSLATE_NOOP("CommandLabels", "Send to Back"), "sendtoback", ".uno:SendToBack", "", "Image"},
      {"writer.imageAlignLeft", QT_TRANSLATE_NOOP("CommandLabels", "Left"), "objectalignleft", ".uno:ObjectAlignLeft", "", "Image", true},
      {"writer.imageAlignCenter", QT_TRANSLATE_NOOP("CommandLabels", "Centered"), "aligncenter", ".uno:AlignCenter", "", "Image", true},
      {"writer.imageAlignRight", QT_TRANSLATE_NOOP("CommandLabels", "Right"), "objectalignright", ".uno:ObjectAlignRight", "", "Image", true},
      {"writer.imageAlignTop", QT_TRANSLATE_NOOP("CommandLabels", "Top"), "alignup", ".uno:AlignUp", "", "Image"},
      {"writer.imageAlignMiddle", QT_TRANSLATE_NOOP("CommandLabels", "Middle"), "alignmiddle", ".uno:AlignMiddle", "", "Image"},
      {"writer.imageAlignBottom", QT_TRANSLATE_NOOP("CommandLabels", "Bottom"), "aligndown", ".uno:AlignDown", "", "Image"},
      {"writer.pageBreak", QT_TRANSLATE_NOOP("CommandLabels", "Page Break"), "page-break", ".uno:InsertPagebreak", "Ctrl+Return", "Insert"},
      {"writer.lineBreak", QT_TRANSLATE_NOOP("CommandLabels", "Insert Manual Row Break"), "", ".uno:InsertLinebreak", "Shift+Return", "Insert"},
      {"writer.columnBreak", QT_TRANSLATE_NOOP("CommandLabels", "Insert Column Break"), "", ".uno:InsertColumnBreak", "Ctrl+Shift+Return", "Insert"},
      {"writer.nonBreakingSpace", QT_TRANSLATE_NOOP("CommandLabels", "Insert No-break Space"), "", ".uno:InsertNonBreakingSpace", "Ctrl+Shift+Space", "Insert"},
      {"writer.nonBreakingHyphen", QT_TRANSLATE_NOOP("CommandLabels", "Insert Non-breaking Hyphen"), "", ".uno:InsertHardHyphen", "Ctrl+Shift+-", "Insert"},
      {"writer.softHyphen", QT_TRANSLATE_NOOP("CommandLabels", "Insert Soft Hyphen"), "", ".uno:InsertSoftHyphen", "Ctrl+-", "Insert"},
      {"writer.insertPageNumberField", QT_TRANSLATE_NOOP("CommandLabels", "Page Number Field"), "insertpagenumberfield", ".uno:InsertPageNumberField", "", "Insert"},
      {"writer.insertPageCountField", QT_TRANSLATE_NOOP("CommandLabels", "Page Count"), "insertpagecountfield", ".uno:InsertPageCountField", "", "Insert"},
      {"writer.insertFixedDateField", QT_TRANSLATE_NOOP("CommandLabels", "Date (fixed)"), "insertfieldctrl", ".uno:InsertDateField", "", "Insert"},
      {"writer.insertTitleField", QT_TRANSLATE_NOOP("CommandLabels", "Title"), "insertfieldctrl", ".uno:InsertTitleField", "", "Insert"},
      {"writer.insertHyperlink", QT_TRANSLATE_NOOP("CommandLabels", "Hyperlink..."), "hyperlinkdialog", ".uno:HyperlinkDialog", "Ctrl+K", "Insert"},
      {"writer.insertFootnote", QT_TRANSLATE_NOOP("CommandLabels", "Footnote"), "insertfootnote", ".uno:InsertFootnote", "", "Insert"},
      {"writer.insertEndnote", QT_TRANSLATE_NOOP("CommandLabels", "Endnote"), "insertendnote", ".uno:InsertEndnote", "", "Insert"},
      {"writer.insertPlainTextContentControl", QT_TRANSLATE_NOOP("CommandLabels", "Plain Text Content Control"), "", ".uno:InsertPlainTextContentControl", "", "Insert"},
      {"writer.insertBookmark", QT_TRANSLATE_NOOP("CommandLabels", "Bookmark..."), "insertbookmark", ".uno:InsertBookmark", "", "Insert"},
      {"writer.insertSection", QT_TRANSLATE_NOOP("CommandLabels", "Section..."), "", ".uno:InsertSection", "", "Insert"},
      {"writer.editSections", QT_TRANSLATE_NOOP("CommandLabels", "Sections..."), "", ".uno:EditRegion", "", "Format"},
      {"writer.insertReference", QT_TRANSLATE_NOOP("CommandLabels", "Cross-reference..."), "insertreferencefield", ".uno:InsertReferenceField", "", "Insert"},
      {"writer.insertSpecialCharacter", QT_TRANSLATE_NOOP("CommandLabels", "Special Character..."), "charmapcontrol", ".uno:InsertSymbol", "", "Insert"},
      {"writer.insertTableOfContents", QT_TRANSLATE_NOOP("CommandLabels", "Table of Contents..."), "insertmultiindex", ".uno:InsertMultiIndex", "", "Insert"},
      {"writer.insertIndexEntry", QT_TRANSLATE_NOOP("CommandLabels", "Index Entry..."), "", ".uno:InsertIndexesEntry", "", "Insert"},
      {"writer.insertTableCaption", QT_TRANSLATE_NOOP("CommandLabels", "Caption..."), "", ".uno:InsertCaptionDialog", "", "Insert"},
      {"writer.updateTableOfContents", QT_TRANSLATE_NOOP("CommandLabels", "Update Index"), "",
       ".uno:UpdateCurIndex", "", "Tools"},
      {"writer.editTableOfContents", QT_TRANSLATE_NOOP("CommandLabels", "Edit Table of Contents..."), "",
       ".uno:EditCurIndex", "", "Tools"},
      {"writer.removeTableOfContents", QT_TRANSLATE_NOOP("CommandLabels", "Delete Table of Contents"), "",
       ".uno:RemoveTableOf", "", "Tools"},
      {"writer.insertFormulaObject", QT_TRANSLATE_NOOP("CommandLabels", "Formula Object..."), "insertobjectstarmath", ".uno:InsertObjectStarMath", "", "Insert"},
      {"writer.insertComment", QT_TRANSLATE_NOOP("CommandLabels", "Comment"), "insertannotation", ".uno:InsertAnnotation", "", "Insert"},
      {"writer.deleteComment", QT_TRANSLATE_NOOP("CommandLabels", "Delete Comment"), "delete", ".uno:DeleteComment", "", "Edit"},
      {"writer.showTrackedChanges", QT_TRANSLATE_NOOP("CommandLabels", "Show Track Changes"), "showtrackedchanges", ".uno:ShowTrackedChanges", "", "Review", true},
      {"view.formattingMarks", QT_TRANSLATE_NOOP("CommandLabels", "Formatting Marks"), "controlcodes",
       ".uno:ControlCodes", "Ctrl+F10", "View", true},
      {"writer.spellOnline", QT_TRANSLATE_NOOP("CommandLabels", "Auto Spellcheck"), "spellonline",
       ".uno:SpellOnline", "Shift+F7", "Tools", true},
      {"writer.onlineAutoFormat", QT_TRANSLATE_NOOP("CommandLabels", "While Typing"), "",
       ".uno:OnlineAutoFormat", "", "Tools", true},
      {"writer.spellingGrammar", QT_TRANSLATE_NOOP("CommandLabels", "Spelling..."), "spellingandgrammardialog",
       ".uno:SpellingAndGrammarDialog", "F7", "Tools"},
      {"writer.thesaurus", QT_TRANSLATE_NOOP("CommandLabels", "Thesaurus..."), "thesaurusdialog",
       ".uno:ThesaurusDialog", "Ctrl+F7", "Tools"},
      {"writer.previousTrackedChange", QT_TRANSLATE_NOOP("CommandLabels", "Previous"), "previous", ".uno:PreviousTrackedChange", "", "Review"},
      {"writer.nextTrackedChange", QT_TRANSLATE_NOOP("CommandLabels", "Next"), "next", ".uno:NextTrackedChange", "", "Review"},
      {"writer.acceptTrackedChange", QT_TRANSLATE_NOOP("CommandLabels", "Accept"), "accept", ".uno:AcceptTrackedChange", "", "Review"},
      {"writer.acceptTrackedChangeToNext", QT_TRANSLATE_NOOP("CommandLabels", "Accept and Move to Next"), "accept", ".uno:AcceptTrackedChangeToNext", "", "Review"},
      {"writer.rejectTrackedChange", QT_TRANSLATE_NOOP("CommandLabels", "Reject"), "reject", ".uno:RejectTrackedChange", "", "Review"},
      {"writer.rejectTrackedChangeToNext", QT_TRANSLATE_NOOP("CommandLabels", "Reject and Move to Next"), "reject", ".uno:RejectTrackedChangeToNext", "", "Review"},
      {"writer.acceptAllTrackedChanges", QT_TRANSLATE_NOOP("CommandLabels", "Accept All"), "accept", ".uno:AcceptAllTrackedChanges", "", "Review"},
      {"writer.rejectAllTrackedChanges", QT_TRANSLATE_NOOP("CommandLabels", "Reject All"), "reject", ".uno:RejectAllTrackedChanges", "", "Review"},
      {"writer.reinstateTrackedChange", QT_TRANSLATE_NOOP("CommandLabels", "Reject but Track"), "", ".uno:ReinstateTrackedChange", "", "Review"},
      {"writer.insertTable", QT_TRANSLATE_NOOP("CommandLabels", "Insert Table..."), "table", ".uno:InsertTable", "", "Insert"},
      {"writer.tableRowsBefore", QT_TRANSLATE_NOOP("CommandLabels", "Insert Rows Above"), "table", ".uno:InsertRowsBefore", "", "Table"},
      {"writer.tableRowsAfter", QT_TRANSLATE_NOOP("CommandLabels", "Insert Rows Below"), "table", ".uno:InsertRowsAfter", "", "Table"},
      {"writer.tableColumnsBefore", QT_TRANSLATE_NOOP("CommandLabels", "Insert Columns Before"), "table", ".uno:InsertColumnsBefore", "", "Table"},
      {"writer.tableColumnsAfter", QT_TRANSLATE_NOOP("CommandLabels", "Insert Columns After"), "table", ".uno:InsertColumnsAfter", "", "Table"},
      {"writer.tableDeleteRows", QT_TRANSLATE_NOOP("CommandLabels", "Delete Rows"), "table", ".uno:DeleteRows", "", "Table"},
      {"writer.tableDeleteColumns", QT_TRANSLATE_NOOP("CommandLabels", "Delete Columns"), "table", ".uno:DeleteColumns", "", "Table"},
      {"writer.tableDeleteTable", QT_TRANSLATE_NOOP("CommandLabels", "Delete Table"), "table", ".uno:DeleteTable", "", "Table"},
      {"writer.tableSelectCell", QT_TRANSLATE_NOOP("CommandLabels", "Select Cell"), "table", ".uno:EntireCell", "", "Table"},
      {"writer.tableSelectRow", QT_TRANSLATE_NOOP("CommandLabels", "Select Row"), "table", ".uno:EntireRow", "", "Table"},
      {"writer.tableSelectColumn", QT_TRANSLATE_NOOP("CommandLabels", "Select Column"), "table", ".uno:EntireColumn", "", "Table"},
      {"writer.tableSelectTable", QT_TRANSLATE_NOOP("CommandLabels", "Select Table"), "table", ".uno:SelectTable", "", "Table"},
      {"writer.tableSplitCell", QT_TRANSLATE_NOOP("CommandLabels", "Split Cells..."), "table", ".uno:SplitCell", "", "Table"},
      {"writer.tableSplitTable", QT_TRANSLATE_NOOP("CommandLabels", "Split Table..."), "table", ".uno:SplitTable", "", "Table"},
      {"writer.textToTable", QT_TRANSLATE_NOOP("CommandLabels", "Text to Table..."), "table", ".uno:ConvertTextToTable", "", "Table"},
      {"writer.tableToText", QT_TRANSLATE_NOOP("CommandLabels", "Table to Text..."), "table", ".uno:ConvertTableToText", "", "Table"},
      {"writer.tableSort", QT_TRANSLATE_NOOP("CommandLabels", "Sort..."), "sort", ".uno:TableSort", "", "Table"},
      {"writer.sortSelection", QT_TRANSLATE_NOOP("CommandLabels", "Sort..."), "sort", ".uno:SortDialog", "", "Tools"},
      {"writer.wordCount", QT_TRANSLATE_NOOP("CommandLabels", "Word Count..."), "", ".uno:WordCountDialog", "", "Tools"},
      {"writer.updateFields", QT_TRANSLATE_NOOP("CommandLabels", "Fields"), "", ".uno:UpdateFields", "F9", "Tools"},
      {"writer.updateSelectedField", QT_TRANSLATE_NOOP("CommandLabels", "Update Selected Field"), "", ".uno:UpdateSelectedField", "", "Tools"},
      {"writer.tableCellVertTop", QT_TRANSLATE_NOOP("CommandLabels", "Align Top"), "table", ".uno:CellVertTop", "", "Table"},
      {"writer.tableCellVertCenter", QT_TRANSLATE_NOOP("CommandLabels", "Center Vertically"), "table", ".uno:CellVertCenter", "", "Table"},
      {"writer.tableCellVertBottom", QT_TRANSLATE_NOOP("CommandLabels", "Align Bottom"), "table", ".uno:CellVertBottom", "", "Table"},
      {"writer.tableDistributeRows", QT_TRANSLATE_NOOP("CommandLabels", "Distribute Rows Evenly"), "table", ".uno:DistributeRows", "", "Table"},
      {"writer.tableProperties", QT_TRANSLATE_NOOP("CommandLabels", "Table Properties..."), "table", ".uno:TableDialog", "", "Table"},
      {"writer.insertImage", QT_TRANSLATE_NOOP("CommandLabels", "Insert Image..."), "image", ".uno:InsertGraphic", "", "Insert"},
      {"writer.replaceImage", QT_TRANSLATE_NOOP("CommandLabels", "Replace Image"), "image", ".uno:ChangePicture", "", "Image"},
      {"writer.insertDocument", QT_TRANSLATE_NOOP("CommandLabels", "Text from File..."), "insertdoc", ".uno:InsertDoc", "", "Insert"},
      {"file.exportPdf", QT_TRANSLATE_NOOP("CommandLabels", "Export Directly as PDF"), "pdf", ".uno:ExportDirectToPDF", "", "File"},
      {"file.exportPdfOptions", QT_TRANSLATE_NOOP("CommandLabels", "Export as PDF"), "", ".uno:ExportToPDF", "", "File"},
      {"file.exportEpub", QT_TRANSLATE_NOOP("CommandLabels", "Export Directly as EPUB"), "", ".uno:ExportDirectToEPUB", "", "File"},
      {"file.exportGeneric", QT_TRANSLATE_NOOP("CommandLabels", "Export..."), "", ".uno:ExportTo", "", "File"},
      {"writer.alignLeft", QT_TRANSLATE_NOOP("CommandLabels", "Align left"), "align-left", ".uno:LeftPara",
       "Ctrl+L", "Paragraph", true},
      {"writer.alignCenter", QT_TRANSLATE_NOOP("CommandLabels", "Center"), "align-center", ".uno:CenterPara",
       "Ctrl+E", "Paragraph", true},
      {"writer.alignRight", QT_TRANSLATE_NOOP("CommandLabels", "Align right"), "align-right", ".uno:RightPara",
       "Ctrl+R", "Paragraph", true},
      {"writer.alignJustify", QT_TRANSLATE_NOOP("CommandLabels", "Justified"), "align-justify", ".uno:JustifyPara",
       "Ctrl+J", "Paragraph", true},
      {"writer.directionLtr", QT_TRANSLATE_NOOP("CommandLabels", "Left-To-Right"), "paralefttoright",
       ".uno:ParaLeftToRight", "Ctrl+Shift+A", "Paragraph", true},
      {"writer.directionRtl", QT_TRANSLATE_NOOP("CommandLabels", "Right-To-Left"), "pararighttoleft",
       ".uno:ParaRightToLeft", "Ctrl+Shift+D", "Paragraph", true},
      {"writer.heading1", QT_TRANSLATE_NOOP("CommandLabels", "Heading 1"), "style", ".uno:StyleApply", "Ctrl+1",
       "Styles"},
      {"edit.gotoPage", QT_TRANSLATE_NOOP("CommandLabels", "Go to Page..."), "page", ".uno:GotoPage", "Ctrl+G", "Edit"},
      {"edit.find", QT_TRANSLATE_NOOP("CommandLabels", "Find..."), "search", "vnd.sun.star.findbar:FocusToFindbar", "Ctrl+F", "Edit"},
      {"edit.findReplace", QT_TRANSLATE_NOOP("CommandLabels", "Find and Replace..."), "search", ".uno:SearchDialog", "Ctrl+H", "Edit"},
      {"edit.selectAll", QT_TRANSLATE_NOOP("CommandLabels", "Select all"), "select-all", ".uno:SelectAll", "Ctrl+A",
       "Edit"},
      {"edit.copy", QT_TRANSLATE_NOOP("CommandLabels", "Copy"), "copy", ".uno:Copy", "Ctrl+C", "Edit"},
      {"edit.cut", QT_TRANSLATE_NOOP("CommandLabels", "Cut"), "cut", ".uno:Cut", "Ctrl+X", "Edit"},
      {"edit.paste", QT_TRANSLATE_NOOP("CommandLabels", "Paste"), "paste", ".uno:Paste", "Ctrl+V", "Edit"},
      {"edit.pasteUnformatted", QT_TRANSLATE_NOOP("CommandLabels", "Paste Unformatted Text"), "paste",
       ".uno:PasteUnformatted", "", "Edit"},
      {"edit.pasteSpecial", QT_TRANSLATE_NOOP("CommandLabels", "Paste Special..."), "paste",
       ".uno:PasteSpecial", "Ctrl+Shift+V", "Edit"}};
  for (auto s : specs) {
    auto *c = new Command(this);
    c->id = s.id;
    c->label = s.label;
    c->icon = s.icon;
    c->uno = s.uno;
    c->shortcut = s.shortcut;
    c->category = s.category;
    c->checkable = s.checkable;
    c->context = "document";
    c->argumentsMetadata = "{}";
    if (c->id == "writer.fontName" || c->id == "writer.fontSize" ||
        c->id == "writer.fontColor" || c->id == "writer.paragraphStyle" ||
        c->id == "writer.characterStyle") {
      c->requiresValue = true;
      c->argumentsMetadata = c->id == "writer.fontSize"
          ? "FontHeight.Height: float (2–999.9 points; one decimal)"
          : c->id == "writer.fontColor"
          ? "Color: long (24-bit RGB from #RRGGBB)"
          : c->id == "writer.paragraphStyle"
          ? "Style: native ParagraphStyles name; FamilyName: string=ParagraphStyles"
          : c->id == "writer.characterStyle"
          ? "Style: native CharacterStyles name; FamilyName: string=CharacterStyles"
          : "CharFontName.FamilyName: string";
    }
    if (c->id == "writer.heading1") {
      c->arguments = "{\"Style\":{\"type\":\"string\",\"value\":\"Heading "
                     "1\"},\"FamilyName\":{\"type\":\"string\",\"value\":"
                     "\"ParagraphStyles\"}}";
      c->argumentsMetadata = "Style: string; FamilyName: string";
    }
    m_commands.append(c);
    m_ids.insert(c->id, c);
    addShortcut(c->id, c->shortcut);
  }
  // Writer25.8.3.2 Accelerators.xcu defines both shortcuts for Redo.
  // Keep the existing primary shortcut and add its official Ctrl+Y alias.
  addShortcut("edit.redo", "Ctrl+Y");
  connect(session, &DocumentSession::changed, this, [this] {
    refreshValueAvailability();
    if (m_lastReady == m_session->ready() &&
        m_lastReadOnly == m_session->readOnly())
      return;
    m_lastReady = m_session->ready();
    m_lastReadOnly = m_session->readOnly();
    for (auto *c : m_commands) {
      if (c->id == "writer.tableSelectTable" && !m_session->ready()) {
        if (c->stateObserved || !c->value.isEmpty()) {
          c->stateObserved = false;
          c->value.clear();
          emit c->stateChanged();
        }
        continue;
      }
      if (c->id == "edit.undo" || c->id == "edit.redo") {
        bool changed = false;
        if (!m_session->ready()) {
          changed = c->stateObserved || c->enabled || !c->value.isEmpty();
          c->stateObserved = false;
          c->enabled = false;
          c->value.clear();
        } else if (m_session->readOnly() && c->enabled) {
          c->enabled = false;
          changed = true;
        }
        // History availability is native state. A newly ready document must
        // not inherit or optimistically enable the previous document's stack.
        if (changed)
          emit c->stateChanged();
        continue;
      }
      if (c->id == "edit.gotoPage" || c->id == "edit.find" || c->id == "edit.findReplace" || c->id == "edit.pasteUnformatted" || c->id == "edit.pasteSpecial" || c->id == "file.save" || c->id == "file.saveAs" || c->id == "file.saveCopy" || c->id.startsWith("file.exportPdf") || c->id == "file.exportEpub" || c->id == "file.exportGeneric" || c->id == "writer.insertTable" || c->id == "writer.insertImage" || c->id == "writer.replaceImage" || c->id == "writer.insertDocument" || c->id == "writer.insertBookmark" || c->id == "writer.insertSection" || c->id == "writer.editSections" || c->id == "writer.insertHyperlink" || c->id == "writer.insertReference" || c->id == "writer.insertSpecialCharacter" || c->id == "writer.insertTableOfContents" || c->id == "writer.updateTableOfContents" || c->id == "writer.updateFields" || c->id == "writer.updateSelectedField" || c->id == "writer.editTableOfContents" || c->id == "writer.removeTableOfContents" || c->id == "writer.insertFormulaObject" || c->id == "writer.insertComment" || c->id == "writer.deleteComment" || c->id.contains("TrackedChange") || c->id == "view.formattingMarks" || c->id == "writer.spellOnline" || c->id == "writer.onlineAutoFormat" || c->id == "writer.formatPaintbrush" || c->id.startsWith("writer.changeCase") || c->id == "writer.increaseFontSize" || c->id == "writer.decreaseFontSize" || c->id == "writer.updateParagraphStyle" || c->id == "writer.createParagraphStyle" || c->id == "writer.removeList" || c->id == "writer.restartNumbering" || c->id == "writer.continueNumbering" || c->id.startsWith("writer.list") || c->requiresValue || c->id == "writer.strikeout" || c->id == "writer.superscript" || c->id == "writer.subscript" || c->id == "writer.shadow" || c->id == "writer.outlineFont" || c->id == "writer.bullets" || c->id == "writer.numbering" ||
          c->id.startsWith("writer.lineSpacing") || c->id.startsWith("writer.paragraphSpacing") ||
          c->id.startsWith("writer.indent") || c->id.startsWith("writer.align") ||
          c->id.startsWith("writer.direction") ||
          c->id == "writer.clearDirectFormatting" || c->id == "writer.textToTable" || c->id == "writer.sortSelection" || c->id == "writer.wordCount" || c->id == "writer.spellingGrammar" || c->id == "writer.thesaurus" || c->id == "file.documentProperties" || c->id == "writer.paragraphDialog" || c->id == "writer.pageColumns" || c->id == "writer.characterDialog" || c->id.startsWith("writer.table") || c->id.startsWith("writer.imageWrap") || c->id.startsWith("writer.imageAnchor") || c->id.startsWith("writer.imageArrange") || c->id.startsWith("writer.imageAlign") || c->id == "writer.pageBreak" || c->id == "writer.lineBreak" || c->id == "writer.columnBreak" || c->id == "writer.nonBreakingSpace" || c->id == "writer.nonBreakingHyphen" || c->id == "writer.softHyphen" || c->id == "writer.insertPageNumberField" || c->id == "writer.insertPageCountField" || c->id == "writer.insertFixedDateField" || c->id == "writer.insertTitleField" || c->id == "writer.insertFootnote" || c->id == "writer.insertEndnote" || c->id == "writer.insertPlainTextContentControl") continue;
      c->enabled = m_session->ready() &&
                   (!m_session->readOnly() || c->id == "edit.copy" ||
                    c->id == "edit.selectAll");
      if (!c->enabled) {
        c->checked = false;
        c->value.clear();
      }
      emit c->stateChanged();
    }
  });
  connect(session, &DocumentSession::commandState, this,
          &CommandRegistry::state);
  connect(session, &DocumentSession::textContextChanged, this,
          &CommandRegistry::refreshValueAvailability);
  connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this,
          &CommandRegistry::refreshValueAvailability);
}
QVariant CommandRegistry::data(const QModelIndex &i, int role) const {
  return i.isValid() && i.row() < m_commands.size() && role == CommandRole
             ? QVariant::fromValue(m_commands[i.row()])
             : QVariant();
}
Command *CommandRegistry::get(const QString &id) const {
  return m_ids.value(id, nullptr);
}
QStringList CommandRegistry::pasteSpecialFormats() const {
  QStringList result;
  if (!m_session->plainTextPasteAvailable())
    return result;
  const auto *mime = QGuiApplication::clipboard()->mimeData();
  if (!mime)
    return result;
  constexpr qsizetype limit = 16 * 1024 * 1024;
  const auto html = mime->hasHtml() ? mime->html().toUtf8() : QByteArray();
  if (const auto *paste = get("edit.paste");
      paste && paste->enabled && !html.isEmpty() && html.size() <= limit)
    result.append("html");
  if (mime->hasFormat("image/png") && m_session->imageClipboardPasteAvailable())
    result.append("png");
  const auto text = mime->hasText() ? mime->text().toUtf8() : QByteArray();
  if (const auto *plain = get("edit.pasteUnformatted");
      plain && plain->enabled && !text.isEmpty() && text.size() <= limit)
    result.append("plain");
  return result;
}
bool CommandRegistry::trigger(const QString &id) {
  auto *c = get(id);
  if (!c || !c->enabled || c->requiresValue)
    return false;
  execute(c);
  return true;
}
bool CommandRegistry::setValue(const QString &id, const QString &input) {
  auto *c = get(id);
  if (!c || !c->requiresValue || !c->enabled || !m_session->ready() ||
      m_session->readOnly() || !m_session->textContextValid())
    return false;
  const auto value = input.trimmed();
  QJsonObject argument;
  QString member;
  if (id == "writer.fontSize") {
    // Official FontSizeBox uses 2..999.9 points / one decimal, not backend's
    // much wider item conversion range. Reject rather than clamp typos.
    static const QRegularExpression number("^[0-9]{1,3}(\\.[0-9])?$");
    bool ok = false;
    const double points = value.toDouble(&ok);
    if (!number.match(value).hasMatch() || !ok || !std::isfinite(points) ||
        points < 2 || points > 999.9)
      return false;
    member = "FontHeight.Height";
    argument = {{"type", "float"}, {"value", points}};
  } else if (id == "writer.fontName") {
    if (value.isEmpty() || value.size() > 256)
      return false;
    for (const auto ch : value)
      if (ch.category() == QChar::Other_Control ||
          ch.category() == QChar::Other_Surrogate)
        return false;
    member = "CharFontName.FamilyName";
    argument = {{"type", "string"}, {"value", value}};
  } else if (id == "writer.fontColor") {
    // Writer 25.8's SvxColorToolBoxControl dispatches SID_ATTR_CHAR_COLOR as
    // a Color long. Keep the public API textual and exact; arbitrary CSS
    // colors, alpha channels and names are outside this verified contract.
    static const QRegularExpression rgb("^#[0-9A-Fa-f]{6}$");
    if (input != value || !rgb.match(value).hasMatch())
      return false;
    bool ok = false;
    const int color = value.mid(1).toInt(&ok, 16);
    const auto normalized = QString("#%1").arg(color, 6, 16, QChar('0'));
    if (!ok || (!c->indeterminate && c->value == normalized))
      return false;
    member = "Color";
    argument = {{"type", "long"}, {"value", color}};
  } else if (id == "writer.characterStyle") {
    if (!m_session->characterStyles().contains(value) ||
        !m_session->applyCharacterStyle(
            value, m_session->documentEpoch(),
            m_session->textContextGeneration()))
      return false;
    emit triggered(id);
    return true;
  } else if (id == "writer.paragraphStyle") {
    // Existing native styles only. Unknown input must not create a style or
    // send an argument-free dialog command to the headless helper.
    const bool internal = m_session->paragraphStyles().contains(value);
    // StyleApply callbacks carry DisplayName, while the catalogue carries the
    // internal name. Previously observed native display names are known styles.
    // Template + FamilyName is the official UI-name path; never guess aliases.
    if (!internal && (value.isEmpty() ||
        (value != c->value && !m_nativeParagraphNames.contains(value)))) return false;
    m_session->command(c->uno, QJsonDocument(QJsonObject{
        {internal ? "Style" : "Template", QJsonObject{{"type", "string"}, {"value", value}}},
        {"FamilyName", QJsonObject{{"type", "string"}, {"value", "ParagraphStyles"}}}})
        .toJson(QJsonDocument::Compact));
    emit triggered(id);
    return true;
  } else {
    return false;
  }
  m_session->command(c->uno, QJsonDocument(QJsonObject{{member, argument}})
                                .toJson(QJsonDocument::Compact));
  // The current value remains native-only: no optimistic selection state.
  emit triggered(id);
  return true;
}
void CommandRegistry::refreshValueAvailability() {
  if (auto *action = get("edit.pasteUnformatted")) {
    const auto *mime = QGuiApplication::clipboard()->mimeData();
    const auto text = mime && mime->hasText() ? mime->text() : QString();
    const bool enabled = m_session->plainTextPasteAvailable() &&
                         !text.isEmpty() &&
                         text.toUtf8().size() <= 16 * 1024 * 1024;
    if (action->enabled != enabled || action->stateObserved ||
        action->checked || !action->value.isEmpty()) {
      action->enabled = enabled;
      action->stateObserved = action->checked = false;
      action->value.clear();
      emit action->stateChanged();
    }
  }
  if (auto *action = get("edit.pasteSpecial")) {
    const bool enabled = !pasteSpecialFormats().isEmpty();
    if (action->enabled != enabled || action->stateObserved ||
        action->checked || !action->value.isEmpty()) {
      action->enabled = enabled;
      action->stateObserved = action->checked = false;
      action->value.clear();
      emit action->stateChanged();
    }
  }
  if (auto *table = get("writer.insertTable")) {
    const bool enabled = m_session->tableInsertionAvailable();
    if (table->enabled != enabled) { table->enabled = enabled; emit table->stateChanged(); }
  }
  if (auto *image = get("writer.insertImage")) {
    const bool enabled = m_session->imageInsertionAvailable();
    if (image->enabled != enabled) { image->enabled = enabled; emit image->stateChanged(); }
  }
  if (auto *image = get("writer.replaceImage")) {
    const bool enabled = m_session->imageReplacementAvailable();
    if (image->enabled != enabled) {
      image->enabled = enabled;
      emit image->stateChanged();
    }
  }
  if (auto *document = get("writer.insertDocument")) {
    const bool enabled = m_session->documentInsertionAvailable();
    if (document->enabled != enabled) {
      document->enabled = enabled;
      emit document->stateChanged();
    }
  }
  if (auto *bookmark = get("writer.insertBookmark")) {
    const bool enabled = m_session->bookmarkInsertionAvailable();
    if (bookmark->enabled != enabled) {
      bookmark->enabled = enabled; emit bookmark->stateChanged();
    }
  }
  if (auto *section = get("writer.insertSection")) {
    const bool enabled = m_session->sectionInsertionAvailable();
    if (section->enabled != enabled) {
      section->enabled = enabled;
      emit section->stateChanged();
    }
  }
  if (auto *hyperlink = get("writer.insertHyperlink")) {
    const bool enabled = m_session->hyperlinkInsertionAvailable();
    if (hyperlink->enabled != enabled) {
      hyperlink->enabled = enabled; emit hyperlink->stateChanged();
    }
  }
  if (auto *reference = get("writer.insertReference")) {
    const bool enabled = m_session->referenceInsertionAvailable();
    if (reference->enabled != enabled) {
      reference->enabled = enabled; emit reference->stateChanged();
    }
  }
  if (auto *comment = get("writer.insertComment")) {
    const bool enabled = m_session->commentInsertionAvailable();
    if (comment->enabled != enabled) {
      comment->enabled = enabled;
      emit comment->stateChanged();
    }
  }
  if (auto *comment = get("writer.deleteComment")) {
    const bool enabled = m_session->commentDeletionAvailable();
    if (comment->enabled != enabled) {
      comment->enabled = enabled;
      emit comment->stateChanged();
    }
  }
  for (const auto &id : {"writer.previousTrackedChange",
                         "writer.nextTrackedChange"}) {
    if (auto *action = get(id)) {
      const bool enabled = m_session->redlineNavigationAvailable();
      if (action->enabled != enabled) {
        action->enabled = enabled;
        emit action->stateChanged();
      }
    }
  }
  for (const auto &id : {"writer.acceptTrackedChange",
                         "writer.rejectTrackedChange",
                         "writer.acceptTrackedChangeToNext",
                         "writer.rejectTrackedChangeToNext"}) {
    if (auto *action = get(id)) {
      const bool enabled = QString::fromLatin1(id).endsWith("ToNext")
          ? m_session->redlineDecisionToNextAvailable()
          : m_session->redlineDecisionAvailable();
      if (action->enabled != enabled) {
        action->enabled = enabled;
        emit action->stateChanged();
      }
    }
  }
  for (const auto &id : {"writer.acceptAllTrackedChanges",
                         "writer.rejectAllTrackedChanges"}) {
    if (auto *action = get(id)) {
      const bool enabled = m_session->redlineBulkDecisionAvailable();
      if (action->enabled != enabled) {
        action->enabled = enabled;
        emit action->stateChanged();
      }
    }
  }
  if (auto *action = get("writer.reinstateTrackedChange")) {
    const bool enabled = m_session->redlineReinstateAvailable();
    if (action->enabled != enabled) {
      action->enabled = enabled;
      emit action->stateChanged();
    }
  }
  if (auto *action = get("writer.showTrackedChanges")) {
    const bool observed = m_session->trackedChangesVisibilityKnown();
    const bool checked = observed && m_session->trackedChangesVisible();
    const bool enabled = m_session->trackedChangesVisibilityAvailable();
    const auto value = observed ? (checked ? QStringLiteral("true")
                                           : QStringLiteral("false"))
                                : QString();
    if (action->stateObserved != observed || action->checked != checked ||
        action->enabled != enabled || action->value != value) {
      action->stateObserved = observed;
      action->checked = checked;
      action->enabled = enabled;
      action->value = value;
      emit action->stateChanged();
    }
  }
  if (auto *action = get("view.formattingMarks")) {
    const bool observed = m_session->formattingMarksKnown();
    const bool checked = observed && m_session->formattingMarksVisible();
    const bool enabled = m_session->formattingMarksAvailable();
    const auto value = observed ? (checked ? QStringLiteral("true")
                                           : QStringLiteral("false"))
                                : QString();
    if (action->stateObserved != observed || action->checked != checked ||
        action->enabled != enabled || action->value != value) {
      action->stateObserved = observed;
      action->checked = checked;
      action->enabled = enabled;
      action->value = value;
      emit action->stateChanged();
    }
  }
  if (auto *action = get("writer.spellOnline")) {
    const bool observed = m_session->spellcheckKnown();
    const bool checked = observed && m_session->spellcheckEnabled();
    const bool enabled = m_session->spellcheckAvailable();
    const auto value = observed ? (checked ? QStringLiteral("true")
                                           : QStringLiteral("false"))
                                : QString();
    if (action->stateObserved != observed || action->checked != checked ||
        action->enabled != enabled || action->value != value) {
      action->stateObserved = observed;
      action->checked = checked;
      action->enabled = enabled;
      action->value = value;
      emit action->stateChanged();
    }
  }
  if (auto *action = get("writer.onlineAutoFormat")) {
    const bool observed = m_session->onlineAutoFormatKnown();
    const bool checked = observed && m_session->onlineAutoFormatEnabled();
    const bool enabled = m_session->onlineAutoFormatAvailable();
    const auto value = observed ? (checked ? QStringLiteral("true")
                                           : QStringLiteral("false"))
                                : QString();
    if (action->stateObserved != observed || action->checked != checked ||
        action->enabled != enabled || action->value != value) {
      action->stateObserved = observed;
      action->checked = checked;
      action->enabled = enabled;
      action->value = value;
      emit action->stateChanged();
    }
  }
  if (auto *action = get("writer.formatPaintbrush")) {
    const bool observed = m_session->formatPaintbrushKnown();
    const bool checked = observed && m_session->formatPaintbrushActive();
    const bool enabled = m_session->formatPaintbrushAvailable();
    const auto value = observed ? (checked ? QStringLiteral("true")
                                           : QStringLiteral("false"))
                                : QString();
    if (action->stateObserved != observed || action->checked != checked ||
        action->enabled != enabled || action->value != value) {
      action->stateObserved = observed;
      action->checked = checked;
      action->enabled = enabled;
      action->value = value;
      emit action->stateChanged();
    }
  }
  for (const auto &id : {"writer.tableSelectCell", "writer.tableSelectRow",
                         "writer.tableSelectColumn", "writer.tableSelectTable"}) {
    if (auto *selection = get(id)) {
      const bool enabled = m_session->tableSelectionAvailable();
      if (selection->enabled != enabled) {
        selection->enabled = enabled; emit selection->stateChanged();
      }
    }
  }
  if (auto *action = get("writer.tableSplitCell")) {
    const bool enabled = action->stateObserved && action->value == "enabled" &&
        m_session->splitTableCellAvailable();
    if (action->enabled != enabled) {
      action->enabled = enabled;
      emit action->stateChanged();
    }
  }
  if (auto *action = get("writer.tableSplitTable")) {
    const bool enabled = action->stateObserved && action->value == "enabled" &&
        m_session->splitTableAvailable();
    if (action->enabled != enabled) {
      action->enabled = enabled;
      emit action->stateChanged();
    }
  }
  if (auto *action = get("writer.tableProperties")) {
    const bool enabled = m_session->tableBorderAvailable() ||
        m_session->tableCellBackgroundAvailable() ||
        m_session->tableCellVerticalAlignmentAvailable();
    if (action->enabled != enabled || action->stateObserved ||
        action->checked || !action->value.isEmpty()) {
      action->enabled = enabled;
      action->stateObserved = action->checked = false;
      action->value.clear();
      emit action->stateChanged();
    }
  }
  for (const auto &id : {"writer.tableCellVertTop",
                         "writer.tableCellVertCenter",
                         "writer.tableCellVertBottom"}) {
    if (auto *action = get(id)) {
      const bool enabled = m_session->tableCellVerticalAlignmentAvailable();
      if (action->enabled != enabled || action->stateObserved ||
          action->checked || !action->value.isEmpty()) {
        action->enabled = enabled;
        action->stateObserved = action->checked = false;
        action->value.clear();
        emit action->stateChanged();
      }
    }
  }
  if (auto *action = get("writer.tableDistributeRows")) {
    const bool enabled = m_session->tableDistributeRowsAvailable();
    if (action->enabled != enabled || action->stateObserved ||
        action->checked || !action->value.isEmpty()) {
      action->enabled = enabled;
      action->stateObserved = action->checked = false;
      action->value.clear();
      emit action->stateChanged();
    }
  }
  if (auto *action = get("writer.tableToText")) {
    const bool enabled = m_session->tableToTextAvailable();
    if (action->enabled != enabled || action->stateObserved ||
        action->checked || !action->value.isEmpty()) {
      action->enabled = enabled;
      action->stateObserved = action->checked = false;
      action->value.clear();
      emit action->stateChanged();
    }
  }
  if (auto *action = get("writer.textToTable")) {
    const bool enabled = m_session->textToTableAvailable();
    if (action->enabled != enabled || action->stateObserved ||
        action->checked || !action->value.isEmpty()) {
      action->enabled = enabled;
      action->stateObserved = action->checked = false;
      action->value.clear();
      emit action->stateChanged();
    }
  }
  for (const auto &entry : {
           std::pair<const char *, bool>{"writer.sortSelection",
                                         m_session->textSortAvailable()},
           std::pair<const char *, bool>{"writer.tableSort",
                                         m_session->tableSortAvailable()}}) {
    if (auto *action = get(QString::fromLatin1(entry.first))) {
      if (action->enabled != entry.second || action->stateObserved ||
          action->checked || !action->value.isEmpty()) {
        action->enabled = entry.second;
        action->stateObserved = action->checked = false;
        action->value.clear();
        emit action->stateChanged();
      }
    }
  }
  if (auto *action = get("writer.wordCount")) {
    const bool enabled = m_session->wordCountAvailable();
    if (action->enabled != enabled || action->stateObserved ||
        action->checked || !action->value.isEmpty()) {
      action->enabled = enabled;
      action->stateObserved = action->checked = false;
      action->value.clear();
      emit action->stateChanged();
    }
  }
  if (auto *action = get("writer.spellingGrammar")) {
    const bool enabled = m_session->spellingDialogAvailable();
    if (action->enabled != enabled || action->stateObserved ||
        action->checked || !action->value.isEmpty()) {
      action->enabled = enabled;
      action->stateObserved = action->checked = false;
      action->value.clear();
      emit action->stateChanged();
    }
  }
  if (auto *action = get("writer.thesaurus")) {
    const bool enabled = m_session->thesaurusAvailable();
    if (action->enabled != enabled || action->stateObserved ||
        action->checked || !action->value.isEmpty()) {
      action->enabled = enabled;
      action->stateObserved = action->checked = false;
      action->value.clear();
      emit action->stateChanged();
    }
  }
  if (auto *action = get("file.documentProperties")) {
    const bool enabled = m_session->documentPropertiesAvailable();
    if (action->enabled != enabled || action->stateObserved ||
        action->checked || !action->value.isEmpty()) {
      action->enabled = enabled;
      action->stateObserved = action->checked = false;
      action->value.clear();
      emit action->stateChanged();
    }
  }
  if (auto *action = get("writer.paragraphDialog")) {
    const bool enabled = m_session->paragraphIndentsAvailable();
    if (action->enabled != enabled || action->stateObserved ||
        action->checked || !action->value.isEmpty()) {
      action->enabled = enabled;
      action->stateObserved = action->checked = false;
      action->value.clear();
      emit action->stateChanged();
    }
  }
  if (auto *action = get("writer.pageColumns")) {
    const bool enabled = m_session->pageColumnsAvailable();
    if (action->enabled != enabled || action->stateObserved ||
        action->checked || !action->value.isEmpty()) {
      action->enabled = enabled;
      action->stateObserved = action->checked = false;
      action->value.clear();
      emit action->stateChanged();
    }
  }
  if (auto *action = get("writer.characterDialog")) {
    const bool enabled = m_session->characterFormatAvailable();
    if (action->enabled != enabled || action->stateObserved ||
        action->checked || !action->value.isEmpty()) {
      action->enabled = enabled;
      action->stateObserved = action->checked = false;
      action->value.clear();
      emit action->stateChanged();
    }
  }
  for (const auto &id : {"writer.changeCaseUpper", "writer.changeCaseLower",
                          "writer.changeCaseCycle", "writer.changeCaseSentence",
                          "writer.changeCaseTitle", "writer.changeCaseToggle"}) {
    if (auto *action = get(id)) {
      const bool enabled = m_session->textCaseAvailable();
      if (action->enabled != enabled || action->stateObserved ||
          action->checked || !action->value.isEmpty()) {
        action->enabled = enabled;
        action->stateObserved = action->checked = false;
        action->value.clear();
        emit action->stateChanged();
      }
    }
  }
  if (auto *action = get("writer.insertSpecialCharacter")) {
    const bool enabled = m_session->specialCharacterAvailable();
    if (action->enabled != enabled || action->stateObserved ||
        action->checked || !action->value.isEmpty()) {
      action->enabled = enabled;
      action->stateObserved = action->checked = false;
      action->value.clear();
      emit action->stateChanged();
    }
  }
  if (auto *action = get("writer.insertTableOfContents")) {
    const bool enabled = m_session->tableOfContentsAvailable();
    if (action->enabled != enabled || action->stateObserved ||
        action->checked || !action->value.isEmpty()) {
      action->enabled = enabled;
      action->stateObserved = action->checked = false;
      action->value.clear();
      emit action->stateChanged();
    }
  }
  if (auto *action = get("writer.insertIndexEntry")) {
    const bool enabled = m_session->indexEntryAvailable();
    if (action->enabled != enabled || action->stateObserved ||
        action->checked || !action->value.isEmpty()) {
      action->enabled = enabled;
      action->stateObserved = action->checked = false;
      action->value.clear();
      emit action->stateChanged();
    }
  }
  if (auto *action = get("writer.insertTableCaption")) {
    const bool enabled = m_session->tableCaptionAvailable() ||
        m_session->imageCaptionAvailable();
    if (action->enabled != enabled || action->stateObserved ||
        action->checked || !action->value.isEmpty()) {
      action->enabled = enabled;
      action->stateObserved = action->checked = false;
      action->value.clear();
      emit action->stateChanged();
    }
  }
  if (auto *action = get("writer.updateTableOfContents")) {
    const bool enabled = m_session->tableOfContentsUpdateAvailable();
    if (action->enabled != enabled || action->stateObserved ||
        action->checked || !action->value.isEmpty()) {
      action->enabled = enabled;
      action->stateObserved = action->checked = false;
      action->value.clear();
      emit action->stateChanged();
    }
  }
  if (auto *action = get("writer.updateFields")) {
    const bool enabled = m_session->fieldsUpdateAvailable();
    if (action->enabled != enabled || action->stateObserved ||
        action->checked || !action->value.isEmpty()) {
      action->enabled = enabled;
      action->stateObserved = action->checked = false;
      action->value.clear();
      emit action->stateChanged();
    }
  }
  if (auto *action = get("writer.updateSelectedField")) {
    const bool enabled = m_session->currentFieldUpdateAvailable();
    if (action->enabled != enabled || action->stateObserved ||
        action->checked || !action->value.isEmpty()) {
      action->enabled = enabled;
      action->stateObserved = action->checked = false;
      action->value.clear();
      emit action->stateChanged();
    }
  }
  if (auto *action = get("writer.editTableOfContents")) {
    const bool enabled = m_session->tableOfContentsEditAvailable();
    if (action->enabled != enabled || action->stateObserved ||
        action->checked || !action->value.isEmpty()) {
      action->enabled = enabled;
      action->stateObserved = action->checked = false;
      action->value.clear();
      emit action->stateChanged();
    }
  }
  if (auto *action = get("writer.editSections")) {
    const bool enabled = m_session->sectionRenameAvailable();
    if (action->enabled != enabled || action->stateObserved ||
        action->checked || !action->value.isEmpty()) {
      action->enabled = enabled;
      action->stateObserved = action->checked = false;
      action->value.clear();
      emit action->stateChanged();
    }
  }
  if (auto *action = get("writer.removeTableOfContents")) {
    const bool enabled = m_session->tableOfContentsRemovalAvailable();
    if (action->enabled != enabled || action->stateObserved ||
        action->checked || !action->value.isEmpty()) {
      action->enabled = enabled;
      action->stateObserved = action->checked = false;
      action->value.clear();
      emit action->stateChanged();
    }
  }
  if (auto *action = get("writer.insertFormulaObject")) {
    const bool enabled = m_session->formulaObjectAvailable();
    if (action->enabled != enabled || action->stateObserved ||
        action->checked || !action->value.isEmpty()) {
      action->enabled = enabled;
      action->stateObserved = action->checked = false;
      action->value.clear();
      emit action->stateChanged();
    }
  }
  // These local APIs are independent of Core's native dialog commands.
  const bool ioAvailable = m_session->ready() &&
                           !m_session->exclusiveDocumentOperationPending() &&
                           !m_session->savePending() &&
                           !m_session->exportPending() && !m_session->recoveryRequired();
  if (auto *page=get("edit.gotoPage")) {
    const bool enabled=m_session->pageNavigationAvailable();
    if (page->enabled != enabled) { page->enabled=enabled; emit page->stateChanged(); }
  }
  if (auto *find=get("edit.find")) {
    const bool enabled=ioAvailable && m_session->documentSearchContextAvailable();
    if (find->enabled != enabled) { find->enabled=enabled; emit find->stateChanged(); }
  }
  if (auto *replace=get("edit.findReplace")) {
    const bool enabled=ioAvailable && m_session->documentSearchContextAvailable();
    if (replace->enabled != enabled) { replace->enabled=enabled; emit replace->stateChanged(); }
  }
  for (const auto &id : {"file.saveAs", "file.saveCopy", "file.exportPdf",
                         "file.exportPdfOptions", "file.exportEpub", "file.exportGeneric"}) {
    auto *action=get(id);
    if (action->enabled != ioAvailable) { action->enabled=ioAvailable; emit action->stateChanged(); }
  }
  if (auto *save=get("file.save")) {
    if (!m_session->ready()) save->value.clear();
    const bool enabled=ioAvailable && !m_session->readOnly() && save->value != "disabled";
    if (save->enabled != enabled) { save->enabled=enabled; emit save->stateChanged(); }
  }
  if (!m_session->ready()) m_nativeParagraphNames.clear();
  if (auto *characterStyle = get("writer.characterStyle")) {
    const bool enabled = m_session->characterStyleApplicationAvailable();
    if (characterStyle->enabled != enabled ||
        characterStyle->stateObserved || characterStyle->checked ||
        characterStyle->indeterminate || !characterStyle->value.isEmpty()) {
      characterStyle->enabled = enabled;
      // Public StyleApply state is the representative paragraph style. The
      // native catalogue makes CharacterStyles selectable but does not expose
      // a reliable current/mixed character-style identity.
      characterStyle->stateObserved = characterStyle->checked =
          characterStyle->indeterminate = false;
      characterStyle->value.clear();
      emit characterStyle->stateChanged();
    }
  }
  if (auto *increase = get("writer.increaseFontSize")) {
    const bool enabled = m_session->increaseFontSizeAvailable();
    if (increase->enabled != enabled || increase->stateObserved ||
        increase->checked || !increase->value.isEmpty()) {
      increase->enabled = enabled;
      increase->stateObserved = increase->checked = false;
      increase->value.clear();
      emit increase->stateChanged();
    }
  }
  if (auto *decrease = get("writer.decreaseFontSize")) {
    const bool enabled = m_session->decreaseFontSizeAvailable();
    if (decrease->enabled != enabled || decrease->stateObserved ||
        decrease->checked || !decrease->value.isEmpty()) {
      decrease->enabled = enabled;
      decrease->stateObserved = decrease->checked = false;
      decrease->value.clear();
      emit decrease->stateChanged();
    }
  }
  if (auto *updateStyle = get("writer.updateParagraphStyle")) {
    auto *paragraphStyle = get("writer.paragraphStyle");
    const bool observed = m_session->ready() &&
        m_session->textContextValid() && paragraphStyle &&
        paragraphStyle->stateObserved &&
        !paragraphStyle->indeterminate && !paragraphStyle->value.isEmpty();
    const bool enabled = observed &&
        m_session->paragraphStyleUpdateAvailable();
    const QString value = observed ? paragraphStyle->value : QString();
    if (updateStyle->enabled != enabled ||
        updateStyle->stateObserved != observed ||
        updateStyle->checked || updateStyle->value != value) {
      updateStyle->enabled = enabled;
      updateStyle->stateObserved = observed;
      updateStyle->checked = false;
      updateStyle->value = value;
      emit updateStyle->stateChanged();
    }
  }
  if (auto *createStyle = get("writer.createParagraphStyle")) {
    const bool enabled = m_session->paragraphStyleCreationAvailable();
    if (createStyle->enabled != enabled || createStyle->stateObserved ||
        createStyle->checked || !createStyle->value.isEmpty()) {
      createStyle->enabled = enabled;
      createStyle->stateObserved = createStyle->checked = false;
      createStyle->value.clear();
      emit createStyle->stateChanged();
    }
  }
  // Plain-paragraph width availability is inconsistent in the pinned Core.
  // Keep that path disabled; these identities are verified only for list levels.
  const bool listContext = (get("writer.bullets")->stateObserved && get("writer.bullets")->checked) ||
                           (get("writer.numbering")->stateObserved && get("writer.numbering")->checked);
  const bool listStateObserved = get("writer.bullets")->stateObserved &&
                                 get("writer.numbering")->stateObserved;
  for (const auto &id : {"writer.removeList", "writer.restartNumbering",
                         "writer.continueNumbering"}) {
    auto *action = get(id);
    const auto commandId = QString::fromLatin1(id);
    const bool enabled = m_session->listActionAvailable() &&
        (commandId == QStringLiteral("writer.restartNumbering")
             ? get("writer.numbering")->checked : listContext);
    const bool checked = commandId == QStringLiteral("writer.removeList") &&
                         listStateObserved && !listContext;
    if (action->enabled != enabled ||
        action->stateObserved != listStateObserved ||
        action->checked != checked || !action->value.isEmpty()) {
      action->enabled = enabled;
      action->stateObserved = listStateObserved;
      action->checked = checked;
      action->value.clear();
      emit action->stateChanged();
    }
  }
  for (const auto &id : {"writer.listPromote", "writer.listDemote",
                         "writer.listPromoteSubLevels",
                         "writer.listDemoteSubLevels",
                         "writer.listInsertUnnumbered"}) {
    if (auto *action = get(id)) {
      const bool enabled = m_session->listStructureAvailable(action->uno);
      if (action->enabled != enabled || action->stateObserved ||
          action->checked || !action->value.isEmpty()) {
        action->enabled = enabled;
        action->stateObserved = action->checked = false;
        action->value.clear();
        emit action->stateChanged();
      }
    }
  }
  for (auto *c : m_commands) {
    // CharacterStyles intentionally has no current-value observation: the
    // public StyleApply callback is the representative ParagraphStyles value.
    // Its dedicated catalogue/context branch above owns availability.
    if (c->id == "writer.characterStyle")
      continue;
    if (c->id.startsWith("writer.tableSelect") ||
        c->id == "writer.tableSplitCell" ||
        c->id == "writer.tableSplitTable" ||
        c->id == "writer.tableProperties" ||
        c->id.startsWith("writer.tableCellVert") ||
        c->id == "writer.tableDistributeRows" ||
        c->id == "writer.textToTable" ||
        c->id == "writer.tableToText" ||
        c->id == "writer.tableSort" ||
        c->id == "writer.sortSelection" ||
        c->id == "writer.wordCount" ||
        c->id == "writer.spellingGrammar" ||
        c->id == "writer.thesaurus" ||
        c->id == "file.documentProperties" ||
        c->id == "writer.paragraphDialog" ||
        c->id == "writer.pageColumns" ||
        c->id == "writer.characterDialog") continue;
    if (c->id.startsWith("writer.imageWrap")) {
      const bool enabled = c->stateObserved && c->value == "enabled" && m_session->imageWrapAvailable(c->uno);
      if (!m_session->ready()) { c->stateObserved = false; c->value.clear(); }
      if (enabled != c->enabled) { c->enabled = enabled; emit c->stateChanged(); }
      continue;
    }
    if (c->id.startsWith("writer.imageAnchor")) {
      const bool enabled = m_session->imageAnchorAvailable(c->uno);
      if (c->enabled != enabled || c->stateObserved || c->checked ||
          !c->value.isEmpty()) {
        c->enabled = enabled;
        c->stateObserved = c->checked = false;
        c->value.clear();
        emit c->stateChanged();
      }
      continue;
    }
    if (c->id.startsWith("writer.imageArrange")) {
      const bool enabled = m_session->imageArrangeAvailable(c->uno);
      if (!m_session->ready()) {
        c->stateObserved = false;
        c->value.clear();
      }
      if (c->enabled != enabled || c->checked) {
        c->enabled = enabled;
        c->checked = false;
        emit c->stateChanged();
      }
      continue;
    }
    if (c->id.startsWith("writer.imageAlign")) {
      const bool reset = !m_session->ready() &&
          (c->stateObserved || c->enabled || c->checked ||
           !c->value.isEmpty());
      if (reset) {
        c->stateObserved = c->enabled = c->checked = false;
        c->value.clear();
        emit c->stateChanged();
        continue;
      }
      const bool enabled = m_session->imageAlignAvailable(c->uno);
      const bool checked =
          c->checkable && m_session->imageAlignChecked(c->uno);
      if (c->enabled != enabled || c->checked != checked) {
        c->enabled = enabled;
        c->checked = checked;
        emit c->stateChanged();
      }
      continue;
    }
    if (c->id.startsWith("writer.direction")) {
      const bool reset = !m_session->ready() &&
          (c->stateObserved || c->enabled || c->checked ||
           c->indeterminate || !c->value.isEmpty());
      if (reset) {
        c->stateObserved = c->enabled = c->checked = c->indeterminate = false;
        c->value.clear();
        emit c->stateChanged();
        continue;
      }
      const bool selected = m_session->textSelectionValid();
      const bool activeState = c->stateObserved &&
          (c->value == "true" || c->value == "false");
      const bool enabled = m_session->ready() && !m_session->readOnly() &&
          m_session->textContextValid() && activeState && !selected;
      const bool checked = activeState && !selected && c->value == "true";
      const bool indeterminate = activeState && selected;
      if (c->enabled != enabled || c->checked != checked ||
          c->indeterminate != indeterminate) {
        c->enabled = enabled;
        c->checked = checked;
        c->indeterminate = indeterminate;
        emit c->stateChanged();
      }
      continue;
    }
    const bool nativeToggle = c->id == "writer.strikeout" || c->id == "writer.superscript" || c->id == "writer.subscript" || c->id == "writer.shadow" || c->id == "writer.outlineFont" || c->id == "writer.bullets" || c->id == "writer.numbering" ||
                              c->id.startsWith("writer.lineSpacing") || c->id.startsWith("writer.align");
    const bool nativeAvailability = c->id.startsWith("writer.paragraphSpacing") ||
                                    c->id.startsWith("writer.indent") || c->id == "writer.clearDirectFormatting" || c->id.startsWith("writer.table") || c->id == "writer.pageBreak" || c->id == "writer.lineBreak" || c->id == "writer.columnBreak" || c->id == "writer.nonBreakingSpace" || c->id == "writer.nonBreakingHyphen" || c->id == "writer.softHyphen" || c->id == "writer.insertPageNumberField" || c->id == "writer.insertPageCountField" || c->id == "writer.insertFixedDateField" || c->id == "writer.insertTitleField" || c->id == "writer.insertFootnote" || c->id == "writer.insertEndnote" || c->id == "writer.insertPlainTextContentControl";
    if (!c->requiresValue && !nativeToggle && !nativeAvailability) continue;
    const bool reset = !m_session->ready() && c->stateObserved;
    if (reset) {
      c->stateObserved = c->indeterminate = false;
      c->value.clear();
      c->checked = false;
    }
    const bool stateKnown = c->id == "writer.lineBreak" ||
                            c->id == "writer.nonBreakingSpace" ||
                            c->id == "writer.nonBreakingHyphen" ||
                            c->id == "writer.softHyphen" ||
                            c->stateObserved;
    const bool enabled = m_session->ready() && !m_session->readOnly() &&
                         m_session->textContextValid() && stateKnown &&
                         (c->id == "writer.lineBreak" ||
                          c->id == "writer.nonBreakingSpace" ||
                          c->id == "writer.nonBreakingHyphen" ||
                          c->id == "writer.softHyphen" || !nativeAvailability ||
                          c->value == "enabled") &&
                         (!c->id.startsWith("writer.table") || m_session->tableStructureAvailable(c->uno)) &&
                         (c->id != "writer.pageBreak" || m_session->pageBreakAvailable()) &&
                         (c->id != "writer.lineBreak" || m_session->lineBreakAvailable()) &&
                         (c->id != "writer.columnBreak" || m_session->columnBreakAvailable()) &&
                         (c->id != "writer.nonBreakingSpace" || m_session->nonBreakingSpaceAvailable()) &&
                         (c->id != "writer.nonBreakingHyphen" || m_session->nonBreakingHyphenAvailable()) &&
                         (c->id != "writer.softHyphen" || m_session->softHyphenAvailable()) &&
                         (c->id != "writer.insertPageNumberField" || m_session->pageNumberFieldAvailable()) &&
                         (c->id != "writer.insertPageCountField" || m_session->pageCountFieldAvailable()) &&
                         (c->id != "writer.insertFixedDateField" || m_session->fixedDateFieldAvailable()) &&
                         (c->id != "writer.insertTitleField" || m_session->titleFieldAvailable()) &&
                         (c->id != "writer.insertFootnote" || m_session->footnoteAvailable()) &&
                         (c->id != "writer.insertEndnote" || m_session->endnoteAvailable()) &&
                         (c->id != "writer.insertPlainTextContentControl" || m_session->plainTextContentControlAvailable()) &&
                         (!c->id.startsWith("writer.indent") || listContext) &&
                         (c->id != "writer.paragraphStyle" || !m_session->paragraphStyles().isEmpty());
    if (reset || enabled != c->enabled) {
      c->enabled = enabled;
      emit c->stateChanged();
    }
  }
}
void CommandRegistry::execute(Command *c) {
  const auto &id = c->id;
  if (id == "file.save")
    m_session->save();
  else if (id == "file.saveAs")
    emit saveAsRequested();
  else if (id == "file.saveCopy")
    emit saveCopyRequested();
  else if (id == "edit.gotoPage")
    emit goToPageRequested();
  else if (id == "edit.find")
    emit findRequested();
  else if (id == "edit.findReplace")
    emit findReplaceRequested();
  else if (id == "writer.pageBreak")
    m_session->insertPageBreak(m_session->documentEpoch());
  else if (id == "writer.lineBreak")
    m_session->insertLineBreak(m_session->documentEpoch());
  else if (id == "writer.columnBreak")
    m_session->insertColumnBreak(m_session->documentEpoch());
  else if (id == "writer.nonBreakingSpace")
    m_session->insertNonBreakingSpace(m_session->documentEpoch());
  else if (id == "writer.nonBreakingHyphen")
    m_session->insertNonBreakingHyphen(m_session->documentEpoch());
  else if (id == "writer.softHyphen")
    m_session->insertSoftHyphen(m_session->documentEpoch());
  else if (id == "writer.increaseFontSize")
    m_session->increaseFontSize(m_session->documentEpoch(),
                                m_session->textContextGeneration());
  else if (id == "writer.decreaseFontSize")
    m_session->decreaseFontSize(m_session->documentEpoch(),
                                m_session->textContextGeneration());
  else if (id == "writer.insertPageNumberField")
    m_session->insertPageNumberField(m_session->documentEpoch());
  else if (id == "writer.insertPageCountField")
    m_session->insertPageCountField(m_session->documentEpoch());
  else if (id == "writer.insertFixedDateField")
    m_session->insertFixedDateField(m_session->documentEpoch());
  else if (id == "writer.insertTitleField")
    m_session->insertTitleField(m_session->documentEpoch());
  else if (id == "writer.insertFootnote")
    m_session->insertFootnote(m_session->documentEpoch());
  else if (id == "writer.insertEndnote")
    m_session->insertEndnote(m_session->documentEpoch());
  else if (id == "writer.insertPlainTextContentControl")
    m_session->insertPlainTextContentControl(
        m_session->documentEpoch(), m_session->textContextGeneration());
  else if (id == "writer.insertBookmark")
    emit insertBookmarkRequested();
  else if (id == "writer.insertSection")
    emit insertSectionRequested();
  else if (id == "writer.insertHyperlink")
    emit insertHyperlinkRequested();
  else if (id.startsWith("writer.changeCase"))
    m_session->changeTextCase(c->uno, m_session->documentEpoch(),
                              m_session->textContextGeneration());
  else if (id == "writer.removeList" || id == "writer.restartNumbering" ||
           id == "writer.continueNumbering")
    m_session->applyListAction(c->uno, m_session->documentEpoch(),
                               m_session->textContextGeneration());
  else if (id.startsWith("writer.list"))
    m_session->applyListStructure(c->uno, m_session->documentEpoch(),
                                  m_session->textContextGeneration());
  else if (id == "writer.updateParagraphStyle") {
    auto *paragraphStyle = get("writer.paragraphStyle");
    if (paragraphStyle && paragraphStyle->stateObserved &&
        !paragraphStyle->indeterminate && !paragraphStyle->value.isEmpty())
      m_session->updateParagraphStyle(
          paragraphStyle->value, m_session->documentEpoch(),
          m_session->textContextGeneration());
  }
  else if (id == "writer.createParagraphStyle")
    emit createParagraphStyleRequested();
  else if (id == "writer.insertReference")
    emit insertReferenceRequested();
  else if (id == "writer.insertSpecialCharacter")
    emit insertSpecialCharacterRequested();
  else if (id == "writer.insertTableOfContents")
    emit insertTableOfContentsRequested();
  else if (id == "writer.insertIndexEntry")
    emit insertIndexEntryRequested();
  else if (id == "writer.insertTableCaption")
    emit insertTableCaptionRequested();
  else if (id == "writer.updateTableOfContents")
    m_session->updateTableOfContents(m_session->documentEpoch(),
                                     m_session->textContextGeneration());
  else if (id == "writer.updateFields")
    m_session->updateFields(m_session->documentEpoch());
  else if (id == "writer.updateSelectedField")
    m_session->updateCurrentField(m_session->documentEpoch(),
                                  m_session->textContextGeneration());
  else if (id == "writer.editTableOfContents")
    emit editTableOfContentsRequested();
  else if (id == "writer.editSections")
    emit editSectionsRequested();
  else if (id == "writer.removeTableOfContents")
    m_session->removeTableOfContents(m_session->documentEpoch(),
                                     m_session->textContextGeneration());
  else if (id == "writer.insertFormulaObject")
    m_session->insertFormulaObject(m_session->documentEpoch(),
                                   m_session->textContextGeneration());
  else if (id == "writer.insertComment")
    emit insertCommentRequested();
  else if (id == "writer.deleteComment")
    m_session->deleteComment(m_session->selectedCommentId(),
                             m_session->commentCatalogueGeneration(),
                             m_session->documentEpoch());
  else if (id == "writer.showTrackedChanges")
    m_session->setTrackedChangesVisible(
        !m_session->trackedChangesVisible(), m_session->documentEpoch());
  else if (id == "view.formattingMarks")
    m_session->setFormattingMarksVisible(
        !m_session->formattingMarksVisible(), m_session->documentEpoch());
  else if (id == "writer.spellOnline")
    m_session->setSpellcheckEnabled(
        !m_session->spellcheckEnabled(), m_session->documentEpoch());
  else if (id == "writer.onlineAutoFormat")
    m_session->setOnlineAutoFormatEnabled(
        !m_session->onlineAutoFormatEnabled(), m_session->documentEpoch());
  else if (id == "writer.formatPaintbrush")
    m_session->setFormatPaintbrushActive(
        !m_session->formatPaintbrushActive(), false,
        m_session->documentEpoch());
  else if (id == "writer.previousTrackedChange" ||
           id == "writer.nextTrackedChange" ||
           id == "writer.acceptTrackedChange" ||
           id == "writer.rejectTrackedChange" ||
           id == "writer.acceptTrackedChangeToNext" ||
           id == "writer.rejectTrackedChangeToNext" ||
           id == "writer.acceptAllTrackedChanges" ||
           id == "writer.rejectAllTrackedChanges" ||
           id == "writer.reinstateTrackedChange")
    m_session->command(c->uno);
  else if (id == "writer.insertTable")
    emit insertTableRequested();
  else if (id == "writer.tableSplitCell")
    emit splitTableCellRequested();
  else if (id == "writer.tableSplitTable")
    emit splitTableRequested();
  else if (id == "writer.tableProperties")
    emit tablePropertiesRequested();
  else if (id == "writer.tableCellVertTop")
    m_session->setTableCellVerticalAlignment(
        QStringLiteral("top"), m_session->documentEpoch(),
        m_session->tableContextGeneration());
  else if (id == "writer.tableCellVertCenter")
    m_session->setTableCellVerticalAlignment(
        QStringLiteral("center"), m_session->documentEpoch(),
        m_session->tableContextGeneration());
  else if (id == "writer.tableCellVertBottom")
    m_session->setTableCellVerticalAlignment(
        QStringLiteral("bottom"), m_session->documentEpoch(),
        m_session->tableContextGeneration());
  else if (id == "writer.tableDistributeRows")
    m_session->distributeTableRows(m_session->documentEpoch(),
                                   m_session->tableContextGeneration());
  else if (id == "writer.textToTable")
    emit convertTextToTableRequested();
  else if (id == "writer.tableToText")
    emit convertTableToTextRequested();
  else if (id == "writer.tableSort")
    emit sortRequested(QStringLiteral("table"));
  else if (id == "writer.sortSelection")
    emit sortRequested(QStringLiteral("text"));
  else if (id == "writer.wordCount")
    emit wordCountRequested();
  else if (id == "writer.spellingGrammar")
    emit spellingRequested();
  else if (id == "writer.thesaurus")
    emit thesaurusRequested();
  else if (id == "file.documentProperties")
    emit documentPropertiesRequested();
  else if (id == "writer.paragraphDialog")
    emit paragraphDialogRequested();
  else if (id == "writer.pageColumns")
    emit pageColumnsDialogRequested();
  else if (id == "writer.characterDialog")
    emit characterDialogRequested();
  else if (id.startsWith("writer.imageWrap"))
    m_session->imageWrap(c->uno, m_session->documentEpoch());
  else if (id.startsWith("writer.imageAnchor"))
    m_session->imageAnchor(c->uno, m_session->documentEpoch(),
                           m_session->graphicSelectionGeneration());
  else if (id.startsWith("writer.imageArrange"))
    m_session->imageArrange(c->uno, m_session->documentEpoch(),
                            m_session->graphicSelectionGeneration());
  else if (id.startsWith("writer.imageAlign"))
    m_session->imageAlign(c->uno, m_session->documentEpoch(),
                          m_session->graphicSelectionGeneration());
  else if (id.startsWith("writer.tableSelect"))
    m_session->selectTableSelection(c->uno, m_session->documentEpoch());
  else if (id.startsWith("writer.table"))
    m_session->tableStructure(c->uno, m_session->documentEpoch());
  else if (id == "writer.insertImage")
    emit insertImageRequested();
  else if (id == "writer.replaceImage")
    emit replaceImageRequested();
  else if (id == "writer.insertDocument")
    emit insertDocumentRequested();
  else if (id == "file.exportPdf")
    emit exportPdfRequested();
  else if (id == "file.exportPdfOptions")
    emit exportPdfOptionsRequested();
  else if (id == "file.exportEpub")
    emit exportEpubRequested();
  else if (id == "file.exportGeneric")
    emit exportRequested();
  else if (id == "edit.copy" || id == "edit.cut")
    m_session->copy(id == "edit.cut");
  else if (id == "edit.paste")
    m_session->pasteClipboard();
  else if (id == "edit.pasteUnformatted")
    m_session->pastePlainClipboard(m_session->documentEpoch());
  else if (id == "edit.pasteSpecial")
    emit pasteSpecialRequested();
  else if (!c->uno.isEmpty())
    m_session->command(c->uno, c->arguments);
  emit triggered(id);
}
void CommandRegistry::state(const QString &uno, const QString &value) {
  // Display names are authoritative observations, not guessed translations.
  // Keep a bounded, document-lifetime set so a known alias remains applicable
  // after selecting several paragraphs changes the reported representative.
  if (uno == ".uno:StyleApply" && m_session->ready() && m_session->textContextValid() &&
      !value.isEmpty() && value != "disabled" && value != "enabled" &&
      value.size() <= 256 && m_nativeParagraphNames.size() < 8192)
    m_nativeParagraphNames.insert(value);
  for (auto *c : m_commands)
    if (c->uno == uno) {
      if (c->id == "edit.gotoPage" || c->id == "edit.pasteUnformatted" || c->id == "edit.pasteSpecial" || c->id == "writer.insertTable" || c->id == "writer.insertImage" || c->id == "writer.replaceImage" || c->id == "writer.insertDocument" || c->id == "writer.insertBookmark" || c->id == "writer.insertSection" || c->id == "writer.editSections" || c->id == "writer.insertHyperlink" || c->id == "writer.insertReference" || c->id == "writer.insertSpecialCharacter" || c->id == "writer.insertTableOfContents" || c->id == "writer.insertIndexEntry" || c->id == "writer.insertTableCaption" || c->id == "writer.updateTableOfContents" || c->id == "writer.updateFields" || c->id == "writer.updateSelectedField" || c->id == "writer.editTableOfContents" || c->id == "writer.removeTableOfContents" || c->id == "writer.insertFormulaObject" || c->id == "writer.insertComment" || c->id == "writer.deleteComment" || c->id.startsWith("writer.tableCellVert") || c->id == "writer.tableDistributeRows" || c->id == "writer.textToTable" || c->id == "writer.tableToText" || c->id == "writer.sortSelection" || c->id == "writer.tableSort" || c->id == "writer.wordCount" || c->id == "writer.spellingGrammar" || c->id == "writer.thesaurus" || c->id == "file.documentProperties" || c->id.contains("TrackedChange") || c->id == "writer.showTrackedChanges" || c->id == "view.formattingMarks" || c->id == "writer.spellOnline" || c->id == "writer.onlineAutoFormat" || c->id == "writer.formatPaintbrush" || c->id.startsWith("writer.changeCase") || c->id == "file.saveAs" || c->id == "file.saveCopy" || c->id.startsWith("file.exportPdf") || c->id == "file.exportEpub" || c->id == "file.exportGeneric") { refreshValueAvailability(); continue; }
      if (c->id == "file.save") { c->value=value; refreshValueAvailability(); continue; }
      if (c->id == "edit.undo" || c->id == "edit.redo") {
        c->stateObserved = value == "enabled" || value == "disabled";
        c->value = c->stateObserved ? value : QString();
        c->enabled = m_session->ready() && !m_session->readOnly() &&
                     c->stateObserved && value == "enabled";
        emit c->stateChanged();
        continue;
      }
      if (c->id.startsWith("writer.imageAlign")) {
        c->stateObserved = value == "true" || value == "false" ||
            value == "disabled";
        c->value = c->stateObserved ? value : QString();
        c->checked = c->checkable && m_session->imageAlignChecked(c->uno);
        refreshValueAvailability();
        emit c->stateChanged();
        continue;
      }
      if (c->id.startsWith("writer.paragraphSpacing") || c->id.startsWith("writer.indent") ||
          c->id == "writer.clearDirectFormatting" || c->id.startsWith("writer.table") || c->id.startsWith("writer.imageWrap") || c->id.startsWith("writer.imageArrange") || c->id == "writer.pageBreak" || c->id == "writer.columnBreak" || c->id == "writer.insertPageNumberField" || c->id == "writer.insertPageCountField" || c->id == "writer.insertFixedDateField" || c->id == "writer.insertTitleField" || c->id == "writer.insertFootnote" || c->id == "writer.insertEndnote" || c->id == "writer.insertPlainTextContentControl") {
        // Core's EnabledPayload owns native availability, including paragraph
        // width and list levels; do not derive it from local margin values.
        // A dispatch result can report false even after changing the document;
        // modified state and undo/save evidence remain authoritative.
        c->stateObserved = value == "enabled" || value == "disabled";
        c->value = c->stateObserved ? value : QString();
        c->checked = false;
        refreshValueAvailability();
        emit c->stateChanged();
        continue;
      }
      if (c->id.startsWith("writer.direction")) {
        // Writer 25.8 serializes these two SfxBoolItem states as a JSON
        // ParaDirectionPayload. DocumentSession normalizes that public
        // payload, including disabled. Core does not publish a mixed-range
        // transition, so selected text is deliberately indeterminate and
        // unavailable instead of retaining a misleading endpoint state.
        c->stateObserved = value == "true" || value == "false" ||
                           value == "disabled";
        c->value = c->stateObserved ? value : QString();
        const bool selected = m_session->textSelectionValid();
        const bool activeState = value == "true" || value == "false";
        c->indeterminate = activeState && selected;
        c->checked = activeState && !selected && value == "true";
        c->enabled = m_session->ready() && !m_session->readOnly() &&
                     m_session->textContextValid() && activeState && !selected;
        emit c->stateChanged();
        continue;
      }
      if (c->id == "writer.characterStyle") {
        const bool enabled =
            m_session->characterStyleApplicationAvailable();
        if (c->enabled != enabled || c->stateObserved || c->checked ||
            c->indeterminate || !c->value.isEmpty()) {
          c->enabled = enabled;
          c->stateObserved = c->checked = c->indeterminate = false;
          c->value.clear();
          emit c->stateChanged();
        }
        continue;
      }
      if (c->id == "writer.bold" || c->id == "writer.italic" || c->id == "writer.strikeout" || c->id == "writer.superscript" || c->id == "writer.subscript" || c->id == "writer.shadow" || c->id == "writer.outlineFont" || c->id == "writer.bullets" || c->id == "writer.numbering" ||
          c->id.startsWith("writer.lineSpacing") || c->id.startsWith("writer.align")) {
        // Official IsActivePayload is a native boolean; do not infer state
        // from a fixture or optimistically invert it after dispatch.
        c->stateObserved = value == "true" || value == "false" ||
                           value == "mixed";
        c->indeterminate = value == "mixed";
        c->value = c->stateObserved && !c->indeterminate ? value : QString();
        c->checked = c->stateObserved && !c->indeterminate && value == "true";
        c->enabled = m_session->ready() && !m_session->readOnly() &&
                     m_session->textContextValid() && c->stateObserved;
        emit c->stateChanged();
        continue;
      }
      if (c->requiresValue) {
        if (c->id == "writer.fontColor") {
          bool ok = false;
          const qlonglong color = value.toLongLong(&ok);
          // Core uses -1 both for mixed/indeterminate selections and its
          // automatic color sentinel. Do not invent a distinction the native
          // state callback does not expose.
          c->stateObserved = ok && color >= -1 && color <= 0xffffff;
          c->indeterminate = c->stateObserved && color == -1;
          c->value = c->stateObserved && !c->indeterminate
              ? QString("#%1").arg(color, 6, 16, QChar('0')) : QString();
          c->enabled = m_session->ready() && !m_session->readOnly() &&
                       m_session->textContextValid() && c->stateObserved;
          emit c->stateChanged();
          continue;
        }
        bool ok = false;
        const double points = value.toDouble(&ok);
        c->stateObserved = c->id == "writer.fontSize"
            ? ok && std::isfinite(points) && points >= 0 && points <= 10000
            : value != "disabled" && value != "enabled";
        c->indeterminate = c->stateObserved &&
            (c->id == "writer.fontSize" ? points == 0 : value.isEmpty());
        c->value = c->stateObserved && !c->indeterminate ? value : QString();
        c->enabled = m_session->ready() && !m_session->readOnly() &&
                     m_session->textContextValid() && c->stateObserved &&
                     (c->id != "writer.paragraphStyle" || !m_session->paragraphStyles().isEmpty());
        emit c->stateChanged();
        continue;
      }
      c->value = value;
      if (value == "disabled")
        c->enabled = false;
      else if (value == "enabled")
        c->enabled = m_session->ready() &&
                     (!m_session->readOnly() || c->id == "edit.copy" ||
                      c->id == "edit.selectAll");
      else if (value == "true" || value == "false")
        c->checked = value == "true";
      emit c->stateChanged();
    }
  if (uno == ".uno:DefaultBullet" || uno == ".uno:DefaultNumbering" ||
      uno == ".uno:StyleApply")
    refreshValueAvailability();
}
bool CommandRegistry::addShortcut(const QString &id, const QString &sequence) {
  const auto key = QKeySequence(sequence);
  if (key.isEmpty() || key.count() != 1)
    return false;
  const auto combined = key[0].toCombined();
  if (m_applicationShortcuts.contains(combined)) {
    emit shortcutConflict(m_applicationShortcuts.value(combined), id);
    return false;
  }
  if (m_shortcuts.contains(combined)) {
    emit shortcutConflict(m_shortcuts.value(combined), id);
    return false;
  }
  m_shortcuts.insert(combined, id);
  return true;
}
bool CommandRegistry::dispatchKey(QKeyEvent *event) {
  const auto id = m_shortcuts.value(
      QKeyCombination(event->modifiers(), Qt::Key(event->key())).toCombined());
  auto *c = get(id);
  if (!c || !m_session->ready())
    return false;
  // Reset has an authoritative EnabledPayload contract. Consume an unavailable
  // shortcut without falling through to raw LOK input or inventing availability.
  if ((id == "writer.clearDirectFormatting" || id == "file.save" ||
       id == "file.saveAs" || id.startsWith("writer.direction") ||
       id.startsWith("writer.changeCase")) &&
      !c->enabled)
    return true;
  // A state callback can lag a preceding Ctrl+A or edit in the same key burst.
  // Keep keyboard intents on the ordered backend path: Core checks the actual
  // current state. UI surfaces still use trigger() and their enabled binding.
  // Falling back to LOK's raw Ctrl+C would update its internal clipboard only.
  execute(c);
  return true;
}
void CommandRegistry::addSyntheticCommands(int count) {
  if (count <= 0)
    return;
  beginInsertRows({}, m_commands.size(), m_commands.size() + count - 1);
  for (int i = 0; i < count; ++i) {
    auto *c = new Command(this);
    c->id = QString("stress.command.%1").arg(i);
    c->label = QString("Generated command %1").arg(i);
    c->icon = "test";
    c->category = "Synthetic";
    c->context = "document";
    c->enabled =
        m_session->ready() && (!m_session->readOnly() || c->id == "edit.copy" ||
                               c->id == "edit.selectAll");
    c->shortcut =
        QKeySequence(QKeyCombination(Qt::ControlModifier | Qt::AltModifier,
                                     Qt::Key(0xE000 + i)))
            .toString();
    m_commands.append(c);
    m_ids.insert(c->id, c);
    addShortcut(c->id, c->shortcut);
  }
  endInsertRows();
}
} // namespace lm

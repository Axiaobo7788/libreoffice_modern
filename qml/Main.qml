import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import Lm.Native
import "components"
import "ClassicColorPalette.js" as Palette
LmApplicationWindow {
    id: root
    objectName: "validationShell"
    width: 1280; height: 820; minimumWidth: 360; minimumHeight: 500
    visible: true
    title: "LibreOffice Modern · Foundation & Design Lab"
    property bool scaleMode: false
    property bool designMode: false
    property int layoutMode: 0 // 0 Classic Reference, 1 existing Modern experiment
    property alias designScenario: design.scenario
    property bool inspectorOpen: false
    readonly property bool phone: width < 600
    readonly property bool tablet: width >= 600 && width < 1050
    property alias documentView: document
    property alias scaleLab: scale
    property alias designLab: design
    property string pendingAction: ""
    property url pendingTarget
    property bool waitingForSave: false
    property bool allowWindowClose: false
    property string protectionError: ""
    property double pendingNewFocusEpoch: -1
    Component.onCompleted: LmTheme.language = uiLanguage.locale === "zh_CN" ? "zh" : "en"
    Connections {
        target: uiLanguage
        function onLocaleChanged() {
            // Compatibility bridge while older bounded bilingual call sites
            // migrate to the Qt catalogue incrementally.
            LmTheme.language = uiLanguage.locale === "zh_CN" ? "zh" : "en"
        }
    }
    property QtObject saveAsDialog: null
    property QtObject saveCopyDialog: null
    readonly property bool saveCopyOpen: saveCopyDialog !== null && saveCopyDialog.visible
    // Keep both save pickers in the existing modal family so document actions
    // remain blocked while either target is being chosen.
    readonly property bool saveAsOpen: (saveAsDialog !== null && saveAsDialog.visible)
                                       || root.saveCopyOpen
    property QtObject pdfExportDialog: null
    readonly property bool pdfExportOpen: pdfExportDialog !== null && pdfExportDialog.visible
    property QtObject epubExportDialog: null
    readonly property bool epubExportOpen: epubExportDialog !== null && epubExportDialog.visible
    readonly property bool portableExportOpen: root.pdfExportOpen || root.epubExportOpen
    property QtObject imageInsertionDialog: null
    readonly property bool imageInsertionOpen: imageInsertionDialog !== null && imageInsertionDialog.visible
    property QtObject documentInsertionDialog: null
    readonly property bool documentInsertionOpen: documentInsertionDialog !== null && documentInsertionDialog.visible
    readonly property bool goToPageOpen: pageDialog.visible
    readonly property bool literalReplaceOpen: replaceDialog.visible
    property alias goToPageDialog: pageDialog
    property alias tableInsertionDialog: tableDialog
    readonly property bool tableInsertionOpen: tableDialog.visible
    property alias splitTableCellDialog: splitCellDialog
    readonly property bool splitTableCellOpen: splitCellDialog.visible
    property alias tablePropertiesDialog: tableBorderDialog
    readonly property bool tablePropertiesOpen: tableBorderDialog.visible
    property alias tableToTextDialog: tableToTextPopup
    readonly property bool tableToTextOpen: tableToTextPopup.visible
    property alias textToTableDialog: textToTablePopup
    readonly property bool textToTableOpen: textToTablePopup.visible
    property alias sortDialog: sortPopup
    readonly property bool sortOpen: sortPopup.visible || sortPopup.preparing
    property alias wordCountDialog: wordCountPopup
    readonly property bool wordCountOpen: wordCountPopup.visible
                                          || documentSession.wordCountPending
    property alias documentPropertiesDialog: documentPropertiesPopup
    readonly property bool documentPropertiesOpen:
            documentPropertiesPopup.visible
            || documentSession.documentPropertiesPending
    readonly property bool tableConversionOpen: tableToTextOpen || textToTableOpen
                                                 || textToTablePopup.preparing
                                                 || documentSession.textToTablePending
                                                 || sortOpen
                                                 || documentSession.sortPending
    property alias bookmarkInsertionDialog: bookmarkDialog
    readonly property bool bookmarkInsertionOpen: bookmarkDialog.visible
    property alias sectionInsertionDialog: sectionDialog
    property alias sectionRenameDialog: sectionRenamePopup
    readonly property bool sectionInsertionOpen: sectionDialog.visible || sectionRenamePopup.visible
    property alias hyperlinkInsertionDialog: hyperlinkDialog
    readonly property bool hyperlinkInsertionOpen: hyperlinkDialog.visible
    property alias referenceInsertionDialog: referenceDialog
    readonly property bool referenceInsertionOpen: referenceDialog.visible
    property alias specialCharacterDialog: specialDialog
    readonly property bool specialCharacterOpen: specialDialog.visible
    property alias tableOfContentsDialog: tocDialog
    property alias tableOfContentsEditDialog: tocEditDialog
    readonly property bool tableOfContentsOpen: tocDialog.visible || tocEditDialog.visible
    readonly property bool tableOfContentsEditOpen: tocEditDialog.visible
    property alias paragraphStyleCreationDialog: styleCreationDialog
    readonly property bool paragraphStyleCreationOpen: styleCreationDialog.visible
    property alias paragraphStyleDeletionDialog: styleDeletionDialog
    readonly property bool paragraphStyleDeletionOpen: styleDeletionDialog.visible
    property alias commentInsertionDialog: commentDialog
    readonly property bool commentInsertionOpen: commentDialog.visible
    property int exportNoticeState: 0
    readonly property string exportNotice: exportNoticeState === 4
        ? qsTr("EPUB exported. Unsaved edits remain in the editable document.")
        : exportNoticeState === 3 ? qsTr("EPUB exported.")
        : exportNoticeState === 2
            ? qsTr("PDF exported. Unsaved edits remain in the editable document.")
        : exportNoticeState === 1 ? qsTr("PDF exported.") : ""
    property double exportNoticeEpoch: -1
    property int copyNoticeState: 0
    readonly property string copyNotice: copyNoticeState === 2
        ? qsTr("Copy saved. Unsaved edits remain in the editable document.")
        : copyNoticeState === 1 ? qsTr("Copy saved.") : ""
    property double copyNoticeEpoch: -1
    function requestProtection(action, target) {
        pendingAction = action; pendingTarget = target; protectionError = ""; unsaved.open()
    }
    function requestNewDocument() {
        const before = documentSession.documentEpoch
        documentSession.createWriter()
        if (documentSession.documentEpoch !== before)
            pendingNewFocusEpoch = documentSession.documentEpoch
    }
    function continueProtectedAction(discard) {
        const action = pendingAction; const target = pendingTarget
        pendingAction = ""; unsaved.close()
        if (action === "open") documentSession.open(target, discard)
        else if (action === "new") {
            const before = documentSession.documentEpoch
            documentSession.createWriter(discard)
            if (documentSession.documentEpoch !== before)
                pendingNewFocusEpoch = documentSession.documentEpoch
        }
        else if (action === "close") documentSession.close(discard)
        else if (action === "stop") documentSession.stop(discard)
        else if (action === "quit") { documentSession.close(discard); allowWindowClose = true; root.close() }
    }
    function requestTableInsertion() {
        const command = commandRegistry.get("writer.insertTable")
        if (!command || !command.enabled || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.wordCountOpen || root.documentPropertiesOpen || foreignFormat.visible || unsaved.visible) return
        tableDialog.requestEpoch = documentSession.documentEpoch
        tableColumns.value = 2; tableRows.value = 2
        tableDialog.open()
    }
    function requestSplitTableCell() {
        const command = commandRegistry.get("writer.tableSplitCell")
        if (!command || !command.enabled || root.designMode || root.scaleMode
                || root.saveAsOpen || root.portableExportOpen
                || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen
                || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen
                || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen
                || root.commentInsertionOpen || root.goToPageOpen
                || root.literalReplaceOpen || root.specialCharacterOpen
                || root.tableOfContentsOpen || root.wordCountOpen || root.documentPropertiesOpen || foreignFormat.visible
                || unsaved.visible) return
        splitCellDialog.requestEpoch = documentSession.documentEpoch
        splitCellDialog.requestContextGeneration = documentSession.tableContextGeneration
        splitCellDialog.waiting = false
        splitCellDialog.problem = ""
        splitCellAmount.value = 2
        splitCellHorizontal.checked = true
        splitCellProportional.checked = false
        splitCellDialog.open()
    }
    function requestTableProperties() {
        const command = commandRegistry.get("writer.tableProperties")
        if (!command || !command.enabled || root.designMode || root.scaleMode
                || root.saveAsOpen || root.portableExportOpen
                || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen
                || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen
                || root.referenceInsertionOpen || root.commentInsertionOpen
                || root.goToPageOpen || root.literalReplaceOpen
                || root.specialCharacterOpen || root.tableOfContentsOpen
                || foreignFormat.visible || unsaved.visible) return
        tableBorderDialog.requestEpoch = documentSession.documentEpoch
        tableBorderDialog.requestContextGeneration = documentSession.tableContextGeneration
        tableBorderDialog.waiting = false
        tableBorderDialog.problem = ""
        tableBorderDialog.preset = ""
        tableBorderDialog.operation = ""
        tableBorderDialog.backgroundColor = ""
        tableBorderDialog.verticalAlignment = ""
        tableBorderDialog.open()
    }
    function requestTableToText() {
        const command = commandRegistry.get("writer.tableToText")
        if (!command || !command.enabled || root.designMode || root.scaleMode
                || root.saveAsOpen || root.portableExportOpen
                || root.documentInsertionOpen || root.imageInsertionOpen
                || root.tableInsertionOpen || root.splitTableCellOpen
                || root.tablePropertiesOpen || root.tableConversionOpen
                || root.bookmarkInsertionOpen || root.sectionInsertionOpen
                || root.hyperlinkInsertionOpen || root.referenceInsertionOpen
                || root.commentInsertionOpen || root.goToPageOpen
                || root.literalReplaceOpen || root.specialCharacterOpen
                || root.tableOfContentsOpen || root.wordCountOpen || root.documentPropertiesOpen || foreignFormat.visible
                || unsaved.visible) return
        tableToTextDialog.requestEpoch = documentSession.documentEpoch
        tableToTextDialog.requestContextGeneration =
                documentSession.tableContextGeneration
        tableToTextDialog.waiting = false
        tableToTextDialog.problem = ""
        tableToTextDialog.open()
    }
    function requestTextToTable() {
        const command = commandRegistry.get("writer.textToTable")
        if (!command || !command.enabled || root.designMode || root.scaleMode
                || root.saveAsOpen || root.portableExportOpen
                || root.documentInsertionOpen || root.imageInsertionOpen
                || root.tableInsertionOpen || root.splitTableCellOpen
                || root.tablePropertiesOpen || root.tableConversionOpen
                || root.bookmarkInsertionOpen || root.sectionInsertionOpen
                || root.hyperlinkInsertionOpen || root.referenceInsertionOpen
                || root.commentInsertionOpen || root.goToPageOpen
                || root.literalReplaceOpen || root.specialCharacterOpen
                || root.tableOfContentsOpen || root.wordCountOpen || root.documentPropertiesOpen || foreignFormat.visible
                || unsaved.visible) return
        textToTableDialog.requestEpoch = documentSession.documentEpoch
        textToTableDialog.requestContextGeneration =
                documentSession.textContextGeneration
        textToTableDialog.requestSelectionTicket = 0
        textToTableDialog.waiting = false
        textToTableDialog.problem = ""
        textToTableDialog.preparing = documentSession.prepareTextToTable(
                textToTableDialog.requestEpoch,
                textToTableDialog.requestContextGeneration)
    }
    function requestSort(mode) {
        const command = commandRegistry.get(mode === "table"
                                            ? "writer.tableSort"
                                            : "writer.sortSelection")
        if (!command || !command.enabled || root.designMode || root.scaleMode
                || root.saveAsOpen || root.portableExportOpen
                || root.documentInsertionOpen || root.imageInsertionOpen
                || root.tableInsertionOpen || root.splitTableCellOpen
                || root.tablePropertiesOpen || root.tableConversionOpen
                || root.bookmarkInsertionOpen || root.sectionInsertionOpen
                || root.hyperlinkInsertionOpen || root.referenceInsertionOpen
                || root.commentInsertionOpen || root.goToPageOpen
                || root.literalReplaceOpen || root.specialCharacterOpen
                || root.tableOfContentsOpen || root.wordCountOpen || root.documentPropertiesOpen || foreignFormat.visible
                || unsaved.visible) return
        sortDialog.mode = mode
        sortDialog.requestEpoch = documentSession.documentEpoch
        sortDialog.requestContextGeneration =
                documentSession.textContextGeneration
        sortDialog.requestSelectionTicket = 0
        sortDialog.waiting = false
        sortDialog.problem = ""
        sortAscending.checked = true
        sortDialog.preparing = documentSession.prepareSortSelection(
                mode, sortDialog.requestEpoch,
                sortDialog.requestContextGeneration)
    }
    function requestWordCount() {
        const command = commandRegistry.get("writer.wordCount")
        if (!command || !command.enabled || root.designMode || root.scaleMode
                || root.saveAsOpen || root.portableExportOpen
                || root.documentInsertionOpen || root.imageInsertionOpen
                || root.tableInsertionOpen || root.splitTableCellOpen
                || root.tablePropertiesOpen || root.tableConversionOpen
                || root.bookmarkInsertionOpen || root.sectionInsertionOpen
                || root.hyperlinkInsertionOpen || root.referenceInsertionOpen
                || root.commentInsertionOpen || root.goToPageOpen
                || root.literalReplaceOpen || root.specialCharacterOpen
                || root.tableOfContentsOpen || root.wordCountOpen || root.documentPropertiesOpen
                || foreignFormat.visible || unsaved.visible) return
        wordCountPopup.requestEpoch = documentSession.documentEpoch
        wordCountPopup.requestContextGeneration =
                documentSession.textContextGeneration
        wordCountPopup.waiting = documentSession.requestWordCount(
                wordCountPopup.requestEpoch,
                wordCountPopup.requestContextGeneration)
        wordCountPopup.problem = wordCountPopup.waiting
                ? "" : documentSession.wordCountError
        if (!wordCountPopup.waiting) wordCountPopup.open()
    }
    function requestDocumentProperties() {
        const command = commandRegistry.get("file.documentProperties")
        if (!command || !command.enabled || root.designMode || root.scaleMode
                || root.saveAsOpen || root.portableExportOpen
                || root.documentInsertionOpen || root.imageInsertionOpen
                || root.tableInsertionOpen || root.splitTableCellOpen
                || root.tablePropertiesOpen || root.tableConversionOpen
                || root.bookmarkInsertionOpen || root.sectionInsertionOpen
                || root.hyperlinkInsertionOpen || root.referenceInsertionOpen
                || root.commentInsertionOpen || root.goToPageOpen
                || root.literalReplaceOpen || root.specialCharacterOpen
                || root.tableOfContentsOpen || root.wordCountOpen
                || root.documentPropertiesOpen || foreignFormat.visible
                || unsaved.visible) return
        documentPropertiesPopup.requestEpoch = documentSession.documentEpoch
        documentPropertiesPopup.requestContextGeneration =
                documentSession.textContextGeneration
        documentPropertiesPopup.preparationTicket = 0
        documentPropertiesPopup.waiting =
                documentSession.requestDocumentProperties(
                    documentPropertiesPopup.requestEpoch,
                    documentPropertiesPopup.requestContextGeneration)
        documentPropertiesPopup.problem = documentPropertiesPopup.waiting
                ? "" : documentSession.documentPropertiesError
        if (!documentPropertiesPopup.waiting)
            documentPropertiesPopup.open()
    }
    function requestBookmarkInsertion() {
        const command = commandRegistry.get("writer.insertBookmark")
        if (!command || !command.enabled || root.designMode || root.scaleMode || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.wordCountOpen || root.documentPropertiesOpen || foreignFormat.visible || unsaved.visible) return
        bookmarkDialog.requestEpoch = documentSession.documentEpoch
        bookmarkDialog.requestCatalogueGeneration = documentSession.bookmarkCatalogueGeneration
        bookmarkDialog.waiting = false
        bookmarkDialog.navigationWaiting = false
        bookmarkDialog.pendingNavigationName = ""
        bookmarkDialog.problem = ""
        bookmarkDialog.notice = ""
        bookmarkDialog.selectedBookmarkName = ""
        bookmarkName.text = ""
        bookmarkDialog.open()
    }
    function requestSectionInsertion() {
        const command = commandRegistry.get("writer.insertSection")
        if (!command || !command.enabled || root.designMode || root.scaleMode
                || root.saveAsOpen || root.portableExportOpen
                || root.documentInsertionOpen || root.imageInsertionOpen
                || root.tableInsertionOpen || root.splitTableCellOpen
                || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen
                || root.sectionInsertionOpen || root.hyperlinkInsertionOpen
                || root.referenceInsertionOpen || root.commentInsertionOpen
                || root.goToPageOpen || root.literalReplaceOpen
                || root.specialCharacterOpen || root.tableOfContentsOpen
                || foreignFormat.visible || unsaved.visible) return
        sectionDialog.requestEpoch = documentSession.documentEpoch
        sectionDialog.waiting = false
        sectionDialog.problem = ""
        sectionName.text = ""
        sectionDialog.open()
    }
    function requestSectionRename() {
        const command = commandRegistry.get("writer.editSections")
        if (!command || !command.enabled || root.designMode || root.scaleMode
                || root.saveAsOpen || root.portableExportOpen
                || root.documentInsertionOpen || root.imageInsertionOpen
                || root.tableInsertionOpen || root.splitTableCellOpen
                || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen
                || root.sectionInsertionOpen || root.hyperlinkInsertionOpen
                || root.referenceInsertionOpen || root.commentInsertionOpen
                || root.goToPageOpen || root.literalReplaceOpen
                || root.specialCharacterOpen || root.tableOfContentsOpen
                || foreignFormat.visible || unsaved.visible) return
        sectionRenamePopup.requestEpoch = documentSession.documentEpoch
        sectionRenamePopup.waiting = false
        sectionRenamePopup.problem = ""
        sectionRenameName.text = ""
        sectionRenamePopup.open()
    }
    function requestParagraphStyleCreation() {
        const command = commandRegistry.get("writer.createParagraphStyle")
        if (!command || !command.enabled || root.designMode || root.scaleMode
                || root.saveAsOpen || root.portableExportOpen
                || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen
                || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen
                || root.referenceInsertionOpen || root.commentInsertionOpen
                || root.goToPageOpen || root.literalReplaceOpen
                || root.specialCharacterOpen || root.tableOfContentsOpen
                || root.paragraphStyleCreationOpen || root.paragraphStyleDeletionOpen || foreignFormat.visible
                || unsaved.visible) return
        styleCreationDialog.requestEpoch = documentSession.documentEpoch
        styleCreationDialog.requestContextGeneration =
                documentSession.textContextGeneration
        styleCreationDialog.waiting = false
        styleCreationDialog.problem = ""
        styleCreationName.text = ""
        styleCreationDialog.open()
    }
    function applyParagraphStyle(styleName) {
        if (root.designMode || root.scaleMode || root.paragraphStyleDeletionOpen)
            return
        if (commandRegistry.setValue("writer.paragraphStyle", styleName))
            Qt.callLater(function() { document.forceActiveFocus() })
    }
    function requestParagraphStyleDeletion(styleName) {
        if (!documentSession.paragraphStyleDeletionAvailable ||
                documentSession.paragraphStyles.indexOf(styleName) < 0 ||
                root.designMode || root.scaleMode || root.saveAsOpen ||
                root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen ||
                root.tableInsertionOpen || root.splitTableCellOpen ||
                root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen ||
                root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen ||
                root.commentInsertionOpen || root.goToPageOpen ||
                root.literalReplaceOpen || root.specialCharacterOpen ||
                root.tableOfContentsOpen || root.paragraphStyleCreationOpen ||
                root.paragraphStyleDeletionOpen || foreignFormat.visible ||
                unsaved.visible) return
        styleDeletionDialog.styleName = styleName
        styleDeletionDialog.requestEpoch = documentSession.documentEpoch
        styleDeletionDialog.requestCatalogueGeneration =
                documentSession.paragraphStyleCatalogueGeneration
        styleDeletionDialog.waiting = false
        styleDeletionDialog.problem = ""
        styleDeletionDialog.open()
    }
    function requestHyperlinkInsertion() {
        const command = commandRegistry.get("writer.insertHyperlink")
        if (!command || !command.enabled || root.designMode || root.scaleMode || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.wordCountOpen || root.documentPropertiesOpen || foreignFormat.visible || unsaved.visible) return
        hyperlinkDialog.requestEpoch = documentSession.documentEpoch
        hyperlinkDialog.requestContextGeneration = documentSession.textContextGeneration
        hyperlinkDialog.selectionLocked = documentSession.hyperlinkSelectionText !== ""
        hyperlinkDialog.waiting = false; hyperlinkDialog.problem = ""
        hyperlinkText.text = documentSession.hyperlinkSelectionText
        hyperlinkUrl.text = "https://"
        hyperlinkDialog.open()
    }
    function requestReferenceInsertion() {
        const command = commandRegistry.get("writer.insertReference")
        if (!command || !command.enabled || root.designMode || root.scaleMode || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.wordCountOpen || root.documentPropertiesOpen || foreignFormat.visible || unsaved.visible) return
        referenceDialog.requestEpoch = documentSession.documentEpoch
        referenceDialog.requestContextGeneration = documentSession.textContextGeneration
        referenceDialog.waiting = false; referenceDialog.problem = ""
        referenceTarget.text = ""
        referenceDialog.open()
    }
    function requestSpecialCharacterInsertion() {
        const command = commandRegistry.get("writer.insertSpecialCharacter")
        if (!command || !command.enabled || root.designMode || root.scaleMode || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.wordCountOpen || root.documentPropertiesOpen || foreignFormat.visible || unsaved.visible) return
        specialCharacterDialog.requestEpoch = documentSession.documentEpoch
        specialCharacterDialog.requestContextGeneration = documentSession.textContextGeneration
        specialCharacterDialog.waiting = false
        specialCharacterDialog.problem = ""
        specialCharacterText.text = ""
        specialCharacterFont.currentIndex = 0
        specialCharacterDialog.open()
    }
    function requestTableOfContentsInsertion() {
        const command = commandRegistry.get("writer.insertTableOfContents")
        if (!command || !command.enabled || root.designMode || root.scaleMode || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.wordCountOpen || root.documentPropertiesOpen || foreignFormat.visible || unsaved.visible) return
        tableOfContentsDialog.requestEpoch = documentSession.documentEpoch
        tableOfContentsDialog.requestContextGeneration = documentSession.textContextGeneration
        tableOfContentsDialog.waiting = false
        tableOfContentsDialog.problem = ""
        tableOfContentsDialog.open()
    }
    function requestTableOfContentsEdit() {
        const command = commandRegistry.get("writer.editTableOfContents")
        if (!command || !command.enabled || root.designMode || root.scaleMode || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.wordCountOpen || root.documentPropertiesOpen || foreignFormat.visible || unsaved.visible) return
        tocEditDialog.requestEpoch = documentSession.documentEpoch
        tocEditDialog.requestContextGeneration = documentSession.textContextGeneration
        tocEditDialog.waiting = false
        tocEditDialog.problem = ""
        tocEditTitle.text = ""
        tocEditDialog.open()
    }
    function requestCommentInsertion() {
        const command = commandRegistry.get("writer.insertComment")
        if (!command || !command.enabled || root.designMode || root.scaleMode || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.wordCountOpen || root.documentPropertiesOpen || foreignFormat.visible || unsaved.visible) return
        commentDialog.requestEpoch = documentSession.documentEpoch
        commentDialog.requestContextGeneration = documentSession.textContextGeneration
        commentDialog.waiting = false; commentDialog.problem = ""
        commentText.text = ""
        commentAuthor.text = LmTheme.tr("LibreOffice Modern", "LibreOffice Modern")
        commentDialog.open()
    }
    function navigateToComment(commentId) {
        if (documentSession.goToComment(commentId,
                                        documentSession.commentCatalogueGeneration,
                                        documentSession.documentEpoch)) {
            Qt.callLater(function() { document.forceActiveFocus() })
            if (inspectorDrawer.visible) inspectorDrawer.close()
        }
    }
    function deleteComment(commentId) {
        if (documentSession.deleteComment(commentId,
                                          documentSession.commentCatalogueGeneration,
                                          documentSession.documentEpoch)) {
            Qt.callLater(function() { document.forceActiveFocus() })
            if (inspectorDrawer.visible) inspectorDrawer.close()
        }
    }
    function navigateToRedline(redlineId) {
        if (documentSession.goToRedline(redlineId,
                                        documentSession.redlineCatalogueGeneration,
                                        documentSession.documentEpoch)) {
            Qt.callLater(function() { document.forceActiveFocus() })
            if (inspectorDrawer.visible) inspectorDrawer.close()
        }
    }
    function decideRedline(redlineId, accept) {
        if (documentSession.decideRedline(redlineId, accept,
                                          documentSession.redlineCatalogueGeneration,
                                          documentSession.documentEpoch)) {
            Qt.callLater(function() { document.forceActiveFocus() })
            if (inspectorDrawer.visible) inspectorDrawer.close()
        }
    }
    function decideAllRedlines(accept) {
        if (documentSession.decideAllRedlines(
                    accept, documentSession.redlineCatalogueGeneration,
                    documentSession.documentEpoch)) {
            Qt.callLater(function() { document.forceActiveFocus() })
            if (inspectorDrawer.visible) inspectorDrawer.close()
        }
    }
    function requestImageInsertion() {
        const command = commandRegistry.get("writer.insertImage")
        if (!command || !command.enabled || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.wordCountOpen || root.documentPropertiesOpen || foreignFormat.visible || unsaved.visible) return
        const picker = imageInsertionComponent.createObject(root, {requestEpoch: documentSession.documentEpoch})
        if (!picker) return
        root.imageInsertionDialog = picker
        const current = documentSession.documentUrl.toString()
        picker.currentFolder = current.slice(0, current.lastIndexOf("/") + 1)
        picker.open()
    }
    function requestDocumentInsertion() {
        const command = commandRegistry.get("writer.insertDocument")
        if (!command || !command.enabled || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.wordCountOpen || root.documentPropertiesOpen || foreignFormat.visible || unsaved.visible) return
        const picker = documentInsertionComponent.createObject(root, {requestEpoch: documentSession.documentEpoch})
        if (!picker) return
        root.documentInsertionDialog = picker
        const current = documentSession.documentUrl.toString()
        picker.currentFolder = current.slice(0, current.lastIndexOf("/") + 1)
        picker.open()
    }
    function requestSaveAs() {
        const command = commandRegistry.get("file.saveAs")
        if (!command || !command.enabled || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.wordCountOpen || root.documentPropertiesOpen || foreignFormat.visible) return
        openSaveAsPicker(documentSession.documentUrl,
                         documentSession.title.toLowerCase().endsWith(".docx") ? "docx" : "odt",
                         documentSession.documentEpoch)
    }
    function requestPdfExport() {
        const command = commandRegistry.get("file.exportPdf")
        if (!command || !command.enabled || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.wordCountOpen || root.documentPropertiesOpen || foreignFormat.visible || unsaved.visible) return
        const target = documentSession.documentUrl.toString().replace(/\.(odt|docx)$/i, ".pdf")
        root.copyNoticeState = 0
        root.exportNoticeState = 0
        openFilePicker(target, "pdf", documentSession.documentEpoch, true)
    }
    function requestEpubExport() {
        const command = commandRegistry.get("file.exportEpub")
        if (!command || !command.enabled || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.wordCountOpen || root.documentPropertiesOpen || foreignFormat.visible || unsaved.visible) return
        const target = documentSession.documentUrl.toString().replace(/\.(odt|docx)$/i, ".epub")
        root.copyNoticeState = 0
        root.exportNoticeState = 0
        openFilePicker(target, "epub", documentSession.documentEpoch,
                       false, false, true)
    }
    function requestSaveCopy() {
        const command = commandRegistry.get("file.saveCopy")
        if (!command || !command.enabled || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.wordCountOpen || root.documentPropertiesOpen || foreignFormat.visible || unsaved.visible) return
        const current = documentSession.documentUrl.toString()
        const target = current === "" ? "" : current.replace(/\.(odt|docx)$/i, "-copy.odt")
        root.exportNoticeState = 0
        root.copyNoticeState = 0
        openFilePicker(target, "odt", documentSession.documentEpoch, false, true)
    }
    function openSaveAsPicker(target, format, epoch) { openFilePicker(target, format, epoch, false) }
    function nameStandardDialogButtons(item) {
        if (!item) return
        const label = item.text === undefined ? "" : String(item.text)
        // Qt 6.11's fallback FileDialog renders translated standard-button
        // text but leaves the corresponding accessible name empty. Use only
        // public attached properties, and preserve any name supplied by the
        // platform or control style.
        if (item.visible && label.length > 0
                && item.DialogButtonBox.buttonRole >= 0
                && item.Accessible.name.length === 0)
            item.Accessible.name = label
        if (item.children)
            for (let i = 0; i < item.children.length; ++i)
                nameStandardDialogButtons(item.children[i])
    }
    function nameFileDialogButtons(picker) {
        Qt.callLater(function() {
            if (picker && picker.visible && root.Overlay.overlay)
                root.nameStandardDialogButtons(root.Overlay.overlay)
        })
    }
    function openFilePicker(target, format, epoch, pdf, copy, epub) {
        if (root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || !documentSession.ready || epoch !== documentSession.documentEpoch) return
        // Qt 6.11's fallback caches a ComboBox index across opens even when
        // the public name-filter changes. Use a fresh public FileDialog and
        // put the current format first so displayed filter and proxy agree.
        const picker = saveAsComponent.createObject(root, {initialFormat: format, requestEpoch: epoch, pdfExportMode: pdf, saveCopyMode: copy === true, epubExportMode: epub === true})
        if (!picker) return
        if (pdf) root.pdfExportDialog = picker
        else if (epub === true) root.epubExportDialog = picker
        else if (copy === true) root.saveCopyDialog = picker
        else root.saveAsDialog = picker
        const current = target.toString()
        picker.currentFolder = current.slice(0, current.lastIndexOf("/") + 1)
        // Changing the folder clears the Qt fallback's old selected file.
        // Apply the initial filename last, including repeated Save As opens.
        picker.selectedFile = target
        picker.open()
    }
    function restoreSaveAsFocus() {
        Qt.callLater(function() {
            if (!root.saveAsOpen && !root.portableExportOpen && !root.documentInsertionOpen && !root.imageInsertionOpen && !root.tableInsertionOpen && !root.splitTableCellOpen && !root.tablePropertiesOpen && !root.tableConversionOpen && !root.bookmarkInsertionOpen && !root.sectionInsertionOpen && !root.hyperlinkInsertionOpen && !root.referenceInsertionOpen && !root.specialCharacterOpen && !root.tableOfContentsOpen && !root.wordCountOpen && !root.documentPropertiesOpen && !root.paragraphStyleCreationOpen && !root.paragraphStyleDeletionOpen && !root.commentInsertionOpen && !root.goToPageOpen && !root.literalReplaceOpen && !foreignFormat.visible && root.visible && !unsaved.visible && !palette.visible && documentSession.ready && !root.designMode && !root.scaleMode) {
                root.requestActivate()
                document.forceActiveFocus()
            }
        })
    }
    Connections {
        target: commandRegistry
        function onGoToPageRequested() { root.requestGoToPage() }
        function onFindRequested() { root.requestFind() }
        function onInsertTableRequested() { root.requestTableInsertion() }
        function onSplitTableCellRequested() { root.requestSplitTableCell() }
        function onTablePropertiesRequested() { root.requestTableProperties() }
        function onConvertTextToTableRequested() { root.requestTextToTable() }
        function onConvertTableToTextRequested() { root.requestTableToText() }
        function onSortRequested(mode) { root.requestSort(mode) }
        function onWordCountRequested() { root.requestWordCount() }
        function onDocumentPropertiesRequested() {
            root.requestDocumentProperties()
        }
        function onCreateParagraphStyleRequested() { root.requestParagraphStyleCreation() }
        function onInsertBookmarkRequested() { root.requestBookmarkInsertion() }
        function onInsertSectionRequested() { root.requestSectionInsertion() }
        function onEditSectionsRequested() { root.requestSectionRename() }
        function onInsertHyperlinkRequested() { root.requestHyperlinkInsertion() }
        function onInsertReferenceRequested() { root.requestReferenceInsertion() }
        function onInsertSpecialCharacterRequested() { root.requestSpecialCharacterInsertion() }
        function onInsertTableOfContentsRequested() { root.requestTableOfContentsInsertion() }
        function onEditTableOfContentsRequested() { root.requestTableOfContentsEdit() }
        function onInsertCommentRequested() { root.requestCommentInsertion() }
        function onInsertImageRequested() { root.requestImageInsertion() }
        function onInsertDocumentRequested() { root.requestDocumentInsertion() }
        function onSaveAsRequested() { root.requestSaveAs() }
        function onSaveCopyRequested() { root.requestSaveCopy() }
        function onExportPdfRequested() { root.requestPdfExport() }
        function onExportEpubRequested() { root.requestEpubExport() }
    }
    Connections {
        target: documentSession
        function onSaveAsRequired(epoch) {
            if (epoch === documentSession.documentEpoch) root.requestSaveAs()
        }
    }
    function requestGoToPage() {
        const command = commandRegistry.get("edit.gotoPage")
        if (!command || !command.enabled || root.designMode || root.scaleMode || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.wordCountOpen || root.documentPropertiesOpen || foreignFormat.visible || unsaved.visible) return
        pageDialog.requestEpoch = documentSession.documentEpoch
        pageDialog.waiting = false; pageDialog.problem = ""
        pageNumber.value = documentSession.currentPhysicalPage
        pageDialog.open()
    }
    Shortcut { sequences: ["Ctrl+G", "Ctrl+Shift+F5"]; enabled: documentSession.pageNavigationAvailable && !root.goToPageOpen && !root.paragraphStyleCreationOpen && !root.paragraphStyleDeletionOpen; onActivated: commandRegistry.trigger("edit.gotoPage") }
    function requestFind() {
        const command = commandRegistry.get("edit.find")
        if (!command || !command.enabled || root.designMode || root.scaleMode || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.wordCountOpen || root.documentPropertiesOpen || foreignFormat.visible || unsaved.visible) return
        findBar.visible = true
        const epoch = documentSession.documentEpoch
        findBar.focusQuery(epoch)
        Qt.callLater(function() { if (findBar.visible && epoch === documentSession.documentEpoch) findBar.focusQuery(epoch) })
    }
    Shortcut { sequence: "Ctrl+F"; enabled: documentSession.ready && !root.paragraphStyleCreationOpen && !root.paragraphStyleDeletionOpen; onActivated: commandRegistry.trigger("edit.find") }
    onClosing: function(event) {
        if (!allowWindowClose && (documentSession.dirty || documentSession.savePending || documentSession.copyPending || documentSession.exportPending || documentSession.recoveryRequired)) {
            event.accepted = false; requestProtection("quit", "")
        }
    }
    Connections {
        target: documentSession
        ignoreUnknownSignals: true
        function onProtectedAction(action, target) { root.requestProtection(action, target) }
        function onExportedPdf(success, target) {
            root.exportNoticeEpoch = documentSession.documentEpoch
            root.exportNoticeState = success
                ? (documentSession.dirty ? 2 : 1) : 0
        }
        function onExportedEpub(success, target) {
            root.exportNoticeEpoch = documentSession.documentEpoch
            root.exportNoticeState = success
                ? (documentSession.dirty ? 4 : 3) : 0
        }
        function onSavedCopy(success, target) {
            root.copyNoticeEpoch = documentSession.documentEpoch
            root.copyNoticeState = success ? (documentSession.dirty ? 2 : 1) : 0
        }
        function onPageNavigationFinished(epoch, ticket, page, caret, error) {
            if (!pageDialog.visible || !pageDialog.waiting || epoch !== pageDialog.requestEpoch) return
            pageDialog.waiting = false; pageDialog.problem = error
            if (error === "") pageDialog.close()
        }
        function onBookmarkInsertionFinished(epoch, name, inserted, error) {
            if (!bookmarkDialog.visible || !bookmarkDialog.waiting || epoch !== bookmarkDialog.requestEpoch || name !== bookmarkName.text) return
            bookmarkDialog.waiting = false; bookmarkDialog.problem = error
            if (inserted) bookmarkDialog.close()
        }
        function onBookmarkNavigationFinished(epoch, ticket, name,
                                              catalogueGeneration,
                                              confirmation, physicalPage,
                                              caret, error) {
            if (!bookmarkDialog.visible || !bookmarkDialog.navigationWaiting ||
                    epoch !== bookmarkDialog.requestEpoch ||
                    catalogueGeneration !== bookmarkDialog.requestCatalogueGeneration ||
                    name !== bookmarkDialog.pendingNavigationName) return
            bookmarkDialog.navigationWaiting = false
            bookmarkDialog.pendingNavigationName = ""
            bookmarkDialog.problem = error
            bookmarkDialog.notice = error === ""
                    ? bookmarkDialog.navigationMessage(name, confirmation,
                                                       physicalPage) : ""
        }
        function onBookmarkDeletionFinished(epoch, catalogueGeneration, name,
                                            deleted, error) {
            if (!bookmarkDialog.visible || !bookmarkDialog.deletionWaiting ||
                    epoch !== bookmarkDialog.requestEpoch ||
                    catalogueGeneration !== bookmarkDialog.requestCatalogueGeneration ||
                    name !== bookmarkDialog.pendingDeletionName) return
            bookmarkDialog.deletionWaiting = false
            bookmarkDialog.pendingDeletionName = ""
            bookmarkDialog.problem = error
            bookmarkDialog.notice = deleted
                    ? qsTr("Deleted bookmark \"%1\".").arg(name) : ""
            if (deleted) {
                bookmarkDialog.requestCatalogueGeneration =
                        documentSession.bookmarkCatalogueGeneration
                bookmarkDialog.selectedBookmarkName = ""
                bookmarkCatalogue.currentIndex = -1
                Qt.callLater(function() {
                    if (bookmarkDialog.visible && bookmarkCatalogue.count > 0)
                        bookmarkCatalogue.forceActiveFocus()
                    else if (bookmarkDialog.visible)
                        bookmarkInsertionCancel.forceActiveFocus()
                })
            }
        }
        function onSectionInsertionFinished(epoch, requestedName, actualName,
                                            inserted, error) {
            if (!sectionDialog.visible || !sectionDialog.waiting ||
                    epoch !== sectionDialog.requestEpoch ||
                    requestedName !== sectionName.text) return
            sectionDialog.waiting = false
            sectionDialog.problem = error
            if (inserted) sectionDialog.close()
        }
        function onSectionRenameFinished(epoch, previousName, requestedName,
                                         renamed, error) {
            if (!sectionRenamePopup.visible ||
                    !sectionRenamePopup.waiting ||
                    sectionRenamePopup.waitingAction !== "rename" ||
                    epoch !== sectionRenamePopup.requestEpoch ||
                    requestedName !== sectionRenameName.text) return
            sectionRenamePopup.waiting = false
            sectionRenamePopup.waitingAction = ""
            sectionRenamePopup.problem = error
            if (renamed) sectionRenamePopup.close()
        }
        function onSectionRemovalFinished(epoch, removed, error) {
            if (!sectionRenamePopup.visible ||
                    !sectionRenamePopup.waiting ||
                    sectionRenamePopup.waitingAction !== "remove" ||
                    epoch !== sectionRenamePopup.requestEpoch) return
            sectionRenamePopup.waiting = false
            sectionRenamePopup.waitingAction = ""
            sectionRenamePopup.problem = error
            if (removed) sectionRenamePopup.close()
        }
        function onParagraphStyleCreationFinished(epoch, contextGeneration,
                                                  styleName, created, error) {
            if (!styleCreationDialog.visible ||
                    !styleCreationDialog.waiting ||
                    epoch !== styleCreationDialog.requestEpoch ||
                    contextGeneration !==
                        styleCreationDialog.requestContextGeneration ||
                    styleName !== styleCreationName.text) return
            styleCreationDialog.waiting = false
            styleCreationDialog.problem = error
            if (created) styleCreationDialog.close()
        }
        function onParagraphStyleDeletionFinished(
            epoch, catalogueGeneration, styleName, deleted, error) {
            if (!styleDeletionDialog.visible ||
                    !styleDeletionDialog.waiting ||
                    epoch !== styleDeletionDialog.requestEpoch ||
                    catalogueGeneration !==
                        styleDeletionDialog.requestCatalogueGeneration ||
                    styleName !== styleDeletionDialog.styleName) return
            styleDeletionDialog.waiting = false
            styleDeletionDialog.problem = error
            if (deleted) styleDeletionDialog.close()
        }
        function onHyperlinkInsertionFinished(epoch, contextGeneration, text, url, inserted, error) {
            if (!hyperlinkDialog.visible || !hyperlinkDialog.waiting || epoch !== hyperlinkDialog.requestEpoch || contextGeneration !== hyperlinkDialog.requestContextGeneration || text !== hyperlinkText.text || url !== hyperlinkUrl.text) return
            hyperlinkDialog.waiting = false; hyperlinkDialog.problem = error
            if (inserted) hyperlinkDialog.close()
        }
        function onReferenceInsertionFinished(epoch, contextGeneration, target, inserted, error) {
            if (!referenceDialog.visible || !referenceDialog.waiting || epoch !== referenceDialog.requestEpoch || contextGeneration !== referenceDialog.requestContextGeneration || target !== referenceTarget.text) return
            referenceDialog.waiting = false; referenceDialog.problem = error
            if (inserted) referenceDialog.close()
        }
        function onSpecialCharacterFinished(epoch, contextGeneration, symbols, fontName, inserted, error) {
            if (!specialCharacterDialog.visible || !specialCharacterDialog.waiting
                    || epoch !== specialCharacterDialog.requestEpoch
                    || contextGeneration !== specialCharacterDialog.requestContextGeneration
                    || symbols !== specialCharacterText.text
                    || fontName !== specialCharacterDialog.selectedFont) return
            specialCharacterDialog.waiting = false
            specialCharacterDialog.problem = error
            if (inserted) specialCharacterDialog.close()
        }
        function onTableOfContentsFinished(epoch, contextGeneration, inserted, error) {
            if (!tableOfContentsDialog.visible || !tableOfContentsDialog.waiting
                    || epoch !== tableOfContentsDialog.requestEpoch
                    || contextGeneration !== tableOfContentsDialog.requestContextGeneration) return
            tableOfContentsDialog.waiting = false
            tableOfContentsDialog.problem = error
            if (inserted) tableOfContentsDialog.close()
        }
        function onTableOfContentsEditFinished(epoch, contextGeneration, title, edited, error) {
            if (!tocEditDialog.visible || !tocEditDialog.waiting
                    || epoch !== tocEditDialog.requestEpoch
                    || contextGeneration !== tocEditDialog.requestContextGeneration
                    || title !== tocEditTitle.text.trim()) return
            tocEditDialog.waiting = false
            tocEditDialog.problem = error
            if (edited) tocEditDialog.close()
        }
        function onSplitTableCellFinished(epoch, contextGeneration, amount,
                                          horizontal, proportional, applied,
                                          error) {
            if (!splitCellDialog.visible || !splitCellDialog.waiting
                    || epoch !== splitCellDialog.requestEpoch
                    || contextGeneration !== splitCellDialog.requestContextGeneration
                    || amount !== splitCellAmount.value
                    || horizontal !== splitCellHorizontal.checked
                    || proportional !== splitCellProportional.checked) return
            splitCellDialog.waiting = false
            splitCellDialog.problem = error
            if (applied) splitCellDialog.close()
        }
        function onTableBorderFinished(epoch, contextGeneration, preset,
                                       applied, error) {
            if (!tableBorderDialog.visible || !tableBorderDialog.waiting
                    || tableBorderDialog.operation !== "border"
                    || epoch !== tableBorderDialog.requestEpoch
                    || contextGeneration !== tableBorderDialog.requestContextGeneration
                    || preset !== tableBorderDialog.preset) return
            tableBorderDialog.waiting = false
            tableBorderDialog.problem = error
            if (applied) tableBorderDialog.close()
        }
        function onTableCellBackgroundFinished(epoch, contextGeneration,
                                               color, applied, error) {
            if (!tableBorderDialog.visible || !tableBorderDialog.waiting
                    || tableBorderDialog.operation !== "background"
                    || epoch !== tableBorderDialog.requestEpoch
                    || contextGeneration !== tableBorderDialog.requestContextGeneration
                    || color !== tableBorderDialog.backgroundColor) return
            tableBorderDialog.waiting = false
            tableBorderDialog.problem = error
            if (applied) tableBorderDialog.close()
        }
        function onTableCellVerticalAlignmentFinished(
            epoch, contextGeneration, alignment, applied, error) {
            if (!tableBorderDialog.visible || !tableBorderDialog.waiting
                    || tableBorderDialog.operation !== "alignment"
                    || epoch !== tableBorderDialog.requestEpoch
                    || contextGeneration !== tableBorderDialog.requestContextGeneration
                    || alignment !== tableBorderDialog.verticalAlignment) return
            tableBorderDialog.waiting = false
            tableBorderDialog.problem = error
            if (applied) tableBorderDialog.close()
        }
        function onTableToTextFinished(epoch, tableGeneration, delimiter,
                                       converted, error) {
            if (!tableToTextDialog.visible || !tableToTextDialog.waiting
                    || epoch !== tableToTextDialog.requestEpoch
                    || tableGeneration !==
                        tableToTextDialog.requestContextGeneration
                    || delimiter !== "\t") return
            tableToTextDialog.waiting = false
            tableToTextDialog.problem = error
            if (converted) tableToTextDialog.close()
        }
        function onTextToTablePrepared(epoch, contextGeneration,
                                       selectionTicket, prepared, error) {
            if (!textToTableDialog.preparing
                    || epoch !== textToTableDialog.requestEpoch
                    || contextGeneration !==
                       textToTableDialog.requestContextGeneration) return
            textToTableDialog.preparing = false
            if (epoch !== documentSession.documentEpoch
                    || contextGeneration !==
                       documentSession.textContextGeneration) {
                textToTableDialog.requestSelectionTicket = 0
                root.restoreSaveAsFocus()
                return
            }
            if (!prepared || error !== "") {
                textToTableDialog.requestSelectionTicket = 0
                root.restoreSaveAsFocus()
                return
            }
            textToTableDialog.requestSelectionTicket = selectionTicket
            textToTableDialog.open()
        }
        function onTextToTableFinished(epoch, contextGeneration,
                                       selectionTicket, converted, error) {
            if (!textToTableDialog.visible || !textToTableDialog.waiting
                    || epoch !== textToTableDialog.requestEpoch
                    || contextGeneration !==
                       textToTableDialog.requestContextGeneration
                    || selectionTicket !==
                       textToTableDialog.requestSelectionTicket) return
            textToTableDialog.waiting = false
            textToTableDialog.problem = error
            if (converted) textToTableDialog.close()
        }
        function onSortSelectionPrepared(epoch, contextGeneration,
                                         selectionTicket, mode, prepared,
                                         error) {
            if (!sortDialog.preparing || mode !== sortDialog.mode
                    || epoch !== sortDialog.requestEpoch
                    || contextGeneration !==
                       sortDialog.requestContextGeneration) return
            sortDialog.preparing = false
            if (!prepared || error !== ""
                    || epoch !== documentSession.documentEpoch
                    || contextGeneration !==
                       documentSession.textContextGeneration) {
                sortDialog.requestSelectionTicket = 0
                root.restoreSaveAsFocus()
                return
            }
            sortDialog.requestSelectionTicket = selectionTicket
            sortDialog.open()
        }
        function onSortSelectionFinished(epoch, contextGeneration,
                                         selectionTicket, mode, descending,
                                         sorted, error) {
            if (!sortDialog.visible || !sortDialog.waiting
                    || mode !== sortDialog.mode
                    || descending !== sortDescending.checked
                    || epoch !== sortDialog.requestEpoch
                    || contextGeneration !==
                       sortDialog.requestContextGeneration
                    || selectionTicket !==
                       sortDialog.requestSelectionTicket) return
            sortDialog.waiting = false
            sortDialog.problem = error
            if (sorted) sortDialog.close()
        }
        function onWordCountFinished(epoch, contextGeneration, ticket,
                                     data, success, error) {
            if (!wordCountPopup.waiting
                    || epoch !== wordCountPopup.requestEpoch
                    || contextGeneration !==
                       wordCountPopup.requestContextGeneration) return
            wordCountPopup.waiting = false
            wordCountPopup.requestTicket = ticket
            wordCountPopup.data = success ? data : ({})
            wordCountPopup.problem = error
            wordCountPopup.open()
        }
        function onDocumentPropertiesPrepared(epoch, contextGeneration,
                                              ticket, data, success, error) {
            if (!documentPropertiesPopup.waiting
                    || epoch !== documentPropertiesPopup.requestEpoch
                    || contextGeneration !==
                       documentPropertiesPopup.requestContextGeneration)
                return
            documentPropertiesPopup.waiting = false
            documentPropertiesPopup.preparationTicket = success ? ticket : 0
            documentPropertiesPopup.data = success ? data : ({})
            documentPropertiesPopup.problem = error
            if (success) {
                documentPropertiesKeywords.text = data.keywords || ""
                documentPropertiesComments.text = data.comments || ""
            }
            documentPropertiesPopup.open()
        }
        function onDocumentPropertiesUpdated(epoch, contextGeneration,
                                             preparationTicket, data,
                                             updated, error) {
            if (!documentPropertiesPopup.visible
                    || !documentPropertiesPopup.waiting
                    || epoch !== documentPropertiesPopup.requestEpoch
                    || contextGeneration !==
                       documentPropertiesPopup.requestContextGeneration
                    || preparationTicket !==
                       documentPropertiesPopup.preparationTicket)
                return
            documentPropertiesPopup.waiting = false
            documentPropertiesPopup.problem = error
            if (updated) documentPropertiesPopup.close()
        }
        function onCommentInsertionFinished(epoch, contextGeneration, text, author, inserted, error) {
            if (!commentDialog.visible || !commentDialog.waiting || epoch !== commentDialog.requestEpoch || contextGeneration !== commentDialog.requestContextGeneration || text !== commentText.text || author !== commentAuthor.text) return
            commentDialog.waiting = false; commentDialog.problem = error
            if (inserted) commentDialog.close()
        }
        function onChanged() {
            if (root.pendingNewFocusEpoch === documentSession.documentEpoch &&
                    documentSession.ready) {
                root.pendingNewFocusEpoch = -1
                Qt.callLater(function() {
                    if (!root.designMode && !root.scaleMode && !unsaved.visible)
                        document.forceActiveFocus()
                })
            } else if (root.pendingNewFocusEpoch >= 0 &&
                       root.pendingNewFocusEpoch !== documentSession.documentEpoch) {
                root.pendingNewFocusEpoch = -1
            }
            if (root.goToPageOpen && (!documentSession.ready || pageDialog.requestEpoch !== documentSession.documentEpoch)) pageDialog.close()
            if (!documentSession.ready || findBar.requestEpoch !== documentSession.documentEpoch) findBar.visible = false
            if (root.literalReplaceOpen && (!documentSession.ready || replaceDialog.requestEpoch !== documentSession.documentEpoch)) replaceDialog.close()
            if (root.tableInsertionOpen && (!documentSession.ready || tableDialog.requestEpoch !== documentSession.documentEpoch)) tableDialog.close()
            if (root.splitTableCellOpen && (!documentSession.ready ||
                    (!splitCellDialog.waiting &&
                     (splitCellDialog.requestEpoch !== documentSession.documentEpoch ||
                      splitCellDialog.requestContextGeneration !== documentSession.tableContextGeneration)))) splitCellDialog.close()
            if (root.tablePropertiesOpen && (!documentSession.ready ||
                    (!tableBorderDialog.waiting &&
                     (tableBorderDialog.requestEpoch !== documentSession.documentEpoch ||
                      tableBorderDialog.requestContextGeneration !== documentSession.tableContextGeneration)))) tableBorderDialog.close()
            if (root.tableToTextOpen && (!documentSession.ready ||
                    (!tableToTextDialog.waiting &&
                     (tableToTextDialog.requestEpoch !== documentSession.documentEpoch ||
                      tableToTextDialog.requestContextGeneration !==
                          documentSession.tableContextGeneration))))
                tableToTextDialog.close()
            if (textToTableDialog.preparing && (!documentSession.ready ||
                    textToTableDialog.requestEpoch !==
                        documentSession.documentEpoch ||
                    textToTableDialog.requestContextGeneration !==
                        documentSession.textContextGeneration)) {
                textToTableDialog.preparing = false
                textToTableDialog.requestSelectionTicket = 0
                textToTableDialog.problem = ""
            }
            if (root.textToTableOpen && (!documentSession.ready ||
                    (!textToTableDialog.waiting &&
                     (textToTableDialog.requestEpoch !==
                          documentSession.documentEpoch ||
                      textToTableDialog.requestContextGeneration !==
                          documentSession.textContextGeneration))))
                textToTableDialog.close()
            if (sortDialog.preparing && (!documentSession.ready ||
                    sortDialog.requestEpoch !== documentSession.documentEpoch ||
                    sortDialog.requestContextGeneration !==
                        documentSession.textContextGeneration)) {
                sortDialog.preparing = false
                sortDialog.requestSelectionTicket = 0
                sortDialog.problem = ""
            }
            if (sortDialog.visible && (!documentSession.ready ||
                    (!sortDialog.waiting &&
                     (sortDialog.requestEpoch !==
                          documentSession.documentEpoch ||
                      sortDialog.requestContextGeneration !==
                          documentSession.textContextGeneration))))
                sortDialog.close()
            if (wordCountPopup.visible && (!documentSession.ready ||
                    wordCountPopup.requestEpoch !==
                        documentSession.documentEpoch))
                wordCountPopup.close()
            if (root.bookmarkInsertionOpen && (!documentSession.ready || bookmarkDialog.requestEpoch !== documentSession.documentEpoch)) bookmarkDialog.close()
            if (sectionDialog.visible && (!documentSession.ready || sectionDialog.requestEpoch !== documentSession.documentEpoch)) sectionDialog.close()
            if (sectionRenamePopup.visible && (!documentSession.ready || sectionRenamePopup.requestEpoch !== documentSession.documentEpoch)) sectionRenamePopup.close()
            if (root.hyperlinkInsertionOpen && (!documentSession.ready || hyperlinkDialog.requestEpoch !== documentSession.documentEpoch || hyperlinkDialog.requestContextGeneration !== documentSession.textContextGeneration)) hyperlinkDialog.close()
            if (root.referenceInsertionOpen && (!documentSession.ready || referenceDialog.requestEpoch !== documentSession.documentEpoch || referenceDialog.requestContextGeneration !== documentSession.textContextGeneration)) referenceDialog.close()
            if (root.specialCharacterOpen && (!documentSession.ready || specialCharacterDialog.requestEpoch !== documentSession.documentEpoch || specialCharacterDialog.requestContextGeneration !== documentSession.textContextGeneration)) specialCharacterDialog.close()
            if (tocDialog.visible && (!documentSession.ready || tableOfContentsDialog.requestEpoch !== documentSession.documentEpoch || tableOfContentsDialog.requestContextGeneration !== documentSession.textContextGeneration)) tableOfContentsDialog.close()
            if (tocEditDialog.visible && (!documentSession.ready || (!tocEditDialog.waiting && (tocEditDialog.requestEpoch !== documentSession.documentEpoch || tocEditDialog.requestContextGeneration !== documentSession.textContextGeneration)))) tocEditDialog.close()
            if (root.paragraphStyleCreationOpen &&
                    (!documentSession.ready ||
                     (!styleCreationDialog.waiting &&
                      (styleCreationDialog.requestEpoch !== documentSession.documentEpoch ||
                       styleCreationDialog.requestContextGeneration !==
                           documentSession.textContextGeneration))))
                styleCreationDialog.close()
            if (root.paragraphStyleDeletionOpen &&
                    (!documentSession.ready ||
                     (!styleDeletionDialog.waiting &&
                      (styleDeletionDialog.requestEpoch !==
                           documentSession.documentEpoch ||
                       styleDeletionDialog.requestCatalogueGeneration !==
                           documentSession.paragraphStyleCatalogueGeneration ||
                       documentSession.paragraphStyles.indexOf(
                           styleDeletionDialog.styleName) < 0))))
                styleDeletionDialog.close()
            if (root.commentInsertionOpen && (!documentSession.ready || commentDialog.requestEpoch !== documentSession.documentEpoch || commentDialog.requestContextGeneration !== documentSession.textContextGeneration)) commentDialog.close()
            if (root.exportNoticeEpoch !== documentSession.documentEpoch) root.exportNoticeState = 0
            if (root.copyNoticeEpoch !== documentSession.documentEpoch) root.copyNoticeState = 0
            if (root.imageInsertionOpen && (!documentSession.ready ||
                imageInsertionDialog.requestEpoch !== documentSession.documentEpoch)) imageInsertionDialog.close()
            if (root.documentInsertionOpen && (!documentSession.ready ||
                documentInsertionDialog.requestEpoch !== documentSession.documentEpoch)) documentInsertionDialog.close()
            if (root.pdfExportOpen && (!documentSession.ready ||
                pdfExportDialog.requestEpoch !== documentSession.documentEpoch)) pdfExportDialog.close()
            if (root.epubExportOpen && (!documentSession.ready ||
                epubExportDialog.requestEpoch !== documentSession.documentEpoch)) epubExportDialog.close()
            if (root.saveCopyOpen && (!documentSession.ready ||
                saveCopyDialog.requestEpoch !== documentSession.documentEpoch)) saveCopyDialog.close()
            if (root.saveAsDialog !== null && saveAsDialog.visible && (!documentSession.ready ||
                saveAsDialog.requestEpoch !== documentSession.documentEpoch)) saveAsDialog.close()
            if (foreignFormat.visible && (!documentSession.ready ||
                foreignFormat.requestEpoch !== documentSession.documentEpoch)) foreignFormat.close()
            if (root.waitingForSave && !documentSession.savePending && !documentSession.ready) {
                root.waitingForSave = false
                root.protectionError = LmTheme.tr("Saving stopped without confirmation. Unsaved edits have not been recovered.", "保存已停止，未获得确认。未保存修改尚未恢复。")
            }
        }
        function onSaved(success) {
            if (!root.waitingForSave) return
            root.waitingForSave = false
            if (success && !documentSession.dirty && !documentSession.recoveryRequired) root.continueProtectedAction(false)
            else root.protectionError = LmTheme.tr("Saving did not confirm all edits. The document stays open.", "未确认所有修改已保存。文档保持打开。")
        }
    }
    Shortcut { sequence: "Ctrl+Shift+P"; enabled: !root.saveAsOpen && !root.portableExportOpen && !root.documentInsertionOpen && !root.tableInsertionOpen && !root.splitTableCellOpen && !root.tablePropertiesOpen && !root.tableConversionOpen && !root.bookmarkInsertionOpen && !root.sectionInsertionOpen && !root.hyperlinkInsertionOpen && !root.referenceInsertionOpen && !root.specialCharacterOpen && !root.tableOfContentsOpen && !root.wordCountOpen && !root.documentPropertiesOpen && !root.paragraphStyleCreationOpen && !root.paragraphStyleDeletionOpen && !root.commentInsertionOpen && !root.goToPageOpen; context: Qt.ApplicationShortcut; onActivated: palette.open() }
    Shortcut { sequence: "Ctrl+N"; enabled: !root.saveAsOpen && !root.portableExportOpen && !root.documentInsertionOpen && !root.imageInsertionOpen && !root.tableInsertionOpen && !root.splitTableCellOpen && !root.tablePropertiesOpen && !root.tableConversionOpen && !root.bookmarkInsertionOpen && !root.sectionInsertionOpen && !root.hyperlinkInsertionOpen && !root.referenceInsertionOpen && !root.commentInsertionOpen && !root.goToPageOpen && !root.literalReplaceOpen && !root.specialCharacterOpen && !root.tableOfContentsOpen && !root.wordCountOpen && !root.documentPropertiesOpen && !root.paragraphStyleCreationOpen && !root.paragraphStyleDeletionOpen && !foreignFormat.visible && !unsaved.visible; context: Qt.ApplicationShortcut; onActivated: root.requestNewDocument() }
    Shortcut { sequence: "Ctrl+O"; enabled: !root.saveAsOpen && !root.portableExportOpen && !root.documentInsertionOpen && !root.tableInsertionOpen && !root.splitTableCellOpen && !root.tablePropertiesOpen && !root.tableConversionOpen && !root.bookmarkInsertionOpen && !root.sectionInsertionOpen && !root.hyperlinkInsertionOpen && !root.referenceInsertionOpen && !root.specialCharacterOpen && !root.tableOfContentsOpen && !root.wordCountOpen && !root.documentPropertiesOpen && !root.paragraphStyleCreationOpen && !root.paragraphStyleDeletionOpen && !root.commentInsertionOpen && !root.goToPageOpen; context: Qt.ApplicationShortcut; onActivated: openDialog.open() }
    Shortcut {
        sequence: "Ctrl+Shift+S"; context: Qt.WindowShortcut
        enabled: {
            const action = commandRegistry.get("file.saveAs")
            return action && action.enabled && !root.saveAsOpen && !root.portableExportOpen && !root.documentInsertionOpen && !root.imageInsertionOpen && !root.tableInsertionOpen && !root.splitTableCellOpen && !root.tablePropertiesOpen && !root.tableConversionOpen && !root.bookmarkInsertionOpen && !root.sectionInsertionOpen && !root.hyperlinkInsertionOpen && !root.referenceInsertionOpen && !root.commentInsertionOpen && !root.goToPageOpen && !root.literalReplaceOpen && !root.specialCharacterOpen && !root.tableOfContentsOpen && !root.wordCountOpen && !root.documentPropertiesOpen && !root.paragraphStyleCreationOpen && !root.paragraphStyleDeletionOpen && !foreignFormat.visible && !unsaved.visible
        }
        onActivated: commandRegistry.trigger("file.saveAs")
    }
    ColumnLayout {
        anchors.fill: parent; spacing: 0
        Rectangle {
            Layout.fillWidth: true; implicitHeight: LmTheme.controlHeight + 2 * LmTheme.spacing; color: LmTheme.surface
            RowLayout {
                anchors.fill: parent; anchors.margins: LmTheme.spacing; spacing: LmTheme.spacing
                Text { text: "LibreOffice Modern"; color: LmTheme.text; font.bold: true; font.pixelSize: LmTheme.bodySize; visible: !root.phone }
                LmButton { text: root.phone ? "↑" : LmTheme.tr("Open", "打开"); Accessible.name: LmTheme.tr("Open document", "打开文档"); onClicked: openDialog.open() }
                LmButton { objectName: "commandMenuButton"; text: "≡"; Accessible.name: LmTheme.tr("Command menu", "命令菜单"); onClicked: commandMenu.popup() }
                Item { Layout.fillWidth: true }
                LmButton { text: "⌕"; Accessible.name: LmTheme.tr("Command palette", "命令搜索"); onClicked: palette.open() }
                LmButton { visible: !root.phone; text: "◐"; Accessible.name: LmTheme.tr("Toggle dark mode", "切换深色模式"); onClicked: { const targetDark = !LmTheme.effectiveDark; LmTheme.colorMode = targetDark ? 1 : 0; LmTheme.dark = targetDark } }
                LmButton { objectName: "appearanceButton"; text: "⚙"; Accessible.name: qsTr("Appearance"); onClicked: appearance.open() }
            }
        }
        LmClassicChrome { Layout.fillWidth: true; visible: root.layoutMode === 0 && !root.scaleMode && (!root.designMode || root.designScenario === 8); recentDocuments: recentDocumentsModel; onNewDocumentRequested: root.requestNewDocument(); onOpenRequested: openDialog.open(); onRecentDocumentRequested: target => documentSession.open(target); onClearRecentDocumentsRequested: recentDocumentsModel.clear(); onCloseDocumentRequested: documentSession.close(); onFormattingCompleted: document.forceActiveFocus() }
        LmDocumentTabs { Layout.fillWidth: true; modified: !!documentSession.dirty; title: (root.designMode ? LmTheme.tr("Design Lab · UI fixture", "设计实验室 · UI 样例") : documentSession.title || LmTheme.tr("Open an ODT or DOCX", "打开 ODT 或 DOCX")) + (modified ? " •" : ""); onCloseRequested: if (!root.designMode) documentSession.close() }
        RowLayout {
            Layout.fillWidth: true; Layout.leftMargin: LmTheme.pageMargin; Layout.rightMargin: LmTheme.pageMargin; spacing: LmTheme.spacing
            LmButton { text: root.phone ? LmTheme.tr("Doc", "文档") : LmTheme.tr("Document", "文档"); checked: !root.scaleMode && !root.designMode; onClicked: { root.scaleMode = false; root.designMode = false } }
            LmButton { objectName: "designLabEntry"; text: LmTheme.tr("Design Lab", "设计实验室"); checked: root.designMode; onClicked: { root.scaleMode = false; root.designMode = true } }
            LmButton { objectName: "classicReferenceEntry"; visible: root.designMode; text: "Classic"; checked: root.designScenario === 8; onClicked: root.designScenario = 8 }
            LmButton { text: root.phone ? LmTheme.tr("Scale", "规模") : LmTheme.tr("Models & scale", "模型与规模"); checked: root.scaleMode; visible: !root.phone || !root.designMode; onClicked: { root.scaleMode = true; root.designMode = false } }
            Item { Layout.fillWidth: true }
            LmButton { text: root.phone ? "☰" : LmTheme.tr("Inspector", "检查器"); Accessible.name: LmTheme.tr("Inspector", "检查器"); checked: root.inspectorOpen; onClicked: { if (root.phone || root.tablet) inspectorDrawer.open(); else root.inspectorOpen = !root.inspectorOpen } }
            LmButton { objectName: "aboutButton"; text: qsTr("About"); visible: !root.phone; onClicked: about.open() }
        }
        Loader { Layout.fillWidth: true; active: root.layoutMode === 1; visible: active && !root.designMode && !root.scaleMode; sourceComponent: LmCommandBar { narrow: root.phone; tablet: root.tablet; onMoreRequested: commandMenu.popup() } }
        LmNotification {
            objectName: "documentErrorNotice"; Layout.fillWidth: true; Layout.leftMargin: LmTheme.pageMargin; Layout.rightMargin: LmTheme.pageMargin
            visible: documentSession.error !== ""
                     || (documentSession.ready && (root.copyNotice !== "" || root.exportNotice !== ""))
            text: documentSession.error || root.copyNotice || root.exportNotice
            severity: documentSession.error ? documentSession.errorSeverity : "success"
        }
        RowLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 0; visible: !root.scaleMode && !root.designMode
            Rectangle {
                Layout.fillWidth: true; Layout.fillHeight: true; color: LmTheme.background
                LmDocumentView {
                    id: document; objectName: "documentView"; anchors.fill: parent
                    session: documentSession; commands: commandRegistry
                    onContextMenuRequested: function(position) { contextMenu.popup(position.x, position.y) }
                    ScrollBar {
                        anchors.right: parent.right; height: parent.height; orientation: Qt.Vertical
                        size: Math.min(1, document.height / Math.max(1, document.contentHeight))
                        position: document.scrollY / Math.max(1, document.contentHeight)
                        onPositionChanged: if (pressed) document.scrollY = position * document.contentHeight
                    }
                    LmMenu {
                        id: contextMenu
                        objectName: "documentContextMenu"
                        commandIds: ["edit.copy", "edit.cut", "edit.paste", "edit.selectAll", "writer.updateTableOfContents", "writer.editTableOfContents", "writer.removeTableOfContents", "writer.bold", "writer.italic", "writer.underline", "edit.undo", "edit.redo", "file.save", "writer.alignLeft", "writer.alignCenter", "writer.alignRight", "writer.heading1"]
                        onClosed: document.forceActiveFocus()
                    }
                }
                Text {
                    anchors.centerIn: parent; width: parent.width - 2 * LmTheme.pageMargin; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
                    text: documentSession.error || (documentSession.title ? LmTheme.tr("Opening document…", "正在打开文档…") : LmTheme.tr("Open or drop an ODT / DOCX for real LibreOffice rendering.", "打开或拖入 ODT / DOCX 验证真实 LibreOffice 渲染。"))
                    color: documentSession.error ? LmTheme.error : LmTheme.muted; visible: !documentSession.ready
                }
            }
            LmClassicSidebar { Layout.preferredWidth: LmTheme.panelWidth; Layout.fillHeight: true; visible: root.inspectorOpen && !root.phone && !root.tablet; onCommentNavigationRequested: function(commentId) { root.navigateToComment(commentId) }; onCommentDeletionRequested: function(commentId) { root.deleteComment(commentId) }; onRedlineNavigationRequested: function(redlineId) { root.navigateToRedline(redlineId) }; onRedlineDecisionRequested: function(redlineId, accept) { root.decideRedline(redlineId, accept) }; onRedlineBulkDecisionRequested: function(accept) { root.decideAllRedlines(accept) }; onParagraphStyleApplicationRequested: function(styleName) { root.applyParagraphStyle(styleName) }; onParagraphStyleCreationRequested: root.requestParagraphStyleCreation(); onParagraphStyleDeletionRequested: function(styleName) { root.requestParagraphStyleDeletion(styleName) } }
        }
        ScaleLab { id: scale; objectName: "scaleLab"; Layout.fillWidth: true; Layout.fillHeight: true; visible: root.scaleMode }
        DesignLab { id: design; Layout.fillWidth: true; Layout.fillHeight: true; classicInspectorOpen: root.inspectorOpen && !root.phone && !root.tablet; visible: root.designMode && !root.scaleMode; onPaletteRequested: palette.open(); onMenuRequested: commandMenu.popup(); onDialogRequested: specimenDialog.open() }
        LmFindBar {
            id: findBar; Layout.fillWidth: true; visible: false
            onCloseRequested: { visible = false; if (documentSession.ready && !root.designMode && !root.scaleMode) document.forceActiveFocus() }
            onReplaceRequested: function(query, matchCase, selected, epoch) {
                if (epoch === documentSession.documentEpoch && documentSession.findAvailable)
                    replaceDialog.prepare(query, matchCase, selected, epoch)
            }
        }
        LmStatusBar {
            objectName: "statusBar"
            Layout.fillWidth: true; narrow: root.phone; zoom: document.zoom
            status: root.designMode ? LmTheme.tr("UI fixtures", "UI 设计样例") : root.scaleMode ? LmTheme.tr("Lazy models", "惰性模型") : documentSession.exportPending ? LmTheme.tr("Exporting PDF…", "正在导出 PDF…") : documentSession.copyPending ? qsTr("Saving a copy…") : documentSession.savePending ? LmTheme.tr("Saving…", "正在保存…") : documentSession.dirtyStateUnknown ? LmTheme.tr("Unsaved state unknown — save to confirm", "修改状态未知，请保存确认") : documentSession.dirty ? LmTheme.tr("Unsaved changes", "未保存的修改") : documentSession.readOnly ? LmTheme.tr("Read-only Writer", "只读 Writer") : documentSession.ready ? LmTheme.tr("Writer · live LOK", "Writer · 真实 LOK") : qsTr("Foundation validation")
            pageDetail: documentSession.ready ? documentSession.pageStatus : ""
            detail: documentSession.ready ? documentSession.wordCountStatus : documentSession.cacheKiB + " KiB"
            languageStatus: documentSession.ready ? documentSession.languageStatus : ""
            languageEnabled: documentSession.languageSelectionAvailable
            languagePending: documentSession.languageSelectionPending
            onLanguageRequested: function(scope, language) {
                documentSession.setLanguage(scope, language,
                    documentSession.documentEpoch,
                    documentSession.textContextGeneration)
                if (documentSession.ready && !root.designMode && !root.scaleMode)
                    document.forceActiveFocus()
            }
            onZoomRequested: function(value) { document.zoom = value }
            onFitRequested: document.zoomToFit()
        }
    }
    LmDrawer { id: inspectorDrawer; objectName: "inspectorDrawer"; width: Math.min(300, root.width - 40); height: root.height; edge: Qt.RightEdge; LmClassicSidebar { anchors.fill: parent; onCommentNavigationRequested: function(commentId) { root.navigateToComment(commentId) }; onCommentDeletionRequested: function(commentId) { root.deleteComment(commentId) }; onRedlineNavigationRequested: function(redlineId) { root.navigateToRedline(redlineId) }; onRedlineDecisionRequested: function(redlineId, accept) { root.decideRedline(redlineId, accept) }; onRedlineBulkDecisionRequested: function(accept) { root.decideAllRedlines(accept) }; onParagraphStyleApplicationRequested: function(styleName) { root.applyParagraphStyle(styleName) }; onParagraphStyleCreationRequested: root.requestParagraphStyleCreation(); onParagraphStyleDeletionRequested: function(styleName) { root.requestParagraphStyleDeletion(styleName) } } }
    // The Qt fallback's file-name field commits on Return, but a focused
    // AbstractButton only activates with Space. Add Return/Enter for its
    // focused button via the public click() method (Qt >= 6.8). The normal
    // button-box path retains overwrite confirmation; never accept a picker
    // directly or infer which translated button is Save.
    Shortcut {
        sequences: ["Return", "Enter"]
        // WindowShortcut outside a modal popup is intentionally blocked by Qt.
        // Application context is fenced to this active window and its picker.
        context: Qt.ApplicationShortcut
        enabled: root.active && (root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen) && root.activeFocusItem
                 && typeof root.activeFocusItem.click === "function" && root.activeFocusItem.enabled && root.activeFocusItem.visible
                 && root.activeFocusItem.DialogButtonBox.buttonRole !== DialogButtonBox.InvalidRole
        onActivated: root.activeFocusItem.click()
    }
    FileDialog { id: openDialog; objectName: "openDocumentDialog"; title: LmTheme.tr("Open document", "打开文档"); nameFilters: ["Writer documents (*.odt *.docx)"]; onAccepted: documentSession.open(selectedFile) }
    LmReplaceDialog {
        id: replaceDialog
        anchors.centerIn: parent
        onClosed: {
            if (findBar.visible && documentSession.ready
                    && findBar.requestEpoch === documentSession.documentEpoch)
                findBar.focusQuery(documentSession.documentEpoch)
            else if (documentSession.ready && !root.designMode && !root.scaleMode)
                document.forceActiveFocus()
        }
    }
    LmDialog {
        id: pageDialog; objectName: "goToPageDialog"; anchors.centerIn: parent
        property double requestEpoch: -1
        property bool waiting: false
        property string problem: ""
        title: LmTheme.tr("Go to Page", "转到页")
        width: Math.min(360, root.width - 32); standardButtons: Dialog.NoButton
        closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape
        onOpened: { pageNumber.contentItem.forceActiveFocus(); pageNumber.contentItem.selectAll() }
        onClosed: root.restoreSaveAsFocus()
        function submit() {
            if (!pageAccept.enabled) return
            problem = ""
            waiting = documentSession.goToPage(pageNumber.value, requestEpoch)
            if (!waiting) problem = documentSession.pageNavigationError
        }
        Shortcut {
            sequences: ["Return", "Enter"]
            enabled: pageDialog.visible && pageAccept.enabled && root.activeFocusItem === pageNumber.contentItem
            onActivated: pageDialog.submit()
        }
        ColumnLayout {
            width: parent.width; spacing: LmTheme.spacing
            RowLayout {
                Layout.fillWidth: true; spacing: LmTheme.spacing
                Text { text: LmTheme.tr("Page:", "页码："); color: LmTheme.text }
                SpinBox {
                    id: pageNumber; objectName: "goToPageNumber"
                    from: 1; to: Math.max(1, documentSession.physicalPageCount)
                    editable: true; live: true; enabled: !pageDialog.waiting
                    Layout.preferredWidth: 110; implicitHeight: LmTheme.controlHeight
                    palette.text: LmTheme.text; palette.buttonText: LmTheme.text
                    palette.base: LmTheme.surface; palette.button: LmTheme.elevated
                    palette.highlight: LmTheme.accent; palette.highlightedText: LmTheme.onAccent
                    palette.mid: LmTheme.border
                    Accessible.name: LmTheme.tr("Page number", "页码")
                    Accessible.description: LmTheme.tr("Physical page in this document", "文档的物理页码")
                }
                Text { objectName: "goToPageCount"; text: LmTheme.tr("of ", "共 ") + documentSession.physicalPageCount; color: LmTheme.text }
            }
            Text { Layout.fillWidth: true; visible: pageDialog.problem !== ""; text: pageDialog.problem; wrapMode: Text.WordWrap; color: LmTheme.error }
            RowLayout {
                Layout.alignment: Qt.AlignRight; spacing: LmTheme.spacing
                LmButton {
                    id: pageAccept; objectName: "goToPageAccept"; text: LmTheme.tr("OK", "确定")
                    enabled: !pageDialog.waiting && pageDialog.requestEpoch === documentSession.documentEpoch && documentSession.pageNavigationAvailable && pageNumber.contentItem.acceptableInput && !pageNumber.inputMethodComposing
                    onClicked: pageDialog.submit()
                }
                LmButton { objectName: "goToPageCancel"; text: LmTheme.tr("Cancel", "取消"); enabled: !pageDialog.waiting; onClicked: pageDialog.close() }
            }
        }
    }
    LmDialog {
        id: bookmarkDialog; objectName: "bookmarkInsertionDialog"; anchors.centerIn: parent
        property double requestEpoch: -1
        property double requestCatalogueGeneration: 0
        property bool waiting: false
        property bool navigationWaiting: false
        property bool deletionWaiting: false
        property string pendingNavigationName: ""
        property string pendingDeletionName: ""
        property string problem: ""
        property string notice: ""
        property string selectedBookmarkName: ""
        readonly property bool busy: waiting || navigationWaiting || deletionWaiting
        readonly property bool catalogueCurrent:
            requestEpoch === documentSession.documentEpoch &&
            requestCatalogueGeneration > 0 &&
            requestCatalogueGeneration === documentSession.bookmarkCatalogueGeneration
        title: qsTr("Bookmark")
        width: Math.min(480, root.width - 32); standardButtons: Dialog.NoButton
        closePolicy: busy ? Popup.NoAutoClose : Popup.CloseOnEscape
        onOpened: {
            const previous = documentSession.selectedBookmarkName
            const index = documentSession.bookmarks.indexOf(previous)
            // Writer leaves every catalogue action disabled until the user
            // selects a bookmark, unless Core supplied an exact current mark.
            bookmarkCatalogue.currentIndex = index >= 0 ? index : -1
            selectedBookmarkName = bookmarkCatalogue.currentIndex >= 0
                    ? documentSession.bookmarks[bookmarkCatalogue.currentIndex] : ""
            bookmarkName.forceActiveFocus()
            bookmarkName.selectAll()
        }
        onClosed: {
            waiting = false
            navigationWaiting = false
            deletionWaiting = false
            pendingNavigationName = ""
            pendingDeletionName = ""
            problem = ""
            notice = ""
            selectedBookmarkName = ""
            bookmarkCatalogue.currentIndex = -1
            root.restoreSaveAsFocus()
        }
        function submit() {
            if (!bookmarkAccept.enabled) return
            problem = ""
            notice = ""
            waiting = documentSession.insertBookmark(bookmarkName.text, requestEpoch)
            if (!waiting) problem = documentSession.bookmarkInsertionError
        }
        function chooseBookmark(index) {
            if (busy) return
            if (index < 0 || index >= documentSession.bookmarks.length) return
            bookmarkCatalogue.currentIndex = index
            selectedBookmarkName = documentSession.bookmarks[index]
            problem = ""
            notice = ""
        }
        function focusBookmark(index) {
            if (busy) return
            if (bookmarkCatalogue.count <= 0) return
            const bounded = Math.max(0, Math.min(bookmarkCatalogue.count - 1,
                                                 index))
            chooseBookmark(bounded)
            bookmarkCatalogue.positionViewAtIndex(bounded, ListView.Contain)
            Qt.callLater(function() { bookmarkCatalogue.forceActiveFocus() })
        }
        function focusAfterBookmarkCatalogue() {
            if (bookmarkGoTo.enabled)
                bookmarkGoTo.forceActiveFocus()
            else if (bookmarkDelete.enabled)
                bookmarkDelete.forceActiveFocus()
            else if (bookmarkAccept.enabled)
                bookmarkAccept.forceActiveFocus()
            else
                bookmarkInsertionCancel.forceActiveFocus()
        }
        function focusBookmarkCatalogueSelection() {
            const selected = bookmarkCatalogue.itemAtIndex(
                    bookmarkCatalogue.currentIndex)
            if (selected && selected.enabled)
                selected.forceActiveFocus()
            else
                bookmarkCatalogue.forceActiveFocus()
        }
        function goToSelectedBookmark() {
            if (!bookmarkGoTo.enabled) return
            problem = ""
            notice = ""
            pendingNavigationName = selectedBookmarkName
            navigationWaiting = documentSession.goToBookmark(
                    pendingNavigationName, requestCatalogueGeneration,
                    requestEpoch)
            if (!navigationWaiting) {
                pendingNavigationName = ""
                problem = documentSession.bookmarkNavigationError
            }
        }
        function deleteSelectedBookmark() {
            if (!bookmarkDelete.enabled) return
            problem = ""
            notice = ""
            pendingDeletionName = selectedBookmarkName
            deletionWaiting = documentSession.deleteBookmark(
                    pendingDeletionName, requestCatalogueGeneration,
                    requestEpoch)
            if (!deletionWaiting) {
                pendingDeletionName = ""
                problem = documentSession.bookmarkDeletionError
            }
        }
        function navigationMessage(name, confirmation, physicalPage) {
            if (confirmation === "exact")
                return qsTr("Reached bookmark \"%1\" on page %2.")
                        .arg(name).arg(physicalPage)
            if (confirmation === "observed-movement")
                return qsTr("Writer moved after requesting bookmark \"%1\" (now on page %2); exact bookmark identity is unavailable.")
                        .arg(name).arg(physicalPage)
            if (confirmation === "idempotent-unconfirmed")
                return qsTr("Writer kept the current position; bookmark \"%1\" may already be here (page %2).")
                        .arg(name).arg(physicalPage)
            return ""
        }
        Shortcut {
            sequences: ["Return", "Enter"]
            enabled: bookmarkDialog.visible && bookmarkAccept.enabled && root.activeFocusItem === bookmarkName
            onActivated: bookmarkDialog.submit()
        }
        ColumnLayout {
            width: parent.width; spacing: LmTheme.spacing
            Text { text: qsTr("Name:"); color: LmTheme.text }
            TextField {
                id: bookmarkName; objectName: "bookmarkInsertionName"
                Layout.fillWidth: true; enabled: !bookmarkDialog.busy
                maximumLength: 1024; selectByMouse: true
                KeyNavigation.tab: bookmarkCatalogue.count > 0
                                   ? bookmarkCatalogue : bookmarkAccept
                KeyNavigation.backtab: bookmarkInsertionCancel
                Accessible.name: qsTr("Bookmark name")
                Accessible.description: qsTr("A unique bookmark name. Slash, backslash, at, star, question mark, quote, comma, number sign and semicolon are unavailable.")
            }
            Text {
                text: qsTr("Bookmarks:")
                color: LmTheme.text
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 150
                color: LmTheme.surface
                border.color: bookmarkCatalogue.activeFocus ? LmTheme.accent
                                                            : LmTheme.border
                border.width: bookmarkCatalogue.activeFocus ? LmTheme.focusWidth : 1
                radius: LmTheme.radius
                ListView {
                    id: bookmarkCatalogue
                    objectName: "bookmarkCatalogueList"
                    anchors.fill: parent
                    anchors.margins: 2
                    clip: true
                    model: documentSession.bookmarks
                    reuseItems: true
                    currentIndex: -1
                    activeFocusOnTab: count > 0
                    KeyNavigation.backtab: bookmarkName
                    KeyNavigation.tab: bookmarkGoTo
                    Accessible.role: Accessible.List
                    Accessible.name: qsTr("Bookmarks")
                    Accessible.description: qsTr("Existing Writer bookmarks available for navigation and management")
                    delegate: LmButton {
                        required property string modelData
                        required property int index
                        objectName: "bookmarkCatalogue-" + index
                        width: ListView.view.width
                        text: modelData
                        checkable: true
                        checked: bookmarkDialog.selectedBookmarkName === modelData
                        enabled: !bookmarkDialog.busy && bookmarkDialog.catalogueCurrent
                        Accessible.name: modelData
                        Accessible.description: qsTr("Select this bookmark")
                        Keys.priority: Keys.BeforeItem
                        Keys.onTabPressed: function(event) {
                            if (event.modifiers & Qt.ShiftModifier)
                                bookmarkName.forceActiveFocus()
                            else
                                bookmarkDialog.focusAfterBookmarkCatalogue()
                            event.accepted = true
                        }
                        Keys.onBacktabPressed: function(event) {
                            bookmarkName.forceActiveFocus()
                            event.accepted = true
                        }
                        Keys.onReturnPressed: function(event) {
                            bookmarkDialog.chooseBookmark(index)
                            bookmarkDialog.goToSelectedBookmark()
                            event.accepted = true
                        }
                        Keys.onEnterPressed: function(event) {
                            bookmarkDialog.chooseBookmark(index)
                            bookmarkDialog.goToSelectedBookmark()
                            event.accepted = true
                        }
                        onClicked: {
                            bookmarkDialog.chooseBookmark(index)
                            bookmarkCatalogue.forceActiveFocus()
                        }
                    }
                    Keys.onUpPressed: function(event) {
                        bookmarkDialog.focusBookmark(currentIndex - 1)
                        event.accepted = true
                    }
                    Keys.onDownPressed: function(event) {
                        bookmarkDialog.focusBookmark(currentIndex + 1)
                        event.accepted = true
                    }
                    Keys.onTabPressed: function(event) {
                        if (event.modifiers & Qt.ShiftModifier)
                            bookmarkName.forceActiveFocus()
                        else
                            bookmarkDialog.focusAfterBookmarkCatalogue()
                        event.accepted = true
                    }
                    Keys.onBacktabPressed: function(event) {
                        bookmarkName.forceActiveFocus()
                        event.accepted = true
                    }
                    Keys.onPressed: function(event) {
                        if (event.key === Qt.Key_Home) {
                            bookmarkDialog.focusBookmark(0)
                            event.accepted = true
                        } else if (event.key === Qt.Key_End) {
                            bookmarkDialog.focusBookmark(count - 1)
                            event.accepted = true
                        }
                    }
                    Keys.onReturnPressed: function(event) {
                        bookmarkDialog.goToSelectedBookmark()
                        event.accepted = true
                    }
                    Keys.onEnterPressed: function(event) {
                        bookmarkDialog.goToSelectedBookmark()
                        event.accepted = true
                    }
                    ScrollBar.vertical: ScrollBar {}
                }
                Text {
                    anchors.centerIn: parent
                    visible: bookmarkCatalogue.count === 0
                    text: documentSession.bookmarkCatalogueError !== ""
                          ? documentSession.bookmarkCatalogueError
                          : qsTr("No bookmarks in this document.")
                    color: documentSession.bookmarkCatalogueError !== ""
                           ? LmTheme.error : LmTheme.muted
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                    width: parent.width - 2 * LmTheme.spacing
                }
            }
            Text {
                objectName: "bookmarkCatalogueStale"
                Layout.fillWidth: true
                visible: bookmarkDialog.requestCatalogueGeneration > 0 &&
                         !bookmarkDialog.catalogueCurrent &&
                         bookmarkDialog.problem === ""
                text: qsTr("The bookmark list changed. Close and reopen the dialog before using it.")
                wrapMode: Text.WordWrap
                color: LmTheme.error
                Accessible.name: text
                Accessible.role: Accessible.StaticText
            }
            Text {
                objectName: "bookmarkNavigationProblem"
                Layout.fillWidth: true
                visible: bookmarkDialog.problem !== ""
                text: bookmarkDialog.problem
                wrapMode: Text.WordWrap
                color: LmTheme.error
                Accessible.name: text
                Accessible.role: Accessible.StaticText
            }
            Text {
                objectName: "bookmarkNavigationStatus"
                Layout.fillWidth: true
                visible: bookmarkDialog.notice !== ""
                text: bookmarkDialog.notice
                wrapMode: Text.WordWrap
                color: LmTheme.muted
                Accessible.name: text
                Accessible.role: Accessible.StaticText
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight; spacing: LmTheme.spacing
                LmButton {
                    id: bookmarkGoTo
                    objectName: "bookmarkGoTo"
                    text: qsTr("Go to")
                    enabled: !bookmarkDialog.busy && bookmarkDialog.catalogueCurrent &&
                             documentSession.bookmarkNavigationAvailable &&
                             bookmarkDialog.selectedBookmarkName !== "" &&
                             documentSession.bookmarks.indexOf(
                                 bookmarkDialog.selectedBookmarkName) >= 0
                    Accessible.name: qsTr("Go to selected bookmark")
                    Accessible.description: qsTr("Move the Writer cursor to the selected bookmark without changing the document")
                    KeyNavigation.backtab: bookmarkCatalogue
                    KeyNavigation.tab: bookmarkDelete.enabled
                                       ? bookmarkDelete : bookmarkAccept
                    Keys.priority: Keys.BeforeItem
                    Keys.onBacktabPressed: function(event) {
                        bookmarkDialog.focusBookmarkCatalogueSelection()
                        event.accepted = true
                    }
                    Keys.onTabPressed: function(event) {
                        if (event.modifiers & Qt.ShiftModifier)
                            bookmarkDialog.focusBookmarkCatalogueSelection()
                        else if (bookmarkDelete.enabled)
                            bookmarkDelete.forceActiveFocus()
                        else if (bookmarkAccept.enabled)
                            bookmarkAccept.forceActiveFocus()
                        else
                            bookmarkInsertionCancel.forceActiveFocus()
                        event.accepted = true
                    }
                    onClicked: bookmarkDialog.goToSelectedBookmark()
                }
                LmButton {
                    id: bookmarkDelete
                    objectName: "bookmarkDelete"
                    text: qsTr("Delete")
                    enabled: !bookmarkDialog.busy && bookmarkDialog.catalogueCurrent &&
                             documentSession.bookmarkDeletionAvailable &&
                             bookmarkDialog.selectedBookmarkName !== "" &&
                             documentSession.bookmarks.indexOf(
                                 bookmarkDialog.selectedBookmarkName) >= 0
                    Accessible.name: qsTr("Delete selected bookmark")
                    Accessible.description: qsTr("Delete the selected bookmark immediately without confirmation")
                    KeyNavigation.backtab: bookmarkGoTo.enabled
                                           ? bookmarkGoTo : bookmarkCatalogue
                    KeyNavigation.tab: bookmarkAccept.enabled
                                       ? bookmarkAccept : bookmarkInsertionCancel
                    Keys.priority: Keys.BeforeItem
                    Keys.onBacktabPressed: function(event) {
                        if (bookmarkGoTo.enabled)
                            bookmarkGoTo.forceActiveFocus()
                        else
                            bookmarkDialog.focusBookmarkCatalogueSelection()
                        event.accepted = true
                    }
                    Keys.onTabPressed: function(event) {
                        if (event.modifiers & Qt.ShiftModifier) {
                            if (bookmarkGoTo.enabled)
                                bookmarkGoTo.forceActiveFocus()
                            else
                                bookmarkDialog.focusBookmarkCatalogueSelection()
                        } else if (bookmarkAccept.enabled) {
                            bookmarkAccept.forceActiveFocus()
                        } else {
                            bookmarkInsertionCancel.forceActiveFocus()
                        }
                        event.accepted = true
                    }
                    onClicked: bookmarkDialog.deleteSelectedBookmark()
                }
                LmButton {
                    id: bookmarkAccept; objectName: "bookmarkInsertionAccept"; text: qsTr("Insert")
                    enabled: !bookmarkDialog.busy && bookmarkDialog.requestEpoch === documentSession.documentEpoch
                             && documentSession.bookmarkInsertionAvailable && bookmarkName.text.length > 0
                             && !bookmarkName.inputMethodComposing
                    Accessible.name: qsTr("Insert bookmark")
                    Accessible.description: qsTr("Insert the named bookmark at the current Writer selection")
                    KeyNavigation.backtab: bookmarkDelete.enabled
                                           ? bookmarkDelete
                                           : bookmarkGoTo.enabled
                                             ? bookmarkGoTo : bookmarkCatalogue
                    KeyNavigation.tab: bookmarkInsertionCancel
                    onClicked: bookmarkDialog.submit()
                }
                LmButton {
                    id: bookmarkInsertionCancel
                    objectName: "bookmarkInsertionCancel"
                    text: qsTr("Cancel")
                    enabled: !bookmarkDialog.busy
                    KeyNavigation.backtab: bookmarkAccept.enabled
                                           ? bookmarkAccept
                                           : bookmarkDelete.enabled
                                             ? bookmarkDelete
                                             : bookmarkGoTo.enabled
                                               ? bookmarkGoTo : bookmarkCatalogue
                    KeyNavigation.tab: bookmarkName
                    onClicked: bookmarkDialog.close()
                }
            }
        }
    }
    LmDialog {
        id: sectionDialog
        objectName: "sectionInsertionDialog"
        anchors.centerIn: parent
        property double requestEpoch: -1
        property bool waiting: false
        property string problem: ""
        title: qsTr("Insert Section")
        width: Math.min(440, root.width - 32)
        standardButtons: Dialog.NoButton
        closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape
        onOpened: { sectionName.forceActiveFocus(); sectionName.selectAll() }
        onClosed: {
            waiting = false
            problem = ""
            root.restoreSaveAsFocus()
        }
        function submit() {
            if (!sectionAccept.enabled) return
            problem = ""
            waiting = documentSession.insertSection(sectionName.text,
                                                      requestEpoch)
            if (!waiting) problem = documentSession.sectionInsertionError
        }
        Shortcut {
            sequences: ["Return", "Enter"]
            enabled: sectionDialog.visible && sectionAccept.enabled &&
                     root.activeFocusItem === sectionName
            onActivated: sectionDialog.submit()
        }
        ColumnLayout {
            width: parent.width
            spacing: LmTheme.spacing
            Text { text: qsTr("Name:"); color: LmTheme.text }
            TextField {
                id: sectionName
                objectName: "sectionInsertionName"
                Layout.fillWidth: true
                enabled: !sectionDialog.waiting
                maximumLength: 1024
                selectByMouse: true
                Accessible.name: qsTr("Section name")
                Accessible.description: qsTr("Name for the new document section")
            }
            Text {
                Layout.fillWidth: true
                visible: sectionDialog.problem !== ""
                text: sectionDialog.problem
                wrapMode: Text.WordWrap
                color: LmTheme.error
            }
            Text {
                Layout.fillWidth: true
                text: qsTr("This bounded workflow inserts a named content section. Link, protection, hiding, conditions and columns remain available in LibreOffice's full dialog.")
                wrapMode: Text.WordWrap
                color: LmTheme.muted
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                spacing: LmTheme.spacing
                LmButton {
                    id: sectionAccept
                    objectName: "sectionInsertionAccept"
                    text: qsTr("Insert")
                    Accessible.name: qsTr("Insert document section")
                    Accessible.description: qsTr("Insert the named section at the current text cursor")
                    enabled: !sectionDialog.waiting &&
                             sectionDialog.requestEpoch === documentSession.documentEpoch &&
                             documentSession.sectionInsertionAvailable &&
                             sectionName.text.length > 0 &&
                             sectionName.text === sectionName.text.trim() &&
                             !sectionName.inputMethodComposing
                    onClicked: sectionDialog.submit()
                }
                LmButton {
                    objectName: "sectionInsertionCancel"
                    text: qsTr("Cancel")
                    enabled: !sectionDialog.waiting
                    onClicked: sectionDialog.close()
                }
            }
        }
    }
    LmDialog {
        id: sectionRenamePopup
        objectName: "sectionRenameDialog"
        anchors.centerIn: parent
        property double requestEpoch: -1
        property bool waiting: false
        property string waitingAction: ""
        property bool removalConfirmation: false
        property string problem: ""
        title: qsTr("Sections")
        width: Math.min(480, root.width - 32)
        standardButtons: Dialog.NoButton
        closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape
        onOpened: {
            removalConfirmation = false
            waitingAction = ""
            sectionRenameName.forceActiveFocus()
            sectionRenameName.selectAll()
        }
        onClosed: {
            waiting = false
            waitingAction = ""
            removalConfirmation = false
            problem = ""
            root.restoreSaveAsFocus()
        }
        function submitRename() {
            if (!sectionRenameAccept.enabled) return
            problem = ""
            waiting = documentSession.renameOnlySection(
                        sectionRenameName.text, requestEpoch)
            waitingAction = waiting ? "rename" : ""
            if (!waiting) problem = documentSession.sectionRenameError
        }
        function submitRemoval() {
            if (!sectionRemoveButton.enabled) return
            if (!removalConfirmation) {
                removalConfirmation = true
                problem = ""
                sectionRemoveButton.forceActiveFocus()
                return
            }
            problem = ""
            waiting = documentSession.removeOnlySection(requestEpoch)
            waitingAction = waiting ? "remove" : ""
            if (!waiting) problem = documentSession.sectionRemovalError
        }
        Shortcut {
            sequences: ["Return", "Enter"]
            enabled: sectionRenamePopup.visible &&
                     sectionRenameAccept.enabled &&
                     root.activeFocusItem === sectionRenameName
            onActivated: sectionRenamePopup.submitRename()
        }
        ColumnLayout {
            width: parent.width
            spacing: LmTheme.spacing
            Text { text: qsTr("New name:"); color: LmTheme.text }
            TextField {
                id: sectionRenameName
                objectName: "sectionRenameName"
                Layout.fillWidth: true
                enabled: !sectionRenamePopup.waiting &&
                         !sectionRenamePopup.removalConfirmation
                maximumLength: 1024
                selectByMouse: true
                Accessible.name: qsTr("New section name")
                Accessible.description: qsTr("Rename the document's only section")
            }
            Text {
                objectName: "sectionRenameExplanation"
                Layout.fillWidth: true
                text: qsTr("This bounded workflow renames or removes a section only when LibreOffice reports exactly one ordinary section. Removing the section keeps its content in the document. Documents with multiple or unsupported section configurations remain unchanged.")
                wrapMode: Text.WordWrap
                color: LmTheme.muted
            }
            Text {
                objectName: "sectionRemoveConfirmation"
                Layout.fillWidth: true
                visible: sectionRenamePopup.removalConfirmation
                text: qsTr("Removing the section keeps its content in the document. Choose Apply removal to continue.")
                wrapMode: Text.WordWrap
                color: LmTheme.error
            }
            Text {
                Layout.fillWidth: true
                visible: sectionRenamePopup.problem !== ""
                text: sectionRenamePopup.problem
                wrapMode: Text.WordWrap
                color: LmTheme.error
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                spacing: LmTheme.spacing
                LmButton {
                    id: sectionRemoveButton
                    objectName: "sectionRemoveButton"
                    text: sectionRenamePopup.removalConfirmation
                          ? qsTr("Apply removal") : qsTr("Remove")
                    Accessible.name: sectionRenamePopup.removalConfirmation
                                     ? qsTr("Apply section removal")
                                     : qsTr("Remove document section")
                    Accessible.description: sectionRenamePopup.removalConfirmation
                            ? qsTr("Remove the section wrapper and retain its content")
                            : qsTr("Prepare to remove the document's only section while retaining its content")
                    enabled: !sectionRenamePopup.waiting &&
                             sectionRenamePopup.requestEpoch === documentSession.documentEpoch &&
                             documentSession.sectionRemovalAvailable
                    Keys.onReturnPressed: event => {
                        if (!event.isAutoRepeat && enabled) click()
                        event.accepted = true
                    }
                    Keys.onEnterPressed: event => {
                        if (!event.isAutoRepeat && enabled) click()
                        event.accepted = true
                    }
                    onClicked: sectionRenamePopup.submitRemoval()
                }
                LmButton {
                    objectName: "sectionRenameCancel"
                    text: qsTr("Cancel")
                    enabled: !sectionRenamePopup.waiting
                    onClicked: sectionRenamePopup.close()
                }
                LmButton {
                    id: sectionRenameAccept
                    objectName: "sectionRenameAccept"
                    text: qsTr("Rename")
                    Accessible.name: qsTr("Rename document section")
                    Accessible.description: qsTr("Apply the new name to the document's only section")
                    enabled: !sectionRenamePopup.waiting &&
                             !sectionRenamePopup.removalConfirmation &&
                             sectionRenamePopup.requestEpoch === documentSession.documentEpoch &&
                             documentSession.sectionRenameAvailable &&
                             sectionRenameName.text.length > 0 &&
                             sectionRenameName.text === sectionRenameName.text.trim() &&
                             !sectionRenameName.inputMethodComposing
                    onClicked: sectionRenamePopup.submitRename()
                }
            }
        }
    }
    LmDialog {
        id: styleCreationDialog
        objectName: "paragraphStyleCreationDialog"
        anchors.centerIn: parent
        property double requestEpoch: -1
        property double requestContextGeneration: -1
        property bool waiting: false
        property string problem: ""
        title: LmTheme.tr("New Style from Selection", "从选择新建样式")
        width: Math.min(440, root.width - 32)
        standardButtons: Dialog.NoButton
        closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape
        onOpened: { styleCreationName.forceActiveFocus(); styleCreationName.selectAll() }
        onClosed: root.restoreSaveAsFocus()
        function submit() {
            if (!styleCreationAccept.enabled) return
            problem = ""
            waiting = documentSession.createParagraphStyle(
                        styleCreationName.text, requestEpoch,
                        requestContextGeneration)
            if (!waiting) problem = documentSession.paragraphStyleCreationError
        }
        Shortcut {
            sequences: ["Return", "Enter"]
            enabled: styleCreationDialog.visible && styleCreationAccept.enabled &&
                     root.activeFocusItem === styleCreationName
            onActivated: styleCreationDialog.submit()
        }
        ColumnLayout {
            width: parent.width
            spacing: LmTheme.spacing
            Text {
                text: LmTheme.tr("Style name:", "样式名称：")
                color: LmTheme.text
            }
            TextField {
                id: styleCreationName
                objectName: "paragraphStyleCreationName"
                Layout.fillWidth: true
                enabled: !styleCreationDialog.waiting
                maximumLength: 256
                selectByMouse: true
                Accessible.name: LmTheme.tr("New paragraph style name", "新段落样式名称")
                Accessible.description: LmTheme.tr(
                    "Creates a unique paragraph style from the current paragraph formatting.",
                    "根据当前段落格式创建唯一的段落样式。")
            }
            Text {
                Layout.fillWidth: true
                visible: styleCreationDialog.problem !== ""
                text: styleCreationDialog.problem
                wrapMode: Text.WordWrap
                color: LmTheme.error
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                spacing: LmTheme.spacing
                LmButton {
                    id: styleCreationAccept
                    objectName: "paragraphStyleCreationAccept"
                    text: LmTheme.tr("Create", "创建")
                    enabled: !styleCreationDialog.waiting &&
                             styleCreationDialog.requestEpoch ===
                                 documentSession.documentEpoch &&
                             styleCreationDialog.requestContextGeneration ===
                                 documentSession.textContextGeneration &&
                             documentSession.paragraphStyleCreationAvailable &&
                             styleCreationName.text.length > 0 &&
                             styleCreationName.text ===
                                 styleCreationName.text.trim() &&
                             documentSession.paragraphStyles.indexOf(
                                 styleCreationName.text) < 0 &&
                             !styleCreationName.inputMethodComposing
                    onClicked: styleCreationDialog.submit()
                }
                LmButton {
                    objectName: "paragraphStyleCreationCancel"
                    text: LmTheme.tr("Cancel", "取消")
                    enabled: !styleCreationDialog.waiting
                    onClicked: styleCreationDialog.close()
                }
            }
        }
    }
    LmDialog {
        id: styleDeletionDialog
        objectName: "paragraphStyleDeletionDialog"
        anchors.centerIn: parent
        property double requestEpoch: -1
        property double requestCatalogueGeneration: -1
        property string styleName: ""
        property bool waiting: false
        property string problem: ""
        title: LmTheme.tr("Delete Style", "删除样式")
        width: Math.min(460, root.width - 32)
        standardButtons: Dialog.NoButton
        closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape
        onOpened: styleDeletionCancel.forceActiveFocus()
        onClosed: root.restoreSaveAsFocus()
        function submit() {
            if (!styleDeletionAccept.enabled) return
            problem = ""
            waiting = documentSession.deleteParagraphStyle(
                        styleName, requestCatalogueGeneration, requestEpoch)
            if (!waiting) problem = documentSession.paragraphStyleDeletionError
        }
        ColumnLayout {
            width: parent.width
            spacing: LmTheme.spacing
            Text {
                Layout.fillWidth: true
                text: LmTheme.tr(
                    "Delete paragraph style “%1”? Paragraphs using it may be reassigned to another style.",
                    "删除段落样式“%1”？使用它的段落可能会被重新指定为其他样式。")
                    .arg(styleDeletionDialog.styleName)
                color: LmTheme.text; wrapMode: Text.WordWrap
            }
            Text {
                Layout.fillWidth: true
                visible: styleDeletionDialog.problem !== ""
                text: styleDeletionDialog.problem
                color: LmTheme.error; wrapMode: Text.WordWrap
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                spacing: LmTheme.spacing
                LmButton {
                    id: styleDeletionAccept
                    objectName: "paragraphStyleDeletionAccept"
                    text: LmTheme.tr("Delete", "删除")
                    destructive: true
                    enabled: !styleDeletionDialog.waiting &&
                             styleDeletionDialog.requestEpoch ===
                                 documentSession.documentEpoch &&
                             styleDeletionDialog.requestCatalogueGeneration ===
                                 documentSession.paragraphStyleCatalogueGeneration &&
                             documentSession.paragraphStyleDeletionAvailable &&
                             documentSession.paragraphStyles.indexOf(
                                 styleDeletionDialog.styleName) >= 0
                    onClicked: styleDeletionDialog.submit()
                }
                LmButton {
                    id: styleDeletionCancel
                    objectName: "paragraphStyleDeletionCancel"
                    text: LmTheme.tr("Cancel", "取消")
                    enabled: !styleDeletionDialog.waiting
                    onClicked: styleDeletionDialog.close()
                }
            }
        }
    }
    LmDialog {
        id: referenceDialog; objectName: "referenceInsertionDialog"; anchors.centerIn: parent
        property double requestEpoch: -1
        property double requestContextGeneration: -1
        property bool waiting: false
        property string problem: ""
        title: LmTheme.tr("Cross-reference", "交叉引用")
        width: Math.min(460, root.width - 32); standardButtons: Dialog.NoButton
        closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape
        onOpened: { referenceTarget.forceActiveFocus(); referenceTarget.selectAll() }
        onClosed: root.restoreSaveAsFocus()
        function submit() {
            if (!referenceAccept.enabled) return
            problem = ""
            waiting = documentSession.insertReference(referenceTarget.text,
                                                        requestEpoch,
                                                        requestContextGeneration)
            if (!waiting) problem = documentSession.referenceInsertionError
        }
        Shortcut {
            sequences: ["Return", "Enter"]
            enabled: referenceDialog.visible && referenceAccept.enabled
                     && root.activeFocusItem === referenceTarget
            onActivated: referenceDialog.submit()
        }
        ColumnLayout {
            width: parent.width; spacing: LmTheme.spacing
            Text { text: LmTheme.tr("Bookmark:", "书签："); color: LmTheme.text }
            TextField {
                id: referenceTarget; objectName: "referenceInsertionTarget"
                Layout.fillWidth: true; enabled: !referenceDialog.waiting
                maximumLength: 1024; selectByMouse: true
                Accessible.name: LmTheme.tr("Cross-reference bookmark", "交叉引用书签")
                Accessible.description: LmTheme.tr("Exact name of an existing bookmark. Inserts its page number.", "现有书签的准确名称。插入其页码。")
            }
            Text {
                Layout.fillWidth: true
                text: LmTheme.tr("Reference format: page number", "引用格式：页码")
                color: LmTheme.muted; wrapMode: Text.WordWrap
            }
            Text { Layout.fillWidth: true; visible: referenceDialog.problem !== ""; text: referenceDialog.problem; wrapMode: Text.WordWrap; color: LmTheme.error }
            RowLayout {
                Layout.alignment: Qt.AlignRight; spacing: LmTheme.spacing
                LmButton {
                    id: referenceAccept; objectName: "referenceInsertionAccept"; text: LmTheme.tr("Insert", "插入")
                    enabled: !referenceDialog.waiting
                             && referenceDialog.requestEpoch === documentSession.documentEpoch
                             && referenceDialog.requestContextGeneration === documentSession.textContextGeneration
                             && documentSession.referenceInsertionAvailable
                             && referenceTarget.text.length > 0
                             && !referenceTarget.inputMethodComposing
                    onClicked: referenceDialog.submit()
                }
                LmButton { objectName: "referenceInsertionCancel"; text: LmTheme.tr("Cancel", "取消"); enabled: !referenceDialog.waiting; onClicked: referenceDialog.close() }
            }
        }
    }
    LmDialog {
        id: specialDialog; objectName: "specialCharacterDialog"; anchors.centerIn: parent
        property double requestEpoch: -1
        property double requestContextGeneration: -1
        property bool waiting: false
        property string problem: ""
        readonly property string selectedFont: specialCharacterFont.currentIndex > 0
                                               ? specialCharacterFont.currentText : ""
        title: LmTheme.tr("Special Character", "特殊字符")
        width: Math.min(520, root.width - 32); standardButtons: Dialog.NoButton
        closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape
        onOpened: specialCharacterText.forceActiveFocus()
        onClosed: root.restoreSaveAsFocus()
        function submit() {
            if (!specialCharacterAccept.enabled) return
            problem = ""
            waiting = documentSession.insertSpecialCharacter(
                        specialCharacterText.text, selectedFont,
                        requestEpoch, requestContextGeneration)
            if (!waiting) problem = documentSession.specialCharacterError
        }
        function appendSymbol(symbol) {
            const start = Math.min(specialCharacterText.selectionStart,
                                   specialCharacterText.selectionEnd)
            const end = Math.max(specialCharacterText.selectionStart,
                                 specialCharacterText.selectionEnd)
            specialCharacterText.remove(start, end)
            specialCharacterText.insert(start, symbol)
            specialCharacterText.cursorPosition = start + symbol.length
            specialCharacterText.forceActiveFocus()
        }
        Shortcut {
            sequences: ["Return", "Enter"]
            enabled: specialCharacterDialog.visible && specialCharacterAccept.enabled
                     && root.activeFocusItem === specialCharacterText
            onActivated: specialCharacterDialog.submit()
        }
        ColumnLayout {
            width: parent.width; spacing: LmTheme.spacing
            Text {
                Layout.fillWidth: true; color: LmTheme.muted; wrapMode: Text.WordWrap
                text: LmTheme.tr("Insert one or more Unicode characters. This bounded selector uses Writer's typed insertion contract; it is not the complete LibreOffice character map.", "插入一个或多个 Unicode 字符。此有界选择器使用 Writer 的类型化插入契约，尚不是 LibreOffice 完整字符映射表。")
            }
            Text { text: LmTheme.tr("Characters:", "字符："); color: LmTheme.text }
            TextField {
                id: specialCharacterText; objectName: "specialCharacterText"
                Layout.fillWidth: true; enabled: !specialCharacterDialog.waiting
                maximumLength: 64; selectByMouse: true
                Accessible.name: LmTheme.tr("Special characters", "特殊字符")
                Accessible.description: LmTheme.tr("Unicode characters to insert at the current Writer selection", "在当前 Writer 选区插入的 Unicode 字符")
            }
            Text { text: LmTheme.tr("Common characters:", "常用字符："); color: LmTheme.text }
            Flow {
                Layout.fillWidth: true; spacing: 4
                Repeater {
                    model: ["Ω", "✓", "©", "®", "€", "£", "¥", "±", "×", "÷", "←", "→"]
                    delegate: LmButton {
                        required property string modelData
                        required property int index
                        objectName: "specialCharacterQuick-" + index
                        text: modelData
                        enabled: !specialCharacterDialog.waiting
                                 && specialCharacterText.text.length + modelData.length <= 64
                        Accessible.name: LmTheme.tr("Add character ", "添加字符 ") + modelData
                        onClicked: specialCharacterDialog.appendSymbol(modelData)
                    }
                }
            }
            Text { text: LmTheme.tr("Font for inserted characters:", "插入字符的字体："); color: LmTheme.text }
            ComboBox {
                id: specialCharacterFont; objectName: "specialCharacterFont"
                Layout.fillWidth: true; enabled: !specialCharacterDialog.waiting
                model: [LmTheme.tr("Keep current formatting", "保留当前格式")].concat(documentSession.fontFamilies)
                Accessible.name: LmTheme.tr("Special-character font", "特殊字符字体")
                Accessible.description: LmTheme.tr("Keep the current formatting or apply an available document font only to the inserted characters", "保留当前格式，或仅对插入字符应用可用的文档字体")
            }
            Text {
                Layout.fillWidth: true; visible: specialCharacterDialog.problem !== ""
                text: specialCharacterDialog.problem; wrapMode: Text.WordWrap
                color: LmTheme.error
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight; spacing: LmTheme.spacing
                LmButton {
                    id: specialCharacterAccept; objectName: "specialCharacterAccept"
                    text: LmTheme.tr("Insert", "插入")
                    enabled: !specialCharacterDialog.waiting
                             && specialCharacterDialog.requestEpoch === documentSession.documentEpoch
                             && specialCharacterDialog.requestContextGeneration === documentSession.textContextGeneration
                             && documentSession.specialCharacterAvailable
                             && specialCharacterText.text.length > 0
                             && !specialCharacterText.inputMethodComposing
                    onClicked: specialCharacterDialog.submit()
                }
                LmButton {
                    objectName: "specialCharacterCancel"; text: LmTheme.tr("Cancel", "取消")
                    enabled: !specialCharacterDialog.waiting
                    onClicked: specialCharacterDialog.close()
                }
            }
        }
    }
    LmDialog {
        id: tocDialog; objectName: "tableOfContentsDialog"; anchors.centerIn: parent
        property double requestEpoch: -1
        property double requestContextGeneration: -1
        property bool waiting: false
        property string problem: ""
        title: LmTheme.tr("Table of Contents", "目录")
        width: Math.min(520, root.width - 32); standardButtons: Dialog.NoButton
        closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape
        onOpened: tableOfContentsAccept.forceActiveFocus()
        onClosed: root.restoreSaveAsFocus()
        function submit() {
            if (!tableOfContentsAccept.enabled) return
            problem = ""
            waiting = documentSession.insertTableOfContents(
                        requestEpoch, requestContextGeneration)
            if (!waiting) problem = documentSession.tableOfContentsError
        }
        Shortcut {
            sequences: ["Return", "Enter"]
            enabled: tableOfContentsDialog.visible && tableOfContentsAccept.enabled
                     && root.activeFocusItem === tableOfContentsAccept
            onActivated: tableOfContentsDialog.submit()
        }
        ColumnLayout {
            width: parent.width; spacing: LmTheme.spacing
            Text {
                Layout.fillWidth: true; color: LmTheme.text; wrapMode: Text.WordWrap
                text: LmTheme.tr("Insert Writer's default table of contents from heading levels 1–10 at the current text cursor.", "在当前文本光标处插入 Writer 默认目录，收集 1–10 级标题。")
            }
            Text {
                Layout.fillWidth: true; color: LmTheme.muted; wrapMode: Text.WordWrap
                text: LmTheme.tr("The generated table is protected from direct edits. Advanced index options are not part of this bounded version.", "生成的目录受保护，不能直接编辑。此有界版本尚不包含高级索引选项。")
            }
            Text {
                Layout.fillWidth: true; visible: tableOfContentsDialog.problem !== ""
                text: tableOfContentsDialog.problem; wrapMode: Text.WordWrap
                color: LmTheme.error
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight; spacing: LmTheme.spacing
                LmButton {
                    id: tableOfContentsAccept; objectName: "tableOfContentsAccept"
                    text: LmTheme.tr("Insert", "插入")
                    enabled: !tableOfContentsDialog.waiting
                             && tableOfContentsDialog.requestEpoch === documentSession.documentEpoch
                             && tableOfContentsDialog.requestContextGeneration === documentSession.textContextGeneration
                             && documentSession.tableOfContentsAvailable
                    Accessible.name: LmTheme.tr("Insert default table of contents", "插入默认目录")
                    Accessible.description: LmTheme.tr("Insert a protected Writer table of contents from heading levels 1–10", "插入收集 1–10 级标题的受保护 Writer 目录")
                    onClicked: tableOfContentsDialog.submit()
                }
                LmButton {
                    objectName: "tableOfContentsCancel"
                    text: LmTheme.tr("Cancel", "取消")
                    enabled: !tableOfContentsDialog.waiting
                    onClicked: tableOfContentsDialog.close()
                }
            }
        }
    }
    LmDialog {
        id: tocEditDialog; objectName: "tableOfContentsEditDialog"; anchors.centerIn: parent
        property double requestEpoch: -1
        property double requestContextGeneration: -1
        property bool waiting: false
        property string problem: ""
        title: qsTr("Edit Table of Contents")
        width: Math.min(520, root.width - 32); standardButtons: Dialog.NoButton
        closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape
        // The context menu finishes closing after this dialog opens. Defer
        // focus so the menu cannot reclaim it from the title field.
        onOpened: Qt.callLater(function() { tocEditTitle.forceActiveFocus() })
        onClosed: root.restoreSaveAsFocus()
        function submit() {
            if (!tocEditAccept.enabled) return
            problem = ""
            waiting = documentSession.editTableOfContents(
                        tocEditTitle.text.trim(), requestEpoch,
                        requestContextGeneration)
            if (!waiting) problem = documentSession.tableOfContentsEditError
        }
        Shortcut {
            sequences: ["Ctrl+Return", "Ctrl+Enter"]
            enabled: tocEditDialog.visible && tocEditAccept.enabled
                     && root.activeFocusItem === tocEditTitle
            onActivated: tocEditDialog.submit()
        }
        ColumnLayout {
            width: parent.width; spacing: LmTheme.spacing
            Text { text: qsTr("New title:"); color: LmTheme.text }
            TextField {
                id: tocEditTitle; objectName: "tableOfContentsEditTitle"
                Layout.fillWidth: true; enabled: !tocEditDialog.waiting
                maximumLength: 256; selectByMouse: true
                Accessible.name: qsTr("Table of contents title")
                Accessible.description: qsTr("Enter a new title for the current table of contents")
            }
            Text {
                Layout.fillWidth: true; color: LmTheme.muted; wrapMode: Text.WordWrap
                text: qsTr("This bounded workflow changes only the current table of contents title. Advanced index options remain available in LibreOffice's full dialog.")
            }
            Text {
                Layout.fillWidth: true; visible: tocEditDialog.problem !== ""
                text: tocEditDialog.problem; wrapMode: Text.WordWrap
                color: LmTheme.error
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight; spacing: LmTheme.spacing
                LmButton {
                    id: tocEditAccept; objectName: "tableOfContentsEditAccept"
                    text: qsTr("Apply")
                    enabled: !tocEditDialog.waiting
                             && tocEditDialog.requestEpoch === documentSession.documentEpoch
                             && tocEditDialog.requestContextGeneration === documentSession.textContextGeneration
                             && documentSession.tableOfContentsEditAvailable
                             && tocEditTitle.text.trim().length > 0
                             && !tocEditTitle.inputMethodComposing
                    Accessible.name: qsTr("Apply table of contents title")
                    Accessible.description: qsTr("Change the title of the current table of contents")
                    onClicked: tocEditDialog.submit()
                }
                LmButton {
                    objectName: "tableOfContentsEditCancel"
                    text: qsTr("Cancel")
                    enabled: !tocEditDialog.waiting
                    onClicked: tocEditDialog.close()
                }
            }
        }
    }
    LmDialog {
        id: commentDialog; objectName: "commentInsertionDialog"; anchors.centerIn: parent
        property double requestEpoch: -1
        property double requestContextGeneration: -1
        property bool waiting: false
        property string problem: ""
        title: LmTheme.tr("Comment", "批注")
        width: Math.min(520, root.width - 32); standardButtons: Dialog.NoButton
        closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape
        onOpened: commentText.forceActiveFocus()
        onClosed: root.restoreSaveAsFocus()
        function submit() {
            if (!commentAccept.enabled) return
            problem = ""
            waiting = documentSession.insertComment(commentText.text,
                                                      commentAuthor.text,
                                                      requestEpoch,
                                                      requestContextGeneration)
            if (!waiting) problem = documentSession.commentInsertionError
        }
        Shortcut {
            sequences: ["Ctrl+Return", "Ctrl+Enter"]
            enabled: commentDialog.visible && commentAccept.enabled
                     && (root.activeFocusItem === commentText || root.activeFocusItem === commentAuthor)
            onActivated: commentDialog.submit()
        }
        ColumnLayout {
            width: parent.width; spacing: LmTheme.spacing
            Text { text: LmTheme.tr("Comment text:", "批注内容："); color: LmTheme.text }
            ScrollView {
                Layout.fillWidth: true; Layout.preferredHeight: 150
                TextArea {
                    id: commentText; objectName: "commentInsertionText"
                    enabled: !commentDialog.waiting
                    selectByMouse: true; wrapMode: TextEdit.Wrap
                    KeyNavigation.tab: commentAuthor
                    Keys.onTabPressed: function(event) {
                        commentAuthor.forceActiveFocus()
                        event.accepted = true
                    }
                    Accessible.name: LmTheme.tr("Comment text", "批注内容")
                    Accessible.description: LmTheme.tr("Text stored in the Writer comment", "存储在 Writer 批注中的文字")
                }
            }
            Text { text: LmTheme.tr("Author:", "作者："); color: LmTheme.text }
            TextField {
                id: commentAuthor; objectName: "commentInsertionAuthor"
                Layout.fillWidth: true; enabled: !commentDialog.waiting
                maximumLength: 1024; selectByMouse: true
                KeyNavigation.backtab: commentText
                KeyNavigation.tab: commentAccept
                Accessible.name: LmTheme.tr("Comment author", "批注作者")
                Accessible.description: LmTheme.tr("Author stored with the comment", "与批注一同存储的作者")
            }
            Text { Layout.fillWidth: true; visible: commentDialog.problem !== ""; text: commentDialog.problem; wrapMode: Text.WordWrap; color: LmTheme.error }
            RowLayout {
                Layout.alignment: Qt.AlignRight; spacing: LmTheme.spacing
                LmButton {
                    id: commentAccept; objectName: "commentInsertionAccept"; text: LmTheme.tr("Insert", "插入")
                    enabled: !commentDialog.waiting
                             && commentDialog.requestEpoch === documentSession.documentEpoch
                             && commentDialog.requestContextGeneration === documentSession.textContextGeneration
                             && documentSession.commentInsertionAvailable
                             && commentText.text.trim().length > 0
                             && commentAuthor.text.trim().length > 0
                             && !commentText.inputMethodComposing
                             && !commentAuthor.inputMethodComposing
                    onClicked: commentDialog.submit()
                }
                LmButton { objectName: "commentInsertionCancel"; text: LmTheme.tr("Cancel", "取消"); enabled: !commentDialog.waiting; onClicked: commentDialog.close() }
            }
        }
    }
    LmDialog {
        id: hyperlinkDialog; objectName: "hyperlinkInsertionDialog"; anchors.centerIn: parent
        property double requestEpoch: -1
        property double requestContextGeneration: -1
        property bool selectionLocked: false
        property bool waiting: false
        property string problem: ""
        title: LmTheme.tr("Hyperlink", "超链接")
        width: Math.min(500, root.width - 32); standardButtons: Dialog.NoButton
        closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape
        onOpened: {
            if (selectionLocked) hyperlinkUrl.forceActiveFocus()
            else { hyperlinkText.forceActiveFocus(); hyperlinkText.selectAll() }
        }
        onClosed: root.restoreSaveAsFocus()
        function submit() {
            if (!hyperlinkAccept.enabled) return
            problem = ""
            waiting = documentSession.insertHyperlink(hyperlinkText.text, hyperlinkUrl.text,
                                                       requestEpoch, requestContextGeneration)
            if (!waiting) problem = documentSession.hyperlinkInsertionError
        }
        Shortcut {
            sequences: ["Return", "Enter"]
            enabled: hyperlinkDialog.visible && hyperlinkAccept.enabled
                     && (root.activeFocusItem === hyperlinkText || root.activeFocusItem === hyperlinkUrl)
            onActivated: hyperlinkDialog.submit()
        }
        ColumnLayout {
            width: parent.width; spacing: LmTheme.spacing
            Text { text: LmTheme.tr("Text:", "文字："); color: LmTheme.text }
            TextField {
                id: hyperlinkText; objectName: "hyperlinkInsertionText"
                Layout.fillWidth: true; enabled: !hyperlinkDialog.waiting
                readOnly: hyperlinkDialog.selectionLocked
                maximumLength: 32768; selectByMouse: true
                Accessible.name: LmTheme.tr("Hyperlink text", "超链接文字")
                Accessible.description: hyperlinkDialog.selectionLocked
                    ? LmTheme.tr("The current selected text is preserved", "保留当前选中的文字")
                    : LmTheme.tr("Text shown in the document", "文档中显示的文字")
            }
            Text { text: LmTheme.tr("URL:", "网址："); color: LmTheme.text }
            TextField {
                id: hyperlinkUrl; objectName: "hyperlinkInsertionUrl"
                Layout.fillWidth: true; enabled: !hyperlinkDialog.waiting
                maximumLength: 8192; selectByMouse: true
                Accessible.name: LmTheme.tr("Hyperlink URL", "超链接网址")
                Accessible.description: LmTheme.tr("A complete http or https web address", "完整的 http 或 https 网页地址")
            }
            Text { Layout.fillWidth: true; visible: hyperlinkDialog.problem !== ""; text: hyperlinkDialog.problem; wrapMode: Text.WordWrap; color: LmTheme.error }
            RowLayout {
                Layout.alignment: Qt.AlignRight; spacing: LmTheme.spacing
                LmButton {
                    id: hyperlinkAccept; objectName: "hyperlinkInsertionAccept"; text: LmTheme.tr("Insert", "插入")
                    enabled: !hyperlinkDialog.waiting
                             && hyperlinkDialog.requestEpoch === documentSession.documentEpoch
                             && hyperlinkDialog.requestContextGeneration === documentSession.textContextGeneration
                             && documentSession.hyperlinkInsertionAvailable
                             && hyperlinkText.text.length > 0 && hyperlinkUrl.text.length > 0
                             && !hyperlinkText.inputMethodComposing && !hyperlinkUrl.inputMethodComposing
                    onClicked: hyperlinkDialog.submit()
                }
                LmButton { objectName: "hyperlinkInsertionCancel"; text: LmTheme.tr("Cancel", "取消"); enabled: !hyperlinkDialog.waiting; onClicked: hyperlinkDialog.close() }
            }
        }
    }
    LmDialog {
        id: tableDialog; objectName: "tableInsertionDialog"; anchors.centerIn: parent
        property double requestEpoch: -1
        readonly property bool dimensionsValid: tableRows.contentItem.acceptableInput
                                               && tableColumns.contentItem.acceptableInput
                                               && !tableRows.inputMethodComposing && !tableColumns.inputMethodComposing
                                               && tableRows.value * tableColumns.value <= 256
        title: LmTheme.tr("Insert Table", "插入表格")
        width: Math.min(480, root.width - 32); standardButtons: Dialog.NoButton
        onOpened: tableColumns.forceActiveFocus()
        onClosed: root.restoreSaveAsFocus()
        onAccepted: documentSession.insertTable(tableRows.value, tableColumns.value, requestEpoch)
        // Native inserttable.ui makes Insert the default action. SpinBox live
        // values and acceptableInput prevent Return from dispatching old text.
        Shortcut {
            sequences: ["Return", "Enter"]
            enabled: tableDialog.visible && tableAccept.enabled
                     && (root.activeFocusItem === tableColumns.contentItem || root.activeFocusItem === tableRows.contentItem)
            onActivated: tableAccept.click()
        }
        // Writer25.8.3.2 inserttable.ui: Columns then Rows, both default2,
        // Insert/Cancel. Local bounded basic slice, not full native dialog parity.
        ColumnLayout {
            width: parent.width; spacing: LmTheme.spacing
            GridLayout {
                Layout.fillWidth: true; columns: tableDialog.width >= 450 ? 4 : 2
                columnSpacing: LmTheme.spacing; rowSpacing: LmTheme.spacing
                Text { text: LmTheme.tr("Columns:", "列数："); color: LmTheme.text }
                SpinBox {
                    id: tableColumns; objectName: "tableInsertionColumns"
                    from: 1; to: 32; value: 2; editable: true; live: true
                    Layout.preferredWidth: 110; implicitHeight: LmTheme.controlHeight
                    palette.text: LmTheme.text; palette.buttonText: LmTheme.text
                    palette.base: LmTheme.surface; palette.button: LmTheme.elevated
                    palette.highlight: LmTheme.accent; palette.highlightedText: LmTheme.onAccent
                    palette.mid: LmTheme.border
                    Accessible.name: LmTheme.tr("Columns", "列数")
                    Accessible.description: LmTheme.tr("1 to 32 columns", "1 到 32 列")
                }
                Text { text: LmTheme.tr("Rows:", "行数："); color: LmTheme.text }
                SpinBox {
                    id: tableRows; objectName: "tableInsertionRows"
                    from: 1; to: 32; value: 2; editable: true; live: true
                    Layout.preferredWidth: 110; implicitHeight: LmTheme.controlHeight
                    palette.text: LmTheme.text; palette.buttonText: LmTheme.text
                    palette.base: LmTheme.surface; palette.button: LmTheme.elevated
                    palette.highlight: LmTheme.accent; palette.highlightedText: LmTheme.onAccent
                    palette.mid: LmTheme.border
                    Accessible.name: LmTheme.tr("Rows", "行数")
                    Accessible.description: LmTheme.tr("1 to 32 rows", "1 到 32 行")
                }
            }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                color: tableDialog.dimensionsValid ? LmTheme.muted : LmTheme.error
                text: LmTheme.tr("Basic table: at most 256 cells. Name, styles and header settings are not yet implemented.", "基本表格：最多 256 个单元格。名称、样式和表头设置尚未实现。")
            }
            Flow {
                Layout.fillWidth: true; spacing: LmTheme.spacing
                LmButton {
                    id: tableAccept; objectName: "tableInsertionAccept"; text: LmTheme.tr("Insert", "插入")
                    enabled: tableDialog.dimensionsValid && documentSession.tableInsertionAvailable && tableDialog.requestEpoch === documentSession.documentEpoch
                    Keys.onReturnPressed: if (enabled) clicked()
                    Keys.onEnterPressed: if (enabled) clicked()
                    onClicked: tableDialog.accept()
                }
                LmButton { objectName: "tableInsertionCancel"; text: LmTheme.tr("Cancel", "取消"); onClicked: tableDialog.reject() }
            }
        }
    }
    LmDialog {
        id: splitCellDialog
        objectName: "splitTableCellDialog"
        anchors.centerIn: parent
        property double requestEpoch: -1
        property double requestContextGeneration: -1
        property bool waiting: false
        property string problem: ""
        title: LmTheme.tr("Split Cells", "拆分单元格")
        width: Math.min(430, root.width - 32)
        standardButtons: Dialog.NoButton
        closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape
        onOpened: splitCellAmount.contentItem.forceActiveFocus()
        onClosed: {
            waiting = false
            problem = ""
            root.restoreSaveAsFocus()
        }
        function submit() {
            if (!splitCellAccept.enabled) return
            waiting = documentSession.splitTableCell(
                splitCellAmount.value, splitCellHorizontal.checked,
                splitCellProportional.checked, requestEpoch,
                requestContextGeneration)
            if (!waiting) problem = documentSession.splitTableCellError
        }
        Shortcut {
            sequences: ["Return", "Enter"]
            enabled: splitCellDialog.visible && splitCellAccept.enabled
                     && root.activeFocusItem === splitCellAmount.contentItem
            onActivated: splitCellDialog.submit()
        }
        ColumnLayout {
            width: parent.width
            spacing: LmTheme.spacing
            RowLayout {
                Layout.fillWidth: true
                Text {
                    text: LmTheme.tr("Split cell into:", "拆分为：")
                    color: LmTheme.text
                }
                SpinBox {
                    id: splitCellAmount
                    objectName: "splitTableCellAmount"
                    from: 2; to: 20; value: 2
                    editable: true; live: true
                    enabled: !splitCellDialog.waiting
                    Layout.preferredWidth: 120
                    implicitHeight: LmTheme.controlHeight
                    palette.text: LmTheme.text
                    palette.buttonText: LmTheme.text
                    palette.base: LmTheme.surface
                    palette.button: LmTheme.elevated
                    palette.highlight: LmTheme.accent
                    palette.highlightedText: LmTheme.onAccent
                    palette.mid: LmTheme.border
                    Accessible.name: LmTheme.tr("Number of cells", "单元格数量")
                    Accessible.description: LmTheme.tr("2 to 20 cells", "2 到 20 个单元格")
                }
            }
            Text {
                text: LmTheme.tr("Direction", "方向")
                color: LmTheme.text
                font.bold: true
            }
            ButtonGroup { id: splitCellDirection }
            RadioButton {
                id: splitCellHorizontal
                objectName: "splitTableCellHorizontal"
                text: LmTheme.tr("Horizontally", "水平")
                checked: true
                enabled: !splitCellDialog.waiting
                ButtonGroup.group: splitCellDirection
                Accessible.name: text
            }
            RadioButton {
                id: splitCellVertical
                objectName: "splitTableCellVertical"
                text: LmTheme.tr("Vertically", "垂直")
                enabled: !splitCellDialog.waiting
                ButtonGroup.group: splitCellDirection
                Accessible.name: text
                onCheckedChanged: if (checked) splitCellProportional.checked = false
            }
            CheckBox {
                id: splitCellProportional
                objectName: "splitTableCellProportional"
                text: LmTheme.tr("Into equal proportions", "按相同比例")
                enabled: splitCellHorizontal.checked && !splitCellDialog.waiting
                Accessible.name: text
            }
            Text {
                Layout.fillWidth: true
                visible: splitCellDialog.problem !== ""
                text: splitCellDialog.problem
                wrapMode: Text.WordWrap
                color: LmTheme.error
            }
            Flow {
                Layout.fillWidth: true
                spacing: LmTheme.spacing
                LmButton {
                    id: splitCellAccept
                    objectName: "splitTableCellAccept"
                    text: LmTheme.tr("OK", "确定")
                    enabled: !splitCellDialog.waiting
                             && splitCellAmount.contentItem.acceptableInput
                             && !splitCellAmount.inputMethodComposing
                             && splitCellDialog.requestEpoch === documentSession.documentEpoch
                             && splitCellDialog.requestContextGeneration === documentSession.tableContextGeneration
                             && documentSession.splitTableCellAvailable
                    onClicked: splitCellDialog.submit()
                }
                LmButton {
                    objectName: "splitTableCellCancel"
                    text: LmTheme.tr("Cancel", "取消")
                    enabled: !splitCellDialog.waiting
                    onClicked: splitCellDialog.close()
                }
            }
        }
    }
    LmDialog {
        id: textToTablePopup
        objectName: "textToTableDialog"
        anchors.centerIn: parent
        property double requestEpoch: -1
        property double requestContextGeneration: -1
        property double requestSelectionTicket: 0
        property bool preparing: false
        property bool waiting: false
        property string problem: ""
        title: qsTr("Convert Text to Table")
        width: Math.min(470, root.width - 32)
        standardButtons: Dialog.NoButton
        closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape
        onOpened: textToTableTabs.forceActiveFocus()
        onClosed: {
            preparing = false
            waiting = false
            problem = ""
            requestSelectionTicket = 0
            root.restoreSaveAsFocus()
        }
        function submit() {
            if (!textToTableAccept.enabled) return
            problem = ""
            waiting = documentSession.convertTextToTable(
                requestEpoch, requestContextGeneration,
                requestSelectionTicket)
            if (!waiting) problem = documentSession.textToTableError
        }
        Shortcut {
            sequences: ["Return", "Enter"]
            enabled: textToTablePopup.visible && textToTableAccept.enabled
                     && root.activeFocusItem === textToTableTabs
            onActivated: textToTablePopup.submit()
        }
        ColumnLayout {
            width: parent.width
            spacing: LmTheme.spacing
            Text {
                text: qsTr("Separate Text At")
                color: LmTheme.text
                font.bold: true
            }
            RadioButton {
                id: textToTableTabs
                objectName: "textToTableTabs"
                text: qsTr("Tabs")
                checked: true
                enabled: !textToTablePopup.waiting
                KeyNavigation.tab: textToTableAccept
                KeyNavigation.backtab: textToTableCancel
                Accessible.name: qsTr("Tabs")
                Accessible.description: qsTr("Use tabs to separate table cells")
            }
            Text {
                objectName: "textToTableFixedOptions"
                Layout.fillWidth: true
                text: qsTr("Tabs separate the selected text into table cells.")
                wrapMode: Text.WordWrap
                color: LmTheme.muted
                font.pixelSize: LmTheme.smallSize
                Accessible.name: text
            }
            Text {
                Layout.fillWidth: true
                visible: textToTablePopup.problem !== ""
                text: textToTablePopup.problem
                wrapMode: Text.WordWrap
                color: LmTheme.error
            }
            Flow {
                Layout.fillWidth: true
                spacing: LmTheme.spacing
                LmButton {
                    id: textToTableAccept
                    objectName: "textToTableAccept"
                    text: qsTr("Convert")
                    enabled: !textToTablePopup.waiting
                             && !documentSession.textToTablePending
                             && textToTablePopup.requestSelectionTicket > 0
                             && textToTablePopup.requestEpoch ===
                                documentSession.documentEpoch
                             && textToTablePopup.requestContextGeneration ===
                                documentSession.textContextGeneration
                             && documentSession.textToTableAvailable
                    KeyNavigation.tab: textToTableCancel
                    KeyNavigation.backtab: textToTableTabs
                    Accessible.name: qsTr("Convert text to table")
                    Accessible.description: qsTr("Convert the selected tab-separated Writer text to a table")
                    onClicked: textToTablePopup.submit()
                }
                LmButton {
                    id: textToTableCancel
                    objectName: "textToTableCancel"
                    text: qsTr("Cancel")
                    enabled: !textToTablePopup.waiting
                    KeyNavigation.tab: textToTableTabs
                    KeyNavigation.backtab: textToTableAccept
                    onClicked: textToTablePopup.close()
                }
            }
        }
    }
    LmDialog {
        id: sortPopup
        objectName: "sortDialog"
        anchors.centerIn: parent
        property string mode: "text"
        property double requestEpoch: -1
        property double requestContextGeneration: -1
        property double requestSelectionTicket: 0
        property bool preparing: false
        property bool waiting: false
        property string problem: ""
        title: qsTr("Sort")
        width: Math.min(440, root.width - 32)
        standardButtons: Dialog.NoButton
        closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape
        onOpened: sortAscending.forceActiveFocus()
        onClosed: {
            preparing = false
            waiting = false
            problem = ""
            requestSelectionTicket = 0
            root.restoreSaveAsFocus()
        }
        function submit() {
            if (!sortAccept.enabled) return
            problem = ""
            waiting = documentSession.sortSelection(
                mode, sortDescending.checked, requestEpoch,
                requestContextGeneration, requestSelectionTicket)
            if (!waiting) problem = documentSession.sortError
        }
        Shortcut {
            sequences: ["Return", "Enter"]
            enabled: sortPopup.visible && sortAccept.enabled
                     && (root.activeFocusItem === sortAscending
                         || root.activeFocusItem === sortDescending)
            onActivated: sortPopup.submit()
        }
        ColumnLayout {
            width: parent.width
            spacing: LmTheme.spacing
            Text {
                Layout.fillWidth: true
                text: sortPopup.mode === "table"
                      ? qsTr("Sort the selected table rows by the first column.")
                      : qsTr("Sort the selected paragraphs by their text.")
                wrapMode: Text.WordWrap
                color: LmTheme.text
                Accessible.name: text
            }
            ButtonGroup { id: sortDirection }
            RadioButton {
                id: sortAscending
                objectName: "sortAscending"
                text: qsTr("Ascending")
                checked: true
                enabled: !sortPopup.waiting
                ButtonGroup.group: sortDirection
                KeyNavigation.tab: sortDescending
                KeyNavigation.backtab: sortCancel
                Accessible.name: qsTr("Ascending sort order")
            }
            RadioButton {
                id: sortDescending
                objectName: "sortDescending"
                text: qsTr("Descending")
                enabled: !sortPopup.waiting
                ButtonGroup.group: sortDirection
                KeyNavigation.tab: sortAccept
                KeyNavigation.backtab: sortAscending
                Accessible.name: qsTr("Descending sort order")
            }
            Text {
                Layout.fillWidth: true
                text: qsTr("Basic Sort uses the official first-key alphanumeric, case-insensitive row defaults. Advanced Sort options remain unavailable.")
                wrapMode: Text.WordWrap
                color: LmTheme.muted
                font.pixelSize: LmTheme.smallSize
                Accessible.name: text
            }
            Text {
                Layout.fillWidth: true
                visible: sortPopup.problem !== ""
                text: sortPopup.problem
                wrapMode: Text.WordWrap
                color: LmTheme.error
                Accessible.name: text
            }
            Flow {
                Layout.fillWidth: true
                spacing: LmTheme.spacing
                LmButton {
                    id: sortAccept
                    objectName: "sortAccept"
                    text: qsTr("Sort")
                    enabled: !sortPopup.waiting && !documentSession.sortPending
                             && sortPopup.requestSelectionTicket > 0
                             && sortPopup.requestEpoch ===
                                documentSession.documentEpoch
                             && sortPopup.requestContextGeneration ===
                                documentSession.textContextGeneration
                             && (sortPopup.mode === "table"
                                 ? documentSession.tableSortAvailable
                                 : documentSession.textSortAvailable)
                    KeyNavigation.tab: sortCancel
                    KeyNavigation.backtab: sortDescending
                    Accessible.name: sortPopup.mode === "table"
                                     ? qsTr("Sort selected table rows")
                                     : qsTr("Sort selected paragraphs")
                    Accessible.description: qsTr("Apply the selected basic Writer sort order")
                    onClicked: sortPopup.submit()
                }
                LmButton {
                    id: sortCancel
                    objectName: "sortCancel"
                    text: qsTr("Cancel")
                    enabled: !sortPopup.waiting
                    KeyNavigation.tab: sortAscending
                    KeyNavigation.backtab: sortAccept
                    onClicked: sortPopup.close()
                }
            }
        }
    }
    LmDialog {
        id: wordCountPopup
        objectName: "wordCountDialog"
        anchors.centerIn: parent
        property double requestEpoch: -1
        property double requestContextGeneration: -1
        property double requestTicket: 0
        property bool waiting: false
        property var data: ({})
        property string problem: ""
        title: data.title || qsTr("Word Count")
        width: Math.min(560, root.width - 32)
        standardButtons: Dialog.NoButton
        closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape
        onOpened: wordCountClose.forceActiveFocus()
        onClosed: {
            waiting = false
            requestTicket = 0
            data = ({})
            problem = ""
            root.restoreSaveAsFocus()
        }
        function rows() {
            if (!data || !data.wordsLabel) return []
            const result = [
                {label: data.wordsLabel, selection: data.selectionWords,
                 document: data.documentWords},
                {label: data.charactersIncludingSpacesLabel,
                 selection: data.selectionCharacters,
                 document: data.documentCharacters},
                {label: data.charactersExcludingSpacesLabel,
                 selection: data.selectionCharactersNoSpaces,
                 document: data.documentCharactersNoSpaces}
            ]
            if (data.cjkVisible)
                result.push({label: data.cjkLabel,
                             selection: data.selectionCjk,
                             document: data.documentCjk})
            if (data.standardizedPagesVisible)
                result.push({label: data.standardizedPagesLabel,
                             selection: data.selectionStandardizedPages,
                             document: data.documentStandardizedPages})
            result.push({label: data.commentsLabel, selection: "",
                         document: data.comments})
            return result
        }
        ColumnLayout {
            width: parent.width
            spacing: LmTheme.spacing
            ColumnLayout {
                Layout.fillWidth: true
                spacing: LmTheme.spacing
                RowLayout {
                    Layout.fillWidth: true
                    spacing: LmTheme.pageMargin
                    Text { Layout.fillWidth: true; text: "" }
                    Text {
                        objectName: "wordCountSelectionHeader"
                        Layout.preferredWidth: 110
                        horizontalAlignment: Text.AlignRight
                        text: wordCountPopup.data.selectionLabel || ""
                        color: LmTheme.text
                        font.bold: true
                        Accessible.name: text
                    }
                    Text {
                        objectName: "wordCountDocumentHeader"
                        Layout.preferredWidth: 110
                        horizontalAlignment: Text.AlignRight
                        text: wordCountPopup.data.documentLabel || ""
                        color: LmTheme.text
                        font.bold: true
                        Accessible.name: text
                    }
                }
                Repeater {
                    model: wordCountPopup.rows()
                    delegate: Item {
                        required property var modelData
                        Layout.fillWidth: true
                        implicitHeight: wordCountRow.implicitHeight
                        Accessible.name: modelData.label + ": "
                                         + modelData.selection + ", "
                                         + modelData.document
                        RowLayout {
                            id: wordCountRow
                            anchors.fill: parent
                            spacing: LmTheme.pageMargin
                            Text {
                                Layout.fillWidth: true
                                text: modelData.label
                                color: LmTheme.text
                            }
                            Text {
                                Layout.preferredWidth: 110
                                horizontalAlignment: Text.AlignRight
                                text: modelData.selection
                                color: LmTheme.text
                            }
                            Text {
                                Layout.preferredWidth: 110
                                horizontalAlignment: Text.AlignRight
                                text: modelData.document
                                color: LmTheme.text
                            }
                        }
                    }
                }
            }
            Text {
                Layout.fillWidth: true
                visible: wordCountPopup.problem !== ""
                text: wordCountPopup.problem
                wrapMode: Text.WordWrap
                color: LmTheme.error
                Accessible.name: text
            }
            LmButton {
                id: wordCountClose
                objectName: "wordCountClose"
                Layout.alignment: Qt.AlignRight
                text: wordCountPopup.data.closeLabel || qsTr("Close")
                enabled: !wordCountPopup.waiting
                Accessible.name: text
                onClicked: wordCountPopup.close()
            }
        }
    }
    LmDialog {
        id: documentPropertiesPopup
        objectName: "documentPropertiesDialog"
        anchors.centerIn: parent
        property double requestEpoch: -1
        property double requestContextGeneration: -1
        property double preparationTicket: 0
        property bool waiting: false
        property var data: ({})
        property string problem: ""
        title: qsTr("Document Properties")
        width: Math.min(600, root.width - 32)
        standardButtons: Dialog.NoButton
        closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape
        onOpened: documentSession.readOnly
                  ? documentPropertiesClose.forceActiveFocus()
                  : documentPropertiesKeywords.forceActiveFocus()
        onClosed: {
            waiting = false
            preparationTicket = 0
            data = ({})
            problem = ""
            documentPropertiesKeywords.text = ""
            documentPropertiesComments.text = ""
            root.restoreSaveAsFocus()
        }
        function submit() {
            if (!documentPropertiesSave.enabled) return
            if (documentPropertiesKeywords.text === (data.keywords || "")
                    && documentPropertiesComments.text ===
                       (data.comments || "")) {
                close()
                return
            }
            problem = ""
            waiting = documentSession.updateDocumentProperties(
                documentPropertiesKeywords.text,
                documentPropertiesComments.text,
                requestEpoch, requestContextGeneration,
                preparationTicket)
            if (!waiting)
                problem = documentSession.documentPropertiesError
        }
        Shortcut {
            sequences: ["Ctrl+Return", "Ctrl+Enter"]
            enabled: documentPropertiesPopup.visible
                     && documentPropertiesSave.enabled
            onActivated: documentPropertiesPopup.submit()
        }
        ColumnLayout {
            width: parent.width
            spacing: LmTheme.spacing
            Text {
                Layout.fillWidth: true
                text: qsTr("Description and keywords are stored in the Writer document. Title and subject remain available through LibreOffice until their public write contract is verified.")
                wrapMode: Text.WordWrap
                color: LmTheme.muted
                Accessible.name: text
            }
            Text {
                text: qsTr("Keywords")
                color: LmTheme.text
                font.bold: true
            }
            TextField {
                id: documentPropertiesKeywords
                objectName: "documentPropertiesKeywords"
                Layout.fillWidth: true
                enabled: !documentPropertiesPopup.waiting
                         && !documentSession.readOnly
                maximumLength: 8192
                placeholderText: qsTr("Separate keywords with commas")
                Accessible.name: qsTr("Document keywords")
                Accessible.description: qsTr("Keywords stored in the Writer document metadata")
                KeyNavigation.tab: documentPropertiesComments
                KeyNavigation.backtab: documentPropertiesClose
            }
            Text {
                text: qsTr("Description")
                color: LmTheme.text
                font.bold: true
            }
            ScrollView {
                Layout.fillWidth: true
                Layout.preferredHeight: 150
                TextArea {
                    id: documentPropertiesComments
                    objectName: "documentPropertiesComments"
                    enabled: !documentPropertiesPopup.waiting
                             && !documentSession.readOnly
                    wrapMode: TextEdit.Wrap
                    placeholderText: qsTr("Document description")
                    Accessible.name: qsTr("Document description")
                    Accessible.description: qsTr("Description stored in the Writer document metadata")
                    KeyNavigation.tab: documentPropertiesSave
                    KeyNavigation.backtab: documentPropertiesKeywords
                }
            }
            Text {
                Layout.fillWidth: true
                visible: documentPropertiesPopup.problem !== ""
                text: documentPropertiesPopup.problem
                wrapMode: Text.WordWrap
                color: LmTheme.error
                Accessible.name: text
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: LmTheme.spacing
                Item { Layout.fillWidth: true }
                LmButton {
                    id: documentPropertiesSave
                    objectName: "documentPropertiesSave"
                    text: qsTr("OK")
                    enabled: !documentPropertiesPopup.waiting
                             && !documentSession.readOnly
                             && documentPropertiesPopup.preparationTicket > 0
                             && documentPropertiesPopup.requestEpoch ===
                                documentSession.documentEpoch
                             && documentPropertiesPopup.requestContextGeneration ===
                                documentSession.textContextGeneration
                             && documentSession.documentPropertiesAvailable
                    KeyNavigation.tab: documentPropertiesClose
                    KeyNavigation.backtab: documentPropertiesComments
                    Accessible.name: qsTr("Apply document properties")
                    Accessible.description: qsTr("Store the description and keywords in this Writer document")
                    onClicked: documentPropertiesPopup.submit()
                }
                LmButton {
                    id: documentPropertiesClose
                    objectName: "documentPropertiesClose"
                    text: documentSession.readOnly ? qsTr("Close")
                                                   : qsTr("Cancel")
                    enabled: !documentPropertiesPopup.waiting
                    KeyNavigation.tab: documentSession.readOnly
                                       ? documentPropertiesClose
                                       : documentPropertiesKeywords
                    KeyNavigation.backtab: documentSession.readOnly
                                           ? documentPropertiesClose
                                           : documentPropertiesSave
                    Accessible.name: text
                    onClicked: documentPropertiesPopup.close()
                }
            }
        }
    }
    LmDialog {
        id: tableToTextPopup
        objectName: "tableToTextDialog"
        anchors.centerIn: parent
        property double requestEpoch: -1
        property double requestContextGeneration: -1
        property bool waiting: false
        property string problem: ""
        title: qsTr("Convert Table to Text")
        width: Math.min(430, root.width - 32)
        standardButtons: Dialog.NoButton
        closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape
        onOpened: tableToTextTabs.forceActiveFocus()
        onClosed: {
            waiting = false
            problem = ""
            root.restoreSaveAsFocus()
        }
        function submit() {
            if (!tableToTextAccept.enabled) return
            problem = ""
            waiting = documentSession.convertTableToText(
                "\t", requestEpoch, requestContextGeneration)
            if (!waiting) problem = documentSession.tableToTextError
        }
        Shortcut {
            sequences: ["Return", "Enter"]
            enabled: tableToTextPopup.visible && tableToTextAccept.enabled
                     && root.activeFocusItem === tableToTextTabs
            onActivated: tableToTextPopup.submit()
        }
        ColumnLayout {
            width: parent.width
            spacing: LmTheme.spacing
            Text {
                text: qsTr("Separate text at:")
                color: LmTheme.text
                font.bold: true
            }
            RadioButton {
                id: tableToTextTabs
                objectName: "tableToTextTabs"
                text: qsTr("Tabs")
                checked: true
                enabled: !tableToTextPopup.waiting
                KeyNavigation.tab: tableToTextAccept
                KeyNavigation.backtab: tableToTextCancel
                Accessible.name: qsTr("Tabs")
                Accessible.description: qsTr("Use one tab between converted table cells")
            }
            Text {
                Layout.fillWidth: true
                visible: tableToTextPopup.problem !== ""
                text: tableToTextPopup.problem
                wrapMode: Text.WordWrap
                color: LmTheme.error
            }
            Flow {
                Layout.fillWidth: true
                spacing: LmTheme.spacing
                LmButton {
                    id: tableToTextAccept
                    objectName: "tableToTextAccept"
                    text: qsTr("Convert")
                    enabled: !tableToTextPopup.waiting
                             && !documentSession.tableToTextPending
                             && tableToTextPopup.requestEpoch ===
                                documentSession.documentEpoch
                             && tableToTextPopup.requestContextGeneration ===
                                documentSession.tableContextGeneration
                             && documentSession.tableToTextAvailable
                    KeyNavigation.tab: tableToTextCancel
                    KeyNavigation.backtab: tableToTextTabs
                    Accessible.name: qsTr("Convert table to text")
                    Accessible.description: qsTr("Convert the current Writer table to tab-separated paragraphs")
                    onClicked: tableToTextPopup.submit()
                }
                LmButton {
                    id: tableToTextCancel
                    objectName: "tableToTextCancel"
                    text: qsTr("Cancel")
                    enabled: !tableToTextPopup.waiting
                    KeyNavigation.tab: tableToTextTabs
                    KeyNavigation.backtab: tableToTextAccept
                    onClicked: tableToTextPopup.close()
                }
            }
        }
    }
    LmDialog {
        id: tableBorderDialog
        objectName: "tablePropertiesDialog"
        anchors.centerIn: parent
        property double requestEpoch: -1
        property double requestContextGeneration: -1
        property bool waiting: false
        property string problem: ""
        property string preset: ""
        property string operation: ""
        property string backgroundColor: ""
        property string verticalAlignment: ""
        readonly property var presets: [
            { id: "none", en: "None", zh: "无" },
            { id: "left", en: "Left", zh: "左边框" },
            { id: "right", en: "Right", zh: "右边框" },
            { id: "left-right", en: "Left and Right", zh: "左右边框" },
            { id: "top", en: "Top", zh: "上边框" },
            { id: "bottom", en: "Bottom", zh: "下边框" },
            { id: "top-bottom", en: "Top and Bottom", zh: "上下边框" },
            { id: "outer", en: "Outer", zh: "外边框" }
        ]
        title: LmTheme.tr("Table Properties", "表格属性")
        width: Math.min(470, root.width - 32)
        standardButtons: Dialog.NoButton
        closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape
        onOpened: Qt.callLater(function() {
            const first = borderPresetRepeater.itemAt(0)
            if (first) first.forceActiveFocus()
        })
        onClosed: {
            waiting = false
            problem = ""
            preset = ""
            operation = ""
            backgroundColor = ""
            verticalAlignment = ""
            root.restoreSaveAsFocus()
        }
        function submit(nextPreset) {
            if (waiting || requestEpoch !== documentSession.documentEpoch
                    || requestContextGeneration !== documentSession.tableContextGeneration
                    || !documentSession.tableBorderAvailable) return
            operation = "border"
            preset = nextPreset
            waiting = documentSession.setTableBorder(
                preset, requestEpoch, requestContextGeneration)
            if (!waiting) problem = documentSession.tableBorderError
        }
        function focusBackgroundIndex(index) {
            const item = tableCellBackgroundRepeater.itemAt(
                Math.max(0, Math.min(index, Palette.entries.length - 1)))
            if (item) item.forceActiveFocus()
        }
        function submitBackground(nextColor) {
            if (waiting || requestEpoch !== documentSession.documentEpoch
                    || requestContextGeneration !== documentSession.tableContextGeneration
                    || !documentSession.tableCellBackgroundAvailable) return
            operation = "background"
            backgroundColor = nextColor
            waiting = documentSession.setTableCellBackground(
                backgroundColor, requestEpoch, requestContextGeneration)
            if (!waiting) problem = documentSession.tableCellBackgroundError
            if (waiting) tableCellBackgroundPopup.close()
        }
        function submitVerticalAlignment(nextAlignment) {
            if (waiting || requestEpoch !== documentSession.documentEpoch
                    || requestContextGeneration !== documentSession.tableContextGeneration
                    || !documentSession.tableCellVerticalAlignmentAvailable) return
            operation = "alignment"
            verticalAlignment = nextAlignment
            waiting = documentSession.setTableCellVerticalAlignment(
                verticalAlignment, requestEpoch, requestContextGeneration)
            if (!waiting)
                problem = documentSession.tableCellVerticalAlignmentError
        }
        ColumnLayout {
            width: parent.width
            spacing: LmTheme.spacing
            Text {
                text: LmTheme.tr("Borders", "边框")
                color: LmTheme.text
                font.bold: true
            }
            Text {
                Layout.fillWidth: true
                text: LmTheme.tr("Choose a border arrangement for the current cell.",
                                 "为当前单元格选择边框排列。")
                color: LmTheme.muted
                wrapMode: Text.WordWrap
            }
            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: LmTheme.spacing
                rowSpacing: LmTheme.spacing
                Repeater {
                    id: borderPresetRepeater
                    model: tableBorderDialog.presets
                    LmButton {
                        required property var modelData
                        objectName: "tableBorderPreset-" + modelData.id
                        Layout.fillWidth: true
                        text: LmTheme.tr(modelData.en, modelData.zh)
                        enabled: !tableBorderDialog.waiting
                                 && tableBorderDialog.requestEpoch === documentSession.documentEpoch
                                 && tableBorderDialog.requestContextGeneration === documentSession.tableContextGeneration
                                 && documentSession.tableBorderAvailable
                        Accessible.name: LmTheme.tr(modelData.en + " border arrangement",
                                                   modelData.zh + "排列")
                        onClicked: tableBorderDialog.submit(modelData.id)
                    }
                }
            }
            Text {
                text: LmTheme.tr("Cell vertical alignment", "单元格垂直对齐")
                color: LmTheme.text
                font.bold: true
            }
            Text {
                Layout.fillWidth: true
                text: LmTheme.tr(
                    "Align content to the top, center, or bottom of the current cell.",
                    "将内容与当前单元格的顶部、居中或底部对齐。")
                color: LmTheme.muted
                wrapMode: Text.WordWrap
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: LmTheme.spacing
                Repeater {
                    model: [
                        { id: "top", en: "Top", zh: "顶部" },
                        { id: "center", en: "Center", zh: "居中" },
                        { id: "bottom", en: "Bottom", zh: "底部" }
                    ]
                    LmButton {
                        required property var modelData
                        objectName: "tableCellVerticalAlignment-" + modelData.id
                        Layout.fillWidth: true
                        text: LmTheme.tr(modelData.en, modelData.zh)
                        enabled: !tableBorderDialog.waiting
                                 && tableBorderDialog.requestEpoch === documentSession.documentEpoch
                                 && tableBorderDialog.requestContextGeneration === documentSession.tableContextGeneration
                                 && documentSession.tableCellVerticalAlignmentAvailable
                        Accessible.name: LmTheme.tr(
                            modelData.en + " cell vertical alignment",
                            "单元格垂直对齐" + modelData.zh)
                        Accessible.description: LmTheme.tr(
                            "Applies an official Writer cell vertical-alignment action; current checked state is unavailable",
                            "应用 Writer 官方单元格垂直对齐操作；当前选中状态不可用")
                        onClicked: tableBorderDialog.submitVerticalAlignment(
                            modelData.id)
                    }
                }
            }
            Text {
                text: LmTheme.tr("Cell background", "单元格背景")
                color: LmTheme.text
                font.bold: true
            }
            Text {
                Layout.fillWidth: true
                text: LmTheme.tr(
                    "Apply No Fill or an official LibreOffice standard palette color to the current cell.",
                    "为当前单元格应用无填充或 LibreOffice 官方标准调色板颜色。")
                color: LmTheme.muted
                wrapMode: Text.WordWrap
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: LmTheme.spacing
                LmButton {
                    objectName: "tableCellBackgroundNone"
                    Layout.fillWidth: true
                    text: LmTheme.tr("No Fill", "无填充")
                    enabled: !tableBorderDialog.waiting
                             && tableBorderDialog.requestEpoch === documentSession.documentEpoch
                             && tableBorderDialog.requestContextGeneration === documentSession.tableContextGeneration
                             && documentSession.tableCellBackgroundAvailable
                    Accessible.name: LmTheme.tr("No Fill cell background", "单元格背景无填充")
                    onClicked: tableBorderDialog.submitBackground("none")
                }
                LmButton {
                    id: tableCellBackgroundPicker
                    objectName: "tableCellBackgroundPicker"
                    Layout.fillWidth: true
                    text: LmTheme.tr("Choose Color…", "选择颜色…")
                    enabled: !tableBorderDialog.waiting
                             && tableBorderDialog.requestEpoch === documentSession.documentEpoch
                             && tableBorderDialog.requestContextGeneration === documentSession.tableContextGeneration
                             && documentSession.tableCellBackgroundAvailable
                    Accessible.name: LmTheme.tr("Choose cell background color", "选择单元格背景颜色")
                    onClicked: tableCellBackgroundPopup.open()
                    Keys.onReturnPressed: event => {
                        tableCellBackgroundPopup.open(); event.accepted = true
                    }
                    Keys.onEnterPressed: event => {
                        tableCellBackgroundPopup.open(); event.accepted = true
                    }
                    LmPopover {
                        id: tableCellBackgroundPopup
                        objectName: "tableCellBackgroundPopup"
                        x: Math.min(0, root.width - tableCellBackgroundPicker.mapToItem(root.contentItem, 0, 0).x - width - 16)
                        y: tableCellBackgroundPicker.height + LmTheme.spacing
                        width: 12 * 24 + 2 * padding
                        height: 10 * 24 + 2 * padding
                        onOpened: Qt.callLater(function() {
                            tableBorderDialog.focusBackgroundIndex(0)
                        })
                        onClosed: if (!tableBorderDialog.waiting)
                            tableCellBackgroundPicker.forceActiveFocus()
                        contentItem: GridLayout {
                            columns: 12
                            rowSpacing: 2
                            columnSpacing: 2
                            Repeater {
                                id: tableCellBackgroundRepeater
                                model: Palette.entries
                                delegate: LmButton {
                                    required property var modelData
                                    required property int index
                                    objectName: "tableCellBackgroundSwatch-" + index
                                    Layout.preferredWidth: 22
                                    Layout.preferredHeight: 22
                                    padding: 2
                                    text: ""
                                    Accessible.name: modelData.name + " " + modelData.color
                                    Accessible.description: LmTheme.tr(
                                        "Official LibreOffice standard palette cell background",
                                        "LibreOffice 官方标准调色板单元格背景")
                                    background: Rectangle {
                                        color: modelData.color
                                        border.color: parent.activeFocus
                                            ? LmTheme.accent : LmTheme.border
                                        border.width: parent.activeFocus ? 2 : 1
                                    }
                                    onClicked: tableBorderDialog.submitBackground(modelData.color)
                                    Keys.onReturnPressed: event => {
                                        tableBorderDialog.submitBackground(modelData.color)
                                        event.accepted = true
                                    }
                                    Keys.onEnterPressed: event => {
                                        tableBorderDialog.submitBackground(modelData.color)
                                        event.accepted = true
                                    }
                                    Keys.onLeftPressed: event => {
                                        tableBorderDialog.focusBackgroundIndex(index - 1)
                                        event.accepted = true
                                    }
                                    Keys.onRightPressed: event => {
                                        tableBorderDialog.focusBackgroundIndex(index + 1)
                                        event.accepted = true
                                    }
                                    Keys.onUpPressed: event => {
                                        tableBorderDialog.focusBackgroundIndex(index - 12)
                                        event.accepted = true
                                    }
                                    Keys.onDownPressed: event => {
                                        tableBorderDialog.focusBackgroundIndex(index + 12)
                                        event.accepted = true
                                    }
                                }
                            }
                        }
                    }
                }
            }
            Text {
                Layout.fillWidth: true
                visible: tableBorderDialog.problem !== ""
                text: tableBorderDialog.problem
                wrapMode: Text.WordWrap
                color: LmTheme.error
            }
            LmButton {
                objectName: "tablePropertiesCancel"
                text: LmTheme.tr("Cancel", "取消")
                enabled: !tableBorderDialog.waiting
                onClicked: tableBorderDialog.close()
            }
        }
    }
    Component { id: imageInsertionComponent; FileDialog {
        id: imagePicker; objectName: "imageInsertionDialog"
        parentWindow: root; popupType: Popup.Item
        property double requestEpoch: -1
        title: LmTheme.tr("Insert Image (embedded PNG)", "插入图像（嵌入 PNG）")
        fileMode: FileDialog.OpenFile; nameFilters: ["PNG images (*.png)"]
        onAccepted: documentSession.insertImage(selectedFile, requestEpoch)
        onVisibleChanged: if (!visible) Qt.callLater(function() {
            if (imagePicker.visible) return
            if (root.imageInsertionDialog === imagePicker) root.imageInsertionDialog = null
            imagePicker.destroy(); root.restoreSaveAsFocus()
        })
    } }
    Component { id: documentInsertionComponent; FileDialog {
        id: documentPicker; objectName: "documentInsertionDialog"
        parentWindow: root; popupType: Popup.Item
        property double requestEpoch: -1
        title: "Text from File..."
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("OpenDocument Text (*.odt)")]
        onAccepted: documentSession.insertDocument(selectedFile, requestEpoch)
        onVisibleChanged: if (!visible) Qt.callLater(function() {
            if (documentPicker.visible) return
            if (root.documentInsertionDialog === documentPicker)
                root.documentInsertionDialog = null
            documentPicker.destroy(); root.restoreSaveAsFocus()
        })
    } }
    Component { id: saveAsComponent; FileDialog {
        id: picker; objectName: pdfExportMode ? "pdfExportDialog" : epubExportMode ? "epubExportDialog" : saveCopyMode ? "saveCopyDialog" : "saveAsDialog"
        property bool pdfExportMode: false
        property bool epubExportMode: false
        property bool saveCopyMode: false
        parentWindow: root
        // Keep the Qt fallback in the existing window: a separate Window
        // can reset its initial file selection during activation (Qt 6.11).
        // Public API since 6.10; Qt native dialogs ignore this property.
        popupType: Popup.Item
        property double requestEpoch: -1
        property string initialFormat: "odt"
        title: pdfExportMode ? LmTheme.tr("Export Directly as PDF", "直接导出为 PDF") : epubExportMode ? qsTr("Export Directly as EPUB") : saveCopyMode ? qsTr("Save a Copy") : LmTheme.tr("Save As", "另存为")
        fileMode: FileDialog.SaveFile
        nameFilters: pdfExportMode ? ["PDF Document (*.pdf)"] : epubExportMode ? [qsTr("EPUB Document (*.epub)")] : saveCopyMode ? [qsTr("OpenDocument Text (*.odt)")] : initialFormat === "docx" ? ["Word Document (*.docx)", "OpenDocument Text (*.odt)"]
                                              : ["OpenDocument Text (*.odt)", "Word Document (*.docx)"]
        defaultSuffix: selectedNameFilter.extensions.length ? selectedNameFilter.extensions[0] : ""
        // Qt's default overwrite confirmation remains enabled. Never rewrite
        // the target extension after that confirmation; Core validates it.
        onAccepted: {
            const format = selectedNameFilter.extensions.length ? selectedNameFilter.extensions[0] : ""
            if (pdfExportMode) documentSession.exportPdf(selectedFile, requestEpoch)
            else if (epubExportMode) documentSession.exportEpub(selectedFile, requestEpoch)
            else if (saveCopyMode) documentSession.saveCopy(selectedFile, requestEpoch)
            else if (format === "docx") {
                foreignFormat.target = selectedFile
                foreignFormat.requestEpoch = requestEpoch
                foreignFormat.open()
            } else documentSession.saveAs(selectedFile, format, requestEpoch)
            root.restoreSaveAsFocus()
        }
        onRejected: {
            if (!pdfExportMode && !epubExportMode && !saveCopyMode
                    && root.waitingForSave) {
                root.waitingForSave = false
                root.protectionError = LmTheme.tr("Save canceled. The document stays open.", "已取消保存。文档保持打开。")
            }
            root.restoreSaveAsFocus()
        }
        onVisibleChanged: {
            if (visible) {
                root.nameFileDialogButtons(picker)
                return
            }
            Qt.callLater(function() {
                if (picker.visible) return
                if (root.saveAsDialog === picker) root.saveAsDialog = null
                if (root.saveCopyDialog === picker) root.saveCopyDialog = null
                if (root.pdfExportDialog === picker) root.pdfExportDialog = null
                if (root.epubExportDialog === picker) root.epubExportDialog = null
                picker.destroy()
                root.restoreSaveAsFocus()
            })
        }
    } }
    LmDialog {
        id: foreignFormat; objectName: "saveAsFormatWarning"; anchors.centerIn: parent
        property url target
        property double requestEpoch: -1
        title: LmTheme.tr("Non-standard file format", "非标准文件格式")
        width: Math.min(520, root.width - 32)
        standardButtons: Dialog.NoButton
        onOpened: keepOdf.forceActiveFocus()
        onClosed: root.restoreSaveAsFocus()
        // Writer 25.8.3.2 guisaveas.cxx WarnUnacceptableFormat and sfx2
        // STR_QUERY_ALIENFORMAT: offer ODF, explicit foreign format, and cancel.
        // This is a local save decision, not a UNO dialog or a fidelity claim.
        ColumnLayout {
            width: parent.width
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; color: LmTheme.text
                text: LmTheme.tr("Some formatting or content may not be preserved in Word DOCX format. Use OpenDocument (ODT) to keep LibreOffice's native format, or explicitly choose DOCX.", "Word DOCX 格式可能无法保留部分格式或内容。可使用 LibreOffice 原生 OpenDocument（ODT）格式，或明确选择 DOCX。")
            }
            Flow {
                Layout.fillWidth: true; spacing: LmTheme.spacing
                LmButton {
                    id: keepOdf; objectName: "saveAsUseOdt"; text: LmTheme.tr("Use ODT Format", "使用 ODT 格式")
                    onClicked: {
                        const target = foreignFormat.target.toString().replace(/\.docx$/i, ".odt")
                        foreignFormat.close()
                        if (documentSession.ready && foreignFormat.requestEpoch === documentSession.documentEpoch) {
                            // Return to the picker BEFORE accepting the ODT target,
                            // so its own overwrite confirmation is required.
                            root.openSaveAsPicker(target, "odt", foreignFormat.requestEpoch)
                        }
                    }
                }
                LmButton {
                    objectName: "saveAsUseDocx"; text: LmTheme.tr("Use Word DOCX Format", "使用 Word DOCX 格式")
                    onClicked: {
                        const target = foreignFormat.target; const epoch = foreignFormat.requestEpoch
                        foreignFormat.close()
                        documentSession.saveAs(target, "docx", epoch)
                    }
                }
                LmButton { objectName: "saveAsFormatCancel"; text: LmTheme.tr("Cancel", "取消"); onClicked: foreignFormat.close() }
            }
        }
    }
    LmMenu { id: commandMenu; objectName: "applicationCommandMenu" }
    LmCommandPalette { id: palette; objectName: "commandPalette"; anchors.centerIn: parent; onClosed: if (!root.designMode && !root.scaleMode && !root.saveAsOpen && !root.portableExportOpen && !root.documentInsertionOpen && !root.imageInsertionOpen && !root.tableInsertionOpen && !root.splitTableCellOpen && !root.tablePropertiesOpen && !root.tableConversionOpen && !root.goToPageOpen && !root.literalReplaceOpen && !root.specialCharacterOpen && !root.tableOfContentsOpen && !foreignFormat.visible) document.forceActiveFocus() }
    LmDialog {
        id: appearance; objectName: "appearanceDialog"; anchors.centerIn: parent; title: qsTr("Appearance"); width: Math.min(440, root.width - 32); standardButtons: Dialog.NoButton
        ColumnLayout {
            width: parent.width
            LmButton { Layout.fillWidth: true; text: LmTheme.tr("Layout: ", "布局：") + (root.layoutMode === 0 ? "Classic Reference" : "Modern experiment"); onClicked: root.layoutMode = 1 - root.layoutMode }
            LmButton { Layout.fillWidth: true; text: LmTheme.tr("Skin: ", "皮肤：") + (LmTheme.skin === 0 ? "LO Modern" : "Material 3"); onClicked: LmTheme.skin = 1 - LmTheme.skin }
            LmButton { Layout.fillWidth: true; text: LmTheme.tr("Density: ", "密度：") + [LmTheme.tr("Compact", "紧凑"), LmTheme.tr("Standard", "标准"), LmTheme.tr("Touch", "触控")][LmTheme.density]; onClicked: LmTheme.density = (LmTheme.density + 1) % 3 }
            LmButton { Layout.fillWidth: true; text: LmTheme.tr("Color: ", "配色：") + (LmTheme.colorMode === 2 ? LmTheme.tr("Follow system", "跟随系统") : LmTheme.effectiveDark ? LmTheme.tr("Dark", "深色") : LmTheme.tr("Light", "浅色")); onClicked: LmTheme.colorMode = (LmTheme.colorMode + 1) % 3 }
            LmButton { Layout.fillWidth: true; text: LmTheme.tr("High contrast", "高对比度"); checked: LmTheme.highContrast; onClicked: LmTheme.highContrast = !LmTheme.highContrast }
            LmButton {
                objectName: "uiLanguageButton"; Layout.fillWidth: true
                text: qsTr("Language: %1").arg(uiLanguage.locale === "zh_CN" ? "中文" : "English")
                onClicked: uiLanguage.setLocale(uiLanguage.locale === "zh_CN" ? "en" : "zh_CN")
            }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: LmTheme.muted; font.pixelSize: LmTheme.smallSize; text: LmTheme.tr("System Native is a platform research target. This lab uses semantic skins on the Qt Basic foundation.", "System Native 是平台研究目标。本实验室在 Qt Basic 基础上切换语义皮肤。") }
            LmButton { objectName: "appearanceAccept"; Layout.fillWidth: true; text: qsTr("OK"); onClicked: appearance.close() }
        }
    }
    LmDialog {
        id: unsaved; objectName: "unsavedDocumentDialog"; anchors.centerIn: parent; title: LmTheme.tr("Protect unsaved changes", "保护未保存修改"); width: Math.min(480, root.width - 32); standardButtons: Dialog.NoButton; closePolicy: Popup.NoAutoClose
        ColumnLayout {
            width: parent.width
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: LmTheme.text; text: documentSession.exportPending ? LmTheme.tr("PDF export is running. Wait for confirmation, or cancel this close request to keep working.", "PDF 正在导出。请等待确认，或取消关闭请求以继续工作。") : documentSession.recoveryRequired ? LmTheme.tr("The document helper stopped. Unsaved edits have not been recovered. Save is unavailable; Discard explicitly abandons these edits.", "文档 helper 已停止。未保存的修改尚未恢复。无法保存；选择放弃将明确丢弃这些修改。") : LmTheme.tr("Save confirmed changes before continuing, discard them, or keep this document open.", "请确认保存后继续、放弃修改，或保持此文档打开。") }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; visible: root.protectionError !== ""; text: root.protectionError; color: LmTheme.error }
            Flow {
                Layout.fillWidth: true; spacing: LmTheme.spacing
                LmButton { objectName: "protectionSave"; text: LmTheme.tr("Save", "保存"); enabled: documentSession.ready && !documentSession.readOnly && !documentSession.savePending && !documentSession.copyPending && !documentSession.exportPending && !documentSession.recoveryRequired && !root.waitingForSave; onClicked: { root.waitingForSave = true; documentSession.save() } }
                LmButton { objectName: "protectionDiscard"; text: LmTheme.tr("Discard", "放弃"); destructive: true; enabled: !documentSession.savePending && !documentSession.copyPending && !documentSession.exportPending && !root.waitingForSave; onClicked: root.continueProtectedAction(true) }
                LmButton { objectName: "protectionCancel"; text: LmTheme.tr("Cancel", "取消"); enabled: !root.waitingForSave; onClicked: { root.pendingAction = ""; unsaved.close() } }
            }
        }
    }
    LmDialog { id: specimenDialog; objectName: "designSpecimenDialog"; anchors.centerIn: parent; title: LmTheme.tr("Dialog specimen", "对话框样例"); width: Math.min(420, root.width - 32); Text { width: parent.width; color: LmTheme.text; wrapMode: Text.WordWrap; text: LmTheme.tr("Fixture dialog. Enter accepts, Escape dismisses. It does not modify the Writer document.", "设计样例对话框。Enter 确认，Escape 关闭，不修改 Writer 文档。") } }
    LmDialog { id: about; anchors.centerIn: parent; title: LmTheme.tr("Foundation & Design Lab", "基础与设计实验室"); width: Math.min(460, root.width - 32); Text { width: parent.width; wrapMode: Text.WordWrap; color: LmTheme.text; text: LmTheme.tr("Qt Quick presentation · C++ sessions, commands and models · isolated LibreOfficeKit helper. Design fixtures validate the UI specification; complete Writer development remains a later phase.", "Qt Quick 展示 · C++ 会话、命令与模型 · 隔离的 LibreOfficeKit helper。设计样例用于验证 UI 规范，完整 Writer 开发属于后续阶段。") } }
}

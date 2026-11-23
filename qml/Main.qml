import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import Lm.Native
import "components"
import "ClassicColorPalette.js" as Palette
import "ClassicIcons.js" as Icons
LmApplicationWindow {
    id: root
    objectName: "validationShell"
    width: 1280; height: 820; minimumWidth: 360; minimumHeight: 500
    visible: true
    // The production entry requests one untitled Writer document through the
    // same guarded QML workflow as the visible New action. Tests, Design Lab,
    // and explicit-file launches retain their own startup contract.
    property bool automaticStartupDocument: false
    Component.onCompleted: {
        if (automaticStartupDocument)
            requestNewDocument()
    }
    title: {
        if (root.writerStartPanelVisible)
            return Qt.application.displayName
        const documentTitle = documentSession.title
        if (documentTitle.length === 0)
            return qsTr("LibreOffice Modern Writer")
        if (documentSession.ready && documentSession.readOnly)
            return qsTr("%1 (read-only) — LibreOffice Modern Writer").arg(documentTitle)
        return qsTr("%1 — LibreOffice Modern Writer").arg(documentTitle)
    }
    property bool scaleMode: false
    property bool designMode: false
    // Prototype navigation is an explicit lab shell.  Normal Classic Writer
    // starts with the official menubar/toolbars directly at the top.
    property bool developmentToolsVisible: false
    property int layoutMode: 0 // 0 Classic Reference, 1 existing Modern experiment
    property bool classicStatusBarVisible: true
    // The Classic Rulers command governs both optional rails.
    property bool classicHorizontalRulerVisible: true
    property bool classicVerticalRulerVisible: false
    property bool classicHorizontalScrollbarVisible: true
    property bool classicVerticalScrollbarVisible: true
    readonly property bool classicFullScreen: visibility === Window.FullScreen
    property int visibilityBeforeFullScreen: Window.Windowed
    property alias designScenario: design.scenario
    property bool inspectorOpen: false
    property int classicSidebarDeckWidth: LmTheme.panelWidth
    readonly property int classicSidebarDeckLimit: Math.max(LmTheme.panelWidth,
        Math.floor(width - sidebarRail.implicitWidth - minimumWidth))
    // Writer's .uno:Sidebar controls the complete Sidebar child window.
    // Keep that visibility separate from whether its current deck is expanded:
    // the default Classic surface shows the collapsed rail.
    property bool classicSidebarVisible: true
    readonly property bool phone: width < 600
    readonly property bool tablet: width >= 600 && width < 1050
    // The 25.8.3.2 Classic reference retains its desktop ruler and collapsed
    // Sidebar rail at 1024 logical px.  Keep that evidence-backed boundary
    // independent from the wider tablet breakpoint used by experimental
    // layouts.
    readonly property bool classicDesktopSurface: layoutMode === 0 && width >= 1024
    // The fixed Writer reference keeps its horizontal ruler and both
    // scrollbars at 800 px. The optional vertical ruler has its own boundary.
    readonly property bool classicDocumentViewport: classicDesktopSurface
        || (layoutMode === 0 && width >= 800 && !designMode && !scaleMode
            && documentSession.ready)
    // Closing the last document returns to the Start Center. Its panel
    // handles the responsive layout independently of the Writer viewport.
    property url startCenterOpenTarget
    readonly property bool startCenterOpenFailed: startCenterOpenTarget.toString() !== ""
        && startCenterOpenTarget.toString() === documentSession.documentUrl.toString()
        && !documentSession.ready && !documentSession.dirty
        && !documentSession.recoveryRequired && documentSession.error.length > 0
    readonly property bool writerStartPanelVisible: layoutMode === 0
        && !designMode && !scaleMode && LmTheme.skin === 0 && !classicFullScreen
        && (startCenterOpenFailed
            || (documentSession.lifecycle === DocumentSession.Ready
                && !documentSession.ready && !documentSession.title.length
                && !documentSession.error.length))
    function moveClassicPaneFocus(step) {
        // Writer's desktop cycle follows the visible toolbars and Sidebar.
        const documentPane = 0
        const sidebarPane = classicChrome.toolbarBandCount + 1
        const paneCount = sidebarPane + 1
        let pane = classicChrome.toolbarBandOf(root.activeFocusItem) + 1
        for (let item = root.activeFocusItem; item; item = item.parent) {
            if (item === desktopSidebar || item === sidebarRail) {
                pane = sidebarPane
                break
            }
        }
        for (let offset = 1; offset <= paneCount; ++offset) {
            const next = (pane + step * offset + paneCount) % paneCount
            if (next === documentPane) {
                document.forceActiveFocus(Qt.ShortcutFocusReason)
                return
            }
            if (next === sidebarPane) {
                if (sidebarRail.visible) {
                    if (root.classicNarrowSidebarRail) {
                        root.openNarrowSidebarDeck(drawerSidebar.deck)
                    } else {
                        root.inspectorOpen = true
                        Qt.callLater(desktopSidebar.focusHeader)
                    }
                    return
                }
            } else if (classicChrome.focusToolbarBand(next - 1)) {
                return
            }
        }
    }
    readonly property bool classicDesktopPresentation: classicDesktopSurface
        && !designMode && !scaleMode && LmTheme.skin === 0
    property string classicDesktopStyleHint: "qt-generic"
    property alias classicStyleSelection: classicPresentation.requested
    readonly property string classicEffectiveStyle: classicPresentation.effectiveIdentity
    readonly property bool classicPlatformPalette: classicPresentation.usesSystemPalette
    readonly property color classicFrameFace: classicPresentation.frame
    LmClassicStyle {
        id: classicPresentation
        desktopHint: root.classicDesktopStyleHint
        desktopPresentation: root.classicDesktopPresentation
        useApplicationMenuFont: !root.designMode && LmTheme.skin === 0
    }
    readonly property bool desktopSidebarAvailable: !phone && (!tablet || classicDesktopSurface)
    readonly property bool classicNarrowSidebarRail: classicDocumentViewport && !desktopSidebarAvailable
    property bool restoreNarrowSidebarDeck: false
    function openNarrowSidebarDeck(deck) {
        if (!inspectorDrawer.visible)
            document.forceActiveFocus()
        drawerSidebar.deck = deck
        inspectorDrawer.open()
    }
    readonly property bool classicStylesShortcutAvailable:
        classicChrome.classicDesktopAccelerators
        && classicChrome.visible && !designMode && documentSession.ready
    property alias documentView: document
    property alias scaleLab: scale
    property alias designLab: design
    readonly property bool aboutOpen: classicAboutDialog.visible
    property string pendingAction: ""
    property url pendingTarget
    property bool waitingForSave: false
    property bool allowWindowClose: false
    property string protectionError: ""
    property string applicationError: ""
    // File launches focus the canvas without activating the top-level window
    // again after a slow load. Explicit New retains its activation behavior.
    property double pendingDocumentFocusEpoch: -1
    property bool activateWindowForDocumentFocus: false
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
    property QtObject genericExportDialog: null
    readonly property bool genericExportOpen: genericExportDialog !== null && genericExportDialog.visible
    readonly property bool portableExportOpen: root.pdfExportOpen || root.epubExportOpen || root.genericExportOpen || pdfOptionsPopup.visible
    property QtObject imageInsertionDialog: null
    readonly property bool imageInsertionOpen: imageInsertionDialog !== null && imageInsertionDialog.visible
    property QtObject documentInsertionDialog: null
    readonly property bool documentInsertionOpen: documentInsertionDialog !== null && documentInsertionDialog.visible
    readonly property bool goToPageOpen: pageDialog.visible
    property alias manualBreakDialog: breakDialog
    readonly property bool manualBreakOpen: breakDialog.visible
    readonly property bool literalReplaceOpen: replaceDialog.visible
    property alias pasteSpecialDialog: pasteSpecialPopup
    readonly property bool pasteSpecialOpen: pasteSpecialPopup.visible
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
    property alias spellingDialog: spellingPopup
    readonly property bool spellingOpen: spellingPopup.visible
                                         || documentSession.spellingDialogPending
    property alias thesaurusDialog: thesaurusPopup
    readonly property bool thesaurusOpen: thesaurusPopup.visible
                                          || documentSession.thesaurusPending
    property alias documentPropertiesDialog: documentPropertiesPopup
    readonly property bool documentPropertiesOpen:
            documentPropertiesPopup.visible
            || documentSession.documentPropertiesPending
    property alias paragraphIndentDialog: paragraphIndentPopup
    readonly property bool paragraphIndentOpen:
            paragraphIndentPopup.visible
            || documentSession.paragraphIndentsPending
    property alias pageColumnsDialog: pageColumnsPopup
    readonly property bool pageColumnsOpen:
            pageColumnsPopup.visible || documentSession.pageColumnsPending
    property alias characterFormatDialog: characterFormatPopup
    readonly property bool characterFormatOpen:
            characterFormatPopup.visible
            || documentSession.characterFormatPending
    readonly property bool formattingDialogOpen:
            paragraphIndentOpen || pageColumnsOpen || characterFormatOpen
            || manualBreakOpen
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
    property alias hyperlinkOpenDialog: openLinkDialog
    readonly property bool hyperlinkInsertionOpen: hyperlinkDialog.visible
                                                   || openLinkDialog.visible
    property alias referenceInsertionDialog: referenceDialog
    readonly property bool referenceInsertionOpen: referenceDialog.visible
    property alias specialCharacterDialog: specialDialog
    readonly property bool specialCharacterOpen: specialDialog.visible
    property alias tableOfContentsDialog: tocDialog
    property alias tableOfContentsEditDialog: tocEditDialog
    readonly property bool tableOfContentsOpen: tocDialog.visible || tocEditDialog.visible
    readonly property bool tableOfContentsEditOpen: tocEditDialog.visible
    property alias indexEntryDialog: indexDialog
    readonly property bool indexEntryOpen: indexDialog.visible
    property alias tableCaptionDialog: captionDialog
    readonly property bool tableCaptionOpen: captionDialog.visible
    property alias paragraphStyleCreationDialog: styleCreationDialog
    readonly property bool paragraphStyleCreationOpen: styleCreationDialog.visible
    property alias paragraphStyleDeletionDialog: styleDeletionDialog
    readonly property bool paragraphStyleDeletionOpen: styleDeletionDialog.visible
    property alias commentInsertionDialog: commentDialog
    readonly property bool commentInsertionOpen: commentDialog.visible
    property int exportNoticeState: 0
    readonly property string exportNotice: exportNoticeState === 6
        ? qsTr("HTML exported. Unsaved edits remain in the editable document.")
        : exportNoticeState === 5 ? qsTr("HTML exported.")
        : exportNoticeState === 4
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
    function toggleClassicFullScreen() {
        if (root.classicFullScreen) {
            if (root.visibilityBeforeFullScreen === Window.Maximized)
                root.showMaximized()
            else
                root.showNormal()
            if (documentSession.ready)
                Qt.callLater(function() { document.forceActiveFocus() })
            return
        }
        root.visibilityBeforeFullScreen = root.visibility === Window.Maximized
            ? Window.Maximized : Window.Windowed
        // Writer hides the current UI before entering its FullScreen work
        // window. Dismiss the find strip rather than leaving chrome over the
        // document; its query remains owned by the existing model.
        findBar.visible = false
        root.showFullScreen()
    }
    function openClassicHelp() {
        root.applicationError = ""
        const locale = uiLanguage.simplifiedChinese ? "zh-CN" : "en-US"
        const topic = root.writerStartPanelVisible ? "/text/shared/guide/startcenter.html"
                                                   : "/text/swriter/main0000.html"
        const target = "https://help.libreoffice.org/25.8/" + locale + topic
        if (!Qt.openUrlExternally(target))
            root.applicationError = qsTr("Could not open LibreOffice Help.")
    }
    function requestProtection(action, target) {
        pendingAction = action; pendingTarget = target; protectionError = ""; unsaved.open()
    }
    function requestNewDocument() {
        root.startCenterOpenTarget = ""
        const before = documentSession.documentEpoch
        documentSession.createWriter()
        if (documentSession.documentEpoch !== before) {
            activateWindowForDocumentFocus = true
            pendingDocumentFocusEpoch = documentSession.documentEpoch
        }
    }
    function requestOpenDocument(target) {
        root.startCenterOpenTarget = writerStartPanelVisible ? target : ""
        documentSession.open(target)
    }
    function continueProtectedAction(discard) {
        const action = pendingAction; const target = pendingTarget
        pendingAction = ""; unsaved.close()
        if (action === "open") documentSession.open(target, discard)
        else if (action === "new") {
            const before = documentSession.documentEpoch
            documentSession.createWriter(discard)
            if (documentSession.documentEpoch !== before) {
                activateWindowForDocumentFocus = true
                pendingDocumentFocusEpoch = documentSession.documentEpoch
            }
        }
        else if (action === "close") documentSession.close(discard)
        else if (action === "stop") documentSession.stop(discard)
        else if (action === "quit") { documentSession.close(discard); allowWindowClose = true; root.close() }
    }
    function requestTableInsertion() {
        const command = commandRegistry.get("writer.insertTable")
        if (!command || !command.enabled || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen || foreignFormat.visible || unsaved.visible) return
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
                || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen || foreignFormat.visible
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
                || root.specialCharacterOpen || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen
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
                || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen || foreignFormat.visible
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
                || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen || foreignFormat.visible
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
                || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen || foreignFormat.visible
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
                || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen
                || foreignFormat.visible || unsaved.visible) return
        wordCountPopup.requestEpoch = documentSession.documentEpoch
        wordCountPopup.requestContextGeneration =
                documentSession.textContextGeneration
        wordCountPopup.waiting = documentSession.requestWordCount(
                wordCountPopup.requestEpoch,
                wordCountPopup.requestContextGeneration,
                root.classicDesktopSurface)
        wordCountPopup.problem = wordCountPopup.waiting
                ? "" : documentSession.wordCountError
        if (!wordCountPopup.waiting) wordCountPopup.open()
    }
    function requestSpelling() {
        const command = commandRegistry.get("writer.spellingGrammar")
        if (!command || !command.enabled || root.designMode || root.scaleMode
                || root.saveAsOpen || root.portableExportOpen
                || root.documentInsertionOpen || root.imageInsertionOpen
                || root.tableInsertionOpen || root.splitTableCellOpen
                || root.tablePropertiesOpen || root.tableConversionOpen
                || root.bookmarkInsertionOpen || root.sectionInsertionOpen
                || root.hyperlinkInsertionOpen || root.referenceInsertionOpen
                || root.commentInsertionOpen || root.goToPageOpen
                || root.literalReplaceOpen || root.specialCharacterOpen
                || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen
                || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen
                || root.documentPropertiesOpen || root.formattingDialogOpen
                || foreignFormat.visible || unsaved.visible) return
        spellingPopup.requestEpoch = documentSession.documentEpoch
        spellingPopup.requestContextGeneration =
                documentSession.textContextGeneration
        spellingPopup.preparationTicket = 0
        spellingPopup.data = ({})
        spellingPopup.problem = ""
        spellingPopup.waiting = documentSession.requestSpellingDialog(
                spellingPopup.requestEpoch,
                spellingPopup.requestContextGeneration)
        spellingPopup.problem = spellingPopup.waiting
                ? "" : documentSession.spellingDialogError
        if (!spellingPopup.waiting) spellingPopup.open()
    }
    function requestThesaurus() {
        const command = commandRegistry.get("writer.thesaurus")
        if (!command || !command.enabled || root.designMode || root.scaleMode
                || root.saveAsOpen || root.portableExportOpen
                || root.documentInsertionOpen || root.imageInsertionOpen
                || root.tableInsertionOpen || root.splitTableCellOpen
                || root.tablePropertiesOpen || root.tableConversionOpen
                || root.bookmarkInsertionOpen || root.sectionInsertionOpen
                || root.hyperlinkInsertionOpen || root.referenceInsertionOpen
                || root.commentInsertionOpen || root.goToPageOpen
                || root.literalReplaceOpen || root.specialCharacterOpen
                || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen
                || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen
                || root.formattingDialogOpen || foreignFormat.visible
                || unsaved.visible) return
        thesaurusPopup.prepare(documentSession.documentEpoch,
                                documentSession.textContextGeneration)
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
                || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen
                || root.documentPropertiesOpen || root.formattingDialogOpen || foreignFormat.visible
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
    function requestParagraphIndents() {
        const command = commandRegistry.get("writer.paragraphDialog")
        if (!command || !command.enabled || root.designMode || root.scaleMode
                || root.saveAsOpen || root.portableExportOpen
                || root.documentInsertionOpen || root.imageInsertionOpen
                || root.tableInsertionOpen || root.splitTableCellOpen
                || root.tablePropertiesOpen || root.tableConversionOpen
                || root.bookmarkInsertionOpen || root.sectionInsertionOpen
                || root.hyperlinkInsertionOpen || root.referenceInsertionOpen
                || root.commentInsertionOpen || root.goToPageOpen
                || root.literalReplaceOpen || root.specialCharacterOpen
                || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen
                || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen || foreignFormat.visible
                || unsaved.visible) return
        paragraphIndentPopup.prepare(documentSession.documentEpoch,
                                     documentSession.textContextGeneration)
    }
    function requestPageColumns() {
        const command = commandRegistry.get("writer.pageColumns")
        if (!command || !command.enabled || root.designMode || root.scaleMode
                || root.saveAsOpen || root.portableExportOpen
                || root.documentInsertionOpen || root.imageInsertionOpen
                || root.tableInsertionOpen || root.splitTableCellOpen
                || root.tablePropertiesOpen || root.tableConversionOpen
                || root.bookmarkInsertionOpen || root.sectionInsertionOpen
                || root.hyperlinkInsertionOpen || root.referenceInsertionOpen
                || root.commentInsertionOpen || root.goToPageOpen
                || root.literalReplaceOpen || root.specialCharacterOpen
                || root.tableOfContentsOpen || root.indexEntryOpen
                || root.tableCaptionOpen || root.wordCountOpen
                || root.spellingOpen || root.thesaurusOpen
                || root.documentPropertiesOpen || root.formattingDialogOpen
                || foreignFormat.visible || unsaved.visible)
            return
        pageColumnsPopup.prepare(documentSession.documentEpoch,
                                 documentSession.textContextGeneration)
    }
    function requestCharacterFormat() {
        const command = commandRegistry.get("writer.characterDialog")
        if (!command || !command.enabled || root.designMode || root.scaleMode
                || root.saveAsOpen || root.portableExportOpen
                || root.documentInsertionOpen || root.imageInsertionOpen
                || root.tableInsertionOpen || root.splitTableCellOpen
                || root.tablePropertiesOpen || root.tableConversionOpen
                || root.bookmarkInsertionOpen || root.sectionInsertionOpen
                || root.hyperlinkInsertionOpen || root.referenceInsertionOpen
                || root.commentInsertionOpen || root.goToPageOpen
                || root.literalReplaceOpen || root.specialCharacterOpen
                || root.tableOfContentsOpen || root.indexEntryOpen
                || root.tableCaptionOpen || root.wordCountOpen
                || root.spellingOpen || root.thesaurusOpen
                || root.documentPropertiesOpen || root.formattingDialogOpen
                || foreignFormat.visible || unsaved.visible) return
        characterFormatPopup.prepare(documentSession.documentEpoch,
                                     documentSession.textContextGeneration)
    }
    function requestBookmarkInsertion() {
        const command = commandRegistry.get("writer.insertBookmark")
        if (!command || !command.enabled || root.designMode || root.scaleMode || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen || foreignFormat.visible || unsaved.visible) return
        bookmarkDialog.prepare(documentSession.documentEpoch,
                               documentSession.bookmarkCatalogueGeneration)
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
                || root.specialCharacterOpen || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen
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
                || root.specialCharacterOpen || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen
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
                || root.specialCharacterOpen || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen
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
    function applyCharacterStyle(styleName) {
        if (root.designMode || root.scaleMode || root.paragraphStyleDeletionOpen)
            return
        if (commandRegistry.setValue("writer.characterStyle", styleName))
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
                root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.paragraphStyleCreationOpen ||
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
        if (!command || !command.enabled || root.designMode || root.scaleMode || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen || foreignFormat.visible || unsaved.visible) return
        hyperlinkDialog.prepare(documentSession.documentEpoch,
                                documentSession.textContextGeneration,
                                documentSession.hyperlinkSelectionText)
    }
    function presentHyperlinkOpen(epoch, requestId, url) {
        if (epoch !== documentSession.documentEpoch
                || requestId !== documentSession.hyperlinkOpenRequestId
                || !documentSession.hyperlinkOpenPending)
            return
        if (root.designMode || root.scaleMode || root.saveAsOpen
                || root.portableExportOpen || root.documentInsertionOpen
                || root.imageInsertionOpen || root.tableInsertionOpen
                || root.splitTableCellOpen || root.tablePropertiesOpen
                || root.tableConversionOpen || root.bookmarkInsertionOpen
                || root.sectionInsertionOpen || hyperlinkDialog.visible
                || root.referenceInsertionOpen || root.commentInsertionOpen
                || root.goToPageOpen || root.literalReplaceOpen
                || root.specialCharacterOpen || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen
                || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen
                || foreignFormat.visible || unsaved.visible || palette.visible) {
            documentSession.cancelHyperlinkOpen(epoch, requestId)
            return
        }
        openLinkDialog.prepare(epoch, requestId, url.toString())
    }
    function requestReferenceInsertion() {
        const command = commandRegistry.get("writer.insertReference")
        if (!command || !command.enabled || root.designMode || root.scaleMode || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen || foreignFormat.visible || unsaved.visible) return
        referenceDialog.prepare(documentSession.documentEpoch,
                                documentSession.textContextGeneration)
    }
    function requestSpecialCharacterInsertion() {
        const command = commandRegistry.get("writer.insertSpecialCharacter")
        if (!command || !command.enabled || root.designMode || root.scaleMode || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen || foreignFormat.visible || unsaved.visible) return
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
        if (!command || !command.enabled || root.designMode || root.scaleMode || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen || foreignFormat.visible || unsaved.visible) return
        tableOfContentsDialog.requestEpoch = documentSession.documentEpoch
        tableOfContentsDialog.requestContextGeneration = documentSession.textContextGeneration
        tableOfContentsDialog.waiting = false
        tableOfContentsDialog.problem = ""
        tableOfContentsDialog.open()
    }
    function requestIndexEntryInsertion() {
        const command = commandRegistry.get("writer.insertIndexEntry")
        if (!command || !command.enabled || root.designMode || root.scaleMode
                || root.saveAsOpen || root.portableExportOpen
                || root.documentInsertionOpen || root.imageInsertionOpen
                || root.tableInsertionOpen || root.splitTableCellOpen
                || root.tablePropertiesOpen || root.tableConversionOpen
                || root.bookmarkInsertionOpen || root.sectionInsertionOpen
                || root.hyperlinkInsertionOpen || root.referenceInsertionOpen
                || root.commentInsertionOpen || root.goToPageOpen
                || root.literalReplaceOpen || root.specialCharacterOpen
                || root.tableOfContentsOpen || root.indexEntryOpen
                || root.tableCaptionOpen || root.wordCountOpen
                || root.spellingOpen || root.thesaurusOpen
                || root.documentPropertiesOpen || root.formattingDialogOpen
                || foreignFormat.visible || unsaved.visible) return
        indexDialog.requestEpoch = documentSession.documentEpoch
        indexDialog.requestContextGeneration = documentSession.textContextGeneration
        indexDialog.requestText = documentSession.selectedText
        indexDialog.waiting = false
        indexDialog.problem = ""
        indexDialog.open()
    }
    function requestTableOfContentsEdit() {
        const command = commandRegistry.get("writer.editTableOfContents")
        if (!command || !command.enabled || root.designMode || root.scaleMode || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen || foreignFormat.visible || unsaved.visible) return
        tocEditDialog.requestEpoch = documentSession.documentEpoch
        tocEditDialog.requestContextGeneration = documentSession.textContextGeneration
        tocEditDialog.waiting = false
        tocEditDialog.problem = ""
        tocEditTitle.text = ""
        tocEditDialog.open()
    }
    function requestTableCaptionInsertion() {
        const command = commandRegistry.get("writer.insertTableCaption")
        if (!command || !command.enabled || root.designMode || root.scaleMode
                || root.saveAsOpen || root.portableExportOpen
                || root.documentInsertionOpen || root.imageInsertionOpen
                || root.tableInsertionOpen || root.splitTableCellOpen
                || root.tablePropertiesOpen || root.tableConversionOpen
                || root.bookmarkInsertionOpen || root.sectionInsertionOpen
                || root.hyperlinkInsertionOpen || root.referenceInsertionOpen
                || root.commentInsertionOpen || root.goToPageOpen
                || root.literalReplaceOpen || root.specialCharacterOpen
                || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen
                || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen
                || foreignFormat.visible || unsaved.visible) return
        captionDialog.requestEpoch = documentSession.documentEpoch
        captionDialog.target = documentSession.captionTarget
        captionDialog.requestContextGeneration = documentSession.textContextGeneration
        captionDialog.requestTableContextGeneration = documentSession.tableContextGeneration
        captionDialog.requestGraphicId = documentSession.graphicSelectionId
        captionDialog.requestGraphicGeneration = documentSession.graphicSelectionGeneration
        captionDialog.waiting = false
        captionDialog.problem = ""
        captionText.text = ""
        captionDialog.open()
    }
    function requestCommentInsertion() {
        const command = commandRegistry.get("writer.insertComment")
        if (!command || !command.enabled || root.designMode || root.scaleMode || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen || foreignFormat.visible || unsaved.visible) return
        commentDialog.requestEpoch = documentSession.documentEpoch
        commentDialog.requestContextGeneration = documentSession.textContextGeneration
        commentDialog.waiting = false; commentDialog.problem = ""
        commentText.text = ""
        commentAuthor.text = qsTr("LibreOffice Modern")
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
        if (!command || !command.enabled || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen || foreignFormat.visible || unsaved.visible) return
        const picker = imageInsertionComponent.createObject(root, {requestEpoch: documentSession.documentEpoch})
        if (!picker) return
        root.imageInsertionDialog = picker
        const current = documentSession.documentUrl.toString()
        picker.currentFolder = current.slice(0, current.lastIndexOf("/") + 1)
        picker.open()
    }
    function requestImageReplacement() {
        const command = commandRegistry.get("writer.replaceImage")
        if (!command || !command.enabled || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen || foreignFormat.visible || unsaved.visible) return
        const picker = imageInsertionComponent.createObject(root, {
            replacementMode: true,
            requestEpoch: documentSession.documentEpoch,
            requestGraphicGeneration: documentSession.graphicSelectionGeneration
        })
        if (!picker) return
        root.imageInsertionDialog = picker
        const current = documentSession.documentUrl.toString()
        picker.currentFolder = current.slice(0, current.lastIndexOf("/") + 1)
        picker.open()
    }
    function requestDocumentInsertion() {
        const command = commandRegistry.get("writer.insertDocument")
        if (!command || !command.enabled || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen || foreignFormat.visible || unsaved.visible) return
        const picker = documentInsertionComponent.createObject(root, {requestEpoch: documentSession.documentEpoch})
        if (!picker) return
        root.documentInsertionDialog = picker
        const current = documentSession.documentUrl.toString()
        picker.currentFolder = current.slice(0, current.lastIndexOf("/") + 1)
        picker.open()
    }
    function requestSaveAs() {
        const command = commandRegistry.get("file.saveAs")
        if (!command || !command.enabled || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen || foreignFormat.visible) return
        openSaveAsPicker(documentSession.documentUrl,
                         documentSession.title.toLowerCase().endsWith(".docx") ? "docx" : "odt",
                         documentSession.documentEpoch)
    }
    function requestPdfExport(withOptions) {
        const command = commandRegistry.get(withOptions ? "file.exportPdfOptions"
                                                        : "file.exportPdf")
        if (!command || !command.enabled || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen || foreignFormat.visible || unsaved.visible) return
        root.copyNoticeState = 0
        root.exportNoticeState = 0
        if (withOptions) {
            pdfOptionsPopup.prepare(documentSession.documentEpoch,
                                    documentSession.physicalPageCount)
        } else {
            const target = documentSession.documentUrl.toString()
                .replace(/\.(odt|docx)$/i, ".pdf")
            openFilePicker(target, "pdf", documentSession.documentEpoch, true)
        }
    }
    function requestEpubExport() {
        const command = commandRegistry.get("file.exportEpub")
        if (!command || !command.enabled || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen || foreignFormat.visible || unsaved.visible) return
        const target = documentSession.documentUrl.toString().replace(/\.(odt|docx)$/i, ".epub")
        root.copyNoticeState = 0
        root.exportNoticeState = 0
        openFilePicker(target, "epub", documentSession.documentEpoch,
                       false, false, true)
    }
    function requestGenericExport() {
        const command = commandRegistry.get("file.exportGeneric")
        if (!command || !command.enabled || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen || foreignFormat.visible || unsaved.visible) return
        // Writer 25.8.3.2's generic ExportTo slot opens one export-only
        // file picker.  This bounded frontend exposes only the two
        // user-facing filters whose typed backends are already verified;
        // diagnostic XML and unsupported Markdown remain absent.
        const target = documentSession.documentUrl.toString().replace(/\.(odt|docx)$/i, ".pdf")
        root.copyNoticeState = 0
        root.exportNoticeState = 0
        openFilePicker(target, "pdf", documentSession.documentEpoch,
                       false, false, false, true)
    }
    function requestSaveCopy() {
        const command = commandRegistry.get("file.saveCopy")
        if (!command || !command.enabled || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen || foreignFormat.visible || unsaved.visible) return
        const current = documentSession.documentUrl.toString()
        const target = current === "" ? "" : current.replace(/\.(odt|docx)$/i, "-copy.odt")
        root.exportNoticeState = 0
        root.copyNoticeState = 0
        openFilePicker(target, "odt", documentSession.documentEpoch, false, true)
    }
    function openSaveAsPicker(target, format, epoch) { openFilePicker(target, format, epoch, false) }
    function nameStandardDialogButtons(item, acceptLabel) {
        if (!item) return
        if (item.visible && item.text !== undefined
                && acceptLabel.length > 0
                && item.DialogButtonBox.buttonRole === DialogButtonBox.AcceptRole)
            item.text = acceptLabel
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
                nameStandardDialogButtons(item.children[i], acceptLabel)
    }
    function nameFileDialogButtons(picker) {
        Qt.callLater(function() {
            if (picker && picker.visible && root.Overlay.overlay)
                root.nameStandardDialogButtons(root.Overlay.overlay,
                                               picker.acceptLabel)
        })
    }
    function openFilePicker(target, format, epoch, pdf, copy, epub, genericExport,
                            pdfOptions) {
        if (root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || !documentSession.ready || epoch !== documentSession.documentEpoch) return
        // Qt 6.11's fallback caches a ComboBox index across opens even when
        // the public name-filter changes. Use a fresh public FileDialog and
        // put the current format first so displayed filter and proxy agree.
        const picker = saveAsComponent.createObject(root, {
            initialFormat: format, requestEpoch: epoch, pdfExportMode: pdf,
            saveCopyMode: copy === true, epubExportMode: epub === true,
            genericExportMode: genericExport === true, pdfOptionsMode: !!pdfOptions,
            pdfPageRange: pdfOptions ? pdfOptions.range : "",
            pdfPageCount: pdfOptions ? pdfOptions.count : 0
        })
        if (!picker) return
        if (pdf) root.pdfExportDialog = picker
        else if (epub === true) root.epubExportDialog = picker
        else if (genericExport === true) root.genericExportDialog = picker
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
            if (!root.saveAsOpen && !root.portableExportOpen && !root.documentInsertionOpen && !root.imageInsertionOpen && !root.tableInsertionOpen && !root.splitTableCellOpen && !root.tablePropertiesOpen && !root.tableConversionOpen && !root.bookmarkInsertionOpen && !root.sectionInsertionOpen && !root.hyperlinkInsertionOpen && !root.referenceInsertionOpen && !root.specialCharacterOpen && !root.tableOfContentsOpen && !root.indexEntryOpen && !root.tableCaptionOpen && !root.wordCountOpen && !root.spellingOpen && !root.thesaurusOpen && !root.documentPropertiesOpen && !root.formattingDialogOpen && !root.paragraphStyleCreationOpen && !root.paragraphStyleDeletionOpen && !root.commentInsertionOpen && !root.goToPageOpen && !root.literalReplaceOpen && !root.pasteSpecialOpen && !foreignFormat.visible && root.visible && !unsaved.visible && !palette.visible && documentSession.ready && !root.designMode && !root.scaleMode) {
                root.requestActivate()
                document.forceActiveFocus()
            }
        })
    }
    Connections {
        target: commandRegistry
        function onGoToPageRequested() { root.requestGoToPage() }
        function onFindRequested() { root.requestFind() }
        function onFindReplaceRequested() { root.requestFindReplace() }
        function onPasteSpecialRequested() { root.requestPasteSpecial() }
        function onInsertTableRequested() { root.requestTableInsertion() }
        function onSplitTableCellRequested() { root.requestSplitTableCell() }
        function onTablePropertiesRequested() { root.requestTableProperties() }
        function onConvertTextToTableRequested() { root.requestTextToTable() }
        function onConvertTableToTextRequested() { root.requestTableToText() }
        function onSortRequested(mode) { root.requestSort(mode) }
        function onWordCountRequested() { root.requestWordCount() }
        function onSpellingRequested() { root.requestSpelling() }
        function onThesaurusRequested() { root.requestThesaurus() }
        function onDocumentPropertiesRequested() {
            root.requestDocumentProperties()
        }
        function onParagraphDialogRequested() {
            root.requestParagraphIndents()
        }
        function onPageColumnsDialogRequested() {
            root.requestPageColumns()
        }
        function onCharacterDialogRequested() {
            root.requestCharacterFormat()
        }
        function onCreateParagraphStyleRequested() { root.requestParagraphStyleCreation() }
        function onInsertBookmarkRequested() { root.requestBookmarkInsertion() }
        function onInsertSectionRequested() { root.requestSectionInsertion() }
        function onEditSectionsRequested() { root.requestSectionRename() }
        function onInsertHyperlinkRequested() { root.requestHyperlinkInsertion() }
        function onInsertReferenceRequested() { root.requestReferenceInsertion() }
        function onInsertSpecialCharacterRequested() { root.requestSpecialCharacterInsertion() }
        function onInsertTableOfContentsRequested() { root.requestTableOfContentsInsertion() }
        function onInsertIndexEntryRequested() { root.requestIndexEntryInsertion() }
        function onInsertTableCaptionRequested() { root.requestTableCaptionInsertion() }
        function onEditTableOfContentsRequested() { root.requestTableOfContentsEdit() }
        function onInsertCommentRequested() { root.requestCommentInsertion() }
        function onInsertImageRequested() { root.requestImageInsertion() }
        function onReplaceImageRequested() { root.requestImageReplacement() }
        function onInsertDocumentRequested() { root.requestDocumentInsertion() }
        function onSaveAsRequested() { root.requestSaveAs() }
        function onSaveCopyRequested() { root.requestSaveCopy() }
        function onExportPdfRequested() { root.requestPdfExport() }
        function onExportPdfOptionsRequested() { root.requestPdfExport(true) }
        function onExportEpubRequested() { root.requestEpubExport() }
        function onExportRequested() { root.requestGenericExport() }
    }
    Connections {
        target: documentSession
        function onSaveAsRequired(epoch) {
            if (epoch === documentSession.documentEpoch) root.requestSaveAs()
        }
    }
    function requestGoToPage() {
        const command = commandRegistry.get("edit.gotoPage")
        if (!command || !command.enabled || root.designMode || root.scaleMode || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen || foreignFormat.visible || unsaved.visible) return
        pageDialog.requestEpoch = documentSession.documentEpoch
        pageDialog.waiting = false; pageDialog.problem = ""
        pageNumber.value = documentSession.currentPhysicalPage
        pageDialog.open()
    }
    function requestPasteSpecial() {
        const command = commandRegistry.get("edit.pasteSpecial")
        if (!command || !command.enabled || root.designMode || root.scaleMode
                || root.saveAsOpen || root.portableExportOpen
                || root.documentInsertionOpen || root.imageInsertionOpen
                || root.tableInsertionOpen || root.splitTableCellOpen
                || root.tablePropertiesOpen || root.tableConversionOpen
                || root.bookmarkInsertionOpen || root.sectionInsertionOpen
                || root.hyperlinkInsertionOpen || root.referenceInsertionOpen
                || root.commentInsertionOpen || root.goToPageOpen
                || root.literalReplaceOpen || root.pasteSpecialOpen
                || root.specialCharacterOpen || root.tableOfContentsOpen
                || root.indexEntryOpen || root.tableCaptionOpen
                || root.wordCountOpen || root.spellingOpen
                || root.thesaurusOpen || root.documentPropertiesOpen
                || root.formattingDialogOpen || foreignFormat.visible
                || unsaved.visible)
            return
        pasteSpecialPopup.prepare(documentSession.documentEpoch)
    }
    Shortcut { sequences: ["Ctrl+G", "Ctrl+Shift+F5"]; enabled: documentSession.pageNavigationAvailable && !root.aboutOpen && !root.manualBreakOpen && !root.goToPageOpen && !root.paragraphStyleCreationOpen && !root.paragraphStyleDeletionOpen; onActivated: commandRegistry.trigger("edit.gotoPage") }
    function requestFind(focusQuery) {
        const command = commandRegistry.get("edit.find")
        if (!command || !command.enabled || root.designMode || root.scaleMode || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen || foreignFormat.visible || unsaved.visible) return
        findBar.visible = true
        const epoch = documentSession.documentEpoch
        if (focusQuery === false) {
            findBar.prepareEpoch(epoch)
            return
        }
        findBar.focusQuery(epoch)
        Qt.callLater(function() { if (findBar.visible && epoch === documentSession.documentEpoch) findBar.focusQuery(epoch) })
    }
    Shortcut { sequence: "Ctrl+F"; enabled: documentSession.ready && !root.aboutOpen && !root.manualBreakOpen && !root.paragraphStyleCreationOpen && !root.paragraphStyleDeletionOpen; onActivated: commandRegistry.trigger("edit.find") }
    function requestFindReplace() {
        if (root.literalReplaceOpen) {
            if (!replaceDialog.modal)
                replaceDialog.close()
            return
        }
        const command = commandRegistry.get("edit.findReplace")
        if (!command || !command.enabled || root.designMode || root.scaleMode || root.saveAsOpen || root.portableExportOpen || root.documentInsertionOpen || root.imageInsertionOpen || root.tableInsertionOpen || root.splitTableCellOpen || root.tablePropertiesOpen || root.tableConversionOpen || root.bookmarkInsertionOpen || root.sectionInsertionOpen || root.hyperlinkInsertionOpen || root.referenceInsertionOpen || root.commentInsertionOpen || root.goToPageOpen || root.literalReplaceOpen || root.specialCharacterOpen || root.tableOfContentsOpen || root.indexEntryOpen || root.tableCaptionOpen || root.wordCountOpen || root.spellingOpen || root.thesaurusOpen || root.documentPropertiesOpen || root.formattingDialogOpen || foreignFormat.visible || unsaved.visible) return
        replaceDialog.prepare("", false, "", documentSession.documentEpoch, false)
    }
    Shortcut {
        sequence: "Ctrl+H"
        autoRepeat: false
        enabled: documentSession.ready && !root.aboutOpen && !root.manualBreakOpen
                 && (!root.literalReplaceOpen || (!replaceDialog.modal && document.activeFocus))
                 && !root.paragraphStyleCreationOpen && !root.paragraphStyleDeletionOpen
        onActivated: {
            if (root.literalReplaceOpen)
                replaceDialog.close()
            else
                commandRegistry.trigger("edit.findReplace")
        }
    }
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
        function onExportedHtml(success, target) {
            root.exportNoticeEpoch = documentSession.documentEpoch
            root.exportNoticeState = success
                ? (documentSession.dirty ? 6 : 5) : 0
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
            if (!hyperlinkDialog.visible || !hyperlinkDialog.waiting || epoch !== hyperlinkDialog.requestEpoch || contextGeneration !== hyperlinkDialog.requestContextGeneration || text !== hyperlinkDialog.displayText || url !== hyperlinkDialog.targetUrl) return
            hyperlinkDialog.waiting = false; hyperlinkDialog.problem = error
            if (inserted) hyperlinkDialog.close()
        }
        function onHyperlinkOpenRequested(epoch, requestId, url) {
            root.presentHyperlinkOpen(epoch, requestId, url)
        }
        function onHyperlinkOpenFinished(epoch, requestId, url, opened, error) {
            if (!openLinkDialog.visible || epoch !== openLinkDialog.requestEpoch
                    || requestId !== openLinkDialog.requestId)
                return
            openLinkDialog.problem = error
            if (opened || error === "")
                openLinkDialog.close()
        }
        function onReferenceInsertionFinished(epoch, contextGeneration, target, inserted, error) {
            if (!referenceDialog.visible || !referenceDialog.waiting || epoch !== referenceDialog.requestEpoch || contextGeneration !== referenceDialog.requestContextGeneration || target !== referenceDialog.targetText) return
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
        function onIndexEntryFinished(epoch, contextGeneration, selectedText,
                                      inserted, error) {
            if (!indexDialog.visible || !indexDialog.waiting
                    || epoch !== indexDialog.requestEpoch
                    || contextGeneration !== indexDialog.requestContextGeneration
                    || selectedText !== indexDialog.requestText) return
            indexDialog.waiting = false
            indexDialog.problem = error
            if (inserted) indexDialog.close()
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
        function onTableCaptionFinished(epoch, contextGeneration,
                                        tableContextGeneration, caption,
                                        inserted, error) {
            if (!captionDialog.visible || !captionDialog.waiting
                    || captionDialog.target !== "table"
                    || epoch !== captionDialog.requestEpoch
                    || contextGeneration !== captionDialog.requestContextGeneration
                    || tableContextGeneration !== captionDialog.requestTableContextGeneration
                    || caption !== captionText.text.trim()) return
            captionDialog.waiting = false
            captionDialog.problem = error
            if (inserted) captionDialog.close()
        }
        function onImageCaptionFinished(epoch, graphicGeneration, graphicId,
                                        caption, inserted, error) {
            if (!captionDialog.visible || !captionDialog.waiting
                    || captionDialog.target !== "image"
                    || epoch !== captionDialog.requestEpoch
                    || graphicGeneration !== captionDialog.requestGraphicGeneration
                    || graphicId !== captionDialog.requestGraphicId
                    || caption !== captionText.text.trim()) return
            captionDialog.waiting = false
            captionDialog.problem = error
            if (inserted) captionDialog.close()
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
            wordCountPopup.live = success && data.live === true
            wordCountPopup.data = success ? data : ({})
            wordCountPopup.problem = error
            wordCountPopup.open()
        }
        function onWordCountLiveChanged(epoch, ticket, data) {
            if (!wordCountPopup.visible || epoch !== wordCountPopup.requestEpoch
                    || ticket !== wordCountPopup.requestTicket) return
            if (!data.wordsLabel) {
                wordCountPopup.close()
                return
            }
            wordCountPopup.data = data
        }
        function onSpellingDialogPrepared(epoch, contextGeneration, ticket,
                                           data, success, error) {
            if (!spellingPopup.waiting
                    || epoch !== spellingPopup.requestEpoch) return
            spellingPopup.waiting = false
            if (success)
                spellingPopup.requestContextGeneration = contextGeneration
            spellingPopup.preparationTicket = success ? ticket : 0
            spellingPopup.data = success ? data : ({})
            spellingPopup.problem = error
            spellingPopup.open()
        }
        function onSpellingSuggestionApplied(epoch, contextGeneration,
                                              preparationTicket, changed,
                                              error) {
            if (!spellingPopup.visible || !spellingPopup.waiting
                    || epoch !== spellingPopup.requestEpoch
                    || contextGeneration !==
                       spellingPopup.requestContextGeneration
                    || preparationTicket !==
                       spellingPopup.preparationTicket) return
            spellingPopup.waiting = false
            spellingPopup.problem = error
            if (changed) spellingPopup.close()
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
            if (documentSession.ready && root.startCenterOpenTarget.toString() !== "") {
                if (root.startCenterOpenTarget.toString() === documentSession.documentUrl.toString()) {
                    // Recovery can stop and reopen the helper at a new epoch.
                    // Focus only after this Start Center target actually opens.
                    root.activateWindowForDocumentFocus = false
                    root.pendingDocumentFocusEpoch = documentSession.documentEpoch
                }
                root.startCenterOpenTarget = ""
            }
            if (root.pendingDocumentFocusEpoch === documentSession.documentEpoch &&
                    documentSession.ready) {
                const epoch = root.pendingDocumentFocusEpoch
                const activateWindow = root.activateWindowForDocumentFocus
                root.pendingDocumentFocusEpoch = -1
                root.activateWindowForDocumentFocus = false
                Qt.callLater(function() {
                    if (epoch === documentSession.documentEpoch &&
                            documentSession.ready && root.visible &&
                            !root.designMode && !root.scaleMode && !unsaved.visible) {
                        if (activateWindow)
                            root.requestActivate()
                        document.forceActiveFocus()
                    }
                })
            } else if (root.pendingDocumentFocusEpoch >= 0 &&
                       root.pendingDocumentFocusEpoch !== documentSession.documentEpoch) {
                root.pendingDocumentFocusEpoch = -1
                root.activateWindowForDocumentFocus = false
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
            if (spellingPopup.visible && (!documentSession.ready ||
                    spellingPopup.requestEpoch !==
                        documentSession.documentEpoch ||
                    (!spellingPopup.waiting &&
                     spellingPopup.requestContextGeneration !==
                         documentSession.textContextGeneration)))
                spellingPopup.close()
            if (root.bookmarkInsertionOpen && (!documentSession.ready || bookmarkDialog.requestEpoch !== documentSession.documentEpoch)) bookmarkDialog.close()
            if (sectionDialog.visible && (!documentSession.ready || sectionDialog.requestEpoch !== documentSession.documentEpoch)) sectionDialog.close()
            if (sectionRenamePopup.visible && (!documentSession.ready || sectionRenamePopup.requestEpoch !== documentSession.documentEpoch)) sectionRenamePopup.close()
            if (hyperlinkDialog.visible && (!documentSession.ready || hyperlinkDialog.requestEpoch !== documentSession.documentEpoch || hyperlinkDialog.requestContextGeneration !== documentSession.textContextGeneration)) hyperlinkDialog.close()
            if (openLinkDialog.visible && (!documentSession.hyperlinkOpenPending || !documentSession.ready || openLinkDialog.requestEpoch !== documentSession.documentEpoch || openLinkDialog.requestId !== documentSession.hyperlinkOpenRequestId)) openLinkDialog.close()
            if (root.referenceInsertionOpen && (!documentSession.ready || referenceDialog.requestEpoch !== documentSession.documentEpoch || referenceDialog.requestContextGeneration !== documentSession.textContextGeneration)) referenceDialog.close()
            if (root.specialCharacterOpen && (!documentSession.ready || specialCharacterDialog.requestEpoch !== documentSession.documentEpoch || specialCharacterDialog.requestContextGeneration !== documentSession.textContextGeneration)) specialCharacterDialog.close()
            if (tocDialog.visible && (!documentSession.ready || tableOfContentsDialog.requestEpoch !== documentSession.documentEpoch || tableOfContentsDialog.requestContextGeneration !== documentSession.textContextGeneration)) tableOfContentsDialog.close()
            if (indexDialog.visible && (!documentSession.ready ||
                    (!indexDialog.waiting &&
                     (indexDialog.requestEpoch !== documentSession.documentEpoch ||
                      indexDialog.requestContextGeneration !== documentSession.textContextGeneration ||
                      indexDialog.requestText !== documentSession.selectedText))))
                indexDialog.close()
            if (tocEditDialog.visible && (!documentSession.ready || (!tocEditDialog.waiting && (tocEditDialog.requestEpoch !== documentSession.documentEpoch || tocEditDialog.requestContextGeneration !== documentSession.textContextGeneration)))) tocEditDialog.close()
            if (captionDialog.visible && (!documentSession.ready ||
                    (!captionDialog.waiting &&
                     (captionDialog.requestEpoch !== documentSession.documentEpoch ||
                      captionDialog.requestContextGeneration !== documentSession.textContextGeneration ||
                      captionDialog.requestTableContextGeneration !== documentSession.tableContextGeneration))))
                captionDialog.close()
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
                imageInsertionDialog.requestEpoch !== documentSession.documentEpoch ||
                (imageInsertionDialog.replacementMode &&
                 imageInsertionDialog.requestGraphicGeneration !==
                     documentSession.graphicSelectionGeneration))) imageInsertionDialog.close()
            if (root.documentInsertionOpen && (!documentSession.ready ||
                documentInsertionDialog.requestEpoch !== documentSession.documentEpoch)) documentInsertionDialog.close()
            if (root.pdfExportOpen && (!documentSession.ready ||
                pdfExportDialog.requestEpoch !== documentSession.documentEpoch)) pdfExportDialog.close()
            if (root.epubExportOpen && (!documentSession.ready ||
                epubExportDialog.requestEpoch !== documentSession.documentEpoch)) epubExportDialog.close()
            if (root.genericExportOpen && (!documentSession.ready ||
                genericExportDialog.requestEpoch !== documentSession.documentEpoch)) genericExportDialog.close()
            if (root.saveCopyOpen && (!documentSession.ready ||
                saveCopyDialog.requestEpoch !== documentSession.documentEpoch)) saveCopyDialog.close()
            if (root.saveAsDialog !== null && saveAsDialog.visible && (!documentSession.ready ||
                saveAsDialog.requestEpoch !== documentSession.documentEpoch)) saveAsDialog.close()
            if (foreignFormat.visible && (!documentSession.ready ||
                foreignFormat.requestEpoch !== documentSession.documentEpoch)) foreignFormat.close()
            if (root.waitingForSave && !documentSession.savePending && !documentSession.ready) {
                root.waitingForSave = false
                root.protectionError = qsTr("Saving stopped without confirmation. Unsaved edits have not been recovered.")
            }
        }
        function onSaved(success) {
            if (!root.waitingForSave) return
            root.waitingForSave = false
            if (success && !documentSession.dirty && !documentSession.recoveryRequired) root.continueProtectedAction(false)
            else root.protectionError = qsTr("Saving did not confirm all edits. The document stays open.")
        }
    }
    Shortcut { sequence: "Ctrl+Shift+P"; enabled: !classicOptions.visible && !root.aboutOpen && !root.saveAsOpen && !root.portableExportOpen && !root.documentInsertionOpen && !root.tableInsertionOpen && !root.splitTableCellOpen && !root.tablePropertiesOpen && !root.tableConversionOpen && !root.bookmarkInsertionOpen && !root.sectionInsertionOpen && !root.hyperlinkInsertionOpen && !root.referenceInsertionOpen && !root.specialCharacterOpen && !root.tableOfContentsOpen && !root.indexEntryOpen && !root.tableCaptionOpen && !root.wordCountOpen && !root.spellingOpen && !root.thesaurusOpen && !root.documentPropertiesOpen && !root.formattingDialogOpen && !root.paragraphStyleCreationOpen && !root.paragraphStyleDeletionOpen && !root.commentInsertionOpen && !root.goToPageOpen; context: Qt.ApplicationShortcut; onActivated: palette.open() }
    Shortcut { sequence: "Ctrl+N"; enabled: !classicOptions.visible && !root.aboutOpen && !root.saveAsOpen && !root.portableExportOpen && !root.documentInsertionOpen && !root.imageInsertionOpen && !root.tableInsertionOpen && !root.splitTableCellOpen && !root.tablePropertiesOpen && !root.tableConversionOpen && !root.bookmarkInsertionOpen && !root.sectionInsertionOpen && !root.hyperlinkInsertionOpen && !root.referenceInsertionOpen && !root.commentInsertionOpen && !root.goToPageOpen && !root.literalReplaceOpen && !root.specialCharacterOpen && !root.tableOfContentsOpen && !root.indexEntryOpen && !root.tableCaptionOpen && !root.wordCountOpen && !root.spellingOpen && !root.thesaurusOpen && !root.documentPropertiesOpen && !root.formattingDialogOpen && !root.paragraphStyleCreationOpen && !root.paragraphStyleDeletionOpen && !foreignFormat.visible && !unsaved.visible; context: Qt.ApplicationShortcut; onActivated: root.requestNewDocument() }
    Shortcut { sequence: "Ctrl+O"; enabled: !classicOptions.visible && !root.aboutOpen && !root.saveAsOpen && !root.portableExportOpen && !root.documentInsertionOpen && !root.tableInsertionOpen && !root.splitTableCellOpen && !root.tablePropertiesOpen && !root.tableConversionOpen && !root.bookmarkInsertionOpen && !root.sectionInsertionOpen && !root.hyperlinkInsertionOpen && !root.referenceInsertionOpen && !root.specialCharacterOpen && !root.tableOfContentsOpen && !root.indexEntryOpen && !root.tableCaptionOpen && !root.wordCountOpen && !root.spellingOpen && !root.thesaurusOpen && !root.documentPropertiesOpen && !root.formattingDialogOpen && !root.paragraphStyleCreationOpen && !root.paragraphStyleDeletionOpen && !root.commentInsertionOpen && !root.goToPageOpen; context: Qt.ApplicationShortcut; onActivated: openDialog.open() }
    Shortcut {
        sequence: "Alt+F12"
        context: Qt.WindowShortcut
        autoRepeat: false
        enabled: classicChrome.visible && classicChrome.applicationOptionsAvailable
            && !root.aboutOpen && !openDialog.visible
        onActivated: classicOptions.open()
    }
    Shortcut {
        sequences: [StandardKey.Close]
        context: Qt.WindowShortcut
        autoRepeat: false
        enabled: documentSession.ready && !root.designMode && !root.scaleMode
                 && !floatingNavigator.active && !unsaved.visible
        // The shell owns document transitions and their save protection.
        onActivated: documentSession.close()
    }
    Shortcut {
        sequence: "Ctrl+Shift+J"
        context: Qt.WindowShortcut
        enabled: root.classicFullScreen
                 || (root.layoutMode === 0 && !root.designMode
                     && !root.writerStartPanelVisible
                     && !root.scaleMode && !root.aboutOpen && !root.saveAsOpen
                     && !root.portableExportOpen
                     && !root.documentInsertionOpen
                     && !root.imageInsertionOpen
                     && !root.tableInsertionOpen
                     && !root.splitTableCellOpen
                     && !root.tablePropertiesOpen
                     && !root.tableConversionOpen
                     && !root.bookmarkInsertionOpen
                     && !root.sectionInsertionOpen
                     && !root.hyperlinkInsertionOpen
                     && !root.referenceInsertionOpen
                     && !root.commentInsertionOpen
                     && !root.goToPageOpen
                     && !root.literalReplaceOpen
                     && !root.specialCharacterOpen
                     && !root.tableOfContentsOpen
                     && !root.indexEntryOpen
                     && !root.tableCaptionOpen
                     && !root.wordCountOpen
                     && !root.spellingOpen
                     && !root.thesaurusOpen
                     && !root.documentPropertiesOpen
                     && !root.formattingDialogOpen
                     && !root.paragraphStyleCreationOpen
                     && !root.paragraphStyleDeletionOpen
                     && !foreignFormat.visible && !unsaved.visible)
        onActivated: root.toggleClassicFullScreen()
    }
    Shortcut {
        sequence: "Ctrl+Shift+S"; context: Qt.WindowShortcut
        enabled: {
            const action = commandRegistry.get("file.saveAs")
            return action && action.enabled && !root.aboutOpen && !root.saveAsOpen && !root.portableExportOpen && !root.documentInsertionOpen && !root.imageInsertionOpen && !root.tableInsertionOpen && !root.splitTableCellOpen && !root.tablePropertiesOpen && !root.tableConversionOpen && !root.bookmarkInsertionOpen && !root.sectionInsertionOpen && !root.hyperlinkInsertionOpen && !root.referenceInsertionOpen && !root.commentInsertionOpen && !root.goToPageOpen && !root.literalReplaceOpen && !root.specialCharacterOpen && !root.tableOfContentsOpen && !root.indexEntryOpen && !root.tableCaptionOpen && !root.wordCountOpen && !root.spellingOpen && !root.thesaurusOpen && !root.documentPropertiesOpen && !root.formattingDialogOpen && !root.paragraphStyleCreationOpen && !root.paragraphStyleDeletionOpen && !foreignFormat.visible && !unsaved.visible
        }
        onActivated: commandRegistry.trigger("file.saveAs")
    }
    Shortcut {
        // Writer 25.8.3.2 maps F11 to DesignerDialog on Linux/Windows.
        sequence: "F11"
        context: Qt.WindowShortcut
        autoRepeat: false
        enabled: root.classicStylesShortcutAvailable && !inspectorDrawer.visible
        onActivated: {
            if (desktopSidebar.visible && desktopSidebar.deck === 1) {
                root.classicSidebarVisible = false
                Qt.callLater(document.forceActiveFocus)
                return
            }
            classicChrome.stylesRequested()
            if (root.desktopSidebarAvailable)
                Qt.callLater(desktopSidebar.focusStyles)
        }
    }
    Shortcut {
        sequence: classicChrome.sidebarShortcut
        context: Qt.WindowShortcut
        autoRepeat: false
        enabled: classicChrome.sidebarShortcut.length > 0 && classicChrome.sidebarAvailable
            && classicChrome.visible && !root.classicFullScreen && !root.designMode
            && !inspectorDrawer.visible
        onActivated: {
            classicChrome.sidebarRequested()
            if (root.desktopSidebarAvailable && !root.classicSidebarVisible && documentSession.ready)
                Qt.callLater(document.forceActiveFocus)
        }
    }
    Shortcut {
        // The transient Navigator and Writer share the window shortcut scope.
        sequence: classicChrome.navigatorShortcut
        context: Qt.WindowShortcut
        autoRepeat: false
        enabled: classicChrome.navigatorShortcut.length > 0 && floatingNavigator.available
        onActivated: classicChrome.navigatorRequested()
    }
    Shortcut {
        id: editorFocusShortcut
        sequence: "Ctrl+F6"
        context: Qt.WindowShortcut
        autoRepeat: false
        enabled: classicChrome.classicDesktopAccelerators && classicChrome.visible
            && root.classicDocumentViewport && !root.classicFullScreen && !root.designMode
            && documentSession.ready && !floatingNavigator.active
            && !inspectorDrawer.visible
        onActivated: document.forceActiveFocus(Qt.ShortcutFocusReason)
    }
    Shortcut {
        sequence: "F6"
        context: Qt.WindowShortcut
        autoRepeat: false
        enabled: editorFocusShortcut.enabled
        onActivated: root.moveClassicPaneFocus(1)
    }
    Shortcut {
        sequence: "Shift+F6"
        context: Qt.WindowShortcut
        autoRepeat: false
        enabled: editorFocusShortcut.enabled
        onActivated: root.moveClassicPaneFocus(-1)
    }
    Shortcut {
        sequence: "F10"
        context: Qt.WindowShortcut
        autoRepeat: false
        enabled: editorFocusShortcut.enabled
        onActivated: classicChrome.openFileMenuFromKeyboard()
    }
    Shortcut {
        // The pinned StartModule's File mnemonic is F in both en and zh_CN.
        sequence: "Alt+F"
        context: Qt.WindowShortcut
        autoRepeat: false
        enabled: root.writerStartPanelVisible && classicChrome.visible && !classicChrome.narrow
            && !classicChrome.menuVisible && !writerStartPanel.item?.recentActionsOpen
            && !root.aboutOpen && !openDialog.visible && !unsaved.visible
            && !palette.visible && !appearance.visible && !classicOptions.visible
            && !commandMenu.visible
        onActivated: classicChrome.openFileMenuFromKeyboard()
    }
    LmFloatingNavigator {
        id: floatingNavigator
        transientParent: root
        session: documentSession
        available: root.visible && classicChrome.visible && root.classicDesktopSurface
            && !root.classicFullScreen && !root.designMode && !root.scaleMode && documentSession.ready
    }
    ColumnLayout {
        anchors.fill: parent; spacing: 0
        Shortcut {
            sequence: "Ctrl+Q"
            context: Qt.WindowShortcut
            autoRepeat: false
            enabled: root.layoutMode === 0 && !root.designMode && !root.scaleMode
            onActivated: root.close()
        }
        Rectangle {
            objectName: "developmentHeader"
            visible: root.developmentToolsVisible && !root.classicFullScreen
            Layout.fillWidth: true; implicitHeight: LmTheme.controlHeight + 2 * LmTheme.spacing; color: LmTheme.surface
            RowLayout {
                anchors.fill: parent; anchors.margins: LmTheme.spacing; spacing: LmTheme.spacing
                Text { text: "LibreOffice Modern"; color: LmTheme.text; font.bold: true; font.pixelSize: LmTheme.bodySize; visible: !root.phone }
                LmButton { text: root.phone ? "↑" : qsTr("Open"); Accessible.name: qsTr("Open document"); onClicked: openDialog.open() }
                LmButton { objectName: "commandMenuButton"; text: "≡"; Accessible.name: qsTr("Command menu"); onClicked: commandMenu.popup() }
                Item { Layout.fillWidth: true }
                LmButton { text: "⌕"; Accessible.name: qsTr("Command palette"); onClicked: palette.open() }
                LmButton { visible: !root.phone; text: "◐"; Accessible.name: qsTr("Toggle dark mode"); onClicked: { const targetDark = !LmTheme.effectiveDark; LmTheme.colorMode = targetDark ? 1 : 0; LmTheme.dark = targetDark } }
                LmButton { objectName: "appearanceButton"; text: "⚙"; Accessible.name: qsTr("Appearance"); onClicked: appearance.open() }
            }
        }
        LmClassicChrome {
            id: classicChrome
            startCenter: root.writerStartPanelVisible
            desktopToolbarKeyboardNavigation: editorFocusShortcut.enabled
            documentActiveFocus: document.activeFocus
            color: root.classicFrameFace
            presentation: classicPresentation
            writerToolbarsAvailable: !root.writerStartPanelVisible
            // Writer keeps the contextual Table dock on the narrow document surface.
            tableToolbarDock: root.classicDocumentViewport
                && !root.designMode && !root.scaleMode && LmTheme.skin === 0
                ? classicBottomDock : null
            findToolbarAvailable: documentSession.ready
                && (findBar.visible || commandRegistry.get("edit.find").enabled)
            findToolbarVisible: findBar.visible
            onFindToolbarVisibilityRequested: function(visible) {
                if (visible) root.requestFind(false)
                else findBar.closeRequested()
            }
            Layout.fillWidth: true
            visible: root.layoutMode === 0 && !root.scaleMode &&
                     (!root.designMode || root.designScenario === 8)
                     && !root.classicFullScreen
            recentDocuments: recentDocumentsModel
            sidebarAvailable: !root.writerStartPanelVisible
                && (root.desktopSidebarAvailable || (documentSession.ready && !root.designMode))
            navigatorAvailable: floatingNavigator.available
            sidebarVisible: sidebarAvailable && (root.desktopSidebarAvailable || root.classicNarrowSidebarRail
                ? root.classicSidebarVisible : inspectorDrawer.visible)
            statusBarToggleAvailable: !root.writerStartPanelVisible
            statusBarVisible: root.classicStatusBarVisible
            rulerToggleAvailable: root.classicDocumentViewport && !root.writerStartPanelVisible
            rulerVisible: root.classicHorizontalRulerVisible
            verticalRulerVisible: root.classicVerticalRulerVisible
            verticalRulerToggleAvailable: root.classicDesktopSurface
                && documentSession.ready && !documentSession.readOnly
                && documentSession.verticalRulerGeometry.pageHeightMm100 > 0
            scrollbarToggleAvailable: root.classicDocumentViewport && !root.writerStartPanelVisible
            horizontalScrollbarVisible: root.classicHorizontalScrollbarVisible
            verticalScrollbarVisible: root.classicVerticalScrollbarVisible
            fullScreenAvailable: root.layoutMode === 0
                                 && !root.designMode && !root.scaleMode
                                 && !root.writerStartPanelVisible
            viewportZoomAvailable: documentSession.ready
            viewportWholePageAvailable: document.wholePageZoomAvailable
            viewportOptimalAvailable: document.optimalZoomAvailable
            viewportZoom: document.zoom
            onNewDocumentRequested: root.requestNewDocument()
            onOpenRequested: openDialog.open()
            onRecentDocumentRequested: target => root.requestOpenDocument(target)
            onClearRecentDocumentsRequested: recentDocumentsModel.clear()
            onCloseDocumentRequested: documentSession.close()
            onQuitRequested: root.close()
            onSidebarRequested: {
                if (!sidebarAvailable) return
                if (root.desktopSidebarAvailable || root.classicNarrowSidebarRail) {
                    root.classicSidebarVisible = !root.classicSidebarVisible
                    if (root.classicNarrowSidebarRail) {
                        if (!root.classicSidebarVisible) {
                            root.restoreNarrowSidebarDeck = inspectorDrawer.visible
                            inspectorDrawer.close()
                            Qt.callLater(document.forceActiveFocus)
                        } else if (root.restoreNarrowSidebarDeck) {
                            root.openNarrowSidebarDeck(drawerSidebar.deck)
                        }
                    }
                } else if (inspectorDrawer.visible) {
                    inspectorDrawer.close()
                } else {
                    root.openNarrowSidebarDeck(drawerSidebar.deck)
                }
            }
            onStylesRequested: {
                if (!sidebarAvailable)
                    return
                if (!root.desktopSidebarAvailable) {
                    root.openNarrowSidebarDeck(1)
                    return
                }
                desktopSidebar.deck = 1
                root.classicSidebarVisible = true
                root.inspectorOpen = true
            }
            onParagraphStyleRequested: function(styleName) {
                root.applyParagraphStyle(styleName)
            }
            onCharacterStyleRequested: function(styleName) {
                root.applyCharacterStyle(styleName)
            }
            onNavigatorRequested: floatingNavigator.toggle(root.activeFocusItem || document)
            onHelpRequested: root.openClassicHelp()
            onAboutRequested: classicAboutDialog.open()
            applicationOptionsAvailable: !root.designMode && !root.scaleMode
                && !root.classicFullScreen && !unsaved.visible && !classicOptions.visible
            onOptionsRequested: classicOptions.open()
            onCommandPaletteRequested: palette.open()
            onStatusBarVisibilityRequested: root.classicStatusBarVisible = !root.classicStatusBarVisible
            onRulerVisibilityRequested: root.classicHorizontalRulerVisible = !root.classicHorizontalRulerVisible
            onVerticalRulerVisibilityRequested: {
                root.classicVerticalRulerVisible = !root.classicVerticalRulerVisible
            }
            onHorizontalScrollbarVisibilityRequested: root.classicHorizontalScrollbarVisible = !root.classicHorizontalScrollbarVisible
            onVerticalScrollbarVisibilityRequested: root.classicVerticalScrollbarVisible = !root.classicVerticalScrollbarVisible
            onFullScreenRequested: root.toggleClassicFullScreen()
            onViewportZoomRequested: function(value) { document.zoom = value }
            onViewportWholePageRequested: document.zoomToFit()
            onViewportOptimalRequested: document.zoomToOptimal()
            onViewportPageWidthRequested: document.zoomToPageWidth()
            onViewportZoomDialogRequested: statusBar.openZoomDialog()
            onManualBreakRequested: function(epoch) {
                breakDialog.prepare(epoch)
            }
            onStartCenterMenuDismissed: {
                if (writerStartPanel.visible && writerStartPanel.item)
                    writerStartPanel.item.focusRecentOrOpenFile()
            }
            onFormattingCompleted: document.forceActiveFocus()
        }
        Rectangle {
            objectName: "classicFullScreenToolbar"
            visible: root.classicFullScreen && root.layoutMode === 0
                     && !root.designMode && !root.scaleMode
            Layout.fillWidth: true
            implicitHeight: visible ? LmTheme.controlHeight + 4 : 0
            color: LmTheme.surface
            border.color: LmTheme.border
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 2
                anchors.rightMargin: 2
                Item { Layout.fillWidth: true }
                LmButton {
                    objectName: "classicFullScreenExit"
                    flatWhenIdle: true
                    text: ""
                    icon.source: Qt.resolvedUrl("assets/classic/colibre/"
                        + (LmTheme.effectiveDark ? "dark/" : "light/")
                        + (Icons.shell[".uno:FullScreen"] || "fullscreen")
                        + ".svg")
                    icon.width: 16
                    icon.height: 16
                    Accessible.name: qsTr("Exit Full Screen")
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Exit Full Screen") + " (Ctrl+Shift+J)"
                    onClicked: root.toggleClassicFullScreen()
                }
            }
        }
        LmDocumentTabs { objectName: "developmentDocumentTabs"; visible: root.developmentToolsVisible && !root.classicFullScreen; Layout.fillWidth: true; modified: !!documentSession.dirty; title: (root.designMode ? qsTr("Design Lab · UI fixture") : documentSession.title || qsTr("Open an ODT or DOCX")) + (modified ? " •" : ""); onCloseRequested: if (!root.designMode) documentSession.close() }
        RowLayout {
            objectName: "developmentNavigation"
            visible: root.developmentToolsVisible && !root.classicFullScreen
            Layout.fillWidth: true; Layout.leftMargin: LmTheme.pageMargin; Layout.rightMargin: LmTheme.pageMargin; spacing: LmTheme.spacing
            LmButton { text: root.phone ? qsTr("Doc") : qsTr("Document"); checked: !root.scaleMode && !root.designMode; onClicked: { root.scaleMode = false; root.designMode = false } }
            LmButton { objectName: "designLabEntry"; text: qsTr("Design Lab"); checked: root.designMode; onClicked: { root.scaleMode = false; root.designMode = true } }
            LmButton { objectName: "classicReferenceEntry"; visible: root.designMode; text: "Classic"; checked: root.designScenario === 8; onClicked: root.designScenario = 8 }
            LmButton { text: root.phone ? qsTr("Scale") : qsTr("Models & scale"); checked: root.scaleMode; visible: !root.phone || !root.designMode; onClicked: { root.scaleMode = true; root.designMode = false } }
            Item { Layout.fillWidth: true }
            LmButton { text: root.phone ? "☰" : qsTr("Inspector"); Accessible.name: qsTr("Inspector"); checked: root.inspectorOpen; onClicked: { if (!root.desktopSidebarAvailable) inspectorDrawer.open(); else root.inspectorOpen = !root.inspectorOpen } }
            LmButton { objectName: "aboutButton"; text: qsTr("About"); visible: !root.phone; onClicked: designAbout.open() }
        }
        Loader { Layout.fillWidth: true; active: root.layoutMode === 1; visible: active && !root.designMode && !root.scaleMode; sourceComponent: LmCommandBar { narrow: root.phone; tablet: root.tablet; onMoreRequested: commandMenu.popup() } }
        LmNotification {
            objectName: "documentErrorNotice"; Layout.fillWidth: true; Layout.leftMargin: LmTheme.pageMargin; Layout.rightMargin: LmTheme.pageMargin
            visible: !root.classicFullScreen
                     && (documentSession.error !== ""
                         || root.applicationError !== ""
                         || (documentSession.ready
                             && (root.copyNotice !== ""
                                 || root.exportNotice !== "")))
            text: root.writerStartPanelVisible && root.startCenterOpenFailed
                  ? qsTr("Could not open “%1”. Choose another file.").arg(documentSession.title)
                  : (documentSession.error || root.applicationError
                      || root.copyNotice || root.exportNotice)
            severity: documentSession.error ? documentSession.errorSeverity
                    : root.applicationError ? "error" : "success"
        }
        RowLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 0; visible: !root.scaleMode && !root.designMode
            Rectangle {
                id: writerCanvas
                objectName: "documentCanvas"
                Layout.fillWidth: true; Layout.fillHeight: true
                // Qt VCL uses Mid for the workspace. Native tile alpha keeps
                // it separate from the painted page and its document colors.
                color: classicPresentation.workspace
                ColumnLayout {
                    anchors.fill: parent
                    anchors.rightMargin: documentVerticalScrollbar.visible
                        ? documentVerticalScrollbar.width
                            + documentVerticalScrollbar.anchors.rightMargin : 0
                    spacing: 0
                    LmClassicHorizontalRuler {
                        color: writerCanvas.color
                        platformTypography: root.classicDesktopPresentation
                        Layout.fillWidth: true
                        Layout.leftMargin: verticalRuler.visible ? verticalRuler.width : 0
                        visible: root.classicDocumentViewport
                                 && root.classicHorizontalRulerVisible
                                 && !root.classicFullScreen
                                 && !root.writerStartPanelVisible
                        documentView: document
                        session: documentSession
                    }
                    Item {
                        id: documentViewport
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        LmClassicVerticalRuler {
                            id: verticalRuler
                            color: writerCanvas.color
                            anchors.left: parent.left
                            anchors.top: parent.top
                            anchors.bottom: documentHorizontalScrollbar.visible
                                ? documentHorizontalScrollbar.top : parent.bottom
                            width: implicitWidth
                            visible: root.classicDesktopSurface
                                && root.classicHorizontalRulerVisible
                                && root.classicVerticalRulerVisible
                                && !root.classicFullScreen
                                && !root.writerStartPanelVisible
                            documentView: document
                            ruler: documentSession.verticalRulerGeometry
                        }
                        LmDocumentView {
                            id: document; objectName: "documentView"; anchors.fill: parent
                            anchors.leftMargin: verticalRuler.visible
                                ? verticalRuler.width : 0
                            anchors.bottomMargin: documentHorizontalScrollbar.visible
                                ? documentHorizontalScrollbar.height : 0
                            visible: !root.writerStartPanelVisible
                            session: documentSession; commands: commandRegistry
                            documentTopMargin: root.layoutMode === 0 ? 0 : 16
                            Shortcut {
                                sequence: classicChrome.characterFormatShortcut
                                context: Qt.WindowShortcut
                                autoRepeat: false
                                enabled: classicChrome.characterFormatShortcut.length > 0 && document.activeFocus
                                    && documentSession.ready && classicChrome.visible && !root.designMode
                                onActivated: commandRegistry.trigger("writer.characterDialog")
                            }
                            Keys.onPressed: function(event) {
                                if (root.layoutMode !== 0 || root.designMode || root.scaleMode
                                        || event.key !== Qt.Key_F8
                                        || (event.modifiers !== (Qt.ShiftModifier | Qt.AltModifier)
                                            && event.modifiers !== (Qt.ShiftModifier | Qt.ControlModifier)))
                                    return
                                event.accepted = true
                                if (!event.isAutoRepeat && documentSession.selectionModeAvailable)
                                    documentSession.setSelectionMode(
                                        documentSession.selectionMode === 3 ? 0 : 3,
                                        documentSession.documentEpoch)
                            }
                            onContextMenuRequested: function(position) {
                                classicChrome.openTextContextMenu(document,
                                                                  position)
                            }
                            onImageContextMenuRequested: function(position) {
                                classicChrome.openImageContextMenu(document,
                                                                   position)
                            }
                        }
                        ScrollBar {
                            id: documentHorizontalScrollbar
                            objectName: "classicDocumentHorizontalScrollbar"
                            anchors.left: document.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            height: 14
                            orientation: Qt.Horizontal
                            policy: ScrollBar.AlwaysOn
                            Binding on palette.mid {
                                when: classicPresentation.useAdwaitaColors
                                value: classicPresentation.scrollbarThumb
                            }
                            Binding on palette.dark {
                                when: classicPresentation.useAdwaitaColors
                                value: classicPresentation.scrollbarPressed
                            }
                            // Visibility changes the document height, which
                            // also invalidates its aggregate viewport metrics.
                            // Apply the decision once the layout has settled.
                            Binding {
                                target: documentHorizontalScrollbar
                                property: "visible"
                                delayed: true
                                value: root.classicDocumentViewport
                                    && root.classicHorizontalScrollbarVisible
                                    && !root.writerStartPanelVisible
                                    && ((root.classicDesktopSurface
                                         && !root.classicDesktopPresentation)
                                        || documentHorizontalScrollbar.size < 1)
                            }
                            readonly property real scrollableWidth:
                                Math.max(document.width,
                                         document.documentWidth + 32)
                            size: Math.min(1, document.width /
                                           Math.max(1, scrollableWidth))
                            position: document.scrollX /
                                      Math.max(1, scrollableWidth)
                            Accessible.name: qsTr("Horizontal Scroll Bar")
                            onPositionChanged: if (pressed)
                                document.scrollX = position * scrollableWidth
                        }
                        Text {
                            objectName: "emptyDocumentMessage"
                            anchors.centerIn: parent; width: parent.width - 2 * LmTheme.pageMargin; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
                            text: documentSession.error || (documentSession.title ? qsTr("Opening document…") : qsTr("Create a new Writer document, or open an ODT or DOCX file."))
                            color: documentSession.error ? LmTheme.error : LmTheme.muted
                            visible: !documentSession.ready && !root.writerStartPanelVisible
                            Accessible.name: text
                        }
                        Loader {
                            id: writerStartPanel
                            anchors.fill: parent
                            active: false
                            visible: root.writerStartPanelVisible
                            enabled: visible
                            // Load once on demand. Keeping the panel alive prevents
                            // a quick reopen from destroying incubating list items.
                            sourceComponent: LmWriterStartPanel {
                                classicStyle: classicPresentation
                                recentDocuments: recentDocumentsModel
                                onOpenFileRequested: openDialog.open()
                                fileDropEnabled: !openDialog.visible && !unsaved.visible && !root.aboutOpen
                                    && !classicOptions.visible
                                    && !classicChrome.menuVisible
                                onNewWriterRequested: root.requestNewDocument()
                                onDocumentRequested: target => root.requestOpenDocument(target)
                            }
                            onVisibleChanged: if (visible) Qt.callLater(present)
                            onLoaded: Qt.callLater(present)
                            function present() {
                                if (!visible)
                                    return
                                if (!active) {
                                    active = true
                                    return
                                }
                                if (!item)
                                    return
                                recentDocumentsModel.refreshAvailability()
                                // A user can enter File while the helper is still closing.
                                if (root.active && !classicChrome.menuVisible && !openDialog.visible
                                        && !unsaved.visible && !root.aboutOpen)
                                    item.focusOpenFile()
                            }
                        }
                    }
                }
                // Writer's left-ruler layout reserves one right gutter for
                // the full height of the ruler and edit area.
                ScrollBar {
                    id: documentVerticalScrollbar
                    objectName: "classicDocumentVerticalScrollbar"
                    anchors.top: parent.top
                    anchors.right: parent.right
                    // Keep the existing narrow edge swipe beside the thumb.
                    anchors.rightMargin: inspectorDrawer.interactive && !sidebarRail.visible
                        ? inspectorDrawer.dragMargin : 0
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: documentHorizontalScrollbar.visible
                        ? documentHorizontalScrollbar.height : 0
                    width: 14
                    orientation: Qt.Vertical
                    policy: ScrollBar.AlwaysOn
                    Binding on palette.mid {
                        when: classicPresentation.useAdwaitaColors
                        value: classicPresentation.scrollbarThumb
                    }
                    Binding on palette.dark {
                        when: classicPresentation.useAdwaitaColors
                        value: classicPresentation.scrollbarPressed
                    }
                    visible: root.classicDocumentViewport
                             && root.classicVerticalScrollbarVisible
                             && !root.writerStartPanelVisible
                    size: Math.min(1, document.height /
                                   Math.max(1, document.contentHeight))
                    position: document.scrollY /
                              Math.max(1, document.contentHeight)
                    Accessible.name: qsTr("Vertical Scroll Bar")
                    onPositionChanged: if (pressed)
                        document.scrollY = position * document.contentHeight
                }
            }
            LmClassicSidebar {
                id: desktopSidebar
                Layout.preferredWidth: root.classicDesktopSurface
                    ? Math.min(Math.max(root.classicSidebarDeckWidth, resizeMinimumWidth),
                               root.classicSidebarDeckLimit)
                    : LmTheme.panelWidth
                Layout.fillHeight: true
                visible: root.classicSidebarVisible && root.inspectorOpen
                         && root.desktopSidebarAvailable && !root.classicFullScreen
                         && !root.writerStartPanelVisible
                resizeEnabled: root.classicDesktopSurface
                paragraphLineSpacingAvailable: classicChrome.sidebarLineSpacingAvailable
                paragraphLineSpacingMenuOpen: classicChrome.sidebarLineSpacingMenuOpen
                onParagraphLineSpacingRequested: (anchor, returnToDocument) =>
                    classicChrome.openSidebarLineSpacing(anchor, returnToDocument)
                Keys.onPressed: function(event) {
                    if (!editorFocusShortcut.enabled || !event.matches(StandardKey.Save))
                        return
                    event.accepted = true
                    if (!event.isAutoRepeat)
                        commandRegistry.trigger("file.save")
                }
                onWidthRequested: function(requestedWidth) {
                    root.classicSidebarDeckWidth = Math.round(Math.min(root.classicSidebarDeckLimit,
                        Math.max(resizeMinimumWidth, requestedWidth)))
                }
                onCollapseRequested: {
                    root.inspectorOpen = false
                    Qt.callLater(sidebarRail.focusCurrentDeckButton)
                }
                onFormattingCompleted: document.forceActiveFocus()
                onCommentNavigationRequested: function(commentId) { root.navigateToComment(commentId) }
                onCommentDeletionRequested: function(commentId) { root.deleteComment(commentId) }
                onRedlineNavigationRequested: function(redlineId) { root.navigateToRedline(redlineId) }
                onRedlineDecisionRequested: function(redlineId, accept) { root.decideRedline(redlineId, accept) }
                onRedlineBulkDecisionRequested: function(accept) { root.decideAllRedlines(accept) }
                onParagraphStyleApplicationRequested: function(styleName) { root.applyParagraphStyle(styleName) }
                onCharacterStyleApplicationRequested: function(styleName) { root.applyCharacterStyle(styleName) }
                onParagraphStyleCreationRequested: root.requestParagraphStyleCreation()
                onParagraphStyleDeletionRequested: function(styleName) { root.requestParagraphStyleDeletion(styleName) }
            }
            LmClassicSidebarRail {
                id: sidebarRail
                classicStyle: classicPresentation
                color: root.classicFrameFace
                Layout.preferredWidth: implicitWidth
                Layout.fillHeight: true
                Layout.rightMargin: root.classicNarrowSidebarRail ? inspectorDrawer.dragMargin : 0
                visible: root.classicSidebarVisible
                         && (root.classicDesktopSurface || root.classicNarrowSidebarRail)
                         && !root.classicFullScreen
                         && !root.writerStartPanelVisible
                currentDeck: root.classicNarrowSidebarRail ? drawerSidebar.deck : desktopSidebar.deck
                expanded: root.classicNarrowSidebarRail ? inspectorDrawer.opened : root.inspectorOpen
                onDeckRequested: function(deck) {
                    if (root.classicNarrowSidebarRail) {
                        root.openNarrowSidebarDeck(deck)
                        return
                    }
                    desktopSidebar.deck = deck
                    root.classicSidebarVisible = true
                    root.inspectorOpen = true
                }
                onCollapseRequested: {
                    if (root.classicNarrowSidebarRail)
                        inspectorDrawer.close()
                    else
                        root.inspectorOpen = false
                }
                onSettingsDeckRequested: function(deck) {
                    if (root.classicNarrowSidebarRail) {
                        root.openNarrowSidebarDeck(deck)
                        return
                    }
                    desktopSidebar.deck = deck
                    root.classicSidebarVisible = true
                    root.inspectorOpen = true
                    Qt.callLater(document.forceActiveFocus)
                }
                onSettingsCloseRequested: {
                    root.classicSidebarVisible = false
                    if (root.classicNarrowSidebarRail)
                        root.restoreNarrowSidebarDeck = false
                    Qt.callLater(document.forceActiveFocus)
                }
            }
        }
        ScaleLab { id: scale; objectName: "scaleLab"; Layout.fillWidth: true; Layout.fillHeight: true; visible: root.scaleMode }
        DesignLab { id: design; Layout.fillWidth: true; Layout.fillHeight: true; classicInspectorOpen: root.classicSidebarVisible && root.inspectorOpen && root.desktopSidebarAvailable; visible: root.designMode && !root.scaleMode; onPaletteRequested: palette.open(); onMenuRequested: commandMenu.popup(); onDialogRequested: specimenDialog.open() }
        LmFindBar {
            id: findBar; Layout.fillWidth: true; visible: false
            onCloseRequested: { visible = false; if (documentSession.ready && !root.designMode && !root.scaleMode) document.forceActiveFocus() }
            onReplaceRequested: function(query, matchCase, selected, epoch, matchDiacritics) {
                if (epoch === documentSession.documentEpoch && documentSession.findAvailable)
                    replaceDialog.prepare(query, matchCase, selected, epoch, matchDiacritics)
            }
        }
        Rectangle {
            id: classicBottomDock
            objectName: "classicBottomDock"
            visible: classicChrome.tableToolbarActive
            Layout.fillWidth: true
            Layout.preferredHeight: classicChrome.toolbarBandHeight
            color: root.classicFrameFace
        }
        LmStatusBar {
            id: statusBar
            objectName: "statusBar"
            classicStyle: classicPresentation
            color: root.classicFrameFace
            visible: root.classicStatusBarVisible && !root.classicFullScreen
                     && !root.writerStartPanelVisible
            Layout.fillWidth: true; compact: root.tablet; narrow: root.phone; zoom: document.zoom
            showPageViewModes: !root.tablet || root.classicDocumentViewport
            status: root.designMode ? qsTr("UI fixtures") : root.scaleMode ? qsTr("Lazy models") : documentSession.exportPending ? qsTr("Exporting PDF…") : documentSession.copyPending ? qsTr("Saving a copy…") : documentSession.savePending ? qsTr("Saving…") : documentSession.dirtyStateUnknown ? qsTr("Unsaved state unknown — save to confirm") : documentSession.readOnly ? qsTr("Read-only Writer") : documentSession.ready ? "" : qsTr("No document open")
            documentAvailable: documentSession.ready
            wholePageFitAvailable: document.wholePageZoomAvailable
            optimalFitAvailable: document.optimalZoomAvailable
            writerSession: documentSession
            modified: documentSession.dirty
            modifiedStateUnknown: documentSession.dirtyStateUnknown
            saveEnabled: commandRegistry.get("file.save").enabled
            pageDetail: documentSession.ready ? documentSession.pageStatus : ""
            pageNavigationEnabled: root.layoutMode === 0 && !root.designMode && !root.scaleMode
                && !root.goToPageOpen && commandRegistry.get("edit.gotoPage").enabled
            onPageNavigationRequested: commandRegistry.trigger("edit.gotoPage")
            detail: documentSession.ready ? documentSession.wordCountStatus : documentSession.cacheKiB + " KiB"
            wordCountEnabled: root.layoutMode === 0 && !root.designMode && !root.scaleMode
                && !root.wordCountOpen && commandRegistry.get("writer.wordCount").enabled
            onWordCountRequested: commandRegistry.trigger("writer.wordCount")
            pageStyleName: documentSession.ready && documentSession.pageStyleNameObserved ? documentSession.pageStyleName : ""
            languageStatus: documentSession.ready ? documentSession.languageStatus : ""
            languageEnabled: documentSession.languageSelectionAvailable
            languagePending: documentSession.languageSelectionPending
            viewLayoutKnown: documentSession.viewLayoutKnown
            viewLayoutMode: documentSession.viewLayoutMode
            viewLayoutEnabled: documentSession.viewLayoutAvailable
            viewLayoutPending: documentSession.viewLayoutPending
            selectionModeKnown: documentSession.selectionModeKnown
            selectionMode: documentSession.selectionMode
            selectionModeEnabled: documentSession.selectionModeAvailable
            selectionModePending: documentSession.selectionModePending
            objectSizeAvailable: documentSession.graphicSelectionSizeAvailable
            objectBoundsTwips: documentSession.graphicSelectionBounds
            objectStatusText: root.classicDocumentViewport && !root.designMode
                && !root.scaleMode && LmTheme.skin === 0 ? documentSession.objectStatusText : ""
            measurementUnit: documentSession.horizontalRulerUnit
            onLanguageRequested: function(scope, language) {
                documentSession.setLanguage(scope, language,
                    documentSession.documentEpoch,
                    documentSession.textContextGeneration)
                if (documentSession.ready && !root.designMode && !root.scaleMode)
                    document.forceActiveFocus()
            }
            Keys.onPressed: function(event) {
                if (root.layoutMode !== 0 || root.designMode || root.scaleMode ||
                        !event.matches(StandardKey.Save))
                    return
                event.accepted = true
                if (statusBar.saveEnabled && !event.isAutoRepeat)
                    statusBar.saveRequested()
            }
            onSaveRequested: {
                commandRegistry.trigger("file.save")
                if (documentSession.ready && !root.designMode && !root.scaleMode)
                    document.forceActiveFocus()
            }
            onViewLayoutRequested: function(mode) {
                documentSession.setViewLayoutMode(
                    mode, documentSession.documentEpoch)
                if (documentSession.ready && !root.designMode &&
                        !root.scaleMode)
                    document.forceActiveFocus()
            }
            onSelectionModeRequested: function(mode) {
                documentSession.setSelectionMode(
                    mode, documentSession.documentEpoch)
                if (documentSession.ready && !root.designMode &&
                        !root.scaleMode)
                    document.forceActiveFocus()
            }
            onZoomRequested: function(value) { document.zoom = value }
            onWholePageFitRequested: document.zoomToFit()
            onOptimalFitRequested: document.zoomToOptimal()
            onFitRequested: document.zoomToPageWidth()
            onFocusRestoreRequested: if (documentSession.ready &&
                    !root.designMode && !root.scaleMode)
                document.forceActiveFocus()
        }
    }
    LmDrawer {
        id: inspectorDrawer
        objectName: "inspectorDrawer"
        width: Math.min(300, root.width - 40)
        height: root.height
        edge: Qt.RightEdge
        focus: true
        interactive: !root.desktopSidebarAvailable
        onInteractiveChanged: if (!interactive && visible) close()
        onOpened: {
            if (root.classicNarrowSidebarRail)
                root.classicSidebarVisible = true
            if (drawerSidebar.deck === 1)
                drawerSidebar.focusStyles()
            else
                drawerSidebar.focusHeader()
        }
        Shortcut {
            sequence: classicChrome.sidebarShortcut
            context: Qt.WindowShortcut
            autoRepeat: false
            enabled: classicChrome.sidebarShortcut.length > 0 && inspectorDrawer.opened
                && classicChrome.visible && !root.designMode
            onActivated: {
                if (root.classicNarrowSidebarRail)
                    classicChrome.sidebarRequested()
                else
                    inspectorDrawer.close()
            }
        }
        Shortcut {
            sequence: "Ctrl+F6"
            context: Qt.WindowShortcut
            autoRepeat: false
            enabled: classicChrome.classicDesktopAccelerators
                && root.classicNarrowSidebarRail && inspectorDrawer.opened
            onActivated: inspectorDrawer.close()
        }
        Shortcut {
            sequence: "F11"
            context: Qt.WindowShortcut
            autoRepeat: false
            enabled: root.classicStylesShortcutAvailable && inspectorDrawer.opened
            onActivated: {
                if (drawerSidebar.deck === 1)
                    inspectorDrawer.close()
                else {
                    drawerSidebar.deck = 1
                    Qt.callLater(drawerSidebar.focusStyles)
                }
            }
        }
        LmClassicSidebar {
            id: drawerSidebar
            anchors.fill: parent
            onCollapseRequested: inspectorDrawer.close()
            onFormattingCompleted: document.forceActiveFocus()
            onCommentNavigationRequested: function(commentId) { root.navigateToComment(commentId) }
            onCommentDeletionRequested: function(commentId) { root.deleteComment(commentId) }
            onRedlineNavigationRequested: function(redlineId) { root.navigateToRedline(redlineId) }
            onRedlineDecisionRequested: function(redlineId, accept) { root.decideRedline(redlineId, accept) }
            onRedlineBulkDecisionRequested: function(accept) { root.decideAllRedlines(accept) }
            onParagraphStyleApplicationRequested: function(styleName) { root.applyParagraphStyle(styleName) }
            onCharacterStyleApplicationRequested: function(styleName) { root.applyCharacterStyle(styleName) }
            onParagraphStyleCreationRequested: root.requestParagraphStyleCreation()
            onParagraphStyleDeletionRequested: function(styleName) { root.requestParagraphStyleDeletion(styleName) }
        }
    }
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
    FileDialog { id: openDialog; objectName: "openDocumentDialog"; title: qsTr("Open document"); nameFilters: ["Writer documents (*.odt *.docx)"]; onAccepted: root.requestOpenDocument(selectedFile) }
    LmManualBreakDialog {
        id: breakDialog
        session: documentSession
        commands: commandRegistry
        onCommandRequested: function(commandId, epoch) {
            if (documentSession.ready && documentSession.documentEpoch === epoch) {
                document.forceActiveFocus()
                Qt.callLater(function() {
                    const command = commandRegistry.get(commandId)
                    if (documentSession.ready
                            && documentSession.documentEpoch === epoch
                            && command && command.enabled)
                        commandRegistry.trigger(commandId)
                })
            }
        }
        onRestoreFocusRequested: root.restoreSaveAsFocus()
    }
    LmPasteSpecialDialog {
        id: pasteSpecialPopup
        commands: commandRegistry
        session: documentSession
        onPasteRequested: function(format, epoch) {
            Qt.callLater(function() {
                if (!documentSession.ready
                        || documentSession.documentEpoch !== epoch) {
                    root.restoreSaveAsFocus()
                    return
                }
                const liveFormats = commandRegistry.pasteSpecialFormats()
                if (format === "png" && liveFormats.indexOf(format) >= 0) {
                    documentSession.pasteImageClipboard(epoch)
                    root.restoreSaveAsFocus()
                    return
                }
                const commandId = format === "html" ? "edit.paste"
                                                     : format === "plain"
                                                     ? "edit.pasteUnformatted" : ""
                const command = commandId === "" ? null
                                                   : commandRegistry.get(commandId)
                if (liveFormats.indexOf(format) >= 0 && command
                        && command.enabled)
                    commandRegistry.trigger(commandId)
                root.restoreSaveAsFocus()
            })
        }
        onRestoreFocusRequested: root.restoreSaveAsFocus()
    }
    LmPdfExportOptionsDialog {
        id: pdfOptionsPopup
        session: documentSession
        onTargetRequested: (range, count, epoch) => Qt.callLater(function() {
            if (!documentSession.ready || documentSession.documentEpoch !== epoch) {
                root.restoreSaveAsFocus()
                return
            }
            const target = documentSession.documentUrl.toString()
                .replace(/\.(odt|docx)$/i, ".pdf")
            root.openFilePicker(target, "pdf", epoch, true, false, false,
                                false, {range: range, count: count})
        })
        onRestoreFocusRequested: root.restoreSaveAsFocus()
    }
    LmReplaceDialog {
        id: replaceDialog
        modal: !root.classicDesktopSurface
        editorFocused: document.activeFocus
        onClosed: {
            if (!modal && document.activeFocus)
                return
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
        title: qsTr("Go to Page")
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
                Text { text: qsTr("Page:"); color: LmTheme.text }
                SpinBox {
                    id: pageNumber; objectName: "goToPageNumber"
                    from: 1; to: Math.max(1, documentSession.physicalPageCount)
                    editable: true; live: true; enabled: !pageDialog.waiting
                    Layout.preferredWidth: 110; implicitHeight: LmTheme.controlHeight
                    palette.text: LmTheme.text; palette.buttonText: LmTheme.text
                    palette.base: LmTheme.surface; palette.button: LmTheme.elevated
                    palette.highlight: LmTheme.accent; palette.highlightedText: LmTheme.onAccent
                    palette.mid: LmTheme.border
                    Accessible.name: qsTr("Page number")
                    Accessible.description: qsTr("Physical page in this document")
                }
                Text { objectName: "goToPageCount"; text: qsTr("of %1").arg(documentSession.physicalPageCount); color: LmTheme.text }
            }
            Text { Layout.fillWidth: true; visible: pageDialog.problem !== ""; text: pageDialog.problem; wrapMode: Text.WordWrap; color: LmTheme.error }
            RowLayout {
                Layout.alignment: Qt.AlignRight; spacing: LmTheme.spacing
                LmButton {
                    id: pageAccept; objectName: "goToPageAccept"; text: qsTr("OK")
                    enabled: !pageDialog.waiting && pageDialog.requestEpoch === documentSession.documentEpoch && documentSession.pageNavigationAvailable && pageNumber.contentItem.acceptableInput && !pageNumber.inputMethodComposing
                    onClicked: pageDialog.submit()
                }
                LmButton { objectName: "goToPageCancel"; text: qsTr("Cancel"); enabled: !pageDialog.waiting; onClicked: pageDialog.close() }
            }
        }
    }
    LmBookmarkDialog {
        id: bookmarkDialog
        anchors.centerIn: parent
        session: documentSession
        focusOwner: root
        onRestoreFocusRequested: root.restoreSaveAsFocus()
    }
    LmParagraphIndentDialog {
        id: paragraphIndentPopup
        session: documentSession
        onRestoreFocusRequested: root.restoreSaveAsFocus()
    }
    LmPageColumnsDialog {
        id: pageColumnsPopup
        session: documentSession
        onRestoreFocusRequested: root.restoreSaveAsFocus()
    }
    LmCharacterFormatDialog {
        id: characterFormatPopup
        session: documentSession
        onRestoreFocusRequested: root.restoreSaveAsFocus()
    }
    LmThesaurusDialog {
        id: thesaurusPopup
        session: documentSession
        onRestoreFocusRequested: root.restoreSaveAsFocus()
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
        title: qsTr("New Style from Selection")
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
                text: qsTr("Style name:")
                color: LmTheme.text
            }
            TextField {
                id: styleCreationName
                objectName: "paragraphStyleCreationName"
                Layout.fillWidth: true
                enabled: !styleCreationDialog.waiting
                maximumLength: 256
                selectByMouse: true
                Accessible.name: qsTr("New paragraph style name")
                Accessible.description: qsTr("Creates a unique paragraph style from the current paragraph formatting.")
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
                    text: qsTr("Create")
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
                    text: qsTr("Cancel")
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
        title: qsTr("Delete Style")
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
                text: qsTr("Delete paragraph style “%1”? Paragraphs using it may be reassigned to another style.")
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
                    text: qsTr("Delete")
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
                    text: qsTr("Cancel")
                    enabled: !styleDeletionDialog.waiting
                    onClicked: styleDeletionDialog.close()
                }
            }
        }
    }
    LmReferenceDialog {
        id: referenceDialog
        onRestoreFocusRequested: root.restoreSaveAsFocus()
    }
    LmDialog {
        id: specialDialog; objectName: "specialCharacterDialog"; anchors.centerIn: parent
        property double requestEpoch: -1
        property double requestContextGeneration: -1
        property bool waiting: false
        property string problem: ""
        readonly property string selectedFont: specialCharacterFont.currentIndex > 0
                                               ? specialCharacterFont.currentText : ""
        title: qsTr("Special Character")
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
                text: qsTr("Insert one or more Unicode characters. This bounded selector uses Writer's typed insertion contract; it is not the complete LibreOffice character map.")
            }
            Text { text: qsTr("Characters:"); color: LmTheme.text }
            TextField {
                id: specialCharacterText; objectName: "specialCharacterText"
                Layout.fillWidth: true; enabled: !specialCharacterDialog.waiting
                maximumLength: 64; selectByMouse: true
                Accessible.name: qsTr("Special characters")
                Accessible.description: qsTr("Unicode characters to insert at the current Writer selection")
            }
            Text { text: qsTr("Common characters:"); color: LmTheme.text }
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
                        Accessible.name: qsTr("Add character %1").arg(modelData)
                        onClicked: specialCharacterDialog.appendSymbol(modelData)
                    }
                }
            }
            Text { text: qsTr("Font for inserted characters:"); color: LmTheme.text }
            ComboBox {
                id: specialCharacterFont; objectName: "specialCharacterFont"
                Layout.fillWidth: true; enabled: !specialCharacterDialog.waiting
                model: [qsTr("Keep current formatting")].concat(documentSession.fontFamilies)
                Accessible.name: qsTr("Special-character font")
                Accessible.description: qsTr("Keep the current formatting or apply an available document font only to the inserted characters")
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
                    text: qsTr("Insert")
                    enabled: !specialCharacterDialog.waiting
                             && specialCharacterDialog.requestEpoch === documentSession.documentEpoch
                             && specialCharacterDialog.requestContextGeneration === documentSession.textContextGeneration
                             && documentSession.specialCharacterAvailable
                             && specialCharacterText.text.length > 0
                             && !specialCharacterText.inputMethodComposing
                    onClicked: specialCharacterDialog.submit()
                }
                LmButton {
                    objectName: "specialCharacterCancel"; text: qsTr("Cancel")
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
        title: qsTr("Table of Contents")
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
                text: qsTr("Insert Writer's default table of contents from heading levels 1–10 at the current text cursor.")
            }
            Text {
                Layout.fillWidth: true; color: LmTheme.muted; wrapMode: Text.WordWrap
                text: qsTr("The generated table is protected from direct edits. Advanced index options are not part of this bounded version.")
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
                    text: qsTr("Insert")
                    enabled: !tableOfContentsDialog.waiting
                             && tableOfContentsDialog.requestEpoch === documentSession.documentEpoch
                             && tableOfContentsDialog.requestContextGeneration === documentSession.textContextGeneration
                             && documentSession.tableOfContentsAvailable
                    Accessible.name: qsTr("Insert default table of contents")
                    Accessible.description: qsTr("Insert a protected Writer table of contents from heading levels 1–10")
                    onClicked: tableOfContentsDialog.submit()
                }
                LmButton {
                    objectName: "tableOfContentsCancel"
                    text: qsTr("Cancel")
                    enabled: !tableOfContentsDialog.waiting
                    onClicked: tableOfContentsDialog.close()
                }
            }
        }
    }
    LmDialog {
        id: indexDialog
        objectName: "indexEntryDialog"
        anchors.centerIn: parent
        property double requestEpoch: -1
        property double requestContextGeneration: -1
        property string requestText: ""
        property bool waiting: false
        property string problem: ""
        title: qsTr("Insert Index Entry")
        width: Math.min(520, root.width - 32)
        standardButtons: Dialog.NoButton
        closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape
        onOpened: indexEntryAccept.forceActiveFocus()
        onClosed: {
            waiting = false
            problem = ""
            root.restoreSaveAsFocus()
        }
        function submit() {
            if (!indexEntryAccept.enabled) return
            problem = ""
            waiting = documentSession.insertIndexEntry(
                        requestEpoch, requestContextGeneration)
            if (!waiting) problem = documentSession.indexEntryError
        }
        Shortcut {
            sequences: ["Return", "Enter"]
            enabled: indexDialog.visible && indexEntryAccept.enabled
                     && root.activeFocusItem === indexEntryAccept
            onActivated: indexDialog.submit()
        }
        ColumnLayout {
            width: parent.width
            spacing: LmTheme.spacing
            Text {
                Layout.fillWidth: true
                color: LmTheme.text
                wrapMode: Text.WordWrap
                text: qsTr("Mark the selected text as an Alphabetical Index entry.")
            }
            Text {
                Layout.fillWidth: true
                color: LmTheme.muted
                wrapMode: Text.WrapAnywhere
                text: indexDialog.requestText
                Accessible.name: qsTr("Selected index entry text")
                Accessible.description: qsTr("Text that will be added to the Alphabetical Index")
            }
            Text {
                Layout.fillWidth: true
                color: LmTheme.muted
                wrapMode: Text.WordWrap
                text: qsTr("Keys, apply-to-all, and other index types remain outside this bounded version.")
            }
            Text {
                Layout.fillWidth: true
                visible: indexDialog.problem !== ""
                text: indexDialog.problem
                wrapMode: Text.WordWrap
                color: LmTheme.error
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                spacing: LmTheme.spacing
                LmButton {
                    id: indexEntryAccept
                    objectName: "indexEntryAccept"
                    text: qsTr("Insert")
                    enabled: !indexDialog.waiting
                             && indexDialog.requestEpoch === documentSession.documentEpoch
                             && indexDialog.requestContextGeneration === documentSession.textContextGeneration
                             && indexDialog.requestText === documentSession.selectedText
                             && documentSession.indexEntryAvailable
                    KeyNavigation.tab: indexEntryCancel
                    KeyNavigation.backtab: indexEntryCancel
                    Accessible.name: qsTr("Insert Alphabetical Index entry")
                    Accessible.description: qsTr("Mark the selected Writer text as an Alphabetical Index entry")
                    onClicked: indexDialog.submit()
                }
                LmButton {
                    id: indexEntryCancel
                    objectName: "indexEntryCancel"
                    text: qsTr("Cancel")
                    enabled: !indexDialog.waiting
                    KeyNavigation.tab: indexEntryAccept
                    KeyNavigation.backtab: indexEntryAccept
                    Accessible.name: text
                    onClicked: indexDialog.close()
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
        id: captionDialog; objectName: "tableCaptionDialog"; anchors.centerIn: parent
        property string target: ""
        property double requestEpoch: -1
        property double requestContextGeneration: -1
        property double requestTableContextGeneration: -1
        property string requestGraphicId: ""
        property double requestGraphicGeneration: -1
        property bool waiting: false
        property string problem: ""
        title: qsTr("Caption")
        width: Math.min(520, root.width - 32); standardButtons: Dialog.NoButton
        closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape
        onOpened: Qt.callLater(function() { captionText.forceActiveFocus() })
        onClosed: root.restoreSaveAsFocus()
        function submit() {
            if (!captionAccept.enabled) return
            problem = ""
            waiting = target === "image"
                    ? documentSession.insertImageCaption(
                          captionText.text.trim(), requestEpoch,
                          requestGraphicId, requestGraphicGeneration)
                    : documentSession.insertTableCaption(
                          captionText.text.trim(), requestEpoch,
                          requestContextGeneration,
                          requestTableContextGeneration)
            if (!waiting)
                problem = target === "image"
                        ? documentSession.imageCaptionError
                        : documentSession.tableCaptionError
        }
        Shortcut {
            sequences: ["Return", "Enter"]
            enabled: captionDialog.visible && captionAccept.enabled
                     && root.activeFocusItem === captionText
            onActivated: captionDialog.submit()
        }
        ColumnLayout {
            width: parent.width; spacing: LmTheme.spacing
            Text { text: qsTr("Caption text:"); color: LmTheme.text }
            TextField {
                id: captionText; objectName: "tableCaptionText"
                Layout.fillWidth: true; enabled: !captionDialog.waiting
                maximumLength: 256; selectByMouse: true
                Accessible.name: captionDialog.target === "image"
                        ? qsTr("Image caption text")
                        : qsTr("Table caption text")
                Accessible.description: captionDialog.target === "image"
                        ? qsTr("Text for the numbered caption below the selected Writer image")
                        : qsTr("Text for the numbered caption above the current Writer table")
            }
            Text {
                Layout.fillWidth: true; color: LmTheme.muted; wrapMode: Text.WordWrap
                text: captionDialog.target === "image"
                        ? qsTr("This bounded workflow uses Writer's native Figure category, Arabic numbering, and Below position. Advanced caption options remain in LibreOffice's full dialog.")
                        : qsTr("This bounded workflow uses Writer's native Table category, Arabic numbering, and Above position. Advanced caption options remain in LibreOffice's full dialog.")
            }
            Text {
                Layout.fillWidth: true; visible: captionDialog.problem !== ""
                text: captionDialog.problem; wrapMode: Text.WordWrap
                color: LmTheme.error
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight; spacing: LmTheme.spacing
                LmButton {
                    id: captionAccept; objectName: "tableCaptionAccept"
                    text: qsTr("Insert")
                    enabled: !captionDialog.waiting
                             && captionDialog.requestEpoch === documentSession.documentEpoch
                             && (captionDialog.target === "image"
                                 ? captionDialog.requestGraphicId === documentSession.graphicSelectionId
                                   && captionDialog.requestGraphicGeneration === documentSession.graphicSelectionGeneration
                                   && documentSession.imageCaptionAvailable
                                 : captionDialog.requestContextGeneration === documentSession.textContextGeneration
                                   && captionDialog.requestTableContextGeneration === documentSession.tableContextGeneration
                                   && documentSession.tableCaptionAvailable)
                             && captionText.text.trim().length > 0
                             && !captionText.inputMethodComposing
                    Accessible.name: captionDialog.target === "image"
                            ? qsTr("Insert image caption")
                            : qsTr("Insert table caption")
                    Accessible.description: captionDialog.target === "image"
                            ? qsTr("Insert a numbered caption below the selected Writer image")
                            : qsTr("Insert a numbered caption above the current Writer table")
                    onClicked: captionDialog.submit()
                }
                LmButton {
                    objectName: "tableCaptionCancel"
                    text: qsTr("Cancel")
                    enabled: !captionDialog.waiting
                    onClicked: captionDialog.close()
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
        title: qsTr("Comment")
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
            Text { text: qsTr("Comment text:"); color: LmTheme.text }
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
                    Accessible.name: qsTr("Comment text")
                    Accessible.description: qsTr("Text stored in the Writer comment")
                }
            }
            Text { text: qsTr("Author:"); color: LmTheme.text }
            TextField {
                id: commentAuthor; objectName: "commentInsertionAuthor"
                Layout.fillWidth: true; enabled: !commentDialog.waiting
                maximumLength: 1024; selectByMouse: true
                KeyNavigation.backtab: commentText
                KeyNavigation.tab: commentAccept
                Accessible.name: qsTr("Comment author")
                Accessible.description: qsTr("Author stored with the comment")
            }
            Text { Layout.fillWidth: true; visible: commentDialog.problem !== ""; text: commentDialog.problem; wrapMode: Text.WordWrap; color: LmTheme.error }
            RowLayout {
                Layout.alignment: Qt.AlignRight; spacing: LmTheme.spacing
                LmButton {
                    id: commentAccept; objectName: "commentInsertionAccept"; text: qsTr("Insert")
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
                LmButton { objectName: "commentInsertionCancel"; text: qsTr("Cancel"); enabled: !commentDialog.waiting; onClicked: commentDialog.close() }
            }
        }
    }
    LmHyperlinkDialog {
        id: hyperlinkDialog
        onRestoreFocusRequested: root.restoreSaveAsFocus()
    }
    LmHyperlinkOpenDialog {
        id: openLinkDialog
        onRestoreFocusRequested: root.restoreSaveAsFocus()
    }
    LmDialog {
        id: tableDialog; objectName: "tableInsertionDialog"; anchors.centerIn: parent
        property double requestEpoch: -1
        readonly property bool dimensionsValid: tableRows.contentItem.acceptableInput
                                               && tableColumns.contentItem.acceptableInput
                                               && !tableRows.inputMethodComposing && !tableColumns.inputMethodComposing
                                               && tableRows.value * tableColumns.value <= 256
        title: qsTr("Insert Table")
        width: Math.min(480, root.width - 32); standardButtons: Dialog.NoButton
        onOpened: {
            // Match the official initial controls: no heading row and page
            // splitting allowed. Reset application-owned options on every
            // fresh dialog transaction.
            tableHeading.checked = false
            tableDontSplit.checked = false
            tableColumns.forceActiveFocus()
        }
        onClosed: root.restoreSaveAsFocus()
        onAccepted: documentSession.insertTableWithOptions(
                        tableRows.value, tableColumns.value,
                        tableHeading.checked, tableDontSplit.checked,
                        requestEpoch)
        // Native inserttable.ui makes Insert the default action. SpinBox live
        // values and acceptableInput prevent Return from dispatching old text.
        Shortcut {
            sequences: ["Return", "Enter"]
            enabled: tableDialog.visible && tableAccept.enabled
                     && (root.activeFocusItem === tableColumns.contentItem || root.activeFocusItem === tableRows.contentItem)
            onActivated: tableAccept.click()
        }
        // Writer 25.8.3.2 inserttable.ui keeps General before Options. The
        // matching instable.cxx hides Styles while LibreOfficeKit is active.
        // Only Rows/Columns have a verified typed contract here; the remaining
        // official fields stay visible but fail closed as unavailable.
        ColumnLayout {
            width: parent.width; spacing: LmTheme.spacing
            GroupBox {
                id: tableGeneralGroup
                objectName: "tableInsertionGeneralGroup"
                Layout.fillWidth: true
                //: Official Writer 25.8.3.2 inserttable.ui label1.
                title: qsTranslate("LibreOfficeInsertTableDialog", "General")
                Accessible.name: title
                background: Rectangle {
                    color: "transparent"
                    border.color: LmTheme.border
                    radius: LmTheme.radius
                }
                label: Label {
                    objectName: "tableInsertionGeneralTitle"
                    text: tableGeneralGroup.title
                    color: LmTheme.text
                    font.bold: true
                    leftPadding: LmTheme.spacing
                    rightPadding: LmTheme.spacing
                    background: Rectangle { color: LmTheme.surface }
                }
                contentItem: GridLayout {
                    columns: tableDialog.width >= 450 ? 4 : 2
                    columnSpacing: LmTheme.spacing
                    rowSpacing: LmTheme.spacing
                    Text {
                        objectName: "tableInsertionNameLabel"
                        //: Official Writer 25.8.3.2 inserttable.ui label3, without the toolkit mnemonic marker.
                        text: qsTranslate("LibreOfficeInsertTableDialog", "Name:")
                        color: LmTheme.text
                    }
                    TextField {
                        objectName: "tableInsertionName"
                        enabled: false
                        Layout.columnSpan: tableDialog.width >= 450 ? 3 : 1
                        Layout.fillWidth: true
                        implicitHeight: LmTheme.controlHeight
                        text: ""
                        placeholderText: qsTr("Not available")
                        Accessible.name: qsTranslate("LibreOfficeInsertTableDialog", "Name")
                        Accessible.description: qsTr("Table naming is not available in this version")
                    }
                    Text {
                        objectName: "tableInsertionColumnsLabel"
                        //: Official Writer 25.8.3.2 inserttable.ui column label, without the toolkit mnemonic marker.
                        text: qsTranslate("LibreOfficeInsertTableDialog", "Columns:")
                        color: LmTheme.text
                    }
                    SpinBox {
                        id: tableColumns; objectName: "tableInsertionColumns"
                        from: 1; to: 32; value: 2; editable: true; live: true
                        Layout.preferredWidth: 110; implicitHeight: LmTheme.controlHeight
                        palette.text: LmTheme.text; palette.buttonText: LmTheme.text
                        palette.base: LmTheme.surface; palette.button: LmTheme.elevated
                        palette.highlight: LmTheme.accent; palette.highlightedText: LmTheme.onAccent
                        palette.mid: LmTheme.border
                        Accessible.name: qsTranslate("LibreOfficeInsertTableDialog", "Columns")
                        Accessible.description: qsTr("1 to 32 columns")
                    }
                    Text {
                        objectName: "tableInsertionRowsLabel"
                        //: Official Writer 25.8.3.2 inserttable.ui row label, without the toolkit mnemonic marker.
                        text: qsTranslate("LibreOfficeInsertTableDialog", "Rows:")
                        color: LmTheme.text
                    }
                    SpinBox {
                        id: tableRows; objectName: "tableInsertionRows"
                        from: 1; to: 32; value: 2; editable: true; live: true
                        Layout.preferredWidth: 110; implicitHeight: LmTheme.controlHeight
                        palette.text: LmTheme.text; palette.buttonText: LmTheme.text
                        palette.base: LmTheme.surface; palette.button: LmTheme.elevated
                        palette.highlight: LmTheme.accent; palette.highlightedText: LmTheme.onAccent
                        palette.mid: LmTheme.border
                        Accessible.name: qsTranslate("LibreOfficeInsertTableDialog", "Rows")
                        Accessible.description: qsTr("1 to 32 rows")
                    }
                }
            }
            GroupBox {
                id: tableOptionsGroup
                objectName: "tableInsertionOptionsGroup"
                Layout.fillWidth: true
                //: Official Writer 25.8.3.2 inserttable.ui label2.
                title: qsTranslate("LibreOfficeInsertTableDialog", "Options")
                Accessible.name: title
                background: Rectangle {
                    color: "transparent"
                    border.color: LmTheme.border
                    radius: LmTheme.radius
                }
                label: Label {
                    objectName: "tableInsertionOptionsTitle"
                    text: tableOptionsGroup.title
                    color: LmTheme.text
                    font.bold: true
                    leftPadding: LmTheme.spacing
                    rightPadding: LmTheme.spacing
                    background: Rectangle { color: LmTheme.surface }
                }
                contentItem: ColumnLayout {
                    spacing: Math.max(2, LmTheme.spacing / 2)
                    CheckBox {
                        id: tableHeading
                        objectName: "tableInsertionHeading"
                        //: Official Writer 25.8.3.2 inserttable.ui headercb, without the toolkit mnemonic marker.
                        text: qsTranslate("LibreOfficeInsertTableDialog", "Heading")
                        checked: false
                        Accessible.name: text
                        Accessible.description: qsTr("Use the first row as a repeated heading row")
                    }
                    CheckBox {
                        id: tableRepeatHeading
                        objectName: "tableInsertionRepeatHeading"
                        //: Official Writer 25.8.3.2 inserttable.ui repeatcb, without the toolkit mnemonic marker.
                        text: qsTranslate("LibreOfficeInsertTableDialog", "Repeat heading rows on new pages")
                        enabled: false
                        checked: true
                        leftPadding: LmTheme.pageMargin
                        Accessible.name: text
                        Accessible.description: qsTr("One heading row is repeated when Heading is selected")
                    }
                    RowLayout {
                        Layout.leftMargin: LmTheme.pageMargin * 2
                        Text {
                            objectName: "tableInsertionHeadingRowsLabel"
                            //: Official Writer 25.8.3.2 inserttable.ui repeatheaderafter, without the toolkit mnemonic marker.
                            text: qsTranslate("LibreOfficeInsertTableDialog", "Heading rows:")
                            color: LmTheme.muted
                        }
                        SpinBox {
                            id: tableHeadingRows
                            objectName: "tableInsertionHeadingRows"
                            from: 1; to: Math.max(1, tableRows.value - 1); value: 1
                            enabled: false
                            Layout.preferredWidth: 110
                            implicitHeight: LmTheme.controlHeight
                            Accessible.name: qsTranslate("LibreOfficeInsertTableDialog", "Heading rows")
                            Accessible.description: qsTr("This version supports one repeated heading row")
                        }
                    }
                    CheckBox {
                        id: tableDontSplit
                        objectName: "tableInsertionDontSplit"
                        //: Official Writer 25.8.3.2 inserttable.ui dontsplitcb, without the toolkit mnemonic marker.
                        text: qsTranslate("LibreOfficeInsertTableDialog", "Don’t split table over pages")
                        Accessible.name: text
                        Accessible.description: qsTr("Keep the table on one page when possible")
                    }
                }
            }
            Text {
                objectName: "tableInsertionLimit"
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: tableDialog.dimensionsValid ? LmTheme.muted : LmTheme.error
                text: qsTr("This version supports basic tables of up to 256 cells.")
            }
            Flow {
                Layout.fillWidth: true; spacing: LmTheme.spacing
                LmButton {
                    id: tableAccept; objectName: "tableInsertionAccept"; text: qsTr("Insert")
                    enabled: tableDialog.dimensionsValid && documentSession.tableInsertionAvailable && tableDialog.requestEpoch === documentSession.documentEpoch
                    Keys.onReturnPressed: if (enabled) clicked()
                    Keys.onEnterPressed: if (enabled) clicked()
                    onClicked: tableDialog.accept()
                }
                LmButton { objectName: "tableInsertionCancel"; text: qsTr("Cancel"); onClicked: tableDialog.reject() }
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
        title: qsTr("Split Cells")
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
                    text: qsTr("Split cell into:")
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
                    Accessible.name: qsTr("Number of cells")
                    Accessible.description: qsTr("2 to 20 cells")
                }
            }
            Text {
                text: qsTr("Direction")
                color: LmTheme.text
                font.bold: true
            }
            ButtonGroup { id: splitCellDirection }
            RadioButton {
                id: splitCellHorizontal
                objectName: "splitTableCellHorizontal"
                text: qsTr("Horizontally")
                checked: true
                enabled: !splitCellDialog.waiting
                ButtonGroup.group: splitCellDirection
                Accessible.name: text
            }
            RadioButton {
                id: splitCellVertical
                objectName: "splitTableCellVertical"
                text: qsTr("Vertically")
                enabled: !splitCellDialog.waiting
                ButtonGroup.group: splitCellDirection
                Accessible.name: text
                onCheckedChanged: if (checked) splitCellProportional.checked = false
            }
            CheckBox {
                id: splitCellProportional
                objectName: "splitTableCellProportional"
                text: qsTr("Into equal proportions")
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
                    text: qsTr("OK")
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
                    text: qsTr("Cancel")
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
        id: spellingPopup
        objectName: "spellingDialog"
        anchors.centerIn: parent
        property double requestEpoch: -1
        property double requestContextGeneration: -1
        property double preparationTicket: 0
        property bool waiting: false
        property var data: ({})
        property string problem: ""
        readonly property int suggestionIndex: spellingSuggestions.currentIndex
        readonly property string suggestion:
                data.suggestions && suggestionIndex >= 0
                && suggestionIndex < data.suggestions.length
                ? data.suggestions[suggestionIndex] : ""
        title: data.title || qsTr("Spelling")
        width: Math.min(620, root.width - 32)
        standardButtons: Dialog.NoButton
        closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape
        onDataChanged: spellingSuggestions.currentIndex =
                data.suggestions && data.suggestions.length > 0 ? 0 : -1
        onOpened: {
            spellingSuggestions.currentIndex =
                    data.suggestions && data.suggestions.length > 0 ? 0 : -1
            spellingSuggestions.forceActiveFocus()
        }
        onClosed: {
            waiting = false
            preparationTicket = 0
            data = ({})
            problem = ""
            root.restoreSaveAsFocus()
        }
        function chooseSuggestion(index) {
            if (!data.suggestions || index < 0
                    || index >= data.suggestions.length)
                return
            spellingSuggestions.currentIndex = index
            spellingSuggestions.positionViewAtIndex(index, ListView.Contain)
            spellingSuggestions.forceActiveFocus()
        }
        ColumnLayout {
            width: parent.width
            spacing: LmTheme.spacing
            Text {
                Layout.fillWidth: true
                text: spellingPopup.data.language || ""
                color: LmTheme.muted
                Accessible.name: text
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 118
                color: LmTheme.surface
                border.color: LmTheme.border
                radius: 2
                Image {
                    objectName: "spellingErrorSentence"
                    anchors.fill: parent
                    anchors.margins: 8
                    source: spellingPopup.data.errorImage || ""
                    fillMode: Image.PreserveAspectFit
                    smooth: false
                    Accessible.role: Accessible.Graphic
                    Accessible.name: qsTr("Sentence containing the spelling error")
                    Accessible.description: qsTr("Native LibreOffice spelling context image")
                }
            }
            Text {
                text: qsTr("Suggested corrections")
                color: LmTheme.muted
                font.bold: true
                Accessible.name: text
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(150, Math.max(
                    LmTheme.controlHeight,
                    spellingSuggestions.count * LmTheme.controlHeight))
                color: LmTheme.surface
                border.color: spellingSuggestions.activeFocus
                              ? LmTheme.accent : LmTheme.border
                border.width: spellingSuggestions.activeFocus
                              ? LmTheme.focusWidth : 1
                radius: LmTheme.radius
                ListView {
                    id: spellingSuggestions
                    objectName: "spellingSuggestions"
                    anchors.fill: parent
                    anchors.margins: 2
                    clip: true
                    model: spellingPopup.data.suggestions || []
                    currentIndex: -1
                    activeFocusOnTab: count > 0
                    KeyNavigation.backtab: spellingClose
                    KeyNavigation.tab: spellingChange
                    Accessible.role: Accessible.List
                    Accessible.name: qsTr("Suggested corrections")
                    Accessible.description: qsTr("Choose a spelling suggestion")
                    Keys.priority: Keys.BeforeItem
                    delegate: LmButton {
                        required property string modelData
                        required property int index
                        objectName: "spellingSuggestion-" + index
                        width: ListView.view.width
                        text: modelData
                        checkable: true
                        checked: spellingSuggestions.currentIndex === index
                        enabled: !spellingPopup.waiting
                        Accessible.name: modelData
                        Accessible.description: qsTr("Select this spelling suggestion")
                        Keys.priority: Keys.BeforeItem
                        Keys.onTabPressed: function(event) {
                            if (event.modifiers & Qt.ShiftModifier)
                                spellingClose.forceActiveFocus()
                            else
                                spellingChange.forceActiveFocus()
                            event.accepted = true
                        }
                        Keys.onBacktabPressed: function(event) {
                            spellingClose.forceActiveFocus()
                            event.accepted = true
                        }
                        onClicked: spellingPopup.chooseSuggestion(index)
                    }
                    Keys.onUpPressed: function(event) {
                        spellingPopup.chooseSuggestion(
                                    Math.max(0, currentIndex - 1))
                        event.accepted = true
                    }
                    Keys.onDownPressed: function(event) {
                        spellingPopup.chooseSuggestion(
                                    Math.min(count - 1, currentIndex + 1))
                        event.accepted = true
                    }
                    Keys.onTabPressed: function(event) {
                        if (event.modifiers & Qt.ShiftModifier)
                            spellingClose.forceActiveFocus()
                        else
                            spellingChange.forceActiveFocus()
                        event.accepted = true
                    }
                    Keys.onBacktabPressed: function(event) {
                        spellingClose.forceActiveFocus()
                        event.accepted = true
                    }
                    Keys.onPressed: function(event) {
                        if (event.key === Qt.Key_Home) {
                            spellingPopup.chooseSuggestion(0)
                            event.accepted = true
                        } else if (event.key === Qt.Key_End) {
                            spellingPopup.chooseSuggestion(count - 1)
                            event.accepted = true
                        }
                    }
                    ScrollBar.vertical: ScrollBar {}
                }
            }
            Text {
                Layout.fillWidth: true
                visible: spellingPopup.problem !== ""
                text: spellingPopup.problem
                wrapMode: Text.WordWrap
                color: LmTheme.error
                Accessible.name: text
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                spacing: LmTheme.spacing
                LmButton {
                    id: spellingChange
                    objectName: "spellingChange"
                    text: spellingPopup.data.changeLabel || qsTr("Correct")
                    enabled: !spellingPopup.waiting
                             && !documentSession.readOnly
                             && spellingPopup.preparationTicket > 0
                             && spellingPopup.suggestionIndex >= 0
                             && spellingPopup.suggestion !== ""
                    Accessible.name: text + ": " + spellingPopup.suggestion
                    Accessible.description: qsTr("Replace the current misspelled word with the verified native suggestion")
                    KeyNavigation.tab: spellingClose
                    KeyNavigation.backtab: spellingSuggestions
                    onClicked: {
                        spellingPopup.problem = ""
                        spellingPopup.waiting =
                                documentSession.applySpellingSuggestion(
                                    spellingPopup.suggestion,
                                    spellingPopup.suggestionIndex,
                                    spellingPopup.requestEpoch,
                                    spellingPopup.requestContextGeneration,
                                    spellingPopup.preparationTicket)
                        if (!spellingPopup.waiting)
                            spellingPopup.problem =
                                    documentSession.spellingDialogError
                    }
                }
                LmButton {
                    id: spellingClose
                    objectName: "spellingClose"
                    text: spellingPopup.data.closeLabel || qsTr("Close")
                    enabled: !spellingPopup.waiting
                    Accessible.name: text
                    KeyNavigation.tab: spellingSuggestions
                    KeyNavigation.backtab: spellingChange
                    onClicked: spellingPopup.close()
                }
            }
        }
    }
    LmDialog {
        id: wordCountPopup
        objectName: "wordCountDialog"
        modal: !live || !root.classicDesktopSurface
        anchors.centerIn: modal ? parent : null
        x: parent ? positionWithin(desktopPosition.x, parent.width - width) : 0
        y: parent ? positionWithin(desktopPosition.y, parent.height - height) : 0
        property point desktopPosition: Qt.point(-1, -1)
        property bool live: false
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
            if (live)
                documentSession.closeLiveWordCount(requestEpoch, requestTicket)
            const restoreFocus = modal || !document.activeFocus
            waiting = false
            requestTicket = 0
            live = false
            data = ({})
            problem = ""
            if (restoreFocus) root.restoreSaveAsFocus()
        }
        function positionWithin(requested, available) {
            const limit = Math.max(0, Math.floor(available))
            return requested < 0 ? Math.round(limit / 2)
                                 : Math.min(Math.round(requested), limit)
        }
        header: Text {
            objectName: "wordCountTitle"
            Accessible.name: wordCountPopup.title
            text: wordCountPopup.title
            font.pixelSize: LmTheme.headingSize
            color: LmTheme.text
            padding: LmTheme.pageMargin
            DragHandler {
                enabled: !wordCountPopup.modal
                cursorShape: Qt.SizeAllCursor
                target: null
                property point origin
                onActiveChanged: {
                    if (active) origin = Qt.point(wordCountPopup.x, wordCountPopup.y)
                }
                onActiveTranslationChanged: {
                    if (active) wordCountPopup.desktopPosition = Qt.point(
                        Math.max(0, origin.x + activeTranslation.x),
                        Math.max(0, origin.y + activeTranslation.y))
                }
            }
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
        //: LibreOffice-originated labels kept in the Qt catalogue until
        //: authoritative localized command metadata is available.
        readonly property var presets: [
            { id: "none", label: qsTranslate("TableBorderPresets", "None") },
            { id: "left", label: qsTranslate("TableBorderPresets", "Left") },
            { id: "right", label: qsTranslate("TableBorderPresets", "Right") },
            { id: "left-right", label: qsTranslate("TableBorderPresets", "Left and Right") },
            { id: "top", label: qsTranslate("TableBorderPresets", "Top") },
            { id: "bottom", label: qsTranslate("TableBorderPresets", "Bottom") },
            { id: "top-bottom", label: qsTranslate("TableBorderPresets", "Top and Bottom") },
            { id: "outer", label: qsTranslate("TableBorderPresets", "Outer") }
        ]
        title: qsTr("Table Properties")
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
                text: qsTr("Borders")
                color: LmTheme.text
                font.bold: true
            }
            Text {
                Layout.fillWidth: true
                text: qsTr("Choose a border arrangement for the current cell.")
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
                        text: modelData.label
                        enabled: !tableBorderDialog.waiting
                                 && tableBorderDialog.requestEpoch === documentSession.documentEpoch
                                 && tableBorderDialog.requestContextGeneration === documentSession.tableContextGeneration
                                 && documentSession.tableBorderAvailable
                        Accessible.name: qsTranslate(
                            "TableBorderPresets", "%1 border arrangement").arg(
                                modelData.label)
                        onClicked: tableBorderDialog.submit(modelData.id)
                    }
                }
            }
            Text {
                text: qsTr("Cell vertical alignment")
                color: LmTheme.text
                font.bold: true
            }
            Text {
                Layout.fillWidth: true
                text: qsTr("Align content to the top, center, or bottom of the current cell.")
                color: LmTheme.muted
                wrapMode: Text.WordWrap
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: LmTheme.spacing
                Repeater {
                    model: [
                        { id: "top", label: qsTranslate("TableCellAlignment", "Top") },
                        { id: "center", label: qsTranslate("TableCellAlignment", "Center") },
                        { id: "bottom", label: qsTranslate("TableCellAlignment", "Bottom") }
                    ]
                    LmButton {
                        required property var modelData
                        objectName: "tableCellVerticalAlignment-" + modelData.id
                        Layout.fillWidth: true
                        text: modelData.label
                        enabled: !tableBorderDialog.waiting
                                 && tableBorderDialog.requestEpoch === documentSession.documentEpoch
                                 && tableBorderDialog.requestContextGeneration === documentSession.tableContextGeneration
                                 && documentSession.tableCellVerticalAlignmentAvailable
                        Accessible.name: qsTranslate(
                            "TableCellAlignment", "%1 cell vertical alignment").arg(
                                modelData.label)
                        Accessible.description: qsTr("Applies an official Writer cell vertical-alignment action; current checked state is unavailable")
                        onClicked: tableBorderDialog.submitVerticalAlignment(
                            modelData.id)
                    }
                }
            }
            Text {
                text: qsTr("Cell background")
                color: LmTheme.text
                font.bold: true
            }
            Text {
                Layout.fillWidth: true
                text: qsTr("Apply No Fill or an official LibreOffice standard palette color to the current cell.")
                color: LmTheme.muted
                wrapMode: Text.WordWrap
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: LmTheme.spacing
                LmButton {
                    objectName: "tableCellBackgroundNone"
                    Layout.fillWidth: true
                    text: qsTr("No Fill")
                    enabled: !tableBorderDialog.waiting
                             && tableBorderDialog.requestEpoch === documentSession.documentEpoch
                             && tableBorderDialog.requestContextGeneration === documentSession.tableContextGeneration
                             && documentSession.tableCellBackgroundAvailable
                    Accessible.name: qsTr("No Fill cell background")
                    onClicked: tableBorderDialog.submitBackground("none")
                }
                LmButton {
                    id: tableCellBackgroundPicker
                    objectName: "tableCellBackgroundPicker"
                    Layout.fillWidth: true
                    text: qsTr("Choose Color…")
                    enabled: !tableBorderDialog.waiting
                             && tableBorderDialog.requestEpoch === documentSession.documentEpoch
                             && tableBorderDialog.requestContextGeneration === documentSession.tableContextGeneration
                             && documentSession.tableCellBackgroundAvailable
                    Accessible.name: qsTr("Choose cell background color")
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
                                    Accessible.description: qsTr("Official LibreOffice standard palette cell background")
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
                text: qsTr("Cancel")
                enabled: !tableBorderDialog.waiting
                onClicked: tableBorderDialog.close()
            }
        }
    }
    Component { id: imageInsertionComponent; FileDialog {
        id: imagePicker
        objectName: replacementMode ? "imageReplacementDialog" : "imageInsertionDialog"
        parentWindow: root; popupType: Popup.Item
        property double requestEpoch: -1
        property double requestGraphicGeneration: -1
        property bool replacementMode: false
        title: replacementMode ? qsTr("Replace Image")
                               : qsTr("Insert Image")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Images (*.png *.jpg *.jpeg)")]
        onAccepted: {
            if (replacementMode)
                documentSession.replaceImage(selectedFile, requestEpoch,
                                             requestGraphicGeneration)
            else
                documentSession.insertImage(selectedFile, requestEpoch)
        }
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
        id: picker; objectName: pdfExportMode ? "pdfExportDialog" : epubExportMode ? "epubExportDialog" : genericExportMode ? "genericExportDialog" : saveCopyMode ? "saveCopyDialog" : "saveAsDialog"
        property bool pdfExportMode: false
        property bool pdfOptionsMode: false
        property string pdfPageRange: ""
        property int pdfPageCount: 0
        property bool epubExportMode: false
        property bool genericExportMode: false
        property bool saveCopyMode: false
        parentWindow: root
        // Keep the Qt fallback in the existing window: a separate Window
        // can reset its initial file selection during activation (Qt 6.11).
        // Public API since 6.10; Qt native dialogs ignore this property.
        popupType: Popup.Item
        property double requestEpoch: -1
        property string initialFormat: "odt"
        title: pdfOptionsMode ? qsTr("Export as PDF") : pdfExportMode ? qsTr("Export Directly as PDF") : epubExportMode ? qsTr("Export Directly as EPUB") : genericExportMode ? qsTr("Export") : saveCopyMode ? qsTr("Save a Copy") : qsTr("Save As")
        fileMode: FileDialog.SaveFile
        nameFilters: pdfExportMode ? [qsTr("PDF Document (*.pdf)")] : epubExportMode ? [qsTr("EPUB Document (*.epub)")] : genericExportMode ? [qsTr("PDF - Portable Document Format (*.pdf)"), qsTr("EPUB Document (*.epub)")] : saveCopyMode ? [qsTr("OpenDocument Text (*.odt)")] : initialFormat === "docx" ? ["Word Document (*.docx)", "OpenDocument Text (*.odt)"]
                                              : ["OpenDocument Text (*.odt)", "Word Document (*.docx)"]
        defaultSuffix: selectedNameFilter.extensions.length ? selectedNameFilter.extensions[0] : ""
        acceptLabel: pdfExportMode || epubExportMode || genericExportMode ? qsTr("Export") : ""
        rejectLabel: pdfExportMode || epubExportMode || genericExportMode ? qsTr("Cancel") : ""
        onAcceptLabelChanged: if (visible) root.nameFileDialogButtons(picker)
        // Qt's default overwrite confirmation remains enabled. Never rewrite
        // the target extension after that confirmation; Core validates it.
        onAccepted: {
            const format = selectedNameFilter.extensions.length ? selectedNameFilter.extensions[0] : ""
            if (genericExportMode) {
                // Only the URL accepted by Qt's overwrite confirmation is
                // authorized. The session rejects a suffix/filter mismatch.
                if (format === "pdf") documentSession.exportPdf(selectedFile, requestEpoch)
                else if (format === "epub") documentSession.exportEpub(selectedFile, requestEpoch)
                else root.protectionError = qsTr("The selected export format is not available.")
            }
            else if (pdfExportMode) {
                if (pdfOptionsMode && pdfPageCount !== 0)
                    documentSession.exportPdfPages(selectedFile, pdfPageRange,
                                                   pdfPageCount, requestEpoch)
                else
                    documentSession.exportPdf(selectedFile, requestEpoch)
            }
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
            if (!pdfExportMode && !epubExportMode && !genericExportMode && !saveCopyMode
                    && root.waitingForSave) {
                root.waitingForSave = false
                root.protectionError = qsTr("Save canceled. The document stays open.")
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
                if (root.genericExportDialog === picker) root.genericExportDialog = null
                picker.destroy()
                root.restoreSaveAsFocus()
            })
        }
    } }
    LmDialog {
        id: foreignFormat; objectName: "saveAsFormatWarning"; anchors.centerIn: parent
        property url target
        property double requestEpoch: -1
        title: qsTr("Non-standard file format")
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
                text: qsTr("Some formatting or content may not be preserved in Word DOCX format. Use OpenDocument (ODT) to keep LibreOffice's native format, or explicitly choose DOCX.")
            }
            Flow {
                Layout.fillWidth: true; spacing: LmTheme.spacing
                LmButton {
                    id: keepOdf; objectName: "saveAsUseOdt"; text: qsTr("Use ODT Format")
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
                    objectName: "saveAsUseDocx"; text: qsTr("Use Word DOCX Format")
                    onClicked: {
                        const target = foreignFormat.target; const epoch = foreignFormat.requestEpoch
                        foreignFormat.close()
                        documentSession.saveAs(target, "docx", epoch)
                    }
                }
                LmButton { objectName: "saveAsFormatCancel"; text: qsTr("Cancel"); onClicked: foreignFormat.close() }
            }
        }
    }
    LmMenu { id: commandMenu; objectName: "applicationCommandMenu" }
    LmClassicOptionsDialog {
        id: classicOptions
        objectName: "classicOptionsDialog"
        anchors.centerIn: parent
        width: Math.min(460, root.width - 32)
        languageController: uiLanguage
        onClosed: {
            if (root.writerStartPanelVisible && writerStartPanel.item)
                writerStartPanel.item.focusOpenFile()
            else if (documentSession.ready && !root.designMode && !root.scaleMode)
                document.forceActiveFocus()
        }
    }
    LmCommandPalette { id: palette; objectName: "commandPalette"; anchors.centerIn: parent; onClosed: if (!root.designMode && !root.scaleMode && !root.saveAsOpen && !root.portableExportOpen && !root.documentInsertionOpen && !root.imageInsertionOpen && !root.tableInsertionOpen && !root.splitTableCellOpen && !root.tablePropertiesOpen && !root.tableConversionOpen && !root.goToPageOpen && !root.literalReplaceOpen && !root.specialCharacterOpen && !root.tableOfContentsOpen && !root.indexEntryOpen && !root.tableCaptionOpen && !foreignFormat.visible) document.forceActiveFocus() }
    LmDialog {
        id: appearance; objectName: "appearanceDialog"; anchors.centerIn: parent; title: qsTr("Appearance"); width: Math.min(440, root.width - 32); standardButtons: Dialog.NoButton
        ColumnLayout {
            width: parent.width
            LmButton { Layout.fillWidth: true; text: qsTr("Layout: %1").arg(root.layoutMode === 0 ? "Classic Reference" : "Modern experiment"); onClicked: root.layoutMode = 1 - root.layoutMode }
            LmButton { Layout.fillWidth: true; text: qsTr("Skin: %1").arg(LmTheme.skin === 0 ? "LO Modern" : "Material 3"); onClicked: LmTheme.skin = 1 - LmTheme.skin }
            ComboBox {
                objectName: "classicStylePicker"
                Layout.fillWidth: true
                Layout.minimumHeight: LmTheme.controlHeight
                visible: root.layoutMode === 0 && LmTheme.skin === 0
                Accessible.name: qsTr("Classic style")
                displayText: qsTr("Classic style: %1").arg(currentText)
                textRole: "label"
                valueRole: "identity"
                model: [
                    {identity: "auto", label: qsTr("Auto")},
                    {identity: "breeze", label: "Breeze"},
                    {identity: "adwaita", label: "Adwaita"},
                    {identity: "qt-generic", label: qsTr("Qt Generic")}
                ]
                currentValue: root.classicStyleSelection
                onActivated: root.classicStyleSelection = currentValue
            }
            LmButton { Layout.fillWidth: true; text: qsTr("Density: %1").arg([qsTr("Compact"), qsTr("Standard"), qsTr("Touch")][LmTheme.density]); onClicked: LmTheme.density = (LmTheme.density + 1) % 3 }
            LmButton { Layout.fillWidth: true; text: qsTr("Color: %1").arg(LmTheme.colorMode === 2 ? qsTr("Follow system") : LmTheme.effectiveDark ? qsTr("Dark") : qsTr("Light")); onClicked: LmTheme.colorMode = (LmTheme.colorMode + 1) % 3 }
            LmButton { Layout.fillWidth: true; text: qsTr("High contrast"); checked: LmTheme.highContrast; onClicked: LmTheme.highContrast = !LmTheme.highContrast }
            LmButton {
                objectName: "uiLanguageButton"; Layout.fillWidth: true
                text: qsTr("Language: %1").arg(uiLanguage.simplifiedChinese ? qsTr("Chinese") : qsTr("English"))
                onClicked: uiLanguage.toggleLocale()
            }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: LmTheme.muted; font.pixelSize: LmTheme.smallSize; text: qsTr("System Native is a platform research target. This lab uses semantic skins on the Qt Basic foundation.") }
            LmButton { objectName: "appearanceAccept"; Layout.fillWidth: true; text: qsTr("OK"); onClicked: appearance.close() }
        }
    }
    LmDialog {
        id: unsaved; objectName: "unsavedDocumentDialog"; anchors.centerIn: parent; title: qsTr("Protect unsaved changes"); width: Math.min(480, root.width - 32); standardButtons: Dialog.NoButton; closePolicy: Popup.NoAutoClose
        ColumnLayout {
            width: parent.width
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: LmTheme.text; text: documentSession.exportPending ? qsTr("PDF export is running. Wait for confirmation, or cancel this close request to keep working.") : documentSession.recoveryRequired ? qsTr("The document helper stopped. Unsaved edits have not been recovered. Save is unavailable; Discard explicitly abandons these edits.") : qsTr("Save confirmed changes before continuing, discard them, or keep this document open.") }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; visible: root.protectionError !== ""; text: root.protectionError; color: LmTheme.error }
            Flow {
                Layout.fillWidth: true; spacing: LmTheme.spacing
                LmButton { objectName: "protectionSave"; text: qsTr("Save"); enabled: documentSession.ready && !documentSession.readOnly && !documentSession.savePending && !documentSession.copyPending && !documentSession.exportPending && !documentSession.recoveryRequired && !root.waitingForSave; onClicked: { root.waitingForSave = true; documentSession.save() } }
                LmButton { objectName: "protectionDiscard"; text: qsTr("Discard"); destructive: true; enabled: !documentSession.savePending && !documentSession.copyPending && !documentSession.exportPending && !root.waitingForSave; onClicked: root.continueProtectedAction(true) }
                LmButton { objectName: "protectionCancel"; text: qsTr("Cancel"); enabled: !root.waitingForSave; onClicked: { root.pendingAction = ""; unsaved.close() } }
            }
        }
    }
    LmDialog { id: specimenDialog; objectName: "designSpecimenDialog"; anchors.centerIn: parent; title: qsTr("Dialog specimen"); width: Math.min(420, root.width - 32); Text { width: parent.width; color: LmTheme.text; wrapMode: Text.WordWrap; text: qsTr("Fixture dialog. Enter accepts, Escape dismisses. It does not modify the Writer document.") } }
    LmDialog { id: designAbout; anchors.centerIn: parent; title: qsTr("Foundation & Design Lab"); width: Math.min(460, root.width - 32); Text { width: parent.width; wrapMode: Text.WordWrap; color: LmTheme.text; text: qsTr("Qt Quick presentation · C++ sessions, commands and models · isolated LibreOfficeKit helper. Design fixtures validate the UI specification; complete Writer development remains a later phase.") } }
    LmAboutDialog {
        id: classicAboutDialog
        anchors.centerIn: parent
        productDisplayName: Qt.application.displayName.length > 0
            ? Qt.application.displayName : "LibreOffice Modern"
        applicationVersion: Qt.application.version
        // Runtime identity belongs to the current document session.  The
        // session deliberately retains the last manifest identity across a
        // close for diagnostics, but About must not present that cached value
        // as an active Writer engine when no document is open.
        writerRuntimeVersion: documentSession.ready
            ? documentSession.runtimeVersion : ""
        interfaceLocale: uiLanguage.locale
        onClosed: {
            if (documentSession.ready && !root.designMode && !root.scaleMode)
                document.forceActiveFocus()
        }
    }
}

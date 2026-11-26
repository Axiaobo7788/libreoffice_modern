import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    objectName: "classicNavigator"

    property var session: null
    property bool headerVisible: true
    property int targetPage: 1
    property bool bookmarksExpanded: true
    property bool commentsExpanded: true
    property double requestEpoch: 0
    property string pendingBookmarkName: ""
    property string pendingCommentId: ""
    property string pendingCommentLabel: ""
    property string problem: ""
    property string notice: ""

    signal commentActivated(string commentId)
    signal escapeRequested()

    color: LmTheme.surface
    border.color: LmTheme.border
    Accessible.name: qsTranslate("LibreOfficeNavigator", "Navigator")
    Accessible.role: Accessible.Pane

    readonly property bool documentReady: session !== null && session.ready
    readonly property var contentRows: buildContentRows()

    function focusContents() {
        contentTree.forceActiveFocus(Qt.ShortcutFocusReason)
    }

    function normalizeCommentText(text) {
        return String(text || "").replace(/[\r\n\t]+/g, " ").trim()
    }

    // Official Writer 25.8.3.2 ContentTypeId order. Bookmarks and Comments are
    // live bounded slices; other categories stay disabled until an
    // authoritative current-document catalogue exists.
    function buildContentRows() {
        const categories = [
            [qsTranslate("LibreOfficeNavigator", "Headings"), "headings"],
            [qsTranslate("LibreOfficeNavigator", "Tables"), "tables"],
            [qsTranslate("LibreOfficeNavigator", "Text frames"), "frames"],
            [qsTranslate("LibreOfficeNavigator", "Images"), "images"],
            [qsTranslate("LibreOfficeNavigator", "OLE objects"), "ole"],
            [qsTranslate("LibreOfficeNavigator", "Bookmarks"), "bookmarks"],
            [qsTranslate("LibreOfficeNavigator", "Sections"), "sections"],
            [qsTranslate("LibreOfficeNavigator", "Hyperlinks"), "hyperlinks"],
            [qsTranslate("LibreOfficeNavigator", "References"), "references"],
            [qsTranslate("LibreOfficeNavigator", "Indexes"), "indexes"],
            [qsTranslate("LibreOfficeNavigator", "Comments"), "comments"],
            [qsTranslate("LibreOfficeNavigator", "Drawing objects"), "drawings"],
            [qsTranslate("LibreOfficeNavigator", "Fields"), "fields"],
            [qsTranslate("LibreOfficeNavigator", "Footnotes"), "footnotes"],
            [qsTranslate("LibreOfficeNavigator", "Endnotes"), "endnotes"]
        ]
        const rows = []
        const commentCatalogueOk = root.documentReady &&
                                   root.session.commentCatalogueError === ""
        for (let i = 0; i < categories.length; ++i) {
            const id = categories[i][1]
            const isBookmarks = id === "bookmarks"
            const isComments = id === "comments"
            const count = isBookmarks && root.documentReady
                ? root.session.bookmarks.length
                : (isComments && commentCatalogueOk
                   ? root.session.comments.length : 0)
            const available = isBookmarks
                ? root.documentReady
                : (isComments && commentCatalogueOk && count > 0)
            rows.push({
                kind: "category",
                id: id,
                label: categories[i][0],
                count: count,
                available: available
            })
            if (isBookmarks && root.bookmarksExpanded && root.documentReady) {
                for (let bookmark = 0;
                     bookmark < root.session.bookmarks.length; ++bookmark) {
                    rows.push({
                        kind: "bookmark",
                        id: "bookmark-" + bookmark,
                        label: root.session.bookmarks[bookmark],
                        bookmarkIndex: bookmark
                    })
                }
            }
            if (isComments && root.commentsExpanded && available) {
                for (let c = 0; c < root.session.comments.length; ++c) {
                    const item = root.session.comments[c]
                    const resolved = Boolean(item.resolved)
                    const author = item.author || qsTr("Unknown author")
                    const normalizedText = normalizeCommentText(item.text)
                    const displayLabel = qsTr("%1%2: %3")
                        .arg(resolved ? "✓ " : "")
                        .arg(author)
                        .arg(normalizedText)
                    rows.push({
                        kind: "comment",
                        id: "comment-" + c,
                        commentId: item.id,
                        author: author,
                        text: normalizedText,
                        resolved: resolved,
                        label: displayLabel,
                        accessibleName: qsTr("Go to comment by %1: %2")
                            .arg(author)
                            .arg(normalizedText),
                        commentIndex: c
                    })
                }
            }
        }
        return rows
    }

    function synchronizePage() {
        if (!root.documentReady) {
            targetPage = 1
            requestEpoch = 0
            pendingBookmarkName = ""
            pendingCommentId = ""
            pendingCommentLabel = ""
            problem = ""
            notice = ""
            return
        }
        if (!root.session.pageNavigationPending)
            targetPage = Math.max(1, root.session.currentPhysicalPage)
        if (requestEpoch > 0 && requestEpoch !== root.session.documentEpoch) {
            requestEpoch = 0
            pendingBookmarkName = ""
            pendingCommentId = ""
            pendingCommentLabel = ""
            problem = qsTr("The document changed before navigation completed.")
            notice = ""
        }
    }

    function goToTargetPage() {
        if (!root.documentReady || !root.session.pageNavigationAvailable)
            return
        requestEpoch = root.session.documentEpoch
        pendingBookmarkName = ""
        pendingCommentId = ""
        pendingCommentLabel = ""
        problem = ""
        notice = ""
        if (!root.session.goToPage(targetPage, requestEpoch)) {
            requestEpoch = 0
            problem = root.session.pageNavigationError
        }
    }

    function goToBookmark(name) {
        if (!root.documentReady || !root.session.bookmarkNavigationAvailable)
            return
        requestEpoch = root.session.documentEpoch
        pendingBookmarkName = name
        pendingCommentId = ""
        pendingCommentLabel = ""
        problem = ""
        notice = ""
        if (!root.session.goToBookmark(
                    name, root.session.bookmarkCatalogueGeneration,
                    requestEpoch)) {
            pendingBookmarkName = ""
            requestEpoch = 0
            problem = root.session.bookmarkNavigationError
        }
    }

    function goToComment(commentId, label) {
        if (!root.documentReady || !root.session.commentNavigationAvailable)
            return
        requestEpoch = root.session.documentEpoch
        pendingBookmarkName = ""
        pendingCommentId = commentId
        pendingCommentLabel = label
        problem = ""
        notice = ""
        if (!root.session.goToComment(
                    commentId, root.session.commentCatalogueGeneration,
                    requestEpoch)) {
            pendingCommentId = ""
            pendingCommentLabel = ""
            requestEpoch = 0
            problem = root.session.commentNavigationError
        }
    }

    function activateEntry(entry) {
        if (!entry)
            return
        if (entry.kind === "category") {
            const categoryId = entry.id
            const keepTreeFocus = contentTree.activeFocus ||
                                  (contentTree.currentItem &&
                                   contentTree.currentItem.activeFocus)
            if (categoryId === "bookmarks")
                root.bookmarksExpanded = !root.bookmarksExpanded
            else if (categoryId === "comments" && entry.available)
                root.commentsExpanded = !root.commentsExpanded
            else
                return
            for (let i = 0; i < root.contentRows.length; ++i) {
                if (root.contentRows[i].kind === "category" &&
                        root.contentRows[i].id === categoryId) {
                    contentTree.currentIndex = i
                    if (keepTreeFocus)
                        contentTree.forceActiveFocus()
                    break
                }
            }
        } else if (entry.kind === "bookmark") {
            root.goToBookmark(entry.label)
        } else if (entry.kind === "comment") {
            root.goToComment(entry.commentId, entry.label)
        }
    }

    onVisibleChanged: if (visible) synchronizePage()

    Keys.onEscapePressed: event => {
        if (!event.isAutoRepeat)
            root.escapeRequested()
        event.accepted = true
    }

    Connections {
        target: root.session
        ignoreUnknownSignals: true

        function onChanged() {
            root.synchronizePage()
        }

        function onPageNavigationFinished(epoch, ticket, page, caret, error) {
            if (epoch !== root.requestEpoch ||
                    root.pendingBookmarkName !== "" ||
                    root.pendingCommentId !== "")
                return
            root.problem = error
            root.notice = error === ""
                    ? qsTr("Reached page %1.").arg(page) : ""
            if (error === "")
                root.targetPage = page
            root.requestEpoch = 0
        }

        function onBookmarkNavigationFinished(
                epoch, ticket, name, generation, confirmation, page,
                caret, error) {
            if (epoch !== root.requestEpoch ||
                    root.pendingCommentId !== "" ||
                    name !== root.pendingBookmarkName)
                return
            root.problem = error
            root.notice = error === ""
                    ? qsTr("Reached bookmark \"%1\" on page %2.")
                        .arg(name).arg(page)
                    : ""
            root.pendingBookmarkName = ""
            root.requestEpoch = 0
            if (error === "")
                root.targetPage = page
        }

        function onCommentNavigationFinished(
                epoch, ticket, id, target, error) {
            if (epoch !== root.requestEpoch ||
                    root.pendingBookmarkName !== "" ||
                    id !== root.pendingCommentId)
                return
            const label = root.pendingCommentLabel
            root.problem = error
            root.notice = error === ""
                    ? qsTr("Reached comment \"%1\".").arg(label)
                    : ""
            root.pendingCommentId = ""
            root.pendingCommentLabel = ""
            root.requestEpoch = 0
            if (error === "")
                root.commentActivated(id)
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 6
        spacing: 6

        Text {
            Layout.fillWidth: true
            visible: root.headerVisible
            text: qsTranslate("LibreOfficeNavigator", "Navigator")
            color: LmTheme.text
            font.pixelSize: LmTheme.bodySize
            font.bold: true
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 4

            SpinBox {
                id: pageNumber
                objectName: "classicNavigatorPageNumber"
                Layout.fillWidth: true
                from: 1
                to: Math.max(1, root.documentReady
                             ? root.session.physicalPageCount : 1)
                value: root.targetPage
                editable: true
                enabled: root.documentReady &&
                         !root.session.pageNavigationPending
                Accessible.name: qsTranslate(
                                     "LibreOfficeNavigator", "Go to page")
                Accessible.description: qsTr(
                    "Enter a physical page number in the current Writer document")
                onValueModified: root.targetPage = value
                Keys.onReturnPressed: event => {
                    if (!event.isAutoRepeat)
                        root.goToTargetPage()
                    event.accepted = true
                }
                Keys.onEnterPressed: event => {
                    if (!event.isAutoRepeat)
                        root.goToTargetPage()
                    event.accepted = true
                }
            }
            LmButton {
                id: goToPage
                objectName: "classicNavigatorGoToPage"
                text: qsTr("Go")
                enabled: root.documentReady &&
                         root.session.pageNavigationAvailable &&
                         !root.session.pageNavigationPending
                Accessible.name: qsTranslate(
                                     "LibreOfficeNavigator", "Go to page")
                Accessible.description: qsTr(
                    "Move the Writer cursor to page %1").arg(root.targetPage)
                onClicked: root.goToTargetPage()
            }
        }

        Text {
            objectName: "classicNavigatorProblem"
            Layout.fillWidth: true
            visible: text !== ""
            text: root.problem ||
                  (root.documentReady ? root.session.commentCatalogueError : "")
            color: LmTheme.error
            font.pixelSize: LmTheme.smallSize
            wrapMode: Text.WordWrap
            Accessible.name: text
        }

        Text {
            objectName: "classicNavigatorNotice"
            Layout.fillWidth: true
            visible: root.notice !== ""
            text: root.notice
            color: LmTheme.muted
            font.pixelSize: LmTheme.smallSize
            wrapMode: Text.WordWrap
            Accessible.name: text
        }

        ListView {
            id: contentTree
            objectName: "classicNavigatorContentTree"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            reuseItems: true
            model: root.contentRows
            Accessible.name: qsTr("Document contents")

            Keys.onReturnPressed: event => {
                if (!event.isAutoRepeat && currentItem && currentItem.enabled)
                    root.activateEntry(currentItem.modelData)
                event.accepted = true
            }
            Keys.onEnterPressed: event => {
                if (!event.isAutoRepeat && currentItem && currentItem.enabled)
                    root.activateEntry(currentItem.modelData)
                event.accepted = true
            }
            Keys.onSpacePressed: event => {
                if (!event.isAutoRepeat && currentItem && currentItem.enabled)
                    root.activateEntry(currentItem.modelData)
                event.accepted = true
            }

            delegate: ItemDelegate {
                id: row
                required property var modelData
                required property int index
                width: ListView.view.width
                implicitHeight: Math.max(LmTheme.rowHeight,
                                         rowLabel.implicitHeight + 8)
                topPadding: 4
                bottomPadding: 4
                leftPadding: (modelData.kind === "bookmark" ||
                              modelData.kind === "comment") ? 28 : 8
                rightPadding: 8
                hoverEnabled: true
                text: modelData.kind === "category"
                      ? (modelData.id === "bookmarks"
                         ? (root.bookmarksExpanded ? "▾ " : "▸ ")
                           + modelData.label + " (" + modelData.count + ")"
                         : (modelData.id === "comments" && modelData.available
                            ? (root.commentsExpanded ? "▾ " : "▸ ")
                              + modelData.label + " (" + modelData.count + ")"
                            : "▸ " + modelData.label))
                      : modelData.label
                enabled: modelData.kind === "category"
                         ? modelData.available
                         : (modelData.kind === "comment"
                            ? (root.documentReady &&
                               root.session.commentNavigationAvailable)
                            : (root.documentReady &&
                               root.session.bookmarkNavigationAvailable))
                focusPolicy: Qt.StrongFocus
                highlighted: (modelData.kind === "bookmark" &&
                              root.session.selectedBookmarkName ===
                              modelData.label) ||
                             (modelData.kind === "comment" &&
                              root.session.selectedCommentId ===
                              modelData.commentId)
                objectName: row.modelData.kind === "category"
                            ? "classicNavigatorCategory-" + row.modelData.id
                            : (row.modelData.kind === "comment"
                               ? "classicNavigatorComment-" +
                                 row.modelData.commentIndex
                               : "classicNavigatorBookmark-" +
                                 row.modelData.bookmarkIndex)
                Accessible.name: modelData.kind === "comment"
                                 ? modelData.accessibleName
                                 : modelData.label
                Accessible.description: modelData.kind === "category"
                    ? (modelData.available
                       ? qsTr("Toggle this Navigator category")
                       : qsTr("%1 is not available in this build")
                           .arg(modelData.label))
                    : (modelData.kind === "comment"
                       ? qsTr("Double-click or press Enter to go to this comment")
                       : qsTr("Double-click or press Enter to go to this bookmark"))

                background: Rectangle {
                    radius: LmTheme.radius
                    color: row.down ? LmTheme.selected
                         : row.highlighted ? LmTheme.selected
                         : row.hovered ? LmTheme.elevated
                         : "transparent"
                    border.color: (row.activeFocus ||
                                   (contentTree.activeFocus &&
                                    row.ListView.isCurrentItem))
                                  ? LmTheme.accent : "transparent"
                    border.width: (row.activeFocus ||
                                   (contentTree.activeFocus &&
                                    row.ListView.isCurrentItem))
                                  ? LmTheme.focusWidth : 0
                }
                contentItem: Text {
                    id: rowLabel
                    text: row.text
                    font: row.font
                    color: !row.enabled ? LmTheme.muted : LmTheme.text
                    elide: Text.ElideRight
                    maximumLineCount: 1
                    verticalAlignment: Text.AlignVCenter
                }
                ToolTip.visible: row.hovered && rowLabel.truncated
                ToolTip.text: row.text

                onClicked: {
                    contentTree.currentIndex = index
                    if (modelData.kind === "category")
                        root.activateEntry(modelData)
                }
                Keys.onReturnPressed: event => {
                    if (!event.isAutoRepeat)
                        root.activateEntry(modelData)
                    event.accepted = true
                }
                Keys.onEnterPressed: event => {
                    if (!event.isAutoRepeat)
                        root.activateEntry(modelData)
                    event.accepted = true
                }
                Keys.onSpacePressed: event => {
                    if (!event.isAutoRepeat)
                        root.activateEntry(modelData)
                    event.accepted = true
                }
                TapHandler {
                    acceptedButtons: Qt.LeftButton
                    onDoubleTapped: {
                        if (row.modelData.kind === "bookmark")
                            root.goToBookmark(row.modelData.label)
                        else if (row.modelData.kind === "comment")
                            root.goToComment(row.modelData.commentId,
                                             row.modelData.label)
                    }
                }
            }
            ScrollBar.vertical: ScrollBar {}
        }
    }
}

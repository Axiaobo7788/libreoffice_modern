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
    property double requestEpoch: 0
    property string pendingBookmarkName: ""
    property string problem: ""
    property string notice: ""

    color: LmTheme.surface
    border.color: LmTheme.border
    Accessible.name: qsTranslate("LibreOfficeNavigator", "Navigator")
    Accessible.role: Accessible.Pane

    readonly property bool documentReady: session !== null && session.ready
    readonly property var contentRows: buildContentRows()

    function focusContents() {
        contentTree.forceActiveFocus(Qt.ShortcutFocusReason)
    }

    // Official Writer 25.8.3.2 ContentTypeId order. Bookmarks is the
    // bounded live slice; other categories stay disabled until an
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
        for (let i = 0; i < categories.length; ++i) {
            const id = categories[i][1]
            const isBookmarks = id === "bookmarks"
            rows.push({
                kind: "category",
                id: id,
                label: categories[i][0],
                count: isBookmarks && root.documentReady
                       ? root.session.bookmarks.length : 0,
                available: isBookmarks && root.documentReady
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
        }
        return rows
    }

    function synchronizePage() {
        if (!root.documentReady) {
            targetPage = 1
            requestEpoch = 0
            pendingBookmarkName = ""
            problem = ""
            notice = ""
            return
        }
        if (!root.session.pageNavigationPending)
            targetPage = Math.max(1, root.session.currentPhysicalPage)
        if (requestEpoch > 0 && requestEpoch !== root.session.documentEpoch) {
            requestEpoch = 0
            pendingBookmarkName = ""
            problem = qsTr("The document changed before navigation completed.")
            notice = ""
        }
    }

    function goToTargetPage() {
        if (!root.documentReady || !root.session.pageNavigationAvailable)
            return
        requestEpoch = root.session.documentEpoch
        pendingBookmarkName = ""
        problem = ""
        notice = ""
        if (!root.session.goToPage(targetPage, requestEpoch))
            problem = root.session.pageNavigationError
    }

    function goToBookmark(name) {
        if (!root.documentReady || !root.session.bookmarkNavigationAvailable)
            return
        requestEpoch = root.session.documentEpoch
        pendingBookmarkName = name
        problem = ""
        notice = ""
        if (!root.session.goToBookmark(
                    name, root.session.bookmarkCatalogueGeneration,
                    requestEpoch)) {
            pendingBookmarkName = ""
            problem = root.session.bookmarkNavigationError
        }
    }

    onVisibleChanged: if (visible) synchronizePage()

    Connections {
        target: root.session
        ignoreUnknownSignals: true

        function onChanged() {
            root.synchronizePage()
        }

        function onPageNavigationFinished(epoch, ticket, page, caret, error) {
            if (epoch !== root.requestEpoch || root.pendingBookmarkName !== "")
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
            visible: root.problem !== ""
            text: root.problem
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

            delegate: ItemDelegate {
                id: row
                required property var modelData
                required property int index
                width: ListView.view.width
                leftPadding: modelData.kind === "bookmark" ? 28 : 8
                rightPadding: 8
                text: modelData.kind === "category"
                      ? (modelData.id === "bookmarks"
                         ? (root.bookmarksExpanded ? "▾ " : "▸ ")
                           + modelData.label + " (" + modelData.count + ")"
                         : "▸ " + modelData.label)
                      : modelData.label
                enabled: modelData.kind === "category"
                         ? modelData.available
                         : root.documentReady &&
                           root.session.bookmarkNavigationAvailable
                focusPolicy: Qt.StrongFocus
                highlighted: modelData.kind === "bookmark" &&
                             root.session.selectedBookmarkName ===
                             modelData.label
                objectName: row.modelData.kind === "category"
                            ? "classicNavigatorCategory-" + row.modelData.id
                            : "classicNavigatorBookmark-" +
                              row.modelData.bookmarkIndex
                Accessible.name: modelData.label
                Accessible.description: modelData.kind === "category"
                    ? (modelData.available
                       ? qsTr("Toggle this Navigator category")
                       : qsTr("%1 is not available in this build")
                           .arg(modelData.label))
                    : qsTr("Double-click or press Enter to go to this bookmark")

                onClicked: {
                    contentTree.currentIndex = index
                    if (modelData.kind === "category" &&
                            modelData.id === "bookmarks") {
                        root.bookmarksExpanded = !root.bookmarksExpanded
                    }
                }
                Keys.onReturnPressed: event => {
                    if (!event.isAutoRepeat) {
                        if (modelData.kind === "category" &&
                                modelData.id === "bookmarks") {
                            root.bookmarksExpanded = !root.bookmarksExpanded
                        } else if (modelData.kind === "bookmark") {
                            root.goToBookmark(modelData.label)
                        }
                    }
                    event.accepted = true
                }
                Keys.onEnterPressed: event => {
                    if (!event.isAutoRepeat) {
                        if (modelData.kind === "category" &&
                                modelData.id === "bookmarks") {
                            root.bookmarksExpanded = !root.bookmarksExpanded
                        } else if (modelData.kind === "bookmark") {
                            root.goToBookmark(modelData.label)
                        }
                    }
                    event.accepted = true
                }
                TapHandler {
                    acceptedButtons: Qt.LeftButton
                    onDoubleTapped: {
                        if (row.modelData.kind === "bookmark")
                            root.goToBookmark(row.modelData.label)
                    }
                }
            }
            ScrollBar.vertical: ScrollBar {}
        }
    }
}

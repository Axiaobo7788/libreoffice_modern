pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

LmDialog {
    id: bookmarkDialog
    objectName: "bookmarkInsertionDialog"; anchors.centerIn: parent
    required property var session
    property var focusOwner: null
    signal restoreFocusRequested()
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
        requestEpoch === bookmarkDialog.session.documentEpoch &&
        requestCatalogueGeneration > 0 &&
        requestCatalogueGeneration === bookmarkDialog.session.bookmarkCatalogueGeneration
    title: qsTr("Bookmark")
    width: Math.min(480, (parent ? parent.width : 512) - 32); standardButtons: Dialog.NoButton
    closePolicy: busy ? Popup.NoAutoClose : Popup.CloseOnEscape
    onOpened: {
        const previous = bookmarkDialog.session.selectedBookmarkName
        const index = bookmarkDialog.session.bookmarks.indexOf(previous)
        // Writer leaves every catalogue action disabled until the user
        // selects a bookmark, unless Core supplied an exact current mark.
        bookmarkCatalogue.currentIndex = index >= 0 ? index : -1
        selectedBookmarkName = bookmarkCatalogue.currentIndex >= 0
                ? bookmarkDialog.session.bookmarks[bookmarkCatalogue.currentIndex] : ""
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
        bookmarkDialog.restoreFocusRequested()
    }
    function prepare(epoch, generation) {
        requestEpoch = epoch
        requestCatalogueGeneration = generation
        waiting = false
        navigationWaiting = false
        deletionWaiting = false
        pendingNavigationName = ""
        pendingDeletionName = ""
        problem = ""
        notice = ""
        selectedBookmarkName = ""
        bookmarkName.text = ""
        open()
    }
    function submit() {
        if (!bookmarkAccept.enabled) return
        problem = ""
        notice = ""
        waiting = bookmarkDialog.session.insertBookmark(bookmarkName.text, requestEpoch)
        if (!waiting) problem = bookmarkDialog.session.bookmarkInsertionError
    }
    function chooseBookmark(index) {
        if (busy) return
        if (index < 0 || index >= bookmarkDialog.session.bookmarks.length) return
        bookmarkCatalogue.currentIndex = index
        selectedBookmarkName = bookmarkDialog.session.bookmarks[index]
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
        navigationWaiting = bookmarkDialog.session.goToBookmark(
                pendingNavigationName, requestCatalogueGeneration,
                requestEpoch)
        if (!navigationWaiting) {
            pendingNavigationName = ""
            problem = bookmarkDialog.session.bookmarkNavigationError
        }
    }
    function deleteSelectedBookmark() {
        if (!bookmarkDelete.enabled) return
        problem = ""
        notice = ""
        pendingDeletionName = selectedBookmarkName
        deletionWaiting = bookmarkDialog.session.deleteBookmark(
                pendingDeletionName, requestCatalogueGeneration,
                requestEpoch)
        if (!deletionWaiting) {
            pendingDeletionName = ""
            problem = bookmarkDialog.session.bookmarkDeletionError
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
    Connections {
        target: bookmarkDialog.session
        ignoreUnknownSignals: true
        function onBookmarkInsertionFinished(epoch, name, inserted, error) {
            if (!bookmarkDialog.visible || !bookmarkDialog.waiting ||
                    epoch !== bookmarkDialog.requestEpoch ||
                    name !== bookmarkName.text) return
            bookmarkDialog.waiting = false
            bookmarkDialog.problem = error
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
                        bookmarkDialog.session.bookmarkCatalogueGeneration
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
    }
    Shortcut {
        sequences: ["Return", "Enter"]
        enabled: bookmarkDialog.visible && bookmarkAccept.enabled && bookmarkDialog.focusOwner && bookmarkDialog.focusOwner.activeFocusItem === bookmarkName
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
                model: bookmarkDialog.session.bookmarks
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
                text: bookmarkDialog.session.bookmarkCatalogueError !== ""
                      ? bookmarkDialog.session.bookmarkCatalogueError
                      : qsTr("No bookmarks in this document.")
                color: bookmarkDialog.session.bookmarkCatalogueError !== ""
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
                         bookmarkDialog.session.bookmarkNavigationAvailable &&
                         bookmarkDialog.selectedBookmarkName !== "" &&
                         bookmarkDialog.session.bookmarks.indexOf(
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
                         bookmarkDialog.session.bookmarkDeletionAvailable &&
                         bookmarkDialog.selectedBookmarkName !== "" &&
                         bookmarkDialog.session.bookmarks.indexOf(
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
                enabled: !bookmarkDialog.busy && bookmarkDialog.requestEpoch === bookmarkDialog.session.documentEpoch
                         && bookmarkDialog.session.bookmarkInsertionAvailable && bookmarkName.text.length > 0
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

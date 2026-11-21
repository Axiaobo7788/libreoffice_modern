import QtQuick
import QtQuick.Window
import QtQuick.Controls
Rectangle {
    id: root
    objectName: "classicFindBar"
    property double requestEpoch: -1
    property double pendingTicket: 0
    property string dispatchedQuery: ""
    property bool dispatchedMatchCase: false
    property string matchedText: ""
    property double matchedTicket: 0
    property string resultText: ""
    signal closeRequested()
    signal replaceRequested(string query, bool matchCase, string selected,
                            double epoch)
    implicitHeight: LmTheme.controlHeight + 8
    color: LmTheme.surface
    Accessible.name: qsTr("Find Bar")
    function revealFocusedControl() {
        if (!visible || !root.Window.window) return
        const item = root.Window.window.activeFocusItem
        if (!item) return
        let ancestor = item
        while (ancestor && ancestor !== row) ancestor = ancestor.parent
        if (ancestor !== row) return
        const left = item.mapToItem(row, 0, 0).x
        let position = viewport.contentX
        if (left < position || item.width > viewport.width) position = left
        else if (left + item.width > position + viewport.width) position = left + item.width - viewport.width
        viewport.contentX = Math.max(0, Math.min(position, Math.max(0, viewport.contentWidth - viewport.width)))
    }
    onWidthChanged: Qt.callLater(revealFocusedControl)
    Connections {
        target: root.Window.window
        function onActiveFocusItemChanged() { root.revealFocusedControl() }
    }
    function prepareEpoch(epoch) {
        if (requestEpoch !== epoch) { query.text = ""; resultText = ""; matchedText = ""; pendingTicket = 0 }
        requestEpoch = epoch
    }
    function focusQuery(epoch) {
        prepareEpoch(epoch)
        query.forceActiveFocus(); query.selectAll()
        revealFocusedControl()
    }
    function run(backward) {
        if (requestEpoch !== documentSession.documentEpoch || !documentSession.findAvailable || !query.text.length) return
        const text = query.text
        const caseSensitive = matchCase.checked
        if (documentSession.findLiteral(text, backward, caseSensitive, requestEpoch)) {
            pendingTicket = documentSession.findTicket; dispatchedQuery = text; dispatchedMatchCase = caseSensitive; matchedText = ""; resultText = ""
        }
        if (root.visible) query.forceActiveFocus()
    }
    function runAll() {
        if (requestEpoch !== documentSession.documentEpoch || !documentSession.findAvailable || !query.text.length) return
        const text = query.text
        const caseSensitive = matchCase.checked
        if (documentSession.findAllLiteral(text, caseSensitive, requestEpoch)) {
            pendingTicket = documentSession.findTicket; dispatchedQuery = text; dispatchedMatchCase = caseSensitive; matchedText = ""; resultText = ""
        }
        if (root.visible) query.forceActiveFocus()
    }
    Keys.onEscapePressed: closeRequested()
    Connections {
        target: documentSession
        function onFindFinished(epoch, ticket, found, selected, rectangle, error) {
            if (!root.visible || epoch !== root.requestEpoch || ticket !== root.pendingTicket) return
            root.pendingTicket = 0
            if (query.text !== root.dispatchedQuery || matchCase.checked !== root.dispatchedMatchCase) return
            root.matchedText = found && !error ? selected : ""
            root.matchedTicket = root.matchedText.length ? ticket : 0
            root.resultText = error || (found ? qsTr("Match selected") : qsTr("Search key not found"))
        }
        function onFindAllFinished(epoch, ticket, count, bounds, error) {
            if (!root.visible || epoch !== root.requestEpoch || ticket !== root.pendingTicket) return
            root.pendingTicket = 0
            if (query.text !== root.dispatchedQuery || matchCase.checked !== root.dispatchedMatchCase) return
            root.matchedText = ""
            root.resultText = error || (count > 0
                ? qsTr("%n matches selected", "", count)
                : qsTr("Search key not found"))
        }
        function onLiteralReplaceFinished(epoch, matchTicket, replaced,
                                           foundNext, selected, rectangle, error) {
            if (!root.visible || epoch !== root.requestEpoch) return
            if (matchTicket !== root.matchedTicket || !root.matchedText.length) {
                root.matchedText = ""
                root.matchedTicket = 0
                root.resultText = ""
                return
            }
            root.matchedText = replaced && foundNext ? selected : ""
            root.matchedTicket = root.matchedText.length ? documentSession.findMatchTicket : 0
            root.resultText = error || (foundNext
                ? qsTr("Match replaced; next match selected")
                : qsTr("Match replaced; no further match"))
        }
    }
    // Official findbar.xml order. Diacritics remains an explicit disabled
    // reference entry; search and replacement use bounded typed APIs.
    Flickable {
        id: viewport
        objectName: "findViewport"
        anchors.fill: parent; clip: true
        contentWidth: row.width; contentHeight: height
        boundsBehavior: Flickable.StopAtBounds
        flickableDirection: Flickable.HorizontalFlick
        ScrollBar.horizontal: ScrollBar { policy: parent.contentWidth > parent.width ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
        Row {
            id: row; height: LmTheme.controlHeight; anchors.verticalCenter: parent.verticalCenter; spacing: 4
            LmButton { objectName: "find-close"; text: qsTr("Close"); Accessible.name: qsTr("Close Find Bar"); Keys.onReturnPressed: event => { if (!event.isAutoRepeat) click() }; onClicked: root.closeRequested() }
            LmSearchField {
                id: query; objectName: "find-query"; width: 250; maximumLength: 1024
                placeholderText: qsTr("Find")
                onTextEdited: { root.resultText = ""; root.matchedText = "" }
                Keys.onReturnPressed: event => { if (!event.isAutoRepeat) root.run((event.modifiers & Qt.ShiftModifier) !== 0) }
                Keys.onEnterPressed: event => { if (!event.isAutoRepeat) root.run((event.modifiers & Qt.ShiftModifier) !== 0) }
                Keys.onEscapePressed: root.closeRequested()
                // Official FindTextFieldControl consumes F3 only in this field.
                // Writer's global F3/Shift+F3 have unrelated command identities.
                Keys.onPressed: event => {
                    if (event.key === Qt.Key_F3) {
                        if (!event.isAutoRepeat) root.run((event.modifiers & Qt.ShiftModifier) !== 0)
                    } else event.accepted = false
                }
            }
            LmButton { objectName: "find-previous"; text: qsTr("Find Previous"); enabled: documentSession.findAvailable && query.text.length > 0; Keys.onReturnPressed: event => { if (!event.isAutoRepeat) click() }; onClicked: root.run(true) }
            LmButton { objectName: "find-next"; text: qsTr("Find Next"); enabled: documentSession.findAvailable && query.text.length > 0; Keys.onReturnPressed: event => { if (!event.isAutoRepeat) click() }; onClicked: root.run(false) }
            LmButton { objectName: "find-all-reference"; text: qsTr("Find All"); enabled: documentSession.findAvailable && query.text.length > 0; Keys.onReturnPressed: event => { if (!event.isAutoRepeat) click() }; onClicked: root.runAll() }
            CheckBox { id: matchCase; objectName: "find-match-case"; height: LmTheme.controlHeight; text: qsTr("Match Case"); Accessible.name: text; onToggled: { root.resultText = ""; root.matchedText = "" } }
            CheckBox { objectName: "find-diacritics-reference"; height: LmTheme.controlHeight; text: qsTr("Match Diacritics"); enabled: false; Accessible.name: text; Accessible.description: qsTr("Not implemented") }
            Rectangle { width: 8; height: LmTheme.controlHeight; color: "transparent"; Rectangle { anchors.centerIn: parent; width: 1; height: 18; color: LmTheme.border } }
            LmButton {
                objectName: "find-replace"
                text: qsTr("Find and Replace")
                enabled: documentSession.findAvailable
                onClicked: {
                    const selected = root.matchedTicket === documentSession.findMatchTicket
                        ? root.matchedText : ""
                    root.replaceRequested(query.text, matchCase.checked, selected, root.requestEpoch)
                }
            }
            Rectangle { width: 8; height: LmTheme.controlHeight; color: "transparent"; Rectangle { anchors.centerIn: parent; width: 1; height: 18; color: LmTheme.border } }
            Text { objectName: "find-result-label"; text: documentSession.findError || root.resultText; color: documentSession.findError ? LmTheme.error : LmTheme.text; height: LmTheme.controlHeight; verticalAlignment: Text.AlignVCenter; Accessible.name: text }
        }
    }
}

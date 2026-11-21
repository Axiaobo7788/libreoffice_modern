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
    property bool dispatchedDiacritics: false
    property string matchedText: ""
    property double matchedTicket: 0
    property string resultText: ""
    signal closeRequested()
    signal replaceRequested(string query, bool matchCase, string selected,
                            double epoch, bool matchDiacritics)
    readonly property int toolbarHeight: LmTheme.controlHeight + 8
    readonly property int feedbackInset: 8
    readonly property bool inlineFeedback: row.width + feedbackMetrics.advanceWidth
                                            + 2 * feedbackInset <= width
    implicitHeight: toolbarHeight + (feedback.visible && !inlineFeedback
                                     ? feedback.implicitHeight + feedbackInset : 0)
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
        if (requestEpoch !== epoch) {
            query.text = ""; clearMatch(); pendingTicket = 0; diacritics.checked = false
        }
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
        const accentsSensitive = diacritics.checked
        if (documentSession.findLiteral(text, backward, caseSensitive, requestEpoch, false, accentsSensitive))
            rememberDispatch(text, caseSensitive, accentsSensitive)
        if (root.visible) query.forceActiveFocus()
    }
    function runAll() {
        if (requestEpoch !== documentSession.documentEpoch || !documentSession.findAvailable || !query.text.length) return
        const text = query.text
        const caseSensitive = matchCase.checked
        const accentsSensitive = diacritics.checked
        if (documentSession.findAllLiteral(text, caseSensitive, requestEpoch,
                                           false, false, 0, Qt.rect(0, 0, 0, 0), accentsSensitive))
            rememberDispatch(text, caseSensitive, accentsSensitive)
        if (root.visible) query.forceActiveFocus()
    }
    function clearMatch() { resultText = ""; matchedText = ""; matchedTicket = 0 }
    function rememberDispatch(text, caseSensitive, accentsSensitive) {
        pendingTicket = documentSession.findTicket
        dispatchedQuery = text
        dispatchedMatchCase = caseSensitive
        dispatchedDiacritics = accentsSensitive
        clearMatch()
    }
    function queryMatchesDispatch() {
        return query.text === dispatchedQuery && matchCase.checked === dispatchedMatchCase
            && diacritics.checked === dispatchedDiacritics
    }
    Keys.onEscapePressed: closeRequested()
    Connections {
        target: documentSession
        function onFindFinished(epoch, ticket, found, selected, rectangle, error) {
            if (!root.visible || epoch !== root.requestEpoch || ticket !== root.pendingTicket) return
            root.pendingTicket = 0
            if (!root.queryMatchesDispatch()) return
            root.matchedText = found && !error ? selected : ""
            root.matchedTicket = root.matchedText.length ? ticket : 0
            root.resultText = error || (found ? qsTr("Match selected") : qsTr("Search key not found"))
        }
        function onFindAllFinished(epoch, ticket, count, bounds, error) {
            if (!root.visible || epoch !== root.requestEpoch || ticket !== root.pendingTicket) return
            root.pendingTicket = 0
            if (!root.queryMatchesDispatch()) return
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
    // Official findbar.xml order; search and replacement use bounded typed APIs.
    Flickable {
        id: viewport
        objectName: "findViewport"
        anchors { top: parent.top; left: parent.left; right: parent.right }
        height: root.toolbarHeight
        clip: true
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
                onTextEdited: root.clearMatch()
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
            CheckBox { id: matchCase; objectName: "find-match-case"; height: LmTheme.controlHeight; text: qsTr("Match Case"); Accessible.name: text; onToggled: root.clearMatch() }
            CheckBox {
                id: diacritics
                objectName: "find-match-diacritics"
                height: LmTheme.controlHeight
                text: qsTr("Match Diacritics")
                enabled: documentSession.diacriticSearchSupported
                Accessible.name: text
                onToggled: root.clearMatch()
                onEnabledChanged: if (!enabled) checked = false
            }
            Rectangle { width: 8; height: LmTheme.controlHeight; color: "transparent"; Rectangle { anchors.centerIn: parent; width: 1; height: 18; color: LmTheme.border } }
            LmButton {
                objectName: "find-replace"
                text: qsTr("Find and Replace")
                enabled: documentSession.findAvailable
                onClicked: {
                    const selected = root.matchedTicket === documentSession.findMatchTicket
                        ? root.matchedText : ""
                    root.replaceRequested(query.text, matchCase.checked, selected,
                                          root.requestEpoch, diacritics.checked)
                }
            }
        }
    }

    Rectangle {
        visible: feedback.visible && root.inlineFeedback
        width: 1
        height: 18
        color: LmTheme.border
        x: row.width + root.feedbackInset / 2
        y: (root.toolbarHeight - height) / 2
    }

    // Status belongs to the viewport, even when keeping the query focused
    // scrolls the toolbar controls to their leading edge.
    TextMetrics {
        id: feedbackMetrics
        font: feedback.font
        text: feedback.text
    }
    Text {
        id: feedback
        objectName: "find-result-label"
        text: documentSession.findError || root.resultText
        visible: text.length > 0
        color: documentSession.findError ? LmTheme.error : LmTheme.text
        x: root.inlineFeedback ? row.width + root.feedbackInset : root.feedbackInset
        y: root.inlineFeedback ? (root.toolbarHeight - height) / 2 : root.toolbarHeight
        width: Math.max(0, root.width - x - root.feedbackInset)
        wrapMode: root.inlineFeedback ? Text.NoWrap : Text.Wrap
        maximumLineCount: root.inlineFeedback ? 1 : 2
        elide: Text.ElideRight
        Accessible.name: text
        ToolTip.text: text
        ToolTip.visible: truncated && feedbackHover.hovered
        ToolTip.delay: 500
        HoverHandler { id: feedbackHover }
    }
}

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
    property string resultText: ""
    signal closeRequested()
    signal replaceRequested(string query, bool matchCase, string selected,
                            double epoch)
    implicitHeight: LmTheme.controlHeight + 8
    color: LmTheme.surface
    Accessible.name: LmTheme.tr("Find Bar", "查找栏")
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
    function focusQuery(epoch) {
        if (requestEpoch !== epoch) { query.text = ""; resultText = ""; matchedText = ""; pendingTicket = 0 }
        requestEpoch = epoch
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
            root.resultText = error || (found ? LmTheme.tr("Match selected", "已选中匹配内容") : LmTheme.tr("Search key not found", "未找到查找内容"))
        }
        function onFindAllFinished(epoch, ticket, count, bounds, error) {
            if (!root.visible || epoch !== root.requestEpoch || ticket !== root.pendingTicket) return
            root.pendingTicket = 0
            if (query.text !== root.dispatchedQuery || matchCase.checked !== root.dispatchedMatchCase) return
            root.matchedText = ""
            root.resultText = error || (count > 0
                ? qsTr("%n matches selected", "", count)
                : LmTheme.tr("Search key not found", "未找到查找内容"))
        }
        function onLiteralReplaceFinished(epoch, matchTicket, replaced,
                                           foundNext, selected, rectangle, error) {
            if (!root.visible || epoch !== root.requestEpoch) return
            root.matchedText = replaced && foundNext ? selected : ""
            root.resultText = error || (foundNext
                ? LmTheme.tr("Match replaced; next match selected",
                             "已替换当前匹配；已选中下一处")
                : LmTheme.tr("Match replaced; no further match",
                             "已替换当前匹配；没有更多结果"))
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
            LmButton { objectName: "find-close"; text: LmTheme.tr("Close", "关闭"); Accessible.name: LmTheme.tr("Close Find Bar", "关闭查找栏"); Keys.onReturnPressed: event => { if (!event.isAutoRepeat) click() }; onClicked: root.closeRequested() }
            LmSearchField {
                id: query; objectName: "find-query"; width: 250; maximumLength: 1024
                placeholderText: LmTheme.tr("Find", "查找")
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
            LmButton { objectName: "find-previous"; text: LmTheme.tr("Find Previous", "查找上一项"); enabled: documentSession.findAvailable && query.text.length > 0; Keys.onReturnPressed: event => { if (!event.isAutoRepeat) click() }; onClicked: root.run(true) }
            LmButton { objectName: "find-next"; text: LmTheme.tr("Find Next", "查找下一项"); enabled: documentSession.findAvailable && query.text.length > 0; Keys.onReturnPressed: event => { if (!event.isAutoRepeat) click() }; onClicked: root.run(false) }
            LmButton { objectName: "find-all-reference"; text: LmTheme.tr("Find All", "查找全部"); enabled: documentSession.findAvailable && query.text.length > 0; Keys.onReturnPressed: event => { if (!event.isAutoRepeat) click() }; onClicked: root.runAll() }
            CheckBox { id: matchCase; objectName: "find-match-case"; height: LmTheme.controlHeight; text: LmTheme.tr("Match Case", "匹配大小写"); Accessible.name: text; onToggled: { root.resultText = ""; root.matchedText = "" } }
            CheckBox { objectName: "find-diacritics-reference"; height: LmTheme.controlHeight; text: LmTheme.tr("Match Diacritics", "匹配变音符号"); enabled: false; Accessible.name: text; Accessible.description: LmTheme.tr("Not implemented", "尚未实现") }
            Rectangle { width: 8; height: LmTheme.controlHeight; color: "transparent"; Rectangle { anchors.centerIn: parent; width: 1; height: 18; color: LmTheme.border } }
            LmButton { objectName: "find-replace"; text: LmTheme.tr("Find and Replace", "查找与替换"); enabled: documentSession.findAvailable; onClicked: root.replaceRequested(query.text, matchCase.checked, root.matchedText, root.requestEpoch) }
            Rectangle { width: 8; height: LmTheme.controlHeight; color: "transparent"; Rectangle { anchors.centerIn: parent; width: 1; height: 18; color: LmTheme.border } }
            Text { objectName: "find-result-label"; text: documentSession.findError || root.resultText; color: documentSession.findError ? LmTheme.error : LmTheme.text; height: LmTheme.controlHeight; verticalAlignment: Text.AlignVCenter; Accessible.name: text }
        }
    }
}

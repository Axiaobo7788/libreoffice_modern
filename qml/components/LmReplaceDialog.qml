import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

LmDialog {
    id: root
    objectName: "literalReplaceDialog"
    modal: true
    standardButtons: Dialog.NoButton
    closePolicy: Popup.CloseOnEscape
    title: LmTheme.tr("Find and Replace", "查找与替换")
    width: Math.min(520, parent ? parent.width - 32 : 520)

    property double requestEpoch: -1
    property double pendingFindTicket: 0
    property double pendingReplaceMatchTicket: 0
    property bool pendingReplaceAll: false
    property string pendingReplaceQuery: ""
    property string pendingReplacementText: ""
    property bool pendingReplaceMatchCase: false
    property string lastFindQuery: ""
    property string matchedText: ""
    property bool lastFindMatchCase: false
    property string resultText: ""

    readonly property bool contextCurrent: requestEpoch === documentSession.documentEpoch
                                                && documentSession.ready
    readonly property bool findReady: contextCurrent && !pendingFindTicket
                                      && !pendingReplaceMatchTicket
                                      && !pendingReplaceAll
                                      && documentSession.findAvailable
                                      && findText.text.length > 0
    readonly property bool replaceReady: contextCurrent && !pendingFindTicket
                                         && !pendingReplaceMatchTicket
                                         && !pendingReplaceAll
                                         && documentSession.literalReplaceAvailable
                                         && lastFindQuery === findText.text
                                         && lastFindMatchCase === matchCase.checked
                                         && matchedText.length > 0
                                         && replacementText.text !== matchedText
    readonly property bool replaceAllReady: contextCurrent && !pendingFindTicket
                                            && !pendingReplaceMatchTicket
                                            && !pendingReplaceAll
                                            && documentSession.literalReplaceAllAvailable
                                            && findText.text.length > 0
                                            && (!matchCase.checked
                                                || replacementText.text !== findText.text)

    function prepare(query, caseSensitive, selected, epoch) {
        requestEpoch = epoch
        pendingFindTicket = 0
        pendingReplaceMatchTicket = 0
        pendingReplaceAll = false
        pendingReplaceQuery = ""
        pendingReplacementText = ""
        pendingReplaceMatchCase = false
        findText.text = query
        replacementText.text = ""
        matchCase.checked = caseSensitive
        lastFindQuery = selected.length > 0 ? query : ""
        lastFindMatchCase = caseSensitive
        matchedText = selected
        resultText = ""
        open()
        Qt.callLater(function() {
            if (root.visible && root.contextCurrent) {
                if (findText.text.length > 0) replacementText.forceActiveFocus()
                else findText.forceActiveFocus()
            }
        })
    }

    function clearCompletedMatch() {
        lastFindQuery = ""
        matchedText = ""
        resultText = ""
    }

    function findNext() {
        if (!findReady) return
        const query = findText.text
        const sensitive = matchCase.checked
        clearCompletedMatch()
        if (documentSession.findLiteral(query, false, sensitive, requestEpoch)) {
            pendingFindTicket = documentSession.findTicket
            lastFindQuery = query
            lastFindMatchCase = sensitive
        }
    }

    function replaceCurrent() {
        if (!replaceReady) return
        const ticket = documentSession.findMatchTicket
        if (documentSession.replaceCurrentLiteral(
                findText.text, replacementText.text, matchCase.checked,
                requestEpoch, ticket, documentSession.textContextGeneration)) {
            pendingReplaceMatchTicket = ticket
            pendingReplaceQuery = findText.text
            pendingReplacementText = replacementText.text
            pendingReplaceMatchCase = matchCase.checked
            resultText = ""
        } else {
            resultText = documentSession.literalReplaceError
        }
    }

    function replaceAll() {
        if (!replaceAllReady) return
        if (documentSession.replaceAllLiteral(
                findText.text, replacementText.text, matchCase.checked,
                requestEpoch, documentSession.textContextGeneration)) {
            pendingReplaceAll = true
            pendingReplaceQuery = findText.text
            pendingReplacementText = replacementText.text
            pendingReplaceMatchCase = matchCase.checked
            resultText = ""
        } else {
            resultText = documentSession.literalReplaceError
        }
    }

    onClosed: {
        pendingFindTicket = 0
        pendingReplaceMatchTicket = 0
        pendingReplaceAll = false
        pendingReplaceQuery = ""
        pendingReplacementText = ""
        pendingReplaceMatchCase = false
        clearCompletedMatch()
    }

    Connections {
        target: documentSession
        function onFindFinished(epoch, ticket, found, selected, rectangle, error) {
            if (!root.visible || epoch !== root.requestEpoch
                    || ticket !== root.pendingFindTicket) return
            root.pendingFindTicket = 0
            if (findText.text !== root.lastFindQuery
                    || matchCase.checked !== root.lastFindMatchCase) {
                root.clearCompletedMatch()
                return
            }
            root.matchedText = found && !error ? selected : ""
            root.resultText = error || (found
                ? LmTheme.tr("Match selected", "已选中匹配内容")
                : LmTheme.tr("Search key not found", "未找到查找内容"))
        }
        function onLiteralReplaceFinished(epoch, matchTicket, replaced,
                                           foundNext, selected, rectangle, error) {
            if (!root.visible || epoch !== root.requestEpoch
                    || matchTicket !== root.pendingReplaceMatchTicket) return
            root.pendingReplaceMatchTicket = 0
            if (findText.text !== root.pendingReplaceQuery
                    || replacementText.text !== root.pendingReplacementText
                    || matchCase.checked !== root.pendingReplaceMatchCase) {
                root.pendingReplaceQuery = ""
                root.pendingReplacementText = ""
                root.pendingReplaceMatchCase = false
                root.clearCompletedMatch()
                return
            }
            root.pendingReplaceQuery = ""
            root.pendingReplacementText = ""
            root.pendingReplaceMatchCase = false
            root.matchedText = replaced && foundNext ? selected : ""
            root.lastFindQuery = replaced && foundNext ? findText.text : ""
            root.lastFindMatchCase = matchCase.checked
            root.resultText = error || (foundNext
                ? LmTheme.tr("Match replaced; next match selected",
                             "已替换当前匹配；已选中下一处")
                : LmTheme.tr("Match replaced; no further match",
                             "已替换当前匹配；没有更多结果"))
        }
        function onLiteralReplaceAllFinished(epoch, replaced, error) {
            if (!root.visible || epoch !== root.requestEpoch
                    || !root.pendingReplaceAll) return
            root.pendingReplaceAll = false
            if (findText.text !== root.pendingReplaceQuery
                    || replacementText.text !== root.pendingReplacementText
                    || matchCase.checked !== root.pendingReplaceMatchCase) {
                root.pendingReplaceQuery = ""
                root.pendingReplacementText = ""
                root.pendingReplaceMatchCase = false
                root.clearCompletedMatch()
                return
            }
            root.pendingReplaceQuery = ""
            root.pendingReplacementText = ""
            root.pendingReplaceMatchCase = false
            root.clearCompletedMatch()
            root.resultText = error || (replaced
                ? LmTheme.tr("All matches replaced", "已替换全部匹配内容")
                : LmTheme.tr("Search key not found", "未找到查找内容"))
        }
    }

    ColumnLayout {
        width: parent.width
        spacing: LmTheme.spacing

        Label {
            text: LmTheme.tr("Find", "查找")
            color: LmTheme.text
        }
        TextField {
            id: findText
            objectName: "replaceFindText"
            Layout.fillWidth: true
            maximumLength: 1024
            Accessible.name: LmTheme.tr("Find", "查找")
            onTextEdited: root.clearCompletedMatch()
            Keys.onReturnPressed: event => {
                if (!event.isAutoRepeat && root.findReady) root.findNext()
            }
            Keys.onEnterPressed: event => {
                if (!event.isAutoRepeat && root.findReady) root.findNext()
            }
        }
        Label {
            text: LmTheme.tr("Replace with", "替换为")
            color: LmTheme.text
        }
        TextField {
            id: replacementText
            objectName: "replaceWithText"
            Layout.fillWidth: true
            maximumLength: 1024
            Accessible.name: LmTheme.tr("Replace with", "替换为")
            Keys.onReturnPressed: event => {
                if (!event.isAutoRepeat && root.replaceReady)
                    root.replaceCurrent()
            }
            Keys.onEnterPressed: event => {
                if (!event.isAutoRepeat && root.replaceReady)
                    root.replaceCurrent()
            }
        }
        CheckBox {
            id: matchCase
            objectName: "replaceMatchCase"
            text: LmTheme.tr("Match Case", "匹配大小写")
            Accessible.name: text
            onToggled: root.clearCompletedMatch()
        }
        Text {
            objectName: "replaceResultLabel"
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: documentSession.literalReplaceError || root.resultText
            color: documentSession.literalReplaceError ? LmTheme.error : LmTheme.text
            Accessible.name: text
        }
        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: LmTheme.spacing
            LmButton {
                objectName: "replaceFindNext"
                text: LmTheme.tr("Find Next", "查找下一项")
                enabled: root.findReady
                Keys.onReturnPressed: event => {
                    if (!event.isAutoRepeat && enabled) click()
                }
                Keys.onEnterPressed: event => {
                    if (!event.isAutoRepeat && enabled) click()
                }
                onClicked: root.findNext()
            }
            LmButton {
                objectName: "replaceCurrent"
                text: LmTheme.tr("Replace", "替换")
                enabled: root.replaceReady
                Keys.onReturnPressed: event => {
                    if (!event.isAutoRepeat && enabled) click()
                }
                Keys.onEnterPressed: event => {
                    if (!event.isAutoRepeat && enabled) click()
                }
                onClicked: root.replaceCurrent()
            }
            LmButton {
                objectName: "replaceAllReference"
                text: LmTheme.tr("Replace All", "全部替换")
                enabled: root.replaceAllReady
                Accessible.name: text
                Keys.onReturnPressed: event => {
                    if (!event.isAutoRepeat && enabled) click()
                }
                Keys.onEnterPressed: event => {
                    if (!event.isAutoRepeat && enabled) click()
                }
                onClicked: root.replaceAll()
            }
            LmButton {
                objectName: "replaceClose"
                text: LmTheme.tr("Close", "关闭")
                Keys.onReturnPressed: event => {
                    if (!event.isAutoRepeat) click()
                }
                Keys.onEnterPressed: event => {
                    if (!event.isAutoRepeat) click()
                }
                onClicked: root.close()
            }
        }
    }
}

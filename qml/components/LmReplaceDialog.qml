import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

LmDialog {
    id: root
    objectName: "literalReplaceDialog"
    modal: true
    standardButtons: Dialog.NoButton
    closePolicy: Popup.CloseOnEscape
    title: qsTr("Find and Replace")
    width: Math.min(520, parent ? parent.width - 32 : 520)

    // Keep the Classic desktop dialog movable so it can uncover a match.
    // Narrow layouts retain the centered modal dialog.
    anchors.centerIn: modal ? parent : null
    x: parent ? positionWithin(desktopPosition.x, parent.width - width) : 0
    y: parent ? positionWithin(desktopPosition.y, parent.height - height) : 0
    property point desktopPosition: Qt.point(-1, -1)

    function positionWithin(requested, available) {
        const limit = Math.max(0, Math.floor(available))
        return requested < 0 ? Math.round(limit / 2) : Math.min(Math.round(requested), limit)
    }

    header: Text {
        objectName: "findReplaceTitle"
        Accessible.name: root.title
        text: root.title
        font.pixelSize: LmTheme.headingSize
        color: LmTheme.text
        padding: LmTheme.pageMargin

        MouseArea {
            anchors.fill: parent
            enabled: !root.modal
            cursorShape: Qt.SizeAllCursor
            property point pressPosition
            property point dialogOrigin

            onPressed: mouse => {
                pressPosition = mapToItem(root.parent, mouse.x, mouse.y)
                dialogOrigin = Qt.point(root.x, root.y)
            }
            onPositionChanged: mouse => {
                if (!pressed)
                    return
                const pointer = mapToItem(root.parent, mouse.x, mouse.y)
                root.desktopPosition = Qt.point(
                    Math.max(0, dialogOrigin.x + pointer.x - pressPosition.x),
                    Math.max(0, dialogOrigin.y + pointer.y - pressPosition.y))
            }
        }
    }

    property double requestEpoch: -1
    property double pendingFindTicket: 0
    property double pendingReplaceMatchTicket: 0
    property bool pendingReplaceAll: false
    property string pendingReplaceQuery: ""
    property string pendingReplacementText: ""
    property bool pendingReplaceMatchCase: false
    property bool pendingReplaceWholeWords: false
    property bool pendingReplaceDiacritics: false
    property bool pendingReplaceRegularExpression: false
    property string lastFindQuery: ""
    property string matchedText: ""
    property bool lastFindMatchCase: false
    property bool lastFindWholeWords: false
    property bool lastFindDiacritics: false
    property bool lastFindRegularExpression: false
    property string resultText: ""
    property double selectionScopeGeneration: -1
    property rect selectionScopeCaret: Qt.rect(0, 0, 0, 0)
    property bool editorFocused: false
    onEditorFocusedChanged: if (visible && editorFocused) selectionScopeGeneration = -1

    readonly property bool contextCurrent: requestEpoch === documentSession.documentEpoch
                                                && documentSession.ready
    readonly property bool scopeAvailable: documentSession.literalScopedReplaceAvailable
                                           || documentSession.literalScopedFindAllAvailable
    readonly property bool scopeCurrent: scopeAvailable
                                         && selectionScopeGeneration === documentSession.textContextGeneration
                                         && selectionScopeCaret.x === documentSession.caret.x
                                         && selectionScopeCaret.y === documentSession.caret.y
                                         && selectionScopeCaret.width === documentSession.caret.width
                                         && selectionScopeCaret.height === documentSession.caret.height
    readonly property bool findRequestReady: contextCurrent && !pendingFindTicket
                                      && !pendingReplaceMatchTicket
                                      && !pendingReplaceAll
                                      && documentSession.findAvailable
                                      && (!regularExpression.checked || documentSession.regularExpressionSearchSupported)
                                      && findText.text.length > 0
    readonly property bool findReady: findRequestReady && !selectionOnly.checked
    readonly property bool findAllReady: findRequestReady && (!selectionOnly.checked ||
        (scopeCurrent && documentSession.literalScopedFindAllAvailable &&
         (!regularExpression.checked || documentSession.scopedRegularExpressionSupported)))
    readonly property bool replaceReady: contextCurrent && !pendingFindTicket
                                         && !pendingReplaceMatchTicket
                                         && !pendingReplaceAll
                                         && !selectionOnly.checked
                                         && (!regularExpression.checked || documentSession.regularExpressionReplaceSupported)
                                         && documentSession.literalReplaceAvailable
                                         && lastFindQuery === findText.text
                                         && lastFindMatchCase === matchCase.checked
                                         && lastFindWholeWords === wholeWords.checked
                                         && lastFindDiacritics === diacritics.checked
                                         && lastFindRegularExpression === regularExpression.checked
                                         && matchedText.length > 0
                                         && (regularExpression.checked || replacementText.text !== matchedText)
    readonly property bool replaceAllReady: contextCurrent && !pendingFindTicket
                                            && !pendingReplaceMatchTicket
                                            && !pendingReplaceAll
                                            && (!regularExpression.checked || documentSession.regularExpressionReplaceSupported)
                                            && documentSession.literalReplaceAllAvailable
                                            && (!selectionOnly.checked || (scopeCurrent
                                                && documentSession.literalScopedReplaceAvailable
                                                && (!regularExpression.checked
                                                    || documentSession.scopedRegularExpressionSupported)))
                                            && findText.text.length > 0
                                            && (regularExpression.checked
                                                || !matchCase.checked
                                                || replacementText.text !== findText.text)

    function prepare(query, caseSensitive, selected, epoch, accentsSensitive) {
        requestEpoch = epoch
        pendingFindTicket = 0
        pendingReplaceMatchTicket = 0
        pendingReplaceAll = false
        pendingReplaceQuery = ""
        pendingReplacementText = ""
        pendingReplaceMatchCase = false
        pendingReplaceWholeWords = false
        pendingReplaceDiacritics = false
        pendingReplaceRegularExpression = false
        selectionScopeGeneration = -1
        selectionScopeCaret = Qt.rect(0, 0, 0, 0)
        regularExpression.checked = false
        otherOptions.checked = accentsSensitive
        selectionOnly.checked = false
        findText.text = query
        replacementText.text = ""
        matchCase.checked = caseSensitive
        wholeWords.checked = false
        diacritics.checked = accentsSensitive && documentSession.diacriticSearchSupported
        lastFindQuery = selected.length > 0 ? query : ""
        lastFindMatchCase = caseSensitive
        lastFindWholeWords = false
        lastFindDiacritics = diacritics.checked
        lastFindRegularExpression = false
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

    function runFind(backward, all) {
        if (all ? !findAllReady : !findReady) return
        const query = findText.text
        const sensitive = matchCase.checked
        const wordsOnly = wholeWords.checked
        const accentsSensitive = diacritics.checked
        clearCompletedMatch()
        let accepted
        if (regularExpression.checked) {
            accepted = all
                ? documentSession.findAllRegularExpression(query, sensitive, requestEpoch, accentsSensitive,
                    selectionOnly.checked, selectionScopeGeneration, selectionScopeCaret)
                : documentSession.findRegularExpression(query, backward, sensitive, requestEpoch, accentsSensitive)
        } else {
            accepted = all
                ? documentSession.findAllLiteral(query, sensitive, requestEpoch, wordsOnly,
                    selectionOnly.checked, selectionScopeGeneration, selectionScopeCaret, accentsSensitive)
                : documentSession.findLiteral(query, backward, sensitive, requestEpoch, wordsOnly, accentsSensitive)
        }
        if (accepted) {
            pendingFindTicket = documentSession.findTicket
            lastFindQuery = query
            lastFindMatchCase = sensitive
            lastFindWholeWords = wordsOnly
            lastFindDiacritics = accentsSensitive
            lastFindRegularExpression = regularExpression.checked
        } else if (regularExpression.checked || (all && selectionOnly.checked)) {
            resultText = documentSession.findError
        }
    }

    function replaceCurrent() {
        if (!replaceReady) return
        const ticket = documentSession.findMatchTicket
        const isRegex = regularExpression.checked
        const accepted = isRegex
            ? documentSession.replaceCurrentRegularExpression(
                  findText.text, replacementText.text, matchCase.checked,
                  requestEpoch, ticket, documentSession.textContextGeneration,
                  diacritics.checked)
            : documentSession.replaceCurrentLiteral(
                  findText.text, replacementText.text, matchCase.checked,
                  requestEpoch, ticket, documentSession.textContextGeneration,
                  wholeWords.checked, diacritics.checked)
        if (accepted) {
            pendingReplaceMatchTicket = ticket
            pendingReplaceQuery = findText.text
            pendingReplacementText = replacementText.text
            pendingReplaceMatchCase = matchCase.checked
            pendingReplaceWholeWords = wholeWords.checked
            pendingReplaceDiacritics = diacritics.checked
            pendingReplaceRegularExpression = isRegex
            resultText = ""
        } else {
            resultText = documentSession.literalReplaceError
        }
    }

    function replaceAll() {
        if (!replaceAllReady) return
        const isRegex = regularExpression.checked
        const accepted = isRegex
            ? documentSession.replaceAllRegularExpression(
                  findText.text, replacementText.text, matchCase.checked,
                  requestEpoch, selectionOnly.checked ? selectionScopeGeneration
                                                      : documentSession.textContextGeneration,
                  diacritics.checked, selectionOnly.checked, selectionScopeCaret)
            : documentSession.replaceAllLiteral(
                  findText.text, replacementText.text, matchCase.checked,
                  requestEpoch, selectionOnly.checked ? selectionScopeGeneration
                                                      : documentSession.textContextGeneration,
                  wholeWords.checked, selectionOnly.checked, selectionScopeCaret,
                  diacritics.checked)
        if (accepted) {
            pendingReplaceAll = true
            pendingReplaceQuery = findText.text
            pendingReplacementText = replacementText.text
            pendingReplaceMatchCase = matchCase.checked
            pendingReplaceWholeWords = wholeWords.checked
            pendingReplaceDiacritics = diacritics.checked
            pendingReplaceRegularExpression = isRegex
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
        pendingReplaceWholeWords = false
        pendingReplaceDiacritics = false
        pendingReplaceRegularExpression = false
        clearCompletedMatch()
    }

    Connections {
        target: documentSession
        function onFindAllFinished(epoch, ticket, count, bounds, error) {
            if (!root.visible || epoch !== root.requestEpoch
                    || ticket !== root.pendingFindTicket) return
            root.pendingFindTicket = 0
            if (findText.text !== root.lastFindQuery
                    || matchCase.checked !== root.lastFindMatchCase
                    || wholeWords.checked !== root.lastFindWholeWords
                    || diacritics.checked !== root.lastFindDiacritics
                    || regularExpression.checked !== root.lastFindRegularExpression) {
                root.clearCompletedMatch()
                return
            }
            root.clearCompletedMatch()
            root.resultText = error || (count > 0
                ? qsTr("%n matches selected", "", count)
                : qsTr("Search key not found"))
        }
        function onFindFinished(epoch, ticket, found, selected, rectangle, error) {
            if (!root.visible || epoch !== root.requestEpoch
                    || ticket !== root.pendingFindTicket) return
            root.pendingFindTicket = 0
            if (findText.text !== root.lastFindQuery
                    || matchCase.checked !== root.lastFindMatchCase
                    || wholeWords.checked !== root.lastFindWholeWords
                    || diacritics.checked !== root.lastFindDiacritics
                    || regularExpression.checked !== root.lastFindRegularExpression) {
                root.clearCompletedMatch()
                return
            }
            root.matchedText = found && !error ? selected : ""
            root.resultText = error || (found
                ? qsTr("Match selected")
                : qsTr("Search key not found"))
        }
        function onLiteralReplaceFinished(epoch, matchTicket, replaced,
                                           foundNext, selected, rectangle, error) {
            if (!root.visible || epoch !== root.requestEpoch
                    || matchTicket !== root.pendingReplaceMatchTicket) return
            root.pendingReplaceMatchTicket = 0
            if (findText.text !== root.pendingReplaceQuery
                    || replacementText.text !== root.pendingReplacementText
                    || matchCase.checked !== root.pendingReplaceMatchCase
                    || wholeWords.checked !== root.pendingReplaceWholeWords
                    || diacritics.checked !== root.pendingReplaceDiacritics
                    || regularExpression.checked !== root.pendingReplaceRegularExpression) {
                root.pendingReplaceQuery = ""
                root.pendingReplacementText = ""
                root.pendingReplaceMatchCase = false
                root.pendingReplaceWholeWords = false
                root.pendingReplaceDiacritics = false
                root.pendingReplaceRegularExpression = false
                root.clearCompletedMatch()
                return
            }
            root.pendingReplaceQuery = ""
            root.pendingReplacementText = ""
            root.pendingReplaceMatchCase = false
            root.pendingReplaceWholeWords = false
            root.pendingReplaceDiacritics = false
            root.pendingReplaceRegularExpression = false
            root.matchedText = replaced && foundNext ? selected : ""
            root.lastFindQuery = replaced && foundNext ? findText.text : ""
            root.lastFindMatchCase = matchCase.checked
            root.lastFindWholeWords = wholeWords.checked
            root.lastFindDiacritics = diacritics.checked
            root.lastFindRegularExpression = regularExpression.checked
            root.resultText = error || (foundNext
                ? qsTr("Match replaced; next match selected")
                : qsTr("Match replaced; no further match"))
        }
        function onLiteralReplaceAllFinished(epoch, replaced, error) {
            if (!root.visible || epoch !== root.requestEpoch
                    || !root.pendingReplaceAll) return
            root.pendingReplaceAll = false
            if (findText.text !== root.pendingReplaceQuery
                    || replacementText.text !== root.pendingReplacementText
                    || matchCase.checked !== root.pendingReplaceMatchCase
                    || wholeWords.checked !== root.pendingReplaceWholeWords
                    || diacritics.checked !== root.pendingReplaceDiacritics
                    || regularExpression.checked !== root.pendingReplaceRegularExpression) {
                root.pendingReplaceQuery = ""
                root.pendingReplacementText = ""
                root.pendingReplaceMatchCase = false
                root.pendingReplaceWholeWords = false
                root.pendingReplaceDiacritics = false
                root.pendingReplaceRegularExpression = false
                root.clearCompletedMatch()
                return
            }
            root.pendingReplaceQuery = ""
            root.pendingReplacementText = ""
            root.pendingReplaceMatchCase = false
            root.pendingReplaceWholeWords = false
            root.pendingReplaceDiacritics = false
            root.pendingReplaceRegularExpression = false
            root.clearCompletedMatch()
            root.resultText = error || (replaced
                ? qsTr("All matches replaced")
                : qsTr("Search key not found"))
        }
    }

    ColumnLayout {
        width: parent.width
        spacing: LmTheme.spacing

        Label {
            text: qsTr("Find")
            color: LmTheme.text
        }
        TextField {
            id: findText
            objectName: "replaceFindText"
            Layout.fillWidth: true
            maximumLength: 1024
            Accessible.name: qsTr("Find")
            onTextEdited: root.clearCompletedMatch()
            Keys.onReturnPressed: event => {
                if (!event.isAutoRepeat) root.runFind(false, false)
            }
            Keys.onEnterPressed: event => {
                if (!event.isAutoRepeat) root.runFind(false, false)
            }
        }
        Label {
            text: qsTr("Replace with")
            color: LmTheme.text
        }
        TextField {
            id: replacementText
            objectName: "replaceWithText"
            Layout.fillWidth: true
            maximumLength: 1024
            Accessible.name: qsTr("Replace with")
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
            text: qsTr("Match Case")
            Accessible.name: text
            onToggled: root.clearCompletedMatch()
        }
        CheckBox {
            id: wholeWords
            objectName: "replaceWholeWords"
            text: qsTr("Whole words only")
            enabled: root.contextCurrent && !regularExpression.checked
                && documentSession.wholeWordSearchSupported
            Accessible.name: text
            onToggled: root.clearCompletedMatch()
        }
        Text {
            objectName: "replaceResultLabel"
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: documentSession.literalReplaceError || root.resultText ||
                  (selectionOnly.checked && !root.pendingReplaceAll
                   ? (root.scopeCurrent ? qsTr("Actions are limited to the selected text.")
                                        : qsTr("Select text again and turn Current selection only off and on."))
                   : "")
            color: documentSession.literalReplaceError ? LmTheme.error : LmTheme.text
            Accessible.name: text
        }
        Flow {
            Layout.fillWidth: true
            spacing: LmTheme.spacing
            LmButton {
                objectName: "replaceFindAll"
                text: qsTr("Find All")
                enabled: root.findAllReady
                Keys.onReturnPressed: event => {
                    if (!event.isAutoRepeat && enabled) click()
                }
                Keys.onEnterPressed: event => {
                    if (!event.isAutoRepeat && enabled) click()
                }
                onClicked: root.runFind(false, true)
            }
            LmButton {
                objectName: "replaceFindPrevious"
                text: qsTr("Find Previous")
                enabled: root.findReady
                Keys.onReturnPressed: event => {
                    if (!event.isAutoRepeat && enabled) click()
                }
                Keys.onEnterPressed: event => {
                    if (!event.isAutoRepeat && enabled) click()
                }
                onClicked: root.runFind(true, false)
            }
            LmButton {
                objectName: "replaceFindNext"
                text: qsTr("Find Next")
                enabled: root.findReady
                Keys.onReturnPressed: event => {
                    if (!event.isAutoRepeat && enabled) click()
                }
                Keys.onEnterPressed: event => {
                    if (!event.isAutoRepeat && enabled) click()
                }
                onClicked: root.runFind(false, false)
            }
            LmButton {
                objectName: "replaceCurrent"
                text: qsTr("Replace")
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
                text: qsTr("Replace All")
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
        }
        LmButton {
            id: otherOptions
            objectName: "replaceOtherOptions"
            text: qsTr("Other options")
            checkable: true
            Accessible.name: text
            Keys.onReturnPressed: event => {
                if (!event.isAutoRepeat) click()
            }
        }
        CheckBox {
            id: selectionOnly
            objectName: "replaceSelectionOnly"
            visible: otherOptions.checked
            text: qsTr("Current selection only")
            enabled: root.contextCurrent && !root.pendingFindTicket &&
                     !root.pendingReplaceMatchTicket && !root.pendingReplaceAll &&
                     (!regularExpression.checked || documentSession.scopedRegularExpressionSupported) &&
                     (checked || root.scopeAvailable)
            Accessible.name: text
            Accessible.description: qsTr("Limits supported actions to the selected text.")
            onToggled: {
                root.selectionScopeGeneration = checked
                    ? documentSession.textContextGeneration : -1
                root.selectionScopeCaret = checked ? documentSession.caret : Qt.rect(0, 0, 0, 0)
                root.clearCompletedMatch()
            }
        }
        CheckBox {
            id: regularExpression
            objectName: "replaceRegularExpression"
            visible: otherOptions.checked || checked
            text: qsTr("Regular expressions")
            enabled: root.contextCurrent && documentSession.regularExpressionSearchSupported &&
                     (!selectionOnly.checked || documentSession.scopedRegularExpressionSupported) &&
                     !root.pendingFindTicket && !root.pendingReplaceMatchTicket &&
                     !root.pendingReplaceAll
            Accessible.name: text
            onToggled: {
                if (checked) wholeWords.checked = false
                root.clearCompletedMatch()
            }
        }
        CheckBox {
            id: diacritics
            objectName: "replaceMatchDiacritics"
            visible: otherOptions.checked || checked
            text: qsTr("Diacritic-sensitive")
            enabled: root.contextCurrent && documentSession.diacriticSearchSupported
            Accessible.name: text
            onToggled: root.clearCompletedMatch()
            onEnabledChanged: if (!enabled) checked = false
        }
        LmButton {
            objectName: "replaceClose"
            Layout.alignment: Qt.AlignRight
            text: qsTr("Close")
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

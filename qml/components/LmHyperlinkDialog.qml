import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

LmDialog {
    id: root
    objectName: "hyperlinkInsertionDialog"
    modal: true
    anchors.centerIn: parent
    standardButtons: Dialog.NoButton
    closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape
    title: qsTr("Hyperlink")
    width: Math.min(500, parent ? parent.width - 32 : 500)

    property double requestEpoch: -1
    property double requestContextGeneration: -1
    property bool selectionLocked: false
    property bool waiting: false
    property string problem: ""
    readonly property string displayText: hyperlinkText.text
    readonly property string targetUrl: hyperlinkUrl.text
    signal restoreFocusRequested()

    function prepare(epoch, contextGeneration, selectedText) {
        requestEpoch = epoch
        requestContextGeneration = contextGeneration
        selectionLocked = selectedText !== ""
        waiting = false
        problem = ""
        hyperlinkText.text = selectedText
        hyperlinkUrl.text = "https://"
        open()
    }

    function submit() {
        if (!hyperlinkAccept.enabled) return
        problem = ""
        waiting = documentSession.insertHyperlink(hyperlinkText.text,
                                                   hyperlinkUrl.text,
                                                   requestEpoch,
                                                   requestContextGeneration)
        if (!waiting) problem = documentSession.hyperlinkInsertionError
    }

    onOpened: {
        if (selectionLocked) hyperlinkUrl.forceActiveFocus()
        else {
            hyperlinkText.forceActiveFocus()
            hyperlinkText.selectAll()
        }
    }
    onClosed: restoreFocusRequested()

    Shortcut {
        sequences: ["Return", "Enter"]
        enabled: root.visible && hyperlinkAccept.enabled
                 && (hyperlinkText.activeFocus || hyperlinkUrl.activeFocus)
        onActivated: root.submit()
    }

    ColumnLayout {
        width: parent.width
        spacing: LmTheme.spacing
        Text { text: qsTr("Text:"); color: LmTheme.text }
        TextField {
            id: hyperlinkText
            objectName: "hyperlinkInsertionText"
            Layout.fillWidth: true
            enabled: !root.waiting
            readOnly: root.selectionLocked
            maximumLength: 32768
            selectByMouse: true
            Accessible.name: qsTr("Hyperlink text")
            Accessible.description: root.selectionLocked
                ? qsTr("The current selected text is preserved")
                : qsTr("Text shown in the document")
        }
        Text { text: qsTr("URL:"); color: LmTheme.text }
        TextField {
            id: hyperlinkUrl
            objectName: "hyperlinkInsertionUrl"
            Layout.fillWidth: true
            enabled: !root.waiting
            maximumLength: 8192
            selectByMouse: true
            Accessible.name: qsTr("Hyperlink URL")
            Accessible.description: qsTr("A complete http or https web address")
        }
        Text {
            Layout.fillWidth: true
            visible: root.problem !== ""
            text: root.problem
            wrapMode: Text.WordWrap
            color: LmTheme.error
        }
        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: LmTheme.spacing
            LmButton {
                id: hyperlinkAccept
                objectName: "hyperlinkInsertionAccept"
                text: qsTr("Insert")
                enabled: !root.waiting
                         && root.requestEpoch === documentSession.documentEpoch
                         && root.requestContextGeneration === documentSession.textContextGeneration
                         && documentSession.hyperlinkInsertionAvailable
                         && hyperlinkText.text.length > 0
                         && hyperlinkUrl.text.length > 0
                         && !hyperlinkText.inputMethodComposing
                         && !hyperlinkUrl.inputMethodComposing
                onClicked: root.submit()
            }
            LmButton {
                objectName: "hyperlinkInsertionCancel"
                text: qsTr("Cancel")
                enabled: !root.waiting
                onClicked: root.close()
            }
        }
    }
}

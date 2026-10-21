import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

LmDialog {
    id: root
    objectName: "referenceInsertionDialog"
    modal: true
    anchors.centerIn: parent
    standardButtons: Dialog.NoButton
    closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape
    title: qsTr("Cross-reference")
    width: Math.min(460, parent ? parent.width - 32 : 460)

    property double requestEpoch: -1
    property double requestContextGeneration: -1
    property bool waiting: false
    property string problem: ""
    readonly property string targetText: referenceTarget.text
    signal restoreFocusRequested()

    function prepare(epoch, contextGeneration) {
        requestEpoch = epoch
        requestContextGeneration = contextGeneration
        waiting = false
        problem = ""
        referenceTarget.text = ""
        open()
    }

    function submit() {
        if (!referenceAccept.enabled) return
        problem = ""
        waiting = documentSession.insertReference(referenceTarget.text,
                                                    requestEpoch,
                                                    requestContextGeneration)
        if (!waiting) problem = documentSession.referenceInsertionError
    }

    onOpened: {
        referenceTarget.forceActiveFocus()
        referenceTarget.selectAll()
    }
    onClosed: restoreFocusRequested()

    Shortcut {
        sequences: ["Return", "Enter"]
        enabled: root.visible && referenceAccept.enabled
                 && referenceTarget.activeFocus
        onActivated: root.submit()
    }

    ColumnLayout {
        width: parent.width
        spacing: LmTheme.spacing
        Text { text: qsTr("Bookmark:"); color: LmTheme.text }
        TextField {
            id: referenceTarget
            objectName: "referenceInsertionTarget"
            Layout.fillWidth: true
            enabled: !root.waiting
            maximumLength: 1024
            selectByMouse: true
            Accessible.name: qsTr("Cross-reference bookmark")
            Accessible.description: qsTr("Exact name of an existing bookmark. Inserts its page number.")
        }
        Text {
            Layout.fillWidth: true
            text: qsTr("Reference format: page number")
            color: LmTheme.muted
            wrapMode: Text.WordWrap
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
                id: referenceAccept
                objectName: "referenceInsertionAccept"
                text: qsTr("Insert")
                enabled: !root.waiting
                         && root.requestEpoch === documentSession.documentEpoch
                         && root.requestContextGeneration === documentSession.textContextGeneration
                         && documentSession.referenceInsertionAvailable
                         && referenceTarget.text.length > 0
                         && !referenceTarget.inputMethodComposing
                onClicked: root.submit()
            }
            LmButton {
                objectName: "referenceInsertionCancel"
                text: qsTr("Cancel")
                enabled: !root.waiting
                onClicked: root.close()
            }
        }
    }
}

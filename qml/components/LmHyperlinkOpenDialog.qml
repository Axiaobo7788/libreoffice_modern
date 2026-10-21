import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

LmDialog {
    id: root
    objectName: "hyperlinkOpenDialog"
    modal: true
    anchors.centerIn: parent
    standardButtons: Dialog.NoButton
    closePolicy: Popup.CloseOnEscape
    title: qsTr("Open Link")
    width: Math.min(520, parent ? parent.width - 32 : 520)

    property double requestEpoch: -1
    property double requestId: -1
    property string targetUrl: ""
    property string problem: ""
    signal restoreFocusRequested()

    function prepare(epoch, request, url) {
        requestEpoch = epoch
        requestId = request
        targetUrl = url
        problem = ""
        open()
    }

    function acceptTarget() {
        problem = ""
        if (!documentSession.confirmHyperlinkOpen(requestEpoch, requestId))
            problem = documentSession.hyperlinkOpenError
    }

    onOpened: openLinkCancel.forceActiveFocus()
    onClosed: {
        documentSession.cancelHyperlinkOpen(requestEpoch, requestId)
        restoreFocusRequested()
    }

    ColumnLayout {
        width: parent.width
        spacing: LmTheme.spacing
        Text {
            Layout.fillWidth: true
            text: qsTr("Open this link in your default browser?")
            color: LmTheme.text
            wrapMode: Text.WordWrap
        }
        TextArea {
            objectName: "hyperlinkOpenUrl"
            Layout.fillWidth: true
            Layout.preferredHeight: 84
            text: root.targetUrl
            readOnly: true
            selectByMouse: true
            wrapMode: Text.WrapAnywhere
            Accessible.name: qsTr("Link address")
            Accessible.description: qsTr("The web address requested by the Writer document")
        }
        Text {
            Layout.fillWidth: true
            visible: root.problem !== ""
            text: root.problem
            color: LmTheme.error
            wrapMode: Text.WordWrap
        }
        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: LmTheme.spacing
            LmButton {
                objectName: "hyperlinkOpenAccept"
                text: qsTr("Open")
                enabled: root.requestEpoch === documentSession.documentEpoch
                         && root.requestId === documentSession.hyperlinkOpenRequestId
                         && documentSession.hyperlinkOpenPending
                Accessible.name: qsTr("Open link in default browser")
                Accessible.description: qsTr("Leave LibreOffice Modern to open this web address")
                onClicked: root.acceptTarget()
            }
            LmButton {
                id: openLinkCancel
                objectName: "hyperlinkOpenCancel"
                text: qsTr("Cancel")
                Accessible.name: qsTr("Cancel opening link")
                Accessible.description: qsTr("Keep the web address closed")
                onClicked: root.close()
            }
        }
    }
}

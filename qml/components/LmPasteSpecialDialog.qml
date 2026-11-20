pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

LmDialog {
    id: dialog
    objectName: "pasteSpecialDialog"
    anchors.centerIn: parent

    required property var commands
    required property var session
    property double requestEpoch: -1
    property var availableFormats: []
    property string pendingFormat: ""
    readonly property QtObject action:
        commands ? commands.get("edit.pasteSpecial") : null
    readonly property string selectedFormat:
        formatList.currentIndex >= 0
            && formatList.currentIndex < availableFormats.length
        ? availableFormats[formatList.currentIndex] : ""
    readonly property bool requestCurrent:
        session !== null && session.ready
        && requestEpoch === session.documentEpoch
    readonly property bool canApply:
        requestCurrent && selectedFormat !== ""
        && availableFormats.indexOf(selectedFormat) >= 0

    signal pasteRequested(string format, double epoch)
    signal restoreFocusRequested()

    // LibreOffice Writer 25.8.3.2:
    // cui/uiconfig/ui/pastespecial.ui and svtools/strings.hrc. The native
    // dialog lists the clipboard formats that are actually available. This
    // bounded Qt slice exposes the verified HTML, bitmap and plain-text routes.
    // The fixed GTK/Wayland reference presents a transported image/png as BMP.
    //: LibreOffice Writer 25.8.3.2 pastespecial.ui title.
    title: qsTr("Paste Special")
    width: Math.min(480, (parent ? parent.width : 512) - 32)
    standardButtons: Dialog.NoButton
    closePolicy: Popup.CloseOnEscape

    function formatLabel(format) {
        if (format === "html") {
            //: LibreOffice Writer 25.8.3.2 STR_FORMAT_ID_HTML.
            return qsTr("HyperText Markup Language (HTML)")
        }
        if (format === "png") {
            //: LibreOffice Writer 25.8.3.2 STR_FORMAT_BITMAP.
            return qsTr("Bitmap Image (BMP)")
        }
        //: LibreOffice Writer 25.8.3.2 STR_FORMAT_STRING.
        return qsTr("Unformatted text")
    }

    function refreshFormats() {
        const previous = selectedFormat
        availableFormats = commands ? commands.pasteSpecialFormats() : []
        const previousIndex = availableFormats.indexOf(previous)
        formatList.currentIndex = previousIndex >= 0 ? previousIndex
                                                      : availableFormats.length > 0 ? 0 : -1
        if (visible && availableFormats.length === 0) {
            pendingFormat = ""
            close()
        }
    }

    function prepare(epoch) {
        requestEpoch = epoch
        pendingFormat = ""
        availableFormats = commands ? commands.pasteSpecialFormats() : []
        formatList.currentIndex = availableFormats.length > 0 ? 0 : -1
        if (!requestCurrent || availableFormats.length === 0)
            return false
        open()
        return true
    }

    function submit() {
        if (!canApply)
            return
        // Re-read the live clipboard contract before accepting a row. A
        // clipboard owner can replace its formats while the modal is open.
        const liveFormats = commands.pasteSpecialFormats()
        if (liveFormats.indexOf(selectedFormat) < 0) {
            refreshFormats()
            return
        }
        pendingFormat = selectedFormat
        close()
    }

    onOpened: Qt.callLater(function() {
        formatList.forceActiveFocus(Qt.TabFocusReason)
    })
    onClosed: {
        const format = pendingFormat
        const epoch = requestEpoch
        pendingFormat = ""
        requestEpoch = -1
        availableFormats = []
        formatList.currentIndex = -1
        if (format !== "")
            pasteRequested(format, epoch)
        else
            restoreFocusRequested()
    }

    Connections {
        target: dialog.action
        ignoreUnknownSignals: true
        function onStateChanged() {
            if (dialog.visible)
                dialog.refreshFormats()
        }
    }

    Connections {
        target: dialog.session
        ignoreUnknownSignals: true
        function onChanged() {
            if (dialog.visible && !dialog.requestCurrent) {
                dialog.pendingFormat = ""
                dialog.close()
            }
        }
    }

    ColumnLayout {
        width: parent.width
        spacing: LmTheme.spacing
        Accessible.description: qsTr("Choose how clipboard content is inserted into the document")

        GroupBox {
            //: LibreOffice Writer 25.8.3.2 pastespecial.ui label1.
            title: qsTr("Selection")
            Layout.fillWidth: true
            Accessible.name: title

            ListView {
                id: formatList
                objectName: "pasteSpecialFormatList"
                width: parent.width
                implicitHeight: Math.min(
                    Math.max(1, dialog.availableFormats.length)
                        * LmTheme.controlHeight,
                    180)
                height: implicitHeight
                clip: true
                model: dialog.availableFormats
                currentIndex: -1
                keyNavigationEnabled: true
                keyNavigationWraps: false
                Keys.onReturnPressed: event => {
                    if (!event.isAutoRepeat) dialog.submit()
                }
                Keys.onEnterPressed: event => {
                    if (!event.isAutoRepeat) dialog.submit()
                }
                Accessible.name: qsTr("Available clipboard formats")
                Accessible.role: Accessible.List

                delegate: ItemDelegate {
                    id: formatRow
                    required property int index
                    required property string modelData
                    objectName: "pasteSpecialFormat-" + modelData
                    width: ListView.view.width
                    height: LmTheme.controlHeight
                    text: dialog.formatLabel(modelData)
                    highlighted: ListView.isCurrentItem
                    palette.text: LmTheme.text
                    palette.highlightedText: LmTheme.text
                    Accessible.name: text
                    Accessible.description: qsTr("Clipboard format option")
                    Accessible.role: Accessible.ListItem
                    Accessible.selected: highlighted
                    onClicked: formatList.currentIndex = index
                    onDoubleClicked: {
                        formatList.currentIndex = index
                        dialog.submit()
                    }
                    background: Rectangle {
                        color: formatRow.highlighted ? LmTheme.selected
                                                     : "transparent"
                        border.color: formatRow.highlighted ? LmTheme.accent
                                                            : "transparent"
                        border.width: formatRow.highlighted ? 1 : 0
                        radius: LmTheme.radius / 2
                    }
                }
            }
        }

        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: LmTheme.spacing
            LmButton {
                id: pasteAccept
                objectName: "pasteSpecialAccept"
                text: qsTr("OK")
                enabled: dialog.canApply
                Keys.onReturnPressed: event => {
                    if (!event.isAutoRepeat) click()
                }
                Keys.onEnterPressed: event => {
                    if (!event.isAutoRepeat) click()
                }
                onClicked: dialog.submit()
            }
            LmButton {
                objectName: "pasteSpecialCancel"
                text: qsTr("Cancel")
                Keys.onReturnPressed: event => {
                    if (!event.isAutoRepeat) click()
                }
                Keys.onEnterPressed: event => {
                    if (!event.isAutoRepeat) click()
                }
                onClicked: dialog.close()
            }
        }
    }
}

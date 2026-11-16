pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

LmDialog {
    id: dialog
    objectName: "manualBreakDialog"
    anchors.centerIn: parent

    required property var session
    required property var commands
    property double requestEpoch: -1
    property string selectedCommandId: "writer.pageBreak"
    property string pendingCommandId: ""

    readonly property QtObject lineCommand:
        commands ? commands.get("writer.lineBreak") : null
    readonly property QtObject columnCommand:
        commands ? commands.get("writer.columnBreak") : null
    readonly property QtObject pageCommand:
        commands ? commands.get("writer.pageBreak") : null
    readonly property QtObject selectedCommand:
        selectedCommandId === "writer.lineBreak" ? lineCommand
        : selectedCommandId === "writer.columnBreak" ? columnCommand
        : pageCommand
    readonly property bool requestCurrent:
        session !== null && session.ready
        && requestEpoch === session.documentEpoch
    readonly property bool canApply:
        requestCurrent && selectedCommand !== null && selectedCommand.enabled

    signal commandRequested(string commandId, double epoch)
    signal restoreFocusRequested()

    // LibreOffice Writer 25.8.3.2:
    // sw/uiconfig/swriter/ui/insertbreak.ui. Only the three argument-free
    // break types are backed by verified typed commands in this bounded v1.
    //: LibreOffice Writer 25.8.3.2 insertbreak.ui title.
    title: qsTr("Insert Break")
    width: Math.min(500, (parent ? parent.width : 532) - 32)
    standardButtons: Dialog.NoButton
    closePolicy: Popup.CloseOnEscape

    function firstAvailableCommand() {
        if (pageCommand && pageCommand.enabled)
            return "writer.pageBreak"
        if (lineCommand && lineCommand.enabled)
            return "writer.lineBreak"
        if (columnCommand && columnCommand.enabled)
            return "writer.columnBreak"
        return ""
    }

    function prepare(epoch) {
        requestEpoch = epoch
        pendingCommandId = ""
        selectedCommandId = firstAvailableCommand()
        if (!requestCurrent || selectedCommandId === "")
            return false
        open()
        return true
    }

    function submit() {
        if (!canApply)
            return
        pendingCommandId = selectedCommandId
        close()
    }

    onOpened: Qt.callLater(function() {
        if (pageBreak.enabled)
            pageBreak.forceActiveFocus(Qt.TabFocusReason)
        else if (lineBreak.enabled)
            lineBreak.forceActiveFocus(Qt.TabFocusReason)
        else if (columnBreak.enabled)
            columnBreak.forceActiveFocus(Qt.TabFocusReason)
    })
    onClosed: {
        const commandId = pendingCommandId
        const epoch = requestEpoch
        pendingCommandId = ""
        requestEpoch = -1
        selectedCommandId = "writer.pageBreak"
        if (commandId !== "")
            commandRequested(commandId, epoch)
        else
            restoreFocusRequested()
    }

    Connections {
        target: dialog.session
        ignoreUnknownSignals: true
        function onChanged() {
            if (dialog.visible && !dialog.requestCurrent) {
                dialog.pendingCommandId = ""
                dialog.close()
            }
        }
    }

    Shortcut {
        sequences: ["Return", "Enter"]
        enabled: dialog.visible && dialog.canApply
        onActivated: dialog.submit()
    }

    ColumnLayout {
        width: parent.width
        spacing: LmTheme.spacing
        Accessible.description: qsTr("Inserts a manual line break, column break or a page break at current cursor position.")

        GroupBox {
            //: LibreOffice Writer 25.8.3.2 insertbreak.ui breaktype label.
            title: qsTr("Type")
            Layout.fillWidth: true
            Accessible.name: title

            ButtonGroup { id: breakTypes }
            ColumnLayout {
                anchors.fill: parent
                spacing: LmTheme.spacing / 2

                RadioButton {
                    id: lineBreak
                    objectName: "manualBreakLine"
                    //: LibreOffice Writer 25.8.3.2 insertbreak.ui line break option.
                    text: qsTr("Line break")
                    enabled: dialog.requestCurrent && dialog.lineCommand !== null
                             && dialog.lineCommand.enabled
                    checked: dialog.selectedCommandId === "writer.lineBreak"
                    ButtonGroup.group: breakTypes
                    Accessible.name: text
                    Accessible.description: qsTr("End the current line and continue on the next line")
                    onClicked: dialog.selectedCommandId = "writer.lineBreak"
                }
                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: LmTheme.pageMargin
                    Label {
                        //: LibreOffice Writer 25.8.3.2 insertbreak.ui restart location label.
                        text: qsTr("Restart Location:")
                        color: LmTheme.muted
                    }
                    ComboBox {
                        objectName: "manualBreakRestartLocation"
                        Layout.fillWidth: true
                        enabled: false
                        model: [qsTr("Next Line"), qsTr("Left"),
                                qsTr("Right"), qsTr("Next Full Line")]
                        Accessible.name: qsTr("Restart Location")
                        Accessible.description: qsTr("Not implemented")
                    }
                }
                RadioButton {
                    id: columnBreak
                    objectName: "manualBreakColumn"
                    //: LibreOffice Writer 25.8.3.2 insertbreak.ui column break option.
                    text: qsTr("Column break")
                    enabled: dialog.requestCurrent && dialog.columnCommand !== null
                             && dialog.columnCommand.enabled
                    checked: dialog.selectedCommandId === "writer.columnBreak"
                    ButtonGroup.group: breakTypes
                    Accessible.name: text
                    Accessible.description: qsTr("End the current column and continue in the next column")
                    onClicked: dialog.selectedCommandId = "writer.columnBreak"
                }
                RadioButton {
                    id: pageBreak
                    objectName: "manualBreakPage"
                    //: LibreOffice Writer 25.8.3.2 insertbreak.ui page break option.
                    text: qsTr("Page break")
                    enabled: dialog.requestCurrent && dialog.pageCommand !== null
                             && dialog.pageCommand.enabled
                    checked: dialog.selectedCommandId === "writer.pageBreak"
                    ButtonGroup.group: breakTypes
                    Accessible.name: text
                    Accessible.description: qsTr("End the current page and continue on a new page")
                    onClicked: dialog.selectedCommandId = "writer.pageBreak"
                }
            }
        }

        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: LmTheme.spacing
            rowSpacing: LmTheme.spacing / 2

            Label {
                //: LibreOffice Writer 25.8.3.2 insertbreak.ui style label.
                text: qsTr("Page Style:")
                color: LmTheme.muted
            }
            ComboBox {
                objectName: "manualBreakPageStyle"
                Layout.fillWidth: true
                enabled: false
                model: [qsTr("[None]")]
                Accessible.name: qsTr("Page Style")
                Accessible.description: qsTr("Not implemented")
            }
            CheckBox {
                objectName: "manualBreakChangePageNumber"
                Layout.columnSpan: 2
                //: LibreOffice Writer 25.8.3.2 insertbreak.ui pagenum checkbox.
                text: qsTr("Change page number")
                enabled: false
                Accessible.description: qsTr("Not implemented")
            }
            SpinBox {
                objectName: "manualBreakPageNumber"
                Layout.row: 2
                Layout.column: 1
                from: 1
                to: 99999
                value: 1
                enabled: false
                Accessible.name: qsTr("Page number")
                Accessible.description: qsTr("Not implemented")
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: LmTheme.spacing
            LmButton {
                objectName: "manualBreakHelp"
                text: qsTr("Help")
                enabled: false
                Accessible.description: qsTr("Not implemented")
            }
            Item { Layout.fillWidth: true }
            LmButton {
                id: acceptButton
                objectName: "manualBreakAccept"
                text: qsTr("OK")
                enabled: dialog.canApply
                onClicked: dialog.submit()
            }
            LmButton {
                objectName: "manualBreakCancel"
                text: qsTr("Cancel")
                onClicked: dialog.close()
            }
        }
    }
}

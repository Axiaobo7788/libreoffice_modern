pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

LmDialog {
    id: dialog
    objectName: "splitTableDialog"
    anchors.centerIn: parent

    required property var session
    property double requestEpoch: -1
    property double requestContextGeneration: -1
    property int selectedMode: 2
    property bool waiting: false
    property string problem: ""

    readonly property bool requestCurrent:
        session !== null && session.ready
        && requestEpoch === session.documentEpoch
        && requestContextGeneration === session.tableContextGeneration
    readonly property bool canApply:
        !waiting && requestCurrent && session.splitTableAvailable

    signal restoreFocusRequested()

    // LibreOffice Writer 25.8.3.2:
    // sw/uiconfig/swriter/ui/splittable.ui & sw/source/ui/table/splittbl.cxx.
    //: LibreOffice Writer 25.8.3.2 splittable.ui title.
    title: qsTr("Split Table")
    width: Math.min(430, (parent ? parent.width : 462) - 32)
    standardButtons: Dialog.NoButton
    closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape

    function radioForMode(mode) {
        switch (mode) {
        case 4:
            return customHeadingApplyStyleRadio
        case 3:
            return customHeadingRadio
        case 1:
            return noHeadingRadio
        default:
            return copyHeadingRadio
        }
    }

    function selectRadio(mode, radio) {
        selectedMode = mode
        radio.forceActiveFocus(Qt.TabFocusReason)
    }

    function prepare(epoch, generation) {
        requestEpoch = epoch
        requestContextGeneration = generation
        selectedMode = 2
        waiting = false
        problem = ""
        if (!requestCurrent || !session.splitTableAvailable)
            return false
        open()
        return true
    }

    function submit() {
        if (!canApply)
            return
        waiting = session.splitTable(selectedMode, requestEpoch,
                                     requestContextGeneration)
        if (!waiting)
            problem = session.splitTableError
    }

    onOpened: Qt.callLater(function() {
        copyHeadingRadio.forceActiveFocus(Qt.TabFocusReason)
    })
    onClosed: {
        waiting = false
        problem = ""
        requestEpoch = -1
        requestContextGeneration = -1
        selectedMode = 2
        restoreFocusRequested()
    }

    Connections {
        target: dialog.session
        ignoreUnknownSignals: true
        function onSplitTableFinished(epoch, contextGeneration, mode, applied,
                                      error) {
            if (!dialog.visible || !dialog.waiting
                    || epoch !== dialog.requestEpoch
                    || contextGeneration !== dialog.requestContextGeneration
                    || mode !== dialog.selectedMode)
                return
            dialog.waiting = false
            dialog.problem = error
            if (applied)
                dialog.close()
        }
        function onChanged() {
            if (dialog.visible && !dialog.waiting && !dialog.requestCurrent)
                dialog.close()
        }
    }

    ColumnLayout {
        width: parent.width
        spacing: LmTheme.spacing
        Accessible.description: qsTr("Splits the current table into two separate tables at the cursor position.")

        GroupBox {
            //: LibreOffice Writer 25.8.3.2 splittable.ui label1.
            title: qsTr("Mode")
            Layout.fillWidth: true
            palette.windowText: LmTheme.text
            Accessible.name: title

            ButtonGroup { id: modeGroup }
            ColumnLayout {
                anchors.fill: parent
                spacing: LmTheme.spacing / 2

                RadioButton {
                    id: copyHeadingRadio
                    objectName: "splitTableCopyHeading"
                    //: LibreOffice Writer 25.8.3.2 splittable.ui copyheading.
                    text: qsTr("Copy heading")
                    enabled: !dialog.waiting
                    checked: dialog.selectedMode === 2
                    palette.windowText: LmTheme.text
                    ButtonGroup.group: modeGroup
                    Accessible.name: text
                    Accessible.description: qsTr("Includes the first row of the original table as the first row of the second table.")
                    KeyNavigation.tab: acceptButton
                    KeyNavigation.backtab: cancelButton
                    onClicked: dialog.selectedMode = 2
                    Keys.onUpPressed: event => {
                        dialog.selectRadio(1, noHeadingRadio)
                        event.accepted = true
                    }
                    Keys.onDownPressed: event => {
                        dialog.selectRadio(4, customHeadingApplyStyleRadio)
                        event.accepted = true
                    }
                    Keys.onReturnPressed: event => {
                        if (!event.isAutoRepeat)
                            dialog.submit()
                    }
                    Keys.onEnterPressed: event => {
                        if (!event.isAutoRepeat)
                            dialog.submit()
                    }
                }
                RadioButton {
                    id: customHeadingApplyStyleRadio
                    objectName: "splitTableCustomHeadingApplyStyle"
                    //: LibreOffice Writer 25.8.3.2 splittable.ui customheadingapplystyle.
                    text: qsTr("Custom heading (apply Style)")
                    enabled: !dialog.waiting
                    checked: dialog.selectedMode === 4
                    palette.windowText: LmTheme.text
                    ButtonGroup.group: modeGroup
                    Accessible.name: text
                    Accessible.description: qsTr("Inserts a blank header row in the second table that is formatted with the style of the first row in the original table.")
                    KeyNavigation.tab: acceptButton
                    KeyNavigation.backtab: cancelButton
                    onClicked: dialog.selectedMode = 4
                    Keys.onUpPressed: event => {
                        dialog.selectRadio(2, copyHeadingRadio)
                        event.accepted = true
                    }
                    Keys.onDownPressed: event => {
                        dialog.selectRadio(3, customHeadingRadio)
                        event.accepted = true
                    }
                    Keys.onReturnPressed: event => {
                        if (!event.isAutoRepeat)
                            dialog.submit()
                    }
                    Keys.onEnterPressed: event => {
                        if (!event.isAutoRepeat)
                            dialog.submit()
                    }
                }
                RadioButton {
                    id: customHeadingRadio
                    objectName: "splitTableCustomHeading"
                    //: LibreOffice Writer 25.8.3.2 splittable.ui customheading.
                    text: qsTr("Custom heading")
                    enabled: !dialog.waiting
                    checked: dialog.selectedMode === 3
                    palette.windowText: LmTheme.text
                    ButtonGroup.group: modeGroup
                    Accessible.name: text
                    Accessible.description: qsTr("Inserts an additional header row in the second table.")
                    KeyNavigation.tab: acceptButton
                    KeyNavigation.backtab: cancelButton
                    onClicked: dialog.selectedMode = 3
                    Keys.onUpPressed: event => {
                        dialog.selectRadio(4, customHeadingApplyStyleRadio)
                        event.accepted = true
                    }
                    Keys.onDownPressed: event => {
                        dialog.selectRadio(1, noHeadingRadio)
                        event.accepted = true
                    }
                    Keys.onReturnPressed: event => {
                        if (!event.isAutoRepeat)
                            dialog.submit()
                    }
                    Keys.onEnterPressed: event => {
                        if (!event.isAutoRepeat)
                            dialog.submit()
                    }
                }
                RadioButton {
                    id: noHeadingRadio
                    objectName: "splitTableNoHeading"
                    //: LibreOffice Writer 25.8.3.2 splittable.ui noheading.
                    text: qsTr("No heading")
                    enabled: !dialog.waiting
                    checked: dialog.selectedMode === 1
                    palette.windowText: LmTheme.text
                    ButtonGroup.group: modeGroup
                    Accessible.name: text
                    Accessible.description: qsTr("Splits the table without copying the header row.")
                    KeyNavigation.tab: acceptButton
                    KeyNavigation.backtab: cancelButton
                    onClicked: dialog.selectedMode = 1
                    Keys.onUpPressed: event => {
                        dialog.selectRadio(3, customHeadingRadio)
                        event.accepted = true
                    }
                    Keys.onDownPressed: event => {
                        dialog.selectRadio(2, copyHeadingRadio)
                        event.accepted = true
                    }
                    Keys.onReturnPressed: event => {
                        if (!event.isAutoRepeat)
                            dialog.submit()
                    }
                    Keys.onEnterPressed: event => {
                        if (!event.isAutoRepeat)
                            dialog.submit()
                    }
                }
            }
        }

        Text {
            objectName: "splitTableProblem"
            Layout.fillWidth: true
            visible: dialog.problem !== ""
            text: dialog.problem
            wrapMode: Text.WordWrap
            color: LmTheme.error
        }

        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: LmTheme.spacing
            LmButton {
                id: acceptButton
                objectName: "splitTableAccept"
                text: qsTr("OK")
                enabled: dialog.canApply
                KeyNavigation.tab: cancelButton
                KeyNavigation.backtab: dialog.radioForMode(dialog.selectedMode)
                Keys.onReturnPressed: event => {
                    if (!event.isAutoRepeat)
                        click()
                }
                Keys.onEnterPressed: event => {
                    if (!event.isAutoRepeat)
                        click()
                }
                onClicked: dialog.submit()
            }
            LmButton {
                id: cancelButton
                objectName: "splitTableCancel"
                text: qsTr("Cancel")
                enabled: !dialog.waiting
                KeyNavigation.tab: dialog.radioForMode(dialog.selectedMode)
                KeyNavigation.backtab: acceptButton
                Keys.onReturnPressed: event => {
                    if (!event.isAutoRepeat)
                        click()
                }
                Keys.onEnterPressed: event => {
                    if (!event.isAutoRepeat)
                        click()
                }
                onClicked: dialog.close()
            }
        }
    }
}

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

LmDialog {
    id: dialog
    objectName: "pageColumnsDialog"
    anchors.centerIn: parent
    required property var session
    signal restoreFocusRequested()

    property double requestEpoch: -1
    property double requestContextGeneration: -1
    property double preparationTicket: 0
    property bool waiting: false
    property var data: ({})
    property string problem: ""

    title: qsTr("Columns")
    focus: true
    width: Math.min(440, (parent ? parent.width : 472) - 32)
    standardButtons: Dialog.NoButton
    closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape

    function prepare(epoch, generation) {
        requestEpoch = epoch
        requestContextGeneration = generation
        preparationTicket = 0
        data = ({})
        problem = ""
        waiting = session.requestPageColumns(epoch, generation)
        if (!waiting) {
            problem = session.pageColumnsError
            open()
        }
    }

    function valuesChanged() {
        return preparationTicket > 0 &&
               columnCount.value !== Number(data.count || 0)
    }

    function submit() {
        if (!applyButton.enabled)
            return
        problem = ""
        waiting = session.updatePageColumns(
                    columnCount.value, requestEpoch,
                    requestContextGeneration, preparationTicket)
        if (!waiting)
            problem = session.pageColumnsError
    }

    onOpened: Qt.callLater(function() {
        columnCount.forceActiveFocus(Qt.TabFocusReason)
    })
    onClosed: {
        waiting = false
        preparationTicket = 0
        data = ({})
        problem = ""
        restoreFocusRequested()
    }

    Connections {
        target: dialog.session
        ignoreUnknownSignals: true
        function onPageColumnsPrepared(epoch, contextGeneration, ticket,
                                       values, success, error) {
            if (!dialog.waiting || epoch !== dialog.requestEpoch ||
                    contextGeneration !== dialog.requestContextGeneration)
                return
            dialog.waiting = false
            dialog.preparationTicket = success ? ticket : 0
            dialog.data = success ? values : ({})
            dialog.problem = error
            if (success) {
                columnCount.from = Math.max(1, Number(values.minimum || 1))
                columnCount.to = Math.min(3, Number(values.maximum || 3))
                columnCount.value = Number(values.count)
            }
            dialog.open()
        }
        function onPageColumnsUpdated(epoch, contextGeneration, ticket,
                                      values, updated, error) {
            if (!dialog.visible || !dialog.waiting ||
                    epoch !== dialog.requestEpoch ||
                    contextGeneration !== dialog.requestContextGeneration ||
                    ticket !== dialog.preparationTicket)
                return
            dialog.waiting = false
            dialog.problem = error
            if (updated)
                dialog.close()
        }
        function onChanged() {
            if (dialog.visible && !dialog.waiting &&
                    (!dialog.session.ready ||
                     dialog.requestEpoch !== dialog.session.documentEpoch ||
                     dialog.requestContextGeneration !==
                         dialog.session.textContextGeneration))
                dialog.close()
        }
    }

    Shortcut {
        sequences: ["Ctrl+Return", "Ctrl+Enter"]
        enabled: dialog.visible && applyButton.enabled
        onActivated: dialog.submit()
    }

    ColumnLayout {
        width: parent.width
        spacing: LmTheme.spacing

        Text {
            Layout.fillWidth: true
            text: qsTr("Page columns")
            color: LmTheme.text
            font.bold: true
        }
        Text {
            id: applyTarget
            objectName: "pageColumnsApplyTarget"
            Layout.fillWidth: true
            text: dialog.data.applyLabel || ""
            color: LmTheme.muted
            wrapMode: Text.WordWrap
            Accessible.name: qsTr("Apply to %1").arg(text)
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: LmTheme.spacing
            Text {
                text: qsTr("Number of columns")
                color: LmTheme.text
            }
            SpinBox {
                id: columnCount
                objectName: "pageColumnsCount"
                Layout.fillWidth: true
                from: 1
                to: 3
                value: 1
                editable: true
                enabled: !dialog.waiting && dialog.preparationTicket > 0
                focusPolicy: Qt.StrongFocus
                Accessible.role: Accessible.SpinBox
                Accessible.name: qsTr("Number of page columns")
                Accessible.description:
                    qsTr("Equal-width columns for the current page style")
                KeyNavigation.tab: applyButton
                KeyNavigation.backtab: cancelButton
            }
        }
        Text {
            objectName: "pageColumnsScopeNote"
            Layout.fillWidth: true
            text: qsTr("This version edits equal-width columns for the current page style.")
            color: LmTheme.muted
            wrapMode: Text.WordWrap
            Accessible.name: text
        }
        Text {
            objectName: "pageColumnsProblem"
            Layout.fillWidth: true
            visible: dialog.problem !== ""
            text: dialog.problem
            wrapMode: Text.WordWrap
            color: LmTheme.error
            Accessible.name: text
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: LmTheme.spacing
            Item { Layout.fillWidth: true }
            LmButton {
                id: applyButton
                objectName: "pageColumnsApply"
                text: qsTr("OK")
                enabled: !dialog.waiting && dialog.valuesChanged() &&
                         dialog.requestEpoch === dialog.session.documentEpoch &&
                         dialog.requestContextGeneration ===
                             dialog.session.textContextGeneration
                KeyNavigation.tab: cancelButton
                KeyNavigation.backtab: columnCount
                onClicked: dialog.submit()
            }
            LmButton {
                id: cancelButton
                objectName: "pageColumnsCancel"
                text: qsTr("Cancel")
                enabled: !dialog.waiting
                KeyNavigation.tab: columnCount
                KeyNavigation.backtab: applyButton
                onClicked: dialog.close()
            }
        }
    }
}

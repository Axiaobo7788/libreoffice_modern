pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

LmDialog {
    id: dialog
    objectName: "paragraphIndentDialog"
    anchors.centerIn: parent
    required property var session
    signal restoreFocusRequested()
    property double requestEpoch: -1
    property double requestContextGeneration: -1
    property double preparationTicket: 0
    property bool waiting: false
    property var data: ({})
    property string problem: ""
    title: qsTr("Paragraph")
    width: Math.min(480, (parent ? parent.width : 512) - 32)
    standardButtons: Dialog.NoButton
    closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape

    function prepare(epoch, generation) {
        requestEpoch = epoch
        requestContextGeneration = generation
        preparationTicket = 0
        data = ({})
        problem = ""
        waiting = session.requestParagraphIndents(epoch, generation)
        if (!waiting) {
            problem = session.paragraphIndentsError
            open()
        }
    }
    function setPreparedValues(values) {
        beforeText.from = Math.round(values.beforeMin * 100)
        beforeText.to = Math.round(values.beforeMax * 100)
        beforeText.value = Math.round(values.beforeText * 100)
        afterText.from = Math.round(values.afterMin * 100)
        afterText.to = Math.round(values.afterMax * 100)
        afterText.value = Math.round(values.afterText * 100)
        firstLine.from = Math.round(values.firstMin * 100)
        firstLine.to = Math.round(values.firstMax * 100)
        firstLine.value = Math.round(values.firstLine * 100)
    }
    function submit() {
        if (!applyButton.enabled) return
        problem = ""
        waiting = session.updateParagraphIndents(
                    beforeText.value / 100.0,
                    afterText.value / 100.0,
                    firstLine.value / 100.0,
                    requestEpoch, requestContextGeneration,
                    preparationTicket)
        if (!waiting) problem = session.paragraphIndentsError
    }
    onOpened: beforeText.forceActiveFocus()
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
        function onParagraphIndentsPrepared(epoch, contextGeneration, ticket,
                                            values, success, error) {
            if (!dialog.waiting || epoch !== dialog.requestEpoch ||
                    contextGeneration !== dialog.requestContextGeneration)
                return
            dialog.waiting = false
            dialog.preparationTicket = success ? ticket : 0
            dialog.data = success ? values : ({})
            dialog.problem = error
            if (success) dialog.setPreparedValues(values)
            dialog.open()
        }
        function onParagraphIndentsUpdated(epoch, contextGeneration,
                                           ticket, values, updated, error) {
            if (!dialog.visible || !dialog.waiting ||
                    epoch !== dialog.requestEpoch ||
                    contextGeneration !== dialog.requestContextGeneration ||
                    ticket !== dialog.preparationTicket)
                return
            dialog.waiting = false
            dialog.problem = error
            if (updated) dialog.close()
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

    component IndentSpinBox: SpinBox {
        editable: true
        stepSize: 5
        focusPolicy: Qt.StrongFocus
        Accessible.role: Accessible.SpinBox
        textFromValue: function(current) {
            return qsTr("%1 in").arg((current / 100.0).toFixed(2))
        }
        valueFromText: function(text) {
            const parsed = Number.fromLocaleString(Qt.locale(),
                                                    text.replace(/[^0-9+\-.,]/g, ""))
            return isNaN(parsed) ? value : Math.round(parsed * 100)
        }
    }

    ColumnLayout {
        width: parent.width
        spacing: LmTheme.spacing
        Text {
            Layout.fillWidth: true
            text: qsTr("Set the direct paragraph indents reported by Writer. Other Paragraph dialog settings remain unchanged.")
            wrapMode: Text.WordWrap
            color: LmTheme.muted
            Accessible.name: text
        }
        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: LmTheme.pageMargin
            rowSpacing: LmTheme.spacing
            Text { text: qsTr("Before text"); color: LmTheme.text }
            IndentSpinBox {
                id: beforeText
                objectName: "paragraphIndentBeforeText"
                Layout.fillWidth: true
                enabled: !dialog.waiting && dialog.preparationTicket > 0
                Accessible.name: qsTr("Before text indent")
                Accessible.description: qsTr("Distance between the left page margin and the paragraph")
                KeyNavigation.tab: afterText
                KeyNavigation.backtab: cancelButton
            }
            Text { text: qsTr("After text"); color: LmTheme.text }
            IndentSpinBox {
                id: afterText
                objectName: "paragraphIndentAfterText"
                Layout.fillWidth: true
                enabled: !dialog.waiting && dialog.preparationTicket > 0
                Accessible.name: qsTr("After text indent")
                Accessible.description: qsTr("Distance between the right page margin and the paragraph")
                KeyNavigation.tab: firstLine
                KeyNavigation.backtab: beforeText
            }
            Text { text: qsTr("First line"); color: LmTheme.text }
            IndentSpinBox {
                id: firstLine
                objectName: "paragraphIndentFirstLine"
                Layout.fillWidth: true
                enabled: !dialog.waiting && dialog.preparationTicket > 0
                Accessible.name: qsTr("First line indent")
                Accessible.description: qsTr("Additional indent for the first line of the paragraph")
                KeyNavigation.tab: applyButton
                KeyNavigation.backtab: afterText
            }
        }
        Text {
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
                objectName: "paragraphIndentApply"
                text: qsTr("OK")
                enabled: !dialog.waiting && dialog.preparationTicket > 0 &&
                         dialog.requestEpoch === dialog.session.documentEpoch &&
                         dialog.requestContextGeneration ===
                             dialog.session.textContextGeneration &&
                         dialog.session.paragraphIndentsAvailable
                KeyNavigation.tab: cancelButton
                KeyNavigation.backtab: firstLine
                Accessible.name: qsTr("Apply paragraph indents")
                Accessible.description: qsTr("Apply these direct indents to the current paragraph")
                onClicked: dialog.submit()
            }
            LmButton {
                id: cancelButton
                objectName: "paragraphIndentCancel"
                text: qsTr("Cancel")
                enabled: !dialog.waiting
                KeyNavigation.tab: beforeText
                KeyNavigation.backtab: applyButton
                Accessible.name: text
                onClicked: dialog.close()
            }
        }
    }
}

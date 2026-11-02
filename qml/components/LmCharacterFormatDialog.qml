pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

LmDialog {
    id: dialog
    objectName: "characterFormatDialog"
    anchors.centerIn: parent
    required property var session
    signal restoreFocusRequested()
    property double requestEpoch: -1
    property double requestContextGeneration: -1
    property double preparationTicket: 0
    property bool waiting: false
    property var data: ({})
    property string problem: ""
    title: qsTr("Character")
    focus: true
    width: Math.min(520, (parent ? parent.width : 552) - 32)
    standardButtons: Dialog.NoButton
    closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape

    function prepare(epoch, generation) {
        requestEpoch = epoch
        requestContextGeneration = generation
        preparationTicket = 0
        data = ({})
        problem = ""
        waiting = session.requestCharacterFormat(epoch, generation)
        if (!waiting) {
            problem = session.characterFormatError
            open()
        }
    }
    function setPreparedValues(values) {
        fontName.model = values.fontNames
        fontStyle.model = values.fontStyles
        fontSize.model = values.fontSizes
        fontSize.currentIndex = values.fontSizeIndex
        fontStyle.currentIndex = values.fontStyleIndex
        fontName.currentIndex = values.fontNameIndex
    }
    function submit() {
        if (!applyButton.enabled) return
        problem = ""
        waiting = session.updateCharacterFormat(
                    fontName.currentIndex, fontStyle.currentIndex,
                    fontSize.currentIndex, requestEpoch,
                    requestContextGeneration, preparationTicket)
        if (!waiting) problem = session.characterFormatError
    }
    // Popup finishes restoring its focus chain after emitting opened. Clear
    // any ComboBox focus state retained by the control implementation before
    // selecting Writer's first Font-page field on the next event-loop turn.
    onOpened: Qt.callLater(function() {
        fontSize.focus = false
        fontStyle.focus = false
        fontName.focus = true
        fontName.forceActiveFocus(Qt.TabFocusReason)
    })
    onClosed: {
        waiting = false
        preparationTicket = 0
        data = ({})
        fontName.model = []
        fontStyle.model = []
        fontSize.model = []
        problem = ""
        restoreFocusRequested()
    }

    Connections {
        target: dialog.session
        ignoreUnknownSignals: true
        function onCharacterFormatPrepared(epoch, contextGeneration, ticket,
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
        function onCharacterFormatUpdated(epoch, contextGeneration,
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

    component FormatComboBox: ComboBox {
        required property Item tabTarget
        required property Item backtabTarget
        Layout.fillWidth: true
        focusPolicy: Qt.StrongFocus
        Accessible.role: Accessible.ComboBox
        Keys.priority: Keys.BeforeItem
        Keys.onTabPressed: function(event) {
            if (event.modifiers & Qt.ShiftModifier)
                backtabTarget.forceActiveFocus(Qt.BacktabFocusReason)
            else
                tabTarget.forceActiveFocus(Qt.TabFocusReason)
            event.accepted = true
        }
        Keys.onBacktabPressed: function(event) {
            backtabTarget.forceActiveFocus(Qt.BacktabFocusReason)
            event.accepted = true
        }
    }

    ColumnLayout {
        width: parent.width
        spacing: LmTheme.spacing
        Text {
            Layout.fillWidth: true
            text: qsTr("Set the Font page values reported by Writer. Effects, Position, Asian, Complex, Language, and Features remain unchanged.")
            wrapMode: Text.WordWrap
            color: LmTheme.muted
            Accessible.name: text
        }
        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: LmTheme.pageMargin
            rowSpacing: LmTheme.spacing
            Text {
                Layout.row: 0
                Layout.column: 0
                text: qsTr("Font")
                color: LmTheme.text
            }
            Text {
                Layout.row: 1
                Layout.column: 0
                text: qsTr("Style")
                color: LmTheme.text
            }
            Text {
                Layout.row: 2
                Layout.column: 0
                text: qsTr("Size")
                color: LmTheme.text
            }
            FormatComboBox {
                id: fontName
                objectName: "characterFormatFontName"
                Layout.row: 0
                Layout.column: 1
                enabled: !dialog.waiting && dialog.preparationTicket > 0
                Accessible.name: qsTr("Font family")
                Accessible.description: qsTr("Font family reported by Writer")
                tabTarget: fontStyle
                backtabTarget: cancelButton
            }
            FormatComboBox {
                id: fontStyle
                objectName: "characterFormatFontStyle"
                Layout.row: 1
                Layout.column: 1
                enabled: !dialog.waiting && dialog.preparationTicket > 0
                Accessible.name: qsTr("Font style")
                Accessible.description: qsTr("Font style reported by Writer")
                tabTarget: fontSize
                backtabTarget: fontName
            }
            FormatComboBox {
                id: fontSize
                objectName: "characterFormatFontSize"
                Layout.row: 2
                Layout.column: 1
                enabled: !dialog.waiting && dialog.preparationTicket > 0
                Accessible.name: qsTr("Font size")
                Accessible.description: qsTr("Font size reported by Writer")
                tabTarget: applyButton
                backtabTarget: fontStyle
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
                objectName: "characterFormatApply"
                text: qsTr("OK")
                enabled: !dialog.waiting && dialog.preparationTicket > 0 &&
                         dialog.requestEpoch === dialog.session.documentEpoch &&
                         dialog.requestContextGeneration ===
                             dialog.session.textContextGeneration &&
                         dialog.session.characterFormatAvailable &&
                         (fontName.currentIndex !== dialog.data.fontNameIndex ||
                          fontStyle.currentIndex !== dialog.data.fontStyleIndex ||
                          fontSize.currentIndex !== dialog.data.fontSizeIndex)
                KeyNavigation.tab: cancelButton
                KeyNavigation.backtab: fontSize
                Accessible.name: qsTr("Apply character format")
                Accessible.description: qsTr("Apply these Font page values to the current text context")
                onClicked: dialog.submit()
            }
            LmButton {
                id: cancelButton
                objectName: "characterFormatCancel"
                text: qsTr("Cancel")
                enabled: !dialog.waiting
                KeyNavigation.tab: fontName
                KeyNavigation.backtab: applyButton
                Accessible.name: text
                onClicked: dialog.close()
            }
        }
    }
}

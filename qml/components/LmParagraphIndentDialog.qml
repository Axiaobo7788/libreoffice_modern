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
    property var pageLabels: []
    property int alignmentIndex: -1
    property bool hyphenateAutomatically: false
    property bool breakEnabled: false
    property bool allowSplitParagraph: false
    property bool keepWithNextParagraph: false
    property bool orphanControl: false
    property bool widowControl: false
    property string problem: ""
    readonly property var proportionalSpacing: data.proportionalSpacing || null
    readonly property bool editProportional: lineSpacing.currentIndex === 4 &&
        proportionalSpacing !== null
    readonly property var absoluteSpacing: data.absoluteSpacing || null
    readonly property bool editAbsolute: absoluteSpacing !== null &&
        (lineSpacing.currentIndex === 5 || lineSpacing.currentIndex === 7)
    readonly property bool absoluteInputValid: !editAbsolute ||
        (absoluteEditor.acceptableInput && !absoluteEditor.inputMethodComposing &&
         (lineSpacing.currentIndex !== 7 || absoluteValue > 0))
    readonly property int absoluteValue: absoluteEditor.acceptableInput
        ? absoluteLength.valueFromText(absoluteEditor.text, absoluteLength.locale) : -1
    readonly property var tabStops: data.tabStops || null
    property int pendingTabDeletion: 0
    readonly property bool tabAdditionPending: tabPosition.text.length > 0
    readonly property bool tabEditPending: tabAdditionPending || pendingTabDeletion > 0
    readonly property var visibleTabStops: tabStops === null ? [] :
        Array.from(tabStops.positions).filter(position => position !== pendingTabDeletion)
    readonly property int tabPositionHundredths: tabPosition.acceptableInput
        ? Math.round(Number(tabPosition.text.replace(",", ".")) * 100) : 0
    readonly property bool tabPositionValid: tabStops !== null &&
        tabPositionHundredths > 0 &&
        tabPositionHundredths <= tabStops.maximumHundredths &&
        tabStops.positions.length < 64 &&
        !Array.from(tabStops.positions).includes(tabPositionHundredths)
    title: qsTr("Paragraph")
    focus: true
    width: Math.min(920, (parent ? parent.width : 952) - 32)
    standardButtons: Dialog.NoButton
    closePolicy: waiting ? Popup.NoAutoClose : Popup.CloseOnEscape

    function prepare(epoch, generation) {
        requestEpoch = epoch
        requestContextGeneration = generation
        preparationTicket = 0
        data = ({})
        pendingTabDeletion = 0
        tabPosition.clear()
        tabPositions.currentIndex = -1
        problem = ""
        waiting = session.requestParagraphIndents(epoch, generation)
        if (!waiting) {
            problem = session.paragraphIndentsError
            open()
        }
    }
    function setPreparedValues(values) {
        // Reuse identical native tabs between invocations. Recreating the
        // delegates lets the tab bar restore a stale item during popup focus.
        const labels = Array.from(values.tabLabels)
        if (pageLabels.length !== labels.length ||
                !pageLabels.every((label, index) => label === labels[index]))
            pageLabels = labels
        beforeText.from = Math.round(values.beforeMin * 100)
        beforeText.to = Math.round(values.beforeMax * 100)
        beforeText.value = Math.round(values.beforeText * 100)
        afterText.from = Math.round(values.afterMin * 100)
        afterText.to = Math.round(values.afterMax * 100)
        afterText.value = Math.round(values.afterText * 100)
        firstLine.from = Math.round(values.firstMin * 100)
        firstLine.to = Math.round(values.firstMax * 100)
        firstLine.value = Math.round(values.firstLine * 100)
        aboveParagraph.from = Math.round(values.aboveMin * 100)
        aboveParagraph.to = Math.round(values.aboveMax * 100)
        aboveParagraph.value = Math.round(values.aboveParagraph * 100)
        belowParagraph.from = Math.round(values.belowMin * 100)
        belowParagraph.to = Math.round(values.belowMax * 100)
        belowParagraph.value = Math.round(values.belowParagraph * 100)
        lineSpacing.model = values.lineSpacings
        lineSpacing.currentIndex = values.lineSpacingIndex
        if (values.proportionalSpacing) {
            percentSpacing.from = values.proportionalSpacing.minimum
            percentSpacing.to = values.proportionalSpacing.maximum
            percentSpacing.value = values.proportionalSpacing.percent
        }
        if (values.absoluteSpacing) {
            absoluteLength.from = values.absoluteSpacing.minimum
            absoluteLength.to = values.absoluteSpacing.maximum
            absoluteLength.value = values.absoluteSpacing.hundredths
        }
        alignmentIndex = values.alignmentIndex
        hyphenateAutomatically = values.hyphenateAutomatically
        breakEnabled = values.breakEnabled
        breakType.model = values.breakTypes
        breakType.currentIndex = values.breakTypeIndex
        breakPosition.model = values.breakPositions
        breakPosition.currentIndex = values.breakPositionIndex
        allowSplitParagraph = values.allowSplitParagraph
        keepWithNextParagraph = values.keepWithNextParagraph
        orphanControl = values.orphanControl
        widowControl = values.widowControl
        tabPositions.currentIndex = values.tabStops && values.tabStops.positions.length > 0 ? 0 : -1
        pageTabs.currentIndex = 0
    }
    function lineSpacingValuesChanged() {
        if (editAbsolute)
            return lineSpacing.currentIndex !== data.lineSpacingIndex ||
                   absoluteValue !== absoluteSpacing.hundredths
        if (!editProportional)
            return lineSpacing.currentIndex !== data.lineSpacingIndex
        const preset = [100, 115, 150, 200].indexOf(percentSpacing.value)
        return preset >= 0 ? preset !== data.lineSpacingIndex
                           : data.lineSpacingIndex !== 4 ||
                             percentSpacing.value !== proportionalSpacing.percent
    }
    function valuesChanged() {
        return beforeText.value !== Math.round(data.beforeText * 100) ||
                afterText.value !== Math.round(data.afterText * 100) ||
                firstLine.value !== Math.round(data.firstLine * 100) ||
                aboveParagraph.value !== Math.round(data.aboveParagraph * 100) ||
                belowParagraph.value !== Math.round(data.belowParagraph * 100) ||
                lineSpacingValuesChanged() ||
                alignmentIndex !== data.alignmentIndex ||
                hyphenateAutomatically !== data.hyphenateAutomatically ||
                breakEnabled !== data.breakEnabled ||
                breakType.currentIndex !== data.breakTypeIndex ||
                breakPosition.currentIndex !== data.breakPositionIndex ||
                allowSplitParagraph !== data.allowSplitParagraph ||
                keepWithNextParagraph !== data.keepWithNextParagraph ||
                orphanControl !== data.orphanControl ||
                widowControl !== data.widowControl
    }
    function submit() {
        if (!applyButton.enabled) return
        problem = ""
        if (pendingTabDeletion > 0) {
            waiting = session.removeParagraphTabStop(
                        pendingTabDeletion, requestEpoch,
                        requestContextGeneration, preparationTicket)
            if (!waiting) problem = session.paragraphIndentsError
            return
        }
        if (tabAdditionPending) {
            waiting = session.addParagraphTabStop(
                        tabPositionHundredths, requestEpoch,
                        requestContextGeneration, preparationTicket)
            if (!waiting) problem = session.paragraphIndentsError
            return
        }
        waiting = session.updateParagraphIndentsAndSpacing(
                    beforeText.value / 100.0,
                    afterText.value / 100.0,
                    firstLine.value / 100.0,
                    aboveParagraph.value / 100.0,
                    belowParagraph.value / 100.0,
                    lineSpacing.currentIndex,
                    alignmentIndex,
                    hyphenateAutomatically,
                    breakEnabled,
                    breakType.currentIndex,
                    breakPosition.currentIndex,
                    allowSplitParagraph,
                    keepWithNextParagraph,
                    orphanControl,
                    widowControl,
                    requestEpoch, requestContextGeneration,
                    preparationTicket, editProportional ? percentSpacing.value : 0,
                    editAbsolute ? absoluteValue : -1)
        if (!waiting) problem = session.paragraphIndentsError
    }
    onOpened: Qt.callLater(function() {
        if (!dialog.visible || dialog.waiting || !dialog.preparationTicket ||
                pageTabs.currentIndex !== 0)
            return
        beforeText.focus = true
        beforeText.forceActiveFocus(Qt.TabFocusReason)
    })
    onClosed: {
        waiting = false
        preparationTicket = 0
        data = ({})
        alignmentIndex = -1
        hyphenateAutomatically = false
        breakEnabled = false
        breakType.model = []
        breakPosition.model = []
        allowSplitParagraph = false
        keepWithNextParagraph = false
        orphanControl = false
        widowControl = false
        lineSpacing.model = []
        pendingTabDeletion = 0
        tabPositions.currentIndex = -1
        tabPosition.clear()
        pageTabs.currentIndex = 0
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

    component ParagraphSpinBox: SpinBox {
        required property Item tabTarget
        required property Item backtabTarget
        editable: true
        stepSize: 2
        focusPolicy: Qt.StrongFocus
        Accessible.role: Accessible.SpinBox
        textFromValue: function(current) {
            return qsTr("%1 in").arg((current / 100.0).toFixed(2))
        }
        valueFromText: function(text) {
            const parsed = Number.fromLocaleString(
                             Qt.locale(), text.replace(/[^0-9+\-.,]/g, ""))
            return isNaN(parsed) ? value : Math.round(parsed * 100)
        }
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
        Flickable {
            id: tabsViewport
            objectName: "paragraphFormatTabsViewport"
            visible: dialog.preparationTicket > 0
            Layout.fillWidth: true
            Layout.preferredHeight: pageTabs.implicitHeight
            contentWidth: Math.max(width, pageTabs.implicitWidth)
            contentHeight: pageTabs.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }
            TabBar {
                id: pageTabs
                width: Math.max(parent.width, implicitWidth)
                Repeater {
                    model: dialog.pageLabels
                    TabButton {
                        required property int index
                        required property string modelData
                        objectName: index === 0 ?
                                        "paragraphFormatTabIndentsSpacing" :
                                    index === 1 ?
                                        "paragraphFormatTabAlignment" :
                                    index === 2 ?
                                        "paragraphFormatTabTextFlow" :
                                    index === 5 ?
                                        "paragraphFormatTabTabs" :
                                        "paragraphFormatTabUnavailable-" + index
                        width: implicitWidth
                        // AbstractButton treats '&' as a mnemonic marker.
                        // Preserve the native LibreOffice label for semantics
                        // while escaping it only for the rendered button text.
                        text: modelData.replace(/&/g, "&&")
                        enabled: !dialog.waiting &&
                                 (index <= 2 ||
                                  (index === 5 && dialog.tabStops !== null))
                        KeyNavigation.tab: index === 5 ? tabPosition : null
                        Accessible.name: modelData
                    }
                }
            }
        }
        GridLayout {
            Layout.fillWidth: true
            visible: pageTabs.currentIndex === 0
            columns: 2
            columnSpacing: LmTheme.pageMargin
            rowSpacing: LmTheme.spacing

            Label {
                Layout.columnSpan: 2
                text: qsTr("Indent")
                font.bold: true
            }
            Text { text: qsTr("Before text"); color: LmTheme.text }
            ParagraphSpinBox {
                id: beforeText
                objectName: "paragraphIndentBeforeText"
                Layout.fillWidth: true
                enabled: !dialog.waiting && dialog.preparationTicket > 0
                Accessible.name: qsTr("Before text indent")
                Accessible.description: qsTr("Distance between the left page margin and the paragraph")
                tabTarget: afterText
                backtabTarget: cancelButton
            }
            Text { text: qsTr("After text"); color: LmTheme.text }
            ParagraphSpinBox {
                id: afterText
                objectName: "paragraphIndentAfterText"
                Layout.fillWidth: true
                enabled: !dialog.waiting && dialog.preparationTicket > 0
                Accessible.name: qsTr("After text indent")
                Accessible.description: qsTr("Distance between the right page margin and the paragraph")
                tabTarget: firstLine
                backtabTarget: beforeText
            }
            Text { text: qsTr("First line"); color: LmTheme.text }
            ParagraphSpinBox {
                id: firstLine
                objectName: "paragraphIndentFirstLine"
                Layout.fillWidth: true
                enabled: !dialog.waiting && dialog.preparationTicket > 0
                Accessible.name: qsTr("First line indent")
                Accessible.description: qsTr("Additional indent for the first line of the paragraph")
                tabTarget: aboveParagraph
                backtabTarget: afterText
            }

            Label {
                Layout.columnSpan: 2
                Layout.topMargin: LmTheme.spacing
                text: qsTr("Spacing")
                font.bold: true
            }
            Text { text: qsTr("Above paragraph"); color: LmTheme.text }
            ParagraphSpinBox {
                id: aboveParagraph
                objectName: "paragraphSpacingAbove"
                Layout.fillWidth: true
                enabled: !dialog.waiting && dialog.preparationTicket > 0
                Accessible.name: qsTr("Above paragraph spacing")
                tabTarget: belowParagraph
                backtabTarget: firstLine
            }
            Text { text: qsTr("Below paragraph"); color: LmTheme.text }
            ParagraphSpinBox {
                id: belowParagraph
                objectName: "paragraphSpacingBelow"
                Layout.fillWidth: true
                enabled: !dialog.waiting && dialog.preparationTicket > 0
                Accessible.name: qsTr("Below paragraph spacing")
                tabTarget: lineSpacing
                backtabTarget: aboveParagraph
            }

            Label {
                Layout.columnSpan: 2
                Layout.topMargin: LmTheme.spacing
                text: qsTr("Line Spacing")
                font.bold: true
            }
            Text { text: qsTr("Line spacing"); color: LmTheme.text }
            GridLayout {
                Layout.fillWidth: true
                columns: dialog.width < 540 ? 1 : 3
                columnSpacing: LmTheme.spacing
                rowSpacing: LmTheme.spacing / 2
                ComboBox {
                    id: lineSpacing
                    objectName: "paragraphLineSpacing"
                    Layout.fillWidth: true
                    enabled: !dialog.waiting && dialog.preparationTicket > 0
                    focusPolicy: Qt.StrongFocus
                    Accessible.role: Accessible.ComboBox
                    Accessible.name: qsTr("Line spacing")
                    delegate: ItemDelegate {
                        required property int index
                        required property string modelData
                        width: lineSpacing.width
                        text: modelData
                        enabled: index <= 3 ||
                                 (index === 4 && dialog.proportionalSpacing !== null) ||
                                 ((index === 5 || index === 7) && dialog.absoluteSpacing !== null) ||
                                 index === dialog.data.lineSpacingIndex
                        highlighted: lineSpacing.highlightedIndex === index
                    }
                    Keys.priority: Keys.BeforeItem
                    Keys.onTabPressed: function(event) {
                        if (event.modifiers & Qt.ShiftModifier)
                            belowParagraph.forceActiveFocus(Qt.BacktabFocusReason)
                        else if (dialog.editProportional)
                            percentSpacing.forceActiveFocus(Qt.TabFocusReason)
                        else if (dialog.editAbsolute)
                            absoluteEditor.forceActiveFocus(Qt.TabFocusReason)
                        else
                            applyButton.forceActiveFocus(Qt.TabFocusReason)
                        event.accepted = true
                    }
                    Keys.onBacktabPressed: function(event) {
                        belowParagraph.forceActiveFocus(Qt.BacktabFocusReason)
                        event.accepted = true
                    }
                }
                Label {
                    visible: dialog.editProportional || dialog.editAbsolute
                    text: dialog.editAbsolute ? dialog.absoluteSpacing.label
                        : dialog.proportionalSpacing ? dialog.proportionalSpacing.label : ""
                }
                SpinBox {
                    id: percentSpacing
                    objectName: "paragraphLineSpacingPercent"
                    visible: dialog.editProportional
                    enabled: !dialog.waiting && dialog.preparationTicket > 0
                    editable: true
                    live: true
                    focusPolicy: Qt.StrongFocus
                    Accessible.name: qsTr("Proportional line spacing percentage")
                    KeyNavigation.tab: applyButton.enabled ? applyButton : cancelButton
                    KeyNavigation.backtab: lineSpacing
                    textFromValue: function(value, locale) {
                        return qsTr("%1%").arg(Number(value).toLocaleString(locale, 'f', 0))
                    }
                    valueFromText: function(text, locale) {
                        const parsed = Number.fromLocaleString(locale, text.replace("%", ""))
                        return isNaN(parsed) ? value : parsed
                    }
                }
                RowLayout {
                    visible: dialog.editAbsolute
                    Layout.fillWidth: true
                    SpinBox {
                        id: absoluteLength
                        objectName: "paragraphLineSpacingLength"
                        Layout.fillWidth: true
                        enabled: !dialog.waiting && dialog.preparationTicket > 0
                        editable: true
                        focusPolicy: Qt.StrongFocus
                        Accessible.name: qsTr("Line spacing in inches")
                        KeyNavigation.tab: applyButton.enabled ? applyButton : cancelButton
                        KeyNavigation.backtab: lineSpacing
                        textFromValue: (value, locale) => Number(value / 100).toLocaleString(locale, "f", 2)
                        valueFromText: (text, locale) => {
                            const amount = Number.fromLocaleString(locale, text)
                            return isFinite(amount) ? Math.round(amount * 100) : -1
                        }
                        validator: DoubleValidator {
                            locale: absoluteLength.locale.name
                            notation: DoubleValidator.StandardNotation
                            decimals: 2
                            bottom: absoluteLength.from / 100.0
                            top: absoluteLength.to / 100.0
                        }
                        contentItem: TextInput {
                            id: absoluteEditor
                            text: absoluteLength.displayText
                            font: absoluteLength.font
                            validator: absoluteLength.validator
                            inputMethodHints: Qt.ImhFormattedNumbersOnly
                            horizontalAlignment: TextInput.AlignHCenter
                            verticalAlignment: TextInput.AlignVCenter
                            selectByMouse: true
                            Accessible.name: qsTr("Line spacing in inches")
                            KeyNavigation.tab: applyButton.enabled ? applyButton : cancelButton
                            KeyNavigation.backtab: lineSpacing
                        }
                    }
                    Text {
                        text: "″"
                        color: LmTheme.text
                        Accessible.ignored: true
                    }
                }
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            visible: pageTabs.currentIndex === 1
            spacing: LmTheme.spacing

            Label {
                objectName: "paragraphAlignmentOptionsLabel"
                text: qsTr("Options")
                font.bold: true
            }
            ButtonGroup { id: alignmentGroup }
            Repeater {
                id: alignmentRepeater
                model: dialog.data.alignmentLabels || []
                RadioButton {
                    required property int index
                    required property string modelData
                    readonly property string renderedLabel:
                        modelData.replace(/~/g, "").replace(/&/g, "&&")
                    objectName: ["paragraphAlignmentLeft",
                                 "paragraphAlignmentRight",
                                 "paragraphAlignmentCenter",
                                 "paragraphAlignmentJustified"][index]
                    text: renderedLabel
                    checked: dialog.alignmentIndex === index
                    enabled: !dialog.waiting && dialog.preparationTicket > 0
                    focusPolicy: Qt.StrongFocus
                    ButtonGroup.group: alignmentGroup
                    Accessible.name: modelData.replace(/~/g, "").replace(/&/g, "")
                    Accessible.description: qsTr("Paragraph alignment option")
                    KeyNavigation.tab: index < 3
                                       ? alignmentRepeater.itemAt(index + 1)
                                       : applyButton
                    KeyNavigation.backtab: index > 0
                                           ? alignmentRepeater.itemAt(index - 1)
                                           : cancelButton
                    onClicked: dialog.alignmentIndex = index
                }
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            visible: pageTabs.currentIndex === 2
            spacing: LmTheme.spacing

            Label {
                objectName: "paragraphHyphenationLabel"
                text: (dialog.data.hyphenationSectionLabel || "")
                      .replace(/~/g, "").replace(/&/g, "&&")
                font.bold: true
                Accessible.name: (dialog.data.hyphenationSectionLabel || "")
                                 .replace(/~/g, "").replace(/&/g, "")
            }
            CheckBox {
                id: hyphenateAutomaticallyControl
                objectName: "paragraphHyphenateAutomatically"
                text: (dialog.data.hyphenateAutomaticallyLabel || "")
                      .replace(/~/g, "").replace(/&/g, "&&")
                checked: dialog.hyphenateAutomatically
                enabled: !dialog.waiting && dialog.preparationTicket > 0
                focusPolicy: Qt.StrongFocus
                Accessible.name: (dialog.data.hyphenateAutomaticallyLabel || "")
                                 .replace(/~/g, "").replace(/&/g, "")
                Accessible.description: qsTr("Paragraph text flow option")
                KeyNavigation.tab: textFlowInsertBreak
                KeyNavigation.backtab: cancelButton
                onClicked: dialog.hyphenateAutomatically = checked
            }
            Label {
                objectName: "paragraphBreaksLabel"
                text: (dialog.data.breakSectionLabel || "")
                      .replace(/~/g, "").replace(/&/g, "&&")
                font.bold: true
                Accessible.name: (dialog.data.breakSectionLabel || "")
                                 .replace(/~/g, "").replace(/&/g, "")
            }
            CheckBox {
                id: textFlowInsertBreak
                objectName: "paragraphBreakInsert"
                text: (dialog.data.breakInsertLabel || "")
                      .replace(/~/g, "").replace(/&/g, "&&")
                checked: dialog.breakEnabled
                enabled: !dialog.waiting && dialog.preparationTicket > 0
                focusPolicy: Qt.StrongFocus
                Accessible.name: (dialog.data.breakInsertLabel || "")
                                 .replace(/~/g, "").replace(/&/g, "")
                Accessible.description: qsTr("Paragraph text flow option")
                KeyNavigation.tab: dialog.breakEnabled
                                   ? breakType : textFlowAllowSplit
                KeyNavigation.backtab: hyphenateAutomaticallyControl
                onClicked: dialog.breakEnabled = checked
            }
            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: LmTheme.pageMargin
                rowSpacing: LmTheme.spacing

                Label {
                    text: (dialog.data.breakTypeLabel || "")
                          .replace(/~/g, "").replace(/&/g, "&&")
                    color: breakType.enabled ? LmTheme.text : LmTheme.muted
                }
                ComboBox {
                    id: breakType
                    objectName: "paragraphBreakType"
                    Layout.fillWidth: true
                    enabled: !dialog.waiting && dialog.preparationTicket > 0 &&
                             dialog.breakEnabled
                    focusPolicy: Qt.StrongFocus
                    Accessible.role: Accessible.ComboBox
                    Accessible.name: (dialog.data.breakTypeLabel || "")
                                     .replace(/~/g, "").replace(/&/g, "")
                    Accessible.description: qsTr("Paragraph text flow option")
                    delegate: ItemDelegate {
                        required property int index
                        required property string modelData
                        width: breakType.width
                        text: modelData
                        highlighted: breakType.highlightedIndex === index
                    }
                    Keys.priority: Keys.BeforeItem
                    Keys.onTabPressed: function(event) {
                        if (event.modifiers & Qt.ShiftModifier)
                            textFlowInsertBreak.forceActiveFocus(Qt.BacktabFocusReason)
                        else
                            breakPosition.forceActiveFocus(Qt.TabFocusReason)
                        event.accepted = true
                    }
                    Keys.onBacktabPressed: function(event) {
                        textFlowInsertBreak.forceActiveFocus(Qt.BacktabFocusReason)
                        event.accepted = true
                    }
                }
                Label {
                    text: (dialog.data.breakPositionLabel || "")
                          .replace(/~/g, "").replace(/&/g, "&&")
                    color: breakPosition.enabled ? LmTheme.text : LmTheme.muted
                }
                ComboBox {
                    id: breakPosition
                    objectName: "paragraphBreakPosition"
                    Layout.fillWidth: true
                    enabled: !dialog.waiting && dialog.preparationTicket > 0 &&
                             dialog.breakEnabled
                    focusPolicy: Qt.StrongFocus
                    Accessible.role: Accessible.ComboBox
                    Accessible.name: (dialog.data.breakPositionLabel || "")
                                     .replace(/~/g, "").replace(/&/g, "")
                    Accessible.description: qsTr("Paragraph text flow option")
                    delegate: ItemDelegate {
                        required property int index
                        required property string modelData
                        width: breakPosition.width
                        text: modelData
                        highlighted: breakPosition.highlightedIndex === index
                    }
                    Keys.priority: Keys.BeforeItem
                    Keys.onTabPressed: function(event) {
                        if (event.modifiers & Qt.ShiftModifier)
                            breakType.forceActiveFocus(Qt.BacktabFocusReason)
                        else
                            textFlowAllowSplit.forceActiveFocus(Qt.TabFocusReason)
                        event.accepted = true
                    }
                    Keys.onBacktabPressed: function(event) {
                        breakType.forceActiveFocus(Qt.BacktabFocusReason)
                        event.accepted = true
                    }
                }
            }
            Label {
                objectName: "paragraphTextFlowOptionsLabel"
                text: (dialog.data.textFlowSectionLabel || "")
                      .replace(/~/g, "").replace(/&/g, "&&")
                font.bold: true
                Accessible.name: (dialog.data.textFlowSectionLabel || "")
                                 .replace(/~/g, "").replace(/&/g, "")
            }
            CheckBox {
                id: textFlowAllowSplit
                objectName: "paragraphTextFlowAllowSplit"
                text: ((dialog.data.textFlowLabels || [])[0] || "")
                      .replace(/~/g, "").replace(/&/g, "&&")
                checked: dialog.allowSplitParagraph
                enabled: !dialog.waiting && dialog.preparationTicket > 0
                focusPolicy: Qt.StrongFocus
                Accessible.name: ((dialog.data.textFlowLabels || [])[0] || "")
                                 .replace(/~/g, "").replace(/&/g, "")
                Accessible.description: qsTr("Paragraph text flow option")
                KeyNavigation.tab: textFlowKeepNext
                KeyNavigation.backtab: dialog.breakEnabled
                                       ? breakPosition : textFlowInsertBreak
                onClicked: dialog.allowSplitParagraph = checked
            }
            CheckBox {
                id: textFlowKeepNext
                objectName: "paragraphTextFlowKeepNext"
                text: ((dialog.data.textFlowLabels || [])[1] || "")
                      .replace(/~/g, "").replace(/&/g, "&&")
                checked: dialog.keepWithNextParagraph
                enabled: !dialog.waiting && dialog.preparationTicket > 0
                focusPolicy: Qt.StrongFocus
                Accessible.name: ((dialog.data.textFlowLabels || [])[1] || "")
                                 .replace(/~/g, "").replace(/&/g, "")
                Accessible.description: qsTr("Paragraph text flow option")
                KeyNavigation.tab: textFlowOrphan
                KeyNavigation.backtab: textFlowAllowSplit
                onClicked: dialog.keepWithNextParagraph = checked
            }
            CheckBox {
                id: textFlowOrphan
                objectName: "paragraphTextFlowOrphan"
                text: ((dialog.data.textFlowLabels || [])[2] || "")
                      .replace(/~/g, "").replace(/&/g, "&&")
                checked: dialog.orphanControl
                enabled: !dialog.waiting && dialog.preparationTicket > 0 &&
                         dialog.allowSplitParagraph
                focusPolicy: Qt.StrongFocus
                Accessible.name: ((dialog.data.textFlowLabels || [])[2] || "")
                                 .replace(/~/g, "").replace(/&/g, "")
                Accessible.description: qsTr("Paragraph text flow option")
                KeyNavigation.tab: textFlowWidow
                KeyNavigation.backtab: textFlowKeepNext
                onClicked: dialog.orphanControl = checked
            }
            CheckBox {
                id: textFlowWidow
                objectName: "paragraphTextFlowWidow"
                text: ((dialog.data.textFlowLabels || [])[3] || "")
                      .replace(/~/g, "").replace(/&/g, "&&")
                checked: dialog.widowControl
                enabled: !dialog.waiting && dialog.preparationTicket > 0 &&
                         dialog.allowSplitParagraph
                focusPolicy: Qt.StrongFocus
                Accessible.name: ((dialog.data.textFlowLabels || [])[3] || "")
                                 .replace(/~/g, "").replace(/&/g, "")
                Accessible.description: qsTr("Paragraph text flow option")
                KeyNavigation.tab: applyButton
                KeyNavigation.backtab: textFlowOrphan
                onClicked: dialog.widowControl = checked
            }
        }
        ColumnLayout {
            id: tabsPage
            readonly property real positionWidth: Math.min(width, 244)
            Layout.fillWidth: true
            visible: pageTabs.currentIndex === 5 && dialog.tabStops !== null
            spacing: LmTheme.spacing
            Text {
                text: dialog.tabStops ? dialog.tabStops.positionLabel : ""
                color: LmTheme.text
            }
            TextField {
                id: tabPosition
                objectName: "paragraphTabPosition"
                Layout.fillWidth: true
                Layout.maximumWidth: tabsPage.positionWidth
                enabled: !dialog.waiting && dialog.preparationTicket > 0 && dialog.pendingTabDeletion === 0
                focusPolicy: Qt.StrongFocus
                inputMethodHints: Qt.ImhFormattedNumbersOnly
                maximumLength: 6
                validator: RegularExpressionValidator {
                    regularExpression: /[0-9]{1,3}([.,][0-9]{1,2})?/
                }
                Accessible.name: dialog.tabStops ? dialog.tabStops.positionLabel : ""
                Accessible.description: qsTr("New tab stop in inches")
                KeyNavigation.tab: applyButton.enabled ? applyButton :
                    tabPositions.count > 0 && tabDelete.visible ? tabPositions : cancelButton
                KeyNavigation.backtab: pageTabs.currentItem
                onAccepted: if (applyButton.enabled) dialog.submit()
            }
            Text {
                Layout.fillWidth: true
                text: qsTr("Enter a new left tab stop in inches, then choose OK.")
                color: LmTheme.text
                wrapMode: Text.WordWrap
            }
            Text {
                Layout.fillWidth: true
                visible: dialog.tabAdditionPending && !dialog.tabPositionValid
                text: qsTr("Enter a position not already used, up to %1 in.")
                      .arg(dialog.tabStops
                           ? (dialog.tabStops.maximumHundredths / 100.0).toFixed(2) : "")
                color: LmTheme.error
                wrapMode: Text.WordWrap
                Accessible.name: text
            }
            Label {
                visible: tabPositions.count > 0
                text: qsTr("Existing tab stops")
            }
            RowLayout {
                Layout.fillWidth: true
                visible: tabPositions.count > 0
                ListView {
                    id: tabPositions
                    objectName: "paragraphTabPositions"
                    Layout.fillWidth: true
                    Layout.maximumWidth: tabsPage.positionWidth
                    Layout.preferredHeight: Math.min(contentHeight, LmTheme.controlHeight * 3)
                    clip: true
                    model: dialog.visibleTabStops
                    currentIndex: -1
                    activeFocusOnTab: tabDelete.visible
                    Accessible.role: Accessible.List
                    Accessible.name: qsTr("Existing tab stops")
                    KeyNavigation.tab: tabDelete.enabled ? tabDelete : cancelButton
                    KeyNavigation.backtab: tabPosition
                    onActiveFocusChanged: {
                        if (activeFocus && currentIndex < 0 && count > 0)
                            currentIndex = 0
                    }
                    delegate: ItemDelegate {
                        required property int index
                        required property int modelData
                        objectName: "paragraphTabStop-" + modelData
                        width: tabPositions.width
                        highlighted: tabPositions.currentIndex === index
                        text: qsTr("%1 in").arg((modelData / 100.0).toFixed(2))
                        Accessible.role: Accessible.ListItem
                        Accessible.name: text
                        Accessible.selected: highlighted
                        onClicked: {
                            tabPositions.currentIndex = index
                            tabPositions.forceActiveFocus(Qt.MouseFocusReason)
                        }
                    }
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                }
                LmButton {
                    id: tabDelete
                    objectName: "paragraphTabDelete"
                    Layout.alignment: Qt.AlignTop
                    visible: dialog.tabStops !== null && !!dialog.tabStops.removeLabel
                    enabled: !dialog.waiting && dialog.preparationTicket > 0 &&
                        tabPositions.currentIndex >= 0 && !dialog.tabEditPending &&
                        !dialog.valuesChanged()
                    text: visible ? dialog.tabStops.removeLabel.replace("~", "") : ""
                    Accessible.name: text
                    KeyNavigation.tab: applyButton.enabled ? applyButton : cancelButton
                    KeyNavigation.backtab: tabPositions
                    onClicked: {
                        dialog.pendingTabDeletion =
                            dialog.visibleTabStops[tabPositions.currentIndex]
                        applyButton.forceActiveFocus(Qt.TabFocusReason)
                    }
                }
                Item { Layout.fillWidth: true }
            }
        }
        Text {
            Layout.fillWidth: true
            visible: dialog.tabEditPending && dialog.valuesChanged()
            text: dialog.pendingTabDeletion > 0
                ? qsTr("Apply the tab stop deletion separately from other paragraph changes.")
                : qsTr("Apply the new tab stop separately from other paragraph changes.")
            wrapMode: Text.WordWrap
            color: LmTheme.error
            Accessible.name: text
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
                         (!dialog.editProportional || !percentSpacing.inputMethodComposing) &&
                         dialog.absoluteInputValid &&
                         (dialog.tabEditPending
                            ? (dialog.pendingTabDeletion > 0 || dialog.tabPositionValid) && !dialog.valuesChanged()
                            : dialog.valuesChanged()) &&
                         dialog.requestEpoch === dialog.session.documentEpoch &&
                         dialog.requestContextGeneration ===
                             dialog.session.textContextGeneration &&
                         dialog.session.paragraphIndentsAvailable
                KeyNavigation.tab: cancelButton
                KeyNavigation.backtab: pageTabs.currentIndex === 1
                                       ? alignmentRepeater.itemAt(3)
                                       : pageTabs.currentIndex === 2
                                         ? textFlowWidow
                                         : pageTabs.currentIndex === 5
                                           ? tabPosition
                                           : dialog.editProportional
                                             ? percentSpacing : lineSpacing
                Accessible.name: qsTr("Apply paragraph formatting")
                Accessible.description: qsTr("Apply these paragraph formatting values")
                Keys.onReturnPressed: event => { if (!event.isAutoRepeat) click() }
                Keys.onEnterPressed: event => { if (!event.isAutoRepeat) click() }
                onClicked: dialog.submit()
            }
            LmButton {
                id: cancelButton
                objectName: "paragraphIndentCancel"
                text: qsTr("Cancel")
                enabled: !dialog.waiting
                KeyNavigation.tab: pageTabs.currentIndex === 1
                                   ? alignmentRepeater.itemAt(0)
                                   : pageTabs.currentIndex === 2
                                     ? hyphenateAutomaticallyControl
                                     : pageTabs.currentIndex === 5
                                       ? tabPosition : beforeText
                KeyNavigation.backtab: applyButton
                Accessible.name: text
                onClicked: dialog.close()
            }
        }
    }
}

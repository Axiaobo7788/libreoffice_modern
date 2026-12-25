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
    property var pageLabels: []
    property string problem: ""
    readonly property bool basicMode: data.basicMode === true
    readonly property string sizeValidationError: fontSize.sizeInputValid ? ""
        : qsTranslate("LmFontSelector", "Enter 2–999.9 points, with at most one decimal.")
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
        // Reuse identical native tabs between invocations. Recreating the
        // delegates lets the tab bar restore a stale item during popup focus.
        const labels = values.basicMode
            ? [qsTr("Font"), qsTr("Font Effects"), qsTr("Position"),
               qsTr("Asian Layout")]
            : Array.from(values.tabLabels)
        if (pageLabels.length !== labels.length ||
                !pageLabels.every((label, index) => label === labels[index]))
            pageLabels = labels
        fontName.model = values.fontNames
        fontStyle.model = values.basicMode
            ? [qsTr("Regular"), qsTr("Bold"), qsTr("Italic"),
               qsTr("Bold Italic")]
            : values.fontStyles
        fontSize.model = values.fontSizes
        fontSize.currentIndex = values.fontSizeIndex
        sizeEditor.text = values.fontSize
        fontStyle.currentIndex = values.fontStyleIndex
        fontName.currentIndex = values.fontNameIndex
        if (values.basicMode) {
            caseEffect.model = []
            relief.model = []
            overline.model = []
            strikeout.model = []
            underline.model = []
            startBracket.model = []
            endBracket.model = []
            outline.checked = false
            shadow.checked = false
            hidden.checked = false
            individualWords.checked = false
            normalPosition.checked = true
            rotation0.checked = true
            pairKerning.checked = false
            noHyphenation.checked = false
            twoLines.checked = false
            startBracket.currentIndex = -1
            endBracket.currentIndex = -1
        } else {
            caseEffect.model = values.caseEffects
            relief.model = values.reliefs
            overline.model = values.overlines
            strikeout.model = values.strikeouts
            underline.model = values.underlines
            caseEffect.currentIndex = values.caseEffectIndex
            relief.currentIndex = values.reliefIndex
            overline.currentIndex = values.overlineIndex
            strikeout.currentIndex = values.strikeoutIndex
            underline.currentIndex = values.underlineIndex
            outline.checked = values.outline
            shadow.checked = values.shadow
            hidden.checked = values.hidden
            individualWords.checked = values.individualWords
            normalPosition.checked = values.positionModeIndex === 0
            superscriptPosition.checked = values.positionModeIndex === 1
            subscriptPosition.checked = values.positionModeIndex === 2
            rotation0.checked = values.rotationIndex === 0
            rotation90.checked = values.rotationIndex === 1
            rotation270.checked = values.rotationIndex === 2
            pairKerning.checked = values.pairKerning
            noHyphenation.checked = values.noHyphenation
            startBracket.model = values.startBrackets
            endBracket.model = values.endBrackets
            startBracket.currentIndex = values.startBracketIndex
            endBracket.currentIndex = values.endBracketIndex
            twoLines.checked = values.twoLines
        }
        pageTabs.currentIndex = 0
        // Set the initial field before showing the prepared popup so a
        // deferred reset cannot take back focus after the first Tab.
        fontSize.focus = false
        fontStyle.focus = false
        caseEffect.focus = false
        relief.focus = false
        overline.focus = false
        strikeout.focus = false
        underline.focus = false
        fontName.focus = true
    }
    function valuesChanged() {
        const basicsChanged = fontName.currentIndex !== data.fontNameIndex ||
                fontStyle.currentIndex !== data.fontStyleIndex ||
                !fontSize.unchanged
        if (basicMode) return basicsChanged
        return basicsChanged ||
                caseEffect.currentIndex !== data.caseEffectIndex ||
                relief.currentIndex !== data.reliefIndex ||
                overline.currentIndex !== data.overlineIndex ||
                strikeout.currentIndex !== data.strikeoutIndex ||
                underline.currentIndex !== data.underlineIndex ||
                outline.checked !== data.outline ||
                shadow.checked !== data.shadow ||
                hidden.checked !== data.hidden ||
                individualWords.checked !== data.individualWords ||
                positionModeIndex() !== data.positionModeIndex ||
                rotationIndex() !== data.rotationIndex ||
                pairKerning.checked !== data.pairKerning ||
                noHyphenation.checked !== data.noHyphenation ||
                twoLines.checked !== data.twoLines ||
                startBracket.currentIndex !== data.startBracketIndex ||
                endBracket.currentIndex !== data.endBracketIndex
    }
    function lineEffectsActive() {
        return overline.currentIndex > 0 || strikeout.currentIndex > 0 ||
                underline.currentIndex > 0
    }
    function positionModeIndex() {
        return superscriptPosition.checked ? 1 :
               (subscriptPosition.checked ? 2 : 0)
    }
    function rotationIndex() {
        return rotation90.checked ? 1 : (rotation270.checked ? 2 : 0)
    }
    function moveRadioFocus(from, to, reason) {
        from.focus = false
        to.focus = true
        Qt.callLater(function() {
            if (dialog.visible)
                to.forceActiveFocus(reason)
        })
    }
    function firstPageControl() {
        return pageTabs.currentIndex === 0 ? fontName :
               (pageTabs.currentIndex === 1 ? caseEffect :
                (pageTabs.currentIndex === 2 ? normalPosition : twoLines))
    }
    function lastPageControl() {
        if (pageTabs.currentIndex === 0) return sizeEditor
        if (pageTabs.currentIndex === 1)
            return individualWords.enabled ? individualWords : underline
        if (pageTabs.currentIndex === 2) return noHyphenation
        return endBracket.enabled ? endBracket : twoLines
    }
    function focusCurrentPage() {
        if (!dialog.opened)
            return
        Qt.callLater(function() {
            if (!dialog.visible || dialog.waiting ||
                    dialog.preparationTicket <= 0) return
            if (pageTabs.currentIndex === 0)
                fontName.forceActiveFocus(Qt.TabFocusReason)
            else if (pageTabs.currentIndex === 1)
                caseEffect.forceActiveFocus(Qt.TabFocusReason)
            else if (pageTabs.currentIndex === 2) {
                normalPosition.focus = true
                normalPosition.forceActiveFocus(Qt.TabFocusReason)
                // GroupBox and ButtonGroup complete their focus restoration
                // after the tab's first deferred callback.
                Qt.callLater(function() {
                    if (dialog.visible && pageTabs.currentIndex === 2)
                        normalPosition.forceActiveFocus(Qt.TabFocusReason)
                })
            } else if (pageTabs.currentIndex === 3)
                twoLines.forceActiveFocus(Qt.TabFocusReason)
        })
    }
    function submit() {
        if (!applyButton.enabled) return
        problem = ""
        waiting = session.updateCharacterFormatWithAsianLayout(
                    fontName.currentIndex, fontStyle.currentIndex,
                    fontSize.unchanged ? dialog.data.fontSizeIndex : fontSize.entryIndex,
                    caseEffect.currentIndex,
                    relief.currentIndex, overline.currentIndex,
                    strikeout.currentIndex, underline.currentIndex,
                    outline.checked, shadow.checked, hidden.checked,
                    individualWords.checked, positionModeIndex(),
                    rotationIndex(), pairKerning.checked,
                    noHyphenation.checked, twoLines.checked,
                    startBracket.currentIndex, endBracket.currentIndex,
                    requestEpoch,
                    requestContextGeneration, preparationTicket,
                    fontSize.unchanged || fontSize.entryIndex >= 0 ? 0 : fontSize.typedTenths)
        if (!waiting) problem = session.characterFormatError
    }
    onOpened: {
        if (!waiting && preparationTicket && pageTabs.currentIndex === 0)
            fontName.forceActiveFocus(Qt.TabFocusReason)
    }
    onClosed: {
        waiting = false
        preparationTicket = 0
        data = ({})
        fontName.model = []
        fontStyle.model = []
        fontSize.model = []
        caseEffect.model = []
        relief.model = []
        overline.model = []
        strikeout.model = []
        underline.model = []
        startBracket.model = []
        endBracket.model = []
        pageTabs.currentIndex = 0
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
        Flickable {
            visible: dialog.preparationTicket > 0
            Layout.fillWidth: true
            Layout.preferredHeight: pageTabs.implicitHeight
            contentWidth: Math.max(width, pageTabs.implicitWidth)
            contentHeight: pageTabs.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.horizontal: ScrollBar {
                policy: ScrollBar.AsNeeded
            }
            TabBar {
                id: pageTabs
                width: Math.max(parent.width, implicitWidth)
                Repeater {
                    model: dialog.pageLabels
                    TabButton {
                        required property int index
                        required property string modelData
                        objectName: index === 0 ? "characterFormatTabFont" :
                                    index === 1 ? "characterFormatTabEffects" :
                                    index === 2 ? "characterFormatTabPosition" :
                                    index === 3 ? "characterFormatTabAsianLayout" :
                                                  "characterFormatTabUnavailable-" + index
                        width: implicitWidth
                        text: modelData
                        enabled: index < 4 && !dialog.waiting &&
                                 (!dialog.basicMode || index === 0)
                        Accessible.name: text
                        onClicked: dialog.focusCurrentPage()
                    }
                }
                onCurrentIndexChanged: dialog.focusCurrentPage()
            }
        }
        StackLayout {
            Layout.fillWidth: true
            currentIndex: pageTabs.currentIndex
            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: LmTheme.pageMargin
                rowSpacing: LmTheme.spacing
                Text { text: qsTr("Font"); color: LmTheme.text }
                FormatComboBox {
                    id: fontName
                    objectName: "characterFormatFontName"
                    enabled: !dialog.waiting && dialog.preparationTicket > 0
                    Accessible.name: qsTr("Font family")
                    Accessible.description: qsTr("Font family reported by Writer")
                    tabTarget: fontStyle
                    backtabTarget: cancelButton
                }
                Text { text: qsTr("Style"); color: LmTheme.text }
                FormatComboBox {
                    id: fontStyle
                    objectName: "characterFormatFontStyle"
                    enabled: !dialog.waiting && dialog.preparationTicket > 0
                    Accessible.name: qsTr("Font style")
                    Accessible.description: qsTr("Font style reported by Writer")
                    tabTarget: sizeEditor
                    backtabTarget: fontName
                }
                Text { text: qsTr("Size"); color: LmTheme.text }
                FormatComboBox {
                    id: fontSize
                    objectName: "characterFormatFontSize"
                    displayText: sizeEditor.text
                    readonly property bool unchanged: sizeEditor.text === (dialog.data.fontSize || "")
                        || (typedTenths > 0 && typedTenths === pointTenths(dialog.data.fontSize || ""))
                    readonly property int entryIndex: find(sizeEditor.text, Qt.MatchExactly)
                    readonly property int typedTenths: pointTenths(sizeEditor.text)
                    function pointTenths(value) {
                        const text = value.trim().replace(/ pt$/, "")
                        if (!/^[0-9]{1,3}(\.[0-9])?$/.test(text)) return 0
                        const points = Math.round(Number(text) * 10)
                        return points >= 20 && points <= 9999 ? points : 0
                    }
                    readonly property bool sizeInputValid: unchanged || entryIndex >= 0 || typedTenths > 0
                    enabled: !dialog.waiting && dialog.preparationTicket > 0
                    Accessible.name: qsTr("Font size")
                    Accessible.description: !sizeInputValid ? dialog.sizeValidationError
                        : dialog.data.fontSize
                            ? qsTr("Font size reported by Writer (%1)").arg(dialog.data.fontSize)
                            : qsTr("Font size reported by Writer")
                    tabTarget: applyButton
                    backtabTarget: fontStyle
                    onCurrentTextChanged: if (currentIndex >= 0) sizeEditor.text = currentText
                    // Keep typed point values exact. Qt's editable ComboBox would
                    // autocomplete a numeric prefix to a different preset.
                    contentItem: TextField {
                        id: sizeEditor
                        objectName: "characterFormatFontSizeEditor"
                        padding: 0
                        leftPadding: 6
                        font: fontSize.font
                        selectByMouse: true
                        background: null
                        Accessible.role: Accessible.EditableText
                        Accessible.editable: !readOnly
                        Accessible.name: fontSize.Accessible.name
                        Accessible.description: fontSize.Accessible.description
                        onTextEdited: fontSize.currentIndex = -1
                        onAccepted: dialog.submit()
                    }
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: LmTheme.spacing
                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: LmTheme.pageMargin
                    rowSpacing: LmTheme.spacing
                    Text { text: dialog.data.effectLabels ? dialog.data.effectLabels[0] : ""; color: LmTheme.text }
                    FormatComboBox {
                        id: caseEffect
                        objectName: "characterFormatCase"
                        enabled: !dialog.waiting && dialog.preparationTicket > 0
                        Accessible.name: dialog.data.effectLabels ? dialog.data.effectLabels[0] : ""
                        tabTarget: relief
                        backtabTarget: cancelButton
                    }
                    Text { text: dialog.data.effectLabels ? dialog.data.effectLabels[1] : ""; color: LmTheme.text }
                    FormatComboBox {
                        id: relief
                        objectName: "characterFormatRelief"
                        enabled: !dialog.waiting && dialog.preparationTicket > 0
                        Accessible.name: dialog.data.effectLabels ? dialog.data.effectLabels[1] : ""
                        tabTarget: outline
                        backtabTarget: caseEffect
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    CheckBox {
                        id: outline
                        objectName: "characterFormatOutline"
                        text: dialog.data.effectLabels ? dialog.data.effectLabels[2] : ""
                        enabled: !dialog.waiting && dialog.preparationTicket > 0
                        KeyNavigation.tab: shadow
                        KeyNavigation.backtab: relief
                        Accessible.name: text
                    }
                    CheckBox {
                        id: shadow
                        objectName: "characterFormatShadow"
                        text: dialog.data.effectLabels ? dialog.data.effectLabels[3] : ""
                        enabled: !dialog.waiting && dialog.preparationTicket > 0
                        KeyNavigation.tab: hidden
                        KeyNavigation.backtab: outline
                        Accessible.name: text
                    }
                    CheckBox {
                        id: hidden
                        objectName: "characterFormatHidden"
                        text: dialog.data.effectLabels ? dialog.data.effectLabels[4] : ""
                        enabled: !dialog.waiting && dialog.preparationTicket > 0
                        KeyNavigation.tab: overline
                        KeyNavigation.backtab: shadow
                        Accessible.name: text
                    }
                    Item { Layout.fillWidth: true }
                }
                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: LmTheme.pageMargin
                    rowSpacing: LmTheme.spacing
                    Text { text: dialog.data.effectLabels ? dialog.data.effectLabels[5] : ""; color: LmTheme.text }
                    FormatComboBox {
                        id: overline
                        objectName: "characterFormatOverline"
                        enabled: !dialog.waiting && dialog.preparationTicket > 0
                        Accessible.name: dialog.data.effectLabels ? dialog.data.effectLabels[5] : ""
                        tabTarget: strikeout
                        backtabTarget: hidden
                        onCurrentIndexChanged: if (!dialog.lineEffectsActive()) individualWords.checked = false
                    }
                    Text { text: dialog.data.effectLabels ? dialog.data.effectLabels[6] : ""; color: LmTheme.text }
                    FormatComboBox {
                        id: strikeout
                        objectName: "characterFormatStrikeout"
                        enabled: !dialog.waiting && dialog.preparationTicket > 0
                        Accessible.name: dialog.data.effectLabels ? dialog.data.effectLabels[6] : ""
                        tabTarget: underline
                        backtabTarget: overline
                        onCurrentIndexChanged: if (!dialog.lineEffectsActive()) individualWords.checked = false
                    }
                    Text { text: dialog.data.effectLabels ? dialog.data.effectLabels[7] : ""; color: LmTheme.text }
                    FormatComboBox {
                        id: underline
                        objectName: "characterFormatUnderline"
                        enabled: !dialog.waiting && dialog.preparationTicket > 0
                        Accessible.name: dialog.data.effectLabels ? dialog.data.effectLabels[7] : ""
                        tabTarget: individualWords.enabled ? individualWords : applyButton
                        backtabTarget: strikeout
                        onCurrentIndexChanged: if (!dialog.lineEffectsActive()) individualWords.checked = false
                    }
                }
                CheckBox {
                    id: individualWords
                    objectName: "characterFormatIndividualWords"
                    text: dialog.data.effectLabels ? dialog.data.effectLabels[8] : ""
                    enabled: !dialog.waiting && dialog.preparationTicket > 0 &&
                             dialog.lineEffectsActive()
                    KeyNavigation.tab: applyButton
                    KeyNavigation.backtab: underline
                    Accessible.name: text
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: LmTheme.spacing
                GroupBox {
                    Layout.fillWidth: true
                    title: dialog.data.positionLabels ? dialog.data.positionLabels[0] : ""
                    Accessible.name: title
                    RowLayout {
                        anchors.fill: parent
                        RadioButton {
                            id: normalPosition
                            objectName: "characterFormatPositionNormal"
                            text: dialog.data.positionModes ? dialog.data.positionModes[0] : ""
                            ButtonGroup.group: positionModeGroup
                            enabled: !dialog.waiting && dialog.preparationTicket > 0
                            Accessible.name: text
                            Keys.priority: Keys.BeforeItem
                            Keys.onRightPressed: function(event) {
                                superscriptPosition.checked = true
                                dialog.moveRadioFocus(normalPosition,
                                                      superscriptPosition,
                                                      Qt.TabFocusReason)
                                event.accepted = true
                            }
                        }
                        RadioButton {
                            id: superscriptPosition
                            objectName: "characterFormatPositionSuperscript"
                            text: dialog.data.positionModes ? dialog.data.positionModes[1] : ""
                            ButtonGroup.group: positionModeGroup
                            enabled: normalPosition.enabled
                            Accessible.name: text
                            Keys.priority: Keys.BeforeItem
                            Keys.onLeftPressed: function(event) {
                                normalPosition.checked = true
                                dialog.moveRadioFocus(superscriptPosition,
                                                      normalPosition,
                                                      Qt.BacktabFocusReason)
                                event.accepted = true
                            }
                            Keys.onRightPressed: function(event) {
                                subscriptPosition.checked = true
                                dialog.moveRadioFocus(superscriptPosition,
                                                      subscriptPosition,
                                                      Qt.TabFocusReason)
                                event.accepted = true
                            }
                        }
                        RadioButton {
                            id: subscriptPosition
                            objectName: "characterFormatPositionSubscript"
                            text: dialog.data.positionModes ? dialog.data.positionModes[2] : ""
                            ButtonGroup.group: positionModeGroup
                            enabled: normalPosition.enabled
                            Accessible.name: text
                            Keys.priority: Keys.BeforeItem
                            Keys.onLeftPressed: function(event) {
                                superscriptPosition.checked = true
                                dialog.moveRadioFocus(subscriptPosition,
                                                      superscriptPosition,
                                                      Qt.BacktabFocusReason)
                                event.accepted = true
                            }
                        }
                        Item { Layout.fillWidth: true }
                    }
                }
                ButtonGroup { id: positionModeGroup }
                GroupBox {
                    Layout.fillWidth: true
                    title: dialog.data.positionLabels ? dialog.data.positionLabels[3] : ""
                    Accessible.name: title
                    ColumnLayout {
                        anchors.fill: parent
                        RowLayout {
                            RadioButton {
                                id: rotation0
                                objectName: "characterFormatRotation0"
                                text: dialog.data.rotationModes ? dialog.data.rotationModes[0] : ""
                                ButtonGroup.group: rotationGroup
                                enabled: !dialog.waiting && dialog.preparationTicket > 0
                                Accessible.name: text
                                Keys.priority: Keys.BeforeItem
                                Keys.onRightPressed: function(event) {
                                    rotation90.checked = true
                                    dialog.moveRadioFocus(rotation0, rotation90,
                                                          Qt.TabFocusReason)
                                    event.accepted = true
                                }
                            }
                            RadioButton {
                                id: rotation90
                                objectName: "characterFormatRotation90"
                                text: dialog.data.rotationModes ? dialog.data.rotationModes[1] : ""
                                ButtonGroup.group: rotationGroup
                                enabled: rotation0.enabled
                                Accessible.name: text
                                Keys.priority: Keys.BeforeItem
                                Keys.onLeftPressed: function(event) {
                                    rotation0.checked = true
                                    dialog.moveRadioFocus(rotation90, rotation0,
                                                          Qt.BacktabFocusReason)
                                    event.accepted = true
                                }
                                Keys.onRightPressed: function(event) {
                                    rotation270.checked = true
                                    dialog.moveRadioFocus(rotation90, rotation270,
                                                          Qt.TabFocusReason)
                                    event.accepted = true
                                }
                            }
                            RadioButton {
                                id: rotation270
                                objectName: "characterFormatRotation270"
                                text: dialog.data.rotationModes ? dialog.data.rotationModes[2] : ""
                                ButtonGroup.group: rotationGroup
                                enabled: rotation0.enabled
                                Accessible.name: text
                                Keys.priority: Keys.BeforeItem
                                Keys.onLeftPressed: function(event) {
                                    rotation90.checked = true
                                    dialog.moveRadioFocus(rotation270, rotation90,
                                                          Qt.BacktabFocusReason)
                                    event.accepted = true
                                }
                            }
                            Item { Layout.fillWidth: true }
                        }
                        RowLayout {
                            Text {
                                text: dialog.data.positionLabels ? dialog.data.positionLabels[4] : ""
                                color: LmTheme.muted
                            }
                            TextField {
                                objectName: "characterFormatScaleWidth"
                                text: dialog.data.scaleWidthText || ""
                                readOnly: true
                                enabled: false
                                Accessible.name: dialog.data.positionLabels ? dialog.data.positionLabels[4] : ""
                            }
                            CheckBox {
                                text: dialog.data.positionLabels ? dialog.data.positionLabels[5] : ""
                                checked: dialog.data.fitToLine || false
                                enabled: false
                                Accessible.name: text
                            }
                            Item { Layout.fillWidth: true }
                        }
                    }
                }
                ButtonGroup { id: rotationGroup }
                GroupBox {
                    Layout.fillWidth: true
                    title: dialog.data.positionLabels ? dialog.data.positionLabels[6] : ""
                    Accessible.name: title
                    RowLayout {
                        anchors.fill: parent
                        Text {
                            text: dialog.data.positionLabels ? dialog.data.positionLabels[7] : ""
                            color: LmTheme.muted
                        }
                        TextField {
                            objectName: "characterFormatCharacterSpacing"
                            text: dialog.data.characterSpacingText || ""
                            readOnly: true
                            enabled: false
                            Accessible.name: dialog.data.positionLabels ? dialog.data.positionLabels[7] : ""
                        }
                        CheckBox {
                            id: pairKerning
                            objectName: "characterFormatPairKerning"
                            text: dialog.data.positionLabels ? dialog.data.positionLabels[8] : ""
                            enabled: !dialog.waiting && dialog.preparationTicket > 0
                            KeyNavigation.tab: noHyphenation
                            KeyNavigation.backtab: rotation270
                            Accessible.name: text
                        }
                        Item { Layout.fillWidth: true }
                    }
                }
                GroupBox {
                    Layout.fillWidth: true
                    title: dialog.data.positionLabels ? dialog.data.positionLabels[9] : ""
                    Accessible.name: title
                    CheckBox {
                        id: noHyphenation
                        objectName: "characterFormatNoHyphenation"
                        anchors.fill: parent
                        text: dialog.data.positionLabels ? dialog.data.positionLabels[10] : ""
                        enabled: !dialog.waiting && dialog.preparationTicket > 0
                        KeyNavigation.tab: applyButton
                        KeyNavigation.backtab: pairKerning
                        Accessible.name: text
                    }
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: LmTheme.spacing
                GroupBox {
                    Layout.fillWidth: true
                    title: dialog.data.asianLabels ? dialog.data.asianLabels[0] : ""
                    Accessible.name: title
                    CheckBox {
                        id: twoLines
                        objectName: "characterFormatTwoLines"
                        anchors.fill: parent
                        text: dialog.data.asianLabels ? dialog.data.asianLabels[1] : ""
                        enabled: !dialog.waiting && dialog.preparationTicket > 0
                        KeyNavigation.tab: checked ? startBracket : applyButton
                        KeyNavigation.backtab: cancelButton
                        Accessible.name: text
                        onToggled: {
                            if (checked) {
                                if (startBracket.currentIndex < 0)
                                    startBracket.currentIndex = 0
                                if (endBracket.currentIndex < 0)
                                    endBracket.currentIndex = 0
                            } else {
                                startBracket.currentIndex = -1
                                endBracket.currentIndex = -1
                            }
                        }
                    }
                }
                GroupBox {
                    Layout.fillWidth: true
                    title: dialog.data.asianLabels ? dialog.data.asianLabels[2] : ""
                    Accessible.name: title
                    GridLayout {
                        anchors.fill: parent
                        columns: 2
                        columnSpacing: LmTheme.pageMargin
                        rowSpacing: LmTheme.spacing
                        Text {
                            text: dialog.data.asianLabels ? dialog.data.asianLabels[3] : ""
                            color: twoLines.checked ? LmTheme.text : LmTheme.muted
                        }
                        Text {
                            text: dialog.data.asianLabels ? dialog.data.asianLabels[4] : ""
                            color: twoLines.checked ? LmTheme.text : LmTheme.muted
                        }
                        FormatComboBox {
                            id: startBracket
                            objectName: "characterFormatStartBracket"
                            enabled: twoLines.enabled && twoLines.checked
                            Accessible.name: dialog.data.asianLabels ? dialog.data.asianLabels[3] : ""
                            tabTarget: endBracket
                            backtabTarget: twoLines
                        }
                        FormatComboBox {
                            id: endBracket
                            objectName: "characterFormatEndBracket"
                            enabled: twoLines.enabled && twoLines.checked
                            Accessible.name: dialog.data.asianLabels ? dialog.data.asianLabels[4] : ""
                            tabTarget: applyButton
                            backtabTarget: startBracket
                        }
                    }
                }
                LmButton {
                    objectName: "characterFormatOtherCharacters"
                    text: dialog.data.asianLabels ? dialog.data.asianLabels[5] : ""
                    enabled: false
                    Accessible.name: text
                }
                Item { Layout.fillHeight: true }
            }
        }
        Text {
            Layout.fillWidth: true
            visible: text !== ""
            text: dialog.problem || dialog.sizeValidationError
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
                         fontSize.sizeInputValid && dialog.valuesChanged()
                KeyNavigation.tab: cancelButton
                KeyNavigation.backtab: dialog.lastPageControl()
                Accessible.name: qsTr("Apply character format")
                Accessible.description: qsTr("Apply these character values to the current text context")
                onClicked: dialog.submit()
            }
            LmButton {
                id: cancelButton
                objectName: "characterFormatCancel"
                text: qsTr("Cancel")
                enabled: !dialog.waiting
                KeyNavigation.tab: dialog.firstPageControl()
                KeyNavigation.backtab: applyButton
                Accessible.name: text
                onClicked: dialog.close()
            }
        }
    }
}

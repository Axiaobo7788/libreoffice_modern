import QtQuick
import QtQuick.Controls
LmFontPicker {
    id: root
    required property QtObject command
    property string objectNamePrefix: ""
    property bool pointSize: false
    property bool paragraphStyle: false
    property bool inputError: false
    property bool tabTraversal: false
    property bool userEdited: false
    readonly property Item toolbarFocusItem: editor
    // LibreOffice's FontSizeBox displays its POINT unit while dispatching the
    // numeric FontHeight.Height value. Keep that presentation detail out of
    // the typed command contract.
    //: Unit suffix shown beside Writer font sizes; follows LibreOffice's point unit.
    readonly property string pointUnit: qsTr("pt")
    signal completed()
    editable: true
    enabled: command.enabled
    accessibleLabel: paragraphStyle ? qsTr("Paragraph style") : pointSize ? qsTr("Font size") : qsTr("Font family")
    // Choices come from Core's document font list, independently of native
    // selection value. An unavailable catalogue stays empty; no Qt substitute.
    // Point presets: official FontList::aStdSizeAry, in points (not decipoints).
    model: paragraphStyle ? documentSession.paragraphStyles : pointSize ? [6,7,8,9,10,10.5,11,12,13,14,15,16,18,20,21,22,24,26,28,32,36,40,42,44,48,54,60,66,72,80,88,96] : documentSession.fontFamilies
    currentIndex: -1
    fontPixelSize: LmTheme.smallSize
    rightPadding: LmTheme.controlPadding + 16
    Accessible.description: inputError
        ? (paragraphStyle ? qsTr("Choose an existing paragraph style. Creating styles is unavailable.") : pointSize ? qsTr("Enter 2–999.9 points, with at most one decimal.") : qsTr("Enter a font family name."))
        : !enabled ? qsTr("Formatting unavailable")
        : command.indeterminate ? qsTr("Mixed or unavailable native selection value")
        : paragraphStyle ? qsTr("Native paragraph style; selected paragraphs may have different styles.")
        : !pointSize && documentSession.fontCatalogueError ? documentSession.fontCatalogueError : ""
    function displayValue(value) {
        const text = String(value)
        return pointSize && text.length > 0 ? text + " " + pointUnit : text
    }
    function commandValue(value) {
        const text = String(value).trim()
        if (!pointSize || !text.endsWith(pointUnit)) return text
        return text.slice(0, -pointUnit.length).trim()
    }
    function restore() {
        // Runtime retranslation can queue this callback while a Loader is
        // tearing the selector down.  At that point QML has already removed
        // JavaScript methods from the half-destroyed object.  Ignore that
        // obsolete callback instead of evaluating it against the replacement
        // selector; the live instance restores itself on completion.
        if (!command || typeof root.displayValue !== "function") return
        inputError = false
        currentIndex = find(command.value)
        editText = root.displayValue(command.value)
        userEdited = false
        // Editable ComboBox keeps TextField's horizontal scroll position
        // across runtime retranslation. A long native value whose catalogue
        // identity differs from its display name can otherwise remain present
        // in editText while being scrolled entirely out of view. Once editing
        // has ended, present the authoritative value from its beginning.
        if (!editor.activeFocus) {
            editor.cursorPosition = 0
            editor.deselect()
        }
    }
    function apply(value) {
        // Editable ComboBox can emit activated during focus-out with Tab.
        // A native value restored by binding is not a user formatting edit.
        if (tabTraversal && !userEdited) { restore(); return }
        if (commandRegistry.setValue(command.id, commandValue(value))) {
            inputError = false
            userEdited = false
            if (!tabTraversal) completed()
        } else {
            inputError = true
            editor.forceActiveFocus()
            editor.selectAll()
            if (tabTraversal) Qt.callLater(() => { editor.forceActiveFocus(); editor.selectAll() })
        }
    }
    Component.onCompleted: restore()
    onAccessibleLabelChanged: Qt.callLater(restore)
    onPointUnitChanged: Qt.callLater(restore)
    onModelChanged: restore()
    onEnabledChanged: if (!enabled) { popup.close(); restore() }
    onAccepted: apply(editText)
    onActivated: apply(currentText)
    delegate: ItemDelegate {
        required property var modelData
        width: root.width
        font: root.font
        implicitHeight: Math.max(LmTheme.rowHeight, implicitContentHeight + LmTheme.spacing)
        text: root.displayValue(modelData)
        palette.text: LmTheme.text
        background: Rectangle { color: parent.highlighted ? LmTheme.selected : LmTheme.surface }
    }
    Connections {
        target: root.command
        function onStateChanged() {
            if ((!editor.activeFocus && !root.popup.visible) || !root.enabled) root.restore()
        }
    }
    contentItem: TextField {
        id: editor
        objectName: root.objectNamePrefix + "fontSelectorEditor-" + root.command.id
        text: root.editText
        font: root.font
        color: root.enabled ? LmTheme.text : LmTheme.muted
        selectionColor: LmTheme.selected
        selectedTextColor: LmTheme.text
        selectByMouse: true
        padding: 0
        background: null
        placeholderText: !root.enabled ? (root.pointSize ? "—" : qsTr("Unavailable"))
            : root.command.indeterminate ? "—" : ""
        Accessible.name: root.accessibleLabel
        onTextEdited: root.userEdited = true
        Keys.onPressed: event => {
            if (event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab) {
                root.tabTraversal = true
                Qt.callLater(() => root.tabTraversal = false)
            }
            event.accepted = false
        }
        onActiveFocusChanged: if (!activeFocus && !root.popup.visible) root.restore()
        Keys.onEscapePressed: event => {
            root.popup.close()
            root.restore()
            root.completed()
            event.accepted = true
        }
    }
    background: Rectangle {
        color: root.platformPalette ? root.classicStyle.field
            : root.hovered ? LmTheme.elevated : LmTheme.surface
        radius: root.classicStyle?.controlRadius ?? LmTheme.radius
        border.color: root.inputError ? LmTheme.error
            : editor.activeFocus || root.activeFocus ? (root.classicStyle?.controlFocus ?? LmTheme.accent)
            : root.platformPalette ? root.classicStyle.fieldBorder : LmTheme.border
        border.width: editor.activeFocus || root.activeFocus ? LmTheme.focusWidth : 1
    }
    ToolTip.visible: hovered || inputError
    ToolTip.text: inputError ? Accessible.description : accessibleLabel
}

import QtQuick
import QtQuick.Controls
LmFontPicker {
    id: root
    required property QtObject command
    property bool pointSize: false
    property bool inputError: false
    signal completed()
    editable: true
    enabled: command.enabled
    accessibleLabel: pointSize ? LmTheme.tr("Font size", "字号") : LmTheme.tr("Font family", "字体")
    // Choices come from Core's document font list, independently of native
    // selection value. An unavailable catalogue stays empty; no Qt substitute.
    // Point presets: official FontList::aStdSizeAry, in points (not decipoints).
    model: pointSize ? [6,7,8,9,10,10.5,11,12,13,14,15,16,18,20,21,22,24,26,28,32,36,40,42,44,48,54,60,66,72,80,88,96] : documentSession.fontFamilies
    currentIndex: -1
    font.pixelSize: LmTheme.smallSize
    rightPadding: LmTheme.controlPadding + 16
    Accessible.description: inputError
        ? (pointSize ? LmTheme.tr("Enter 2–999.9 points, with at most one decimal.", "请输入 2–999.9 磅，最多一位小数。") : LmTheme.tr("Enter a font family name.", "请输入字体名称。"))
        : !enabled ? LmTheme.tr("Formatting unavailable", "格式不可用")
        : command.indeterminate ? LmTheme.tr("Mixed or unavailable native selection value", "原生选区值混合或不可用")
        : !pointSize && documentSession.fontCatalogueError ? documentSession.fontCatalogueError : ""
    function restore() { inputError = false; editText = command.value }
    function apply(value) {
        if (commandRegistry.setValue(command.id, String(value))) {
            inputError = false
            completed()
        } else {
            inputError = true
            editor.forceActiveFocus()
            editor.selectAll()
        }
    }
    Component.onCompleted: restore()
    onEnabledChanged: if (!enabled) restore()
    onAccepted: apply(editText)
    onActivated: apply(currentText)
    Connections {
        target: root.command
        function onStateChanged() {
            if (!editor.activeFocus || !root.enabled) root.restore()
        }
    }
    contentItem: TextField {
        id: editor
        objectName: "fontSelectorEditor-" + root.command.id
        text: root.editText
        font: root.font
        color: root.enabled ? LmTheme.text : LmTheme.muted
        selectionColor: LmTheme.selected
        selectedTextColor: LmTheme.text
        selectByMouse: true
        padding: 0
        background: null
        placeholderText: !root.enabled ? LmTheme.tr("Unavailable", "不可用")
            : root.command.indeterminate ? "—" : ""
        Accessible.name: root.accessibleLabel
        onActiveFocusChanged: if (!activeFocus && !root.popup.visible) root.restore()
        Keys.onEscapePressed: event => {
            root.popup.close()
            root.restore()
            root.completed()
            event.accepted = true
        }
    }
    background: Rectangle {
        color: root.hovered ? LmTheme.elevated : LmTheme.surface
        radius: LmTheme.radius
        border.color: root.inputError ? LmTheme.error : editor.activeFocus || root.activeFocus ? LmTheme.accent : LmTheme.border
        border.width: editor.activeFocus || root.activeFocus ? LmTheme.focusWidth : 1
    }
    ToolTip.visible: hovered || inputError
    ToolTip.text: inputError ? Accessible.description : accessibleLabel
}

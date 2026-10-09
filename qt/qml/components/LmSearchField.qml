import QtQuick
import QtQuick.Controls
TextField {
    id: root
    implicitHeight: LmTheme.controlHeight
    color: LmTheme.text
    placeholderTextColor: LmTheme.muted
    selectionColor: LmTheme.selected
    Accessible.name: placeholderText
    background: Rectangle { color: LmTheme.surface; radius: LmTheme.radius; border.width: root.activeFocus ? LmTheme.focusWidth : 1; border.color: root.activeFocus ? LmTheme.accent : LmTheme.border }
}

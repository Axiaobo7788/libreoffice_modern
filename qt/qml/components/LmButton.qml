import QtQuick
import QtQuick.Controls
Button {
    id: root
    implicitHeight: LmTheme.controlHeight
    implicitWidth: Math.max(implicitContentWidth + 22, LmTheme.controlHeight)
    padding: 8
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: text
    Accessible.role: Accessible.Button
    background: Rectangle {
        radius: LmTheme.radius
        color: root.checked || root.down ? LmTheme.selected : root.hovered ? LmTheme.elevated : LmTheme.surface
        border.color: root.activeFocus ? LmTheme.accent : LmTheme.border
        border.width: root.activeFocus ? 2 : 1
        opacity: root.enabled ? 1 : 0.45
    }
    contentItem: Text {
        text: root.text; color: LmTheme.text; font: root.font
        horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight; opacity: root.enabled ? 1 : 0.45
    }
}

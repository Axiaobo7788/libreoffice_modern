import QtQuick
import QtQuick.Controls
Button {
    id: root
    property bool destructive: false
    implicitHeight: LmTheme.controlHeight
    implicitWidth: Math.max(Math.ceil(implicitContentWidth + leftPadding + rightPadding), LmTheme.controlHeight)
    padding: LmTheme.controlPadding
    horizontalPadding: LmTheme.controlPadding
    verticalPadding: LmTheme.spacing / 2
    readonly property bool labelClipped: contentItem.truncated
    font.pixelSize: LmTheme.bodySize
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: text
    Accessible.role: Accessible.Button
    background: Rectangle {
        radius: LmTheme.radius
        color: root.checked || root.down ? LmTheme.selected : root.hovered ? LmTheme.elevated : LmTheme.surface
        border.color: root.activeFocus ? LmTheme.accent : root.destructive ? LmTheme.error : LmTheme.border
        border.width: root.activeFocus ? LmTheme.focusWidth : 1
        // Disabled state retains readable text rather than fading the whole control.
        opacity: root.enabled ? 1 : 0.7
    }
    contentItem: Text {
        text: root.text; color: root.enabled ? (root.destructive ? LmTheme.error : LmTheme.text) : LmTheme.muted; font: root.font
        horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
}

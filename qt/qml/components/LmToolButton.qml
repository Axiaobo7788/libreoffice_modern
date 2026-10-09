import QtQuick
import QtQuick.Controls
import Lm.Native
LmButton {
    id: root
    required property Command command
    objectName: "tool-" + command.id
    text: LmTheme.glyph(command.icon)
    checked: command.checked
    enabled: command.enabled
    Accessible.name: LmTheme.commandLabel(command)
    font.pixelSize: LmTheme.iconSize
    font.bold: command.id === "writer.bold"
    font.italic: command.id === "writer.italic"
    font.underline: command.id === "writer.underline"
    ToolTip.visible: hovered
    ToolTip.text: LmTheme.commandLabel(command) + "  " + command.shortcut
    onClicked: commandRegistry.trigger(command.id)
}

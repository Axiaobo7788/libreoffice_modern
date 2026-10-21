import QtQuick
import QtQuick.Controls
import Lm.Native
LmButton {
    id: root
    required property Command command
    readonly property string translatedLabel: uiLanguage.locale.length > 0
        ? qsTranslate("CommandLabels", command.label) : command.label
    objectName: "tool-" + command.id
    text: LmTheme.glyph(command.icon)
    checked: command.checked
    enabled: command.enabled
    Accessible.name: translatedLabel
    font.pixelSize: LmTheme.iconSize
    font.bold: command.id === "writer.bold"
    font.italic: command.id === "writer.italic"
    font.underline: command.id === "writer.underline"
    ToolTip.visible: hovered
    ToolTip.text: qsTr("%1  %2").arg(translatedLabel).arg(command.shortcut)
    onClicked: commandRegistry.trigger(command.id)
}

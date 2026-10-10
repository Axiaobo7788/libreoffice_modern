import QtQuick
import QtQuick.Controls
Menu {
    id: root
    property list<string> commandIds: ["edit.copy", "edit.cut", "edit.paste", "edit.selectAll", "writer.bold", "writer.italic", "writer.underline", "edit.undo", "edit.redo", "file.save", "writer.alignLeft", "writer.alignCenter", "writer.alignRight", "writer.heading1"]
    width: 250
    background: Rectangle { color: LmTheme.surface; border.color: LmTheme.border; radius: LmTheme.radius }
    Repeater {
        model: root.commandIds
        delegate: MenuItem {
            required property string modelData
            readonly property QtObject command: commandRegistry.get(modelData)
            objectName: "menu-" + modelData
            text: LmTheme.commandLabel(command) + "   " + command.shortcut
            enabled: command.enabled
            checked: command.checked
            implicitHeight: LmTheme.rowHeight
            Accessible.name: LmTheme.commandLabel(command)
            onTriggered: commandRegistry.trigger(modelData)
            contentItem: Text { text: parent.text; color: parent.enabled ? LmTheme.text : LmTheme.muted; verticalAlignment: Text.AlignVCenter }
            background: Rectangle { color: parent.highlighted || parent.checked ? LmTheme.selected : "transparent"; radius: LmTheme.radius }
        }
    }
}

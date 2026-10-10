import QtQuick
import QtQuick.Layouts
RowLayout {
    id: root
    property bool narrow: false
    property bool tablet: false
    signal moreRequested()
    spacing: LmTheme.spacing
    LmToolButton { command: commandRegistry.get("edit.undo"); visible: !root.narrow }
    LmToolButton { command: commandRegistry.get("edit.redo"); visible: !root.narrow }
    LmToolButton { command: commandRegistry.get("file.save"); visible: !root.narrow }
    Rectangle { width: 1; height: 20; color: LmTheme.border; visible: !root.narrow }
    LmToolButton { command: commandRegistry.get("writer.bold") }
    LmToolButton { command: commandRegistry.get("writer.italic") }
    LmToolButton { command: commandRegistry.get("writer.underline"); visible: !root.narrow }
    LmToolButton { command: commandRegistry.get("writer.alignLeft"); visible: !root.narrow && !root.tablet }
    LmToolButton { command: commandRegistry.get("writer.alignCenter"); visible: !root.narrow && !root.tablet }
    LmToolButton { command: commandRegistry.get("writer.alignRight"); visible: !root.narrow && !root.tablet }
    LmToolButton { command: commandRegistry.get("writer.heading1"); visible: !root.narrow && !root.tablet }
    LmButton { text: root.narrow ? LmTheme.tr("Format", "格式") : LmTheme.tr("More", "更多"); visible: root.narrow || root.tablet; onClicked: root.moreRequested() }
    Item { Layout.fillWidth: true }
}

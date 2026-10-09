import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
LmDialog {
    id: root
    title: "Command palette"
    width: Math.min(520, parent.width - 32)
    height: Math.min(520, parent.height - 32)
    standardButtons: Dialog.NoButton
    onOpened: search.forceActiveFocus()
    ColumnLayout {
        anchors.fill: parent
        LmSearchField {
            id: search; Layout.fillWidth: true; placeholderText: "Find a command…"
            Keys.onDownPressed: list.incrementCurrentIndex()
            onAccepted: { if (list.currentItem) { commandRegistry.trigger(list.currentItem.command.id); root.close() } }
        }
        ListView {
            id: list; Layout.fillWidth: true; Layout.fillHeight: true; clip: true
            model: commandRegistry; reuseItems: true
            delegate: ItemDelegate {
                id: row
                required property QtObject command
                width: ListView.view.width
                height: visible ? LmTheme.rowHeight : 0
                visible: command.label.toLowerCase().includes(search.text.toLowerCase())
                enabled: command.enabled
                text: command.label
                Accessible.name: command.label
                onClicked: { commandRegistry.trigger(command.id); root.close() }
                contentItem: RowLayout {
                    Text { text: row.command.label; color: LmTheme.text; Layout.fillWidth: true }
                    Text { text: row.command.shortcut; color: LmTheme.muted }
                }
                background: Rectangle { color: row.hovered || row.ListView.isCurrentItem ? LmTheme.selected : "transparent"; radius: LmTheme.radius }
            }
            ScrollBar.vertical: ScrollBar {}
        }
    }
}

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
LmDialog {
    id: root
    property alias commandList: list
    title: LmTheme.tr("Command palette", "命令搜索")
    width: Math.min(520, parent.width - 32)
    height: Math.min(520, parent.height - 32)
    standardButtons: Dialog.NoButton
    onAboutToShow: { search.clear(); list.currentIndex = 0 }
    onOpened: search.forceActiveFocus()
    ColumnLayout {
        anchors.fill: parent
        LmSearchField {
            id: search; objectName: "paletteSearch"; focus: true; Layout.fillWidth: true; placeholderText: LmTheme.tr("Find a command…", "搜索命令…")
            onTextChanged: { commandSearchModel.query = text; list.currentIndex = 0 }
            Keys.onUpPressed: list.decrementCurrentIndex()
            Keys.onDownPressed: list.incrementCurrentIndex()
            onAccepted: { if (list.currentItem && list.currentItem.enabled) { commandRegistry.trigger(list.currentItem.command.id); root.close() } }
        }
        ListView {
            id: list; Layout.fillWidth: true; Layout.fillHeight: true; clip: true
            model: commandSearchModel; reuseItems: true
            delegate: ItemDelegate {
                id: row
                required property QtObject command
                objectName: "palette-" + command.id
                width: ListView.view.width
                height: LmTheme.rowHeight
                enabled: command.enabled
                text: LmTheme.commandLabel(command)
                Accessible.name: LmTheme.commandLabel(command)
                onClicked: { commandRegistry.trigger(command.id); root.close() }
                contentItem: RowLayout {
                    Text { text: LmTheme.commandLabel(row.command); color: LmTheme.text; Layout.fillWidth: true }
                    Text { text: row.command.shortcut; color: LmTheme.muted }
                }
                background: Rectangle { color: row.hovered || row.ListView.isCurrentItem ? LmTheme.selected : "transparent"; radius: LmTheme.radius }
            }
            ScrollBar.vertical: ScrollBar {}
        }
    }
}

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
LmDialog {
    id: root
    property alias commandList: list
    title: qsTr("Command palette")
    width: Math.min(520, parent.width - 32)
    height: Math.min(520, parent.height - 32)
    standardButtons: Dialog.NoButton
    onAboutToShow: { search.clear(); list.currentIndex = 0 }
    onOpened: search.forceActiveFocus()
    ColumnLayout {
        anchors.fill: parent
        LmSearchField {
            id: search; objectName: "paletteSearch"; focus: true; Layout.fillWidth: true; placeholderText: qsTr("Find a command…")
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
                readonly property string translatedLabel: uiLanguage.locale.length > 0
                    ? qsTranslate("CommandLabels", command.label) : command.label
                objectName: "palette-" + command.id
                width: ListView.view.width
                height: LmTheme.rowHeight
                enabled: command.enabled
                text: translatedLabel
                Accessible.name: translatedLabel
                Accessible.description: command.id === "writer.tableDistributeRows"
                    ? (uiLanguage.locale.length > 0
                        ? qsTranslate("LmClassicChrome", "Equalizes the height of selected rows in a writable single-level table")
                        : "Equalizes the height of selected rows in a writable single-level table")
                    : ""
                onClicked: { commandRegistry.trigger(command.id); root.close() }
                contentItem: RowLayout {
                    Text { text: row.translatedLabel; color: LmTheme.text; Layout.fillWidth: true }
                    Text { text: row.command.shortcut; color: LmTheme.muted }
                }
                background: Rectangle { color: row.hovered || row.ListView.isCurrentItem ? LmTheme.selected : "transparent"; radius: LmTheme.radius }
            }
            ScrollBar.vertical: ScrollBar {}
        }
    }
}

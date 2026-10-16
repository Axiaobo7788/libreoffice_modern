import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "components"
SplitView {
    id: root
    property int createdDelegates: 0
    property int reusedDelegates: 0
    function positionTable(row: int, column: int) {
        table.positionViewAtCell(Qt.point(column, row), TableView.AlignLeft | TableView.AlignTop)
    }
    orientation: Qt.Horizontal
    Rectangle {
        SplitView.fillWidth: true; color: LmTheme.surface
        TableView {
            id: table; objectName: "stressTable"
            anchors.fill: parent; clip: true; model: tableModel
            reuseItems: true; alternatingRows: true
            selectionModel: ItemSelectionModel { model: tableModel }
            selectionBehavior: TableView.SelectCells
            selectionMode: TableView.ExtendedSelection
            keyNavigationEnabled: true; pointerNavigationEnabled: true
            activeFocusOnTab: true
            columnWidthProvider: function(column: int): real { return 112 }
            rowHeightProvider: function(row: int): real { return LmTheme.rowHeight }
            delegate: TableViewDelegate {
                required property string modelText
                id: cell
                implicitWidth: 112; implicitHeight: LmTheme.rowHeight
                background: Rectangle { color: cell.selected ? LmTheme.selected : cell.row % 2 ? LmTheme.elevated : LmTheme.surface; border.color: cell.current ? LmTheme.accent : LmTheme.border }
                Accessible.role: Accessible.StaticText
                Accessible.name: modelText
                Component.onCompleted: root.createdDelegates++
                TableView.onReused: root.reusedDelegates++
                contentItem: Text { text: cell.modelText; color: LmTheme.text; verticalAlignment: Text.AlignVCenter; font.pixelSize: 12 }
            }
            ScrollBar.vertical: ScrollBar {}
            ScrollBar.horizontal: ScrollBar {}
        }
        SelectionRectangle { target: table; selectionMode: SelectionRectangle.Drag }
    }
    ColumnLayout {
        SplitView.preferredWidth: root.width > 700 ? 270 : 140
        Text { Layout.fillWidth: true; elide: Text.ElideRight; text: "Styles · 50,000"; color: LmTheme.muted; font.pixelSize: 11 }
        ListView {
            objectName: "stylesList"; Layout.fillWidth: true
            Layout.preferredHeight: root.height / 4
            model: stylesModel; clip: true; reuseItems: true
            delegate: Text {
                required property string modelText
                width: ListView.view.width; height: LmTheme.rowHeight
                text: modelText; color: LmTheme.text
                Accessible.name: modelText
            }
            ScrollBar.vertical: ScrollBar {}
        }
        Text { Layout.fillWidth: true; elide: Text.ElideRight; text: "Navigator · 101,000 nodes"; color: LmTheme.muted; font.pixelSize: 11 }
        TreeView {
            objectName: "stressTree"; Layout.fillHeight: true; Layout.fillWidth: true; model: navigatorModel; clip: true
            delegate: TreeViewDelegate {
                required property string modelText
                id: treeDelegate
                text: modelText
                contentItem: Text { text: treeDelegate.modelText; color: LmTheme.text; verticalAlignment: Text.AlignVCenter }
                implicitWidth: 240; implicitHeight: LmTheme.rowHeight
                palette.text: LmTheme.text
                palette.windowText: LmTheme.text
                background: Rectangle { color: treeDelegate.selected ? LmTheme.selected : LmTheme.surface }
                Accessible.name: text
            }
            ScrollBar.vertical: ScrollBar {}
        }
        Text { Layout.fillWidth: true; elide: Text.ElideRight; text: "Inspector properties · 100,000"; color: LmTheme.muted; font.pixelSize: 11 }
        ListView {
            objectName: "propertiesList"; Layout.fillWidth: true; Layout.preferredHeight: root.height / 3
            model: propertiesModel; clip: true; reuseItems: true
            delegate: Text {
                required property string modelText
                width: ListView.view.width; height: LmTheme.rowHeight; text: modelText; color: LmTheme.text
                Accessible.name: modelText
            }
            ScrollBar.vertical: ScrollBar {}
        }
    }
}

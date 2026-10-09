import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "components"
SplitView {
    id: root
    property int createdDelegates: 0
    property int reusedDelegates: 0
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
            delegate: Rectangle {
                required property string display
                required property int row
                required property bool selected
                implicitWidth: 112; implicitHeight: LmTheme.rowHeight
                color: selected ? LmTheme.selected : row % 2 ? LmTheme.elevated : LmTheme.surface
                border.color: LmTheme.border
                Accessible.role: Accessible.Cell
                Accessible.name: display
                Component.onCompleted: root.createdDelegates++
                TableView.onReused: root.reusedDelegates++
                Text { anchors.fill: parent; anchors.leftMargin: 8; text: parent.display; color: LmTheme.text; verticalAlignment: Text.AlignVCenter; font.pixelSize: 12 }
            }
            ScrollBar.vertical: ScrollBar {}
            ScrollBar.horizontal: ScrollBar {}
        }
    }
    ColumnLayout {
        SplitView.preferredWidth: root.width > 700 ? 270 : 140
        Text { text: "Navigator · 101,000 nodes"; color: LmTheme.muted; font.pixelSize: 11 }
        TreeView {
            objectName: "stressTree"; Layout.fillHeight: true; Layout.fillWidth: true; model: navigatorModel; clip: true
            delegate: TreeViewDelegate {
                implicitWidth: 240; implicitHeight: LmTheme.rowHeight
                Accessible.name: text
            }
            ScrollBar.vertical: ScrollBar {}
        }
        Text { text: "Inspector properties · 100,000"; color: LmTheme.muted; font.pixelSize: 11 }
        ListView {
            objectName: "propertiesList"; Layout.fillWidth: true; Layout.preferredHeight: root.height / 3
            model: propertiesModel; clip: true; reuseItems: true
            delegate: Text {
                required property string display
                width: ListView.view.width; height: LmTheme.rowHeight; text: display; color: LmTheme.text
                Accessible.name: display
            }
            ScrollBar.vertical: ScrollBar {}
        }
    }
}

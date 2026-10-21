import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
Rectangle {
    id: root
    property var entries: []
    signal entryActivated(int index)
    color: LmTheme.surface; border.color: LmTheme.border
    Accessible.name: qsTr("Navigator")
    ColumnLayout {
        anchors.fill: parent; anchors.margins: LmTheme.pageMargin
        Text { text: qsTr("Navigator · fixture"); color: LmTheme.muted; font.pixelSize: LmTheme.smallSize; Layout.fillWidth: true; wrapMode: Text.WordWrap }
        ListView {
            Layout.fillWidth: true; Layout.fillHeight: true; clip: true; model: root.entries; reuseItems: true
            delegate: LmButton {
                required property string modelData
                required property int index
                width: ListView.view.width; text: modelData
                onClicked: root.entryActivated(index)
            }
            ScrollBar.vertical: ScrollBar {}
        }
    }
}

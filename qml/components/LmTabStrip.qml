import QtQuick
import QtQuick.Layouts
RowLayout {
    id: root
    property string title: "No document"
    signal closeRequested()
    spacing: 0
    Rectangle {
        Layout.preferredWidth: Math.min(250, label.implicitWidth + 54); Layout.preferredHeight: LmTheme.rowHeight + 6
        color: LmTheme.surface
        RowLayout {
            anchors.fill: parent; anchors.leftMargin: 12
            Text { id: label; text: root.title; color: LmTheme.text; elide: Text.ElideMiddle; Layout.fillWidth: true }
            LmButton { text: "×"; Accessible.name: "Close document"; onClicked: root.closeRequested() }
        }
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 2; color: LmTheme.accent }
    }
    Item { Layout.fillWidth: true }
}

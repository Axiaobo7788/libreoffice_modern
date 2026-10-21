import QtQuick
import QtQuick.Layouts
RowLayout {
    id: root
    property string text: ""
    property bool checked: false
    property alias mainButton: primary
    signal triggered()
    signal menuRequested()
    spacing: 0
    LmButton { id: primary; text: root.text; checked: root.checked; Layout.fillWidth: true; onClicked: root.triggered() }
    LmButton { text: "▾"; Accessible.name: qsTr("%1 options").arg(root.text); onClicked: root.menuRequested() }
}

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
Rectangle {
    color: LmTheme.surface
    border.color: LmTheme.border
    ColumnLayout {
        anchors.fill: parent; anchors.margins: 14; spacing: 12
        Text { text: qsTr("INSPECTOR"); font.pixelSize: 11; font.bold: true; color: LmTheme.muted }
        Text { text: qsTr("Paragraph"); font.pixelSize: 17; color: LmTheme.text }
        LmButton { text: qsTr("Apply Heading 1"); Layout.fillWidth: true; enabled: commandRegistry.get("writer.heading1").enabled; onClicked: commandRegistry.trigger("writer.heading1") }
        Text { text: qsTr("Stress fixture · 50,000 styles"); color: LmTheme.muted; font.pixelSize: 11 }
        ListView {
            objectName: "stylesList"; Layout.fillWidth: true; Layout.fillHeight: true; model: stylesModel
            clip: true; reuseItems: true
            delegate: ItemDelegate {
                required property string modelText
                width: ListView.view.width; height: LmTheme.rowHeight
                Accessible.name: modelText
                contentItem: Text { text: parent.modelText; color: LmTheme.text; verticalAlignment: Text.AlignVCenter }
            }
            ScrollBar.vertical: ScrollBar {}
        }
    }
}

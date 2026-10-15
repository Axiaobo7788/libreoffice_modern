import QtQuick
import QtQuick.Layouts
Rectangle {
    id: root
    property string status: ""
    property string pageDetail: ""
    property string detail: ""
    property bool narrow: false
    property real zoom: 1
    signal zoomRequested(real value)
    signal fitRequested()
    implicitHeight: LmTheme.controlHeight + 2 * LmTheme.spacing
    color: LmTheme.surface
    Accessible.name: LmTheme.tr("Document status", "文档状态")
    RowLayout {
        anchors.fill: parent; anchors.leftMargin: LmTheme.pageMargin; anchors.rightMargin: LmTheme.pageMargin; spacing: LmTheme.spacing
        Text { text: root.status; color: LmTheme.muted; font.pixelSize: LmTheme.smallSize; elide: Text.ElideRight; Layout.fillWidth: true }
        Text { objectName: "statusBarPageDetail"; text: root.pageDetail; color: LmTheme.muted; font.pixelSize: LmTheme.smallSize; visible: !root.narrow && text.length > 0; Accessible.name: text }
        Text { objectName: "statusBarDetail"; text: root.detail; color: LmTheme.muted; font.pixelSize: LmTheme.smallSize; visible: !root.narrow; Accessible.name: text }
        LmButton { text: LmTheme.tr("Fit", "适合"); visible: root.narrow; onClicked: root.fitRequested() }
        LmButton { text: "−"; Accessible.name: LmTheme.tr("Zoom out", "缩小"); onClicked: root.zoomRequested(root.zoom - 0.1) }
        Text { text: Math.round(root.zoom * 100) + "%"; color: LmTheme.text; font.pixelSize: LmTheme.smallSize }
        LmButton { text: "+"; Accessible.name: LmTheme.tr("Zoom in", "放大"); onClicked: root.zoomRequested(root.zoom + 0.1) }
    }
}

import QtQuick
import QtQuick.Layouts
Rectangle {
    id: root
    property string text: ""
    property string severity: "info"
    readonly property color messageColor: severity === "error" ? LmTheme.error : severity === "warning" ? LmTheme.warning : severity === "success" ? LmTheme.success : LmTheme.text
    implicitHeight: message.implicitHeight + 2 * LmTheme.spacing
    color: LmTheme.elevated; border.color: messageColor; radius: LmTheme.radius
    Accessible.role: Accessible.StaticText
    Accessible.name: text
    Text {
        id: message
        anchors.fill: parent
        anchors.margins: LmTheme.spacing
        color: root.messageColor
        text: root.text
        textFormat: Text.PlainText
        wrapMode: Text.WordWrap
        font.pixelSize: LmTheme.smallSize
    }
}

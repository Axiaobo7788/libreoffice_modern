import QtQuick
import QtQuick.Controls
Dialog {
    id: root
    modal: true
    padding: 20
    standardButtons: Dialog.Ok
    Accessible.name: title
    background: Rectangle { color: LmTheme.surface; radius: LmTheme.radius; border.color: LmTheme.border }
    header: Text { text: root.title; font.pixelSize: 18; color: LmTheme.text; padding: 20 }
}

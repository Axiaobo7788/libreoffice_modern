import QtQuick
import QtQuick.Controls
Dialog {
    id: root
    modal: true
    padding: LmTheme.pageMargin
    standardButtons: Dialog.Ok
    background: Rectangle { color: LmTheme.surface; radius: LmTheme.radius; border.color: LmTheme.border }
    header: Text { Accessible.name: root.title; text: root.title; font.pixelSize: LmTheme.headingSize; color: LmTheme.text; padding: LmTheme.pageMargin }
}

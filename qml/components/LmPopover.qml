import QtQuick
import QtQuick.Controls
Popup {
    focus: true
    padding: LmTheme.pageMargin
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: Rectangle { color: LmTheme.surface; radius: LmTheme.radius; border.color: LmTheme.border }
}

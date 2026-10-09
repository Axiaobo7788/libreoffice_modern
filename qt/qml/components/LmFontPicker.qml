import QtQuick
import QtQuick.Controls
ComboBox {
    id: root
    // Model and activation are semantic. Writer binding requires a typed command.
    property string accessibleLabel: LmTheme.tr("Font family", "字体")
    implicitHeight: LmTheme.controlHeight
    implicitWidth: 180
    font.pixelSize: LmTheme.bodySize
    leftPadding: LmTheme.controlPadding
    rightPadding: LmTheme.controlPadding + LmTheme.iconSize + LmTheme.spacing
    Accessible.name: accessibleLabel
    focusPolicy: Qt.StrongFocus
    hoverEnabled: true
    contentItem: Text { text: root.displayText; color: root.enabled ? LmTheme.text : LmTheme.muted; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight; leftPadding: 0; rightPadding: 0 }
    indicator: Text {
        text: "▾"; color: root.enabled ? LmTheme.muted : LmTheme.border; font.pixelSize: LmTheme.iconSize
        x: root.width - width - LmTheme.controlPadding; y: (root.height - height) / 2
    }
    background: Rectangle { color: root.hovered ? LmTheme.elevated : LmTheme.surface; radius: LmTheme.radius; border.color: root.activeFocus ? LmTheme.accent : LmTheme.border; border.width: root.activeFocus ? LmTheme.focusWidth : 1 }
    delegate: ItemDelegate {
        required property var modelData
        width: root.width; implicitHeight: LmTheme.rowHeight
        text: String(modelData); palette.text: LmTheme.text
        background: Rectangle { color: parent.highlighted ? LmTheme.selected : LmTheme.surface }
    }
    popup: Popup {
        y: root.height; width: root.width; padding: 1; implicitHeight: Math.min(240, contentItem.implicitHeight)
        contentItem: ListView { clip: true; implicitHeight: contentHeight; model: root.popup.visible ? root.delegateModel : null; currentIndex: root.highlightedIndex; ScrollBar.vertical: ScrollBar {} }
        background: Rectangle { color: LmTheme.surface; border.color: LmTheme.border; radius: LmTheme.radius }
    }
}

import QtQuick
import QtQuick.Controls
ComboBox {
    id: root
    // Model and activation are semantic. Writer binding requires a typed command.
    property string accessibleLabel: qsTr("Font family")
    property LmClassicStyle classicStyle: null
    readonly property bool platformPalette: classicStyle?.separatedFieldArrow ?? false
    implicitHeight: LmTheme.controlHeight
    implicitWidth: 180
    property int fontPixelSize: LmTheme.bodySize
    font: classicStyle?.compactFields ? classicStyle.menuFont : Qt.font({ pixelSize: fontPixelSize })
    leftPadding: LmTheme.controlPadding
    rightPadding: LmTheme.controlPadding + LmTheme.iconSize + LmTheme.spacing
    Accessible.name: accessibleLabel
    focusPolicy: Qt.StrongFocus
    hoverEnabled: true
    contentItem: Text { text: root.displayText; color: root.enabled ? LmTheme.text : LmTheme.muted; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight; leftPadding: 0; rightPadding: 0 }
    indicator: Item {
        // The Qt VCL combo has distinct edit and arrow subcontrols. Share
        // the ComboBox's reserved padding so neither can cover the other.
        width: root.platformPalette ? root.rightPadding : arrow.implicitWidth
        height: root.height
        x: root.width - width - (root.platformPalette ? 0 : LmTheme.controlPadding)
        Accessible.ignored: true
        Rectangle {
            visible: root.platformPalette
            width: 1
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.topMargin: 2
            anchors.bottomMargin: 2
            color: root.classicStyle?.fieldBorder ?? LmTheme.border
        }
        Text {
            id: arrow
            anchors.centerIn: parent
            text: "▾"
            color: !root.enabled ? LmTheme.border
                : root.classicStyle?.fieldArrow ?? LmTheme.muted
            font.pixelSize: LmTheme.iconSize
        }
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

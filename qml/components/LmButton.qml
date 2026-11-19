import QtQuick
import QtQuick.Controls
Button {
    id: root
    property LmClassicStyle classicStyle: null
    property bool destructive: false
    // Classic VCL toolboxes and menubars have no persistent button plate in
    // their normal state. Keep this opt-in so dialogs and the experimental
    // skins retain the existing control presentation.
    property bool flatWhenIdle: false
    readonly property bool chromeEmphasized: checked || down || hovered || activeFocus
    implicitHeight: LmTheme.controlHeight
    implicitWidth: Math.max(Math.ceil(implicitContentWidth + leftPadding + rightPadding), LmTheme.controlHeight)
    padding: LmTheme.controlPadding
    horizontalPadding: LmTheme.controlPadding
    verticalPadding: LmTheme.spacing / 2
    readonly property bool labelClipped: contentItem.truncated
    font.pixelSize: LmTheme.bodySize
    property font labelFont: root.font
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: text
    Accessible.role: Accessible.Button
    background: Rectangle {
        radius: root.classicStyle?.controlRadius ?? LmTheme.radius
        color: root.down ? (root.classicStyle?.controlPressed ?? LmTheme.selected)
            : root.checked ? (root.classicStyle?.controlChecked ?? LmTheme.selected)
            : root.hovered ? (root.classicStyle?.controlHover ?? LmTheme.elevated)
            : root.flatWhenIdle ? "transparent" : LmTheme.surface
        border.color: root.activeFocus ? (root.classicStyle?.controlFocus ?? LmTheme.accent)
            : root.destructive ? LmTheme.error
            : root.flatWhenIdle && !root.chromeEmphasized ? "transparent" : (root.classicStyle?.controlBorder ?? LmTheme.border)
        border.width: root.activeFocus ? LmTheme.focusWidth
            : root.flatWhenIdle && !root.chromeEmphasized ? 0 : 1
        // Disabled state retains readable text rather than fading the whole control.
        opacity: root.enabled ? 1 : 0.7
    }
    contentItem: Item {
        readonly property bool hasIcon: root.icon.source.toString().length > 0
        readonly property bool truncated: label.visible && label.truncated
        implicitWidth: hasIcon ? root.icon.width : label.implicitWidth
        implicitHeight: hasIcon ? root.icon.height : label.implicitHeight
        Text {
            id: label
            anchors.fill: parent
            visible: !parent.hasIcon
            text: root.text
            color: root.enabled ? (root.destructive ? LmTheme.error : LmTheme.text) : LmTheme.muted
            font: root.labelFont
            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        Image {
            objectName: "buttonIcon"
            anchors.centerIn: parent
            visible: parent.hasIcon
            source: root.icon.source
            width: root.icon.width; height: root.icon.height
            sourceSize.width: Math.ceil(width * Screen.devicePixelRatio)
            sourceSize.height: Math.ceil(height * Screen.devicePixelRatio)
            fillMode: Image.PreserveAspectFit
            opacity: root.enabled ? 1 : 0.4
        }
    }
}

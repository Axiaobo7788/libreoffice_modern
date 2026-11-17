import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../ClassicColorPalette.js" as Palette

LmButton {
    id: root
    required property QtObject command
    required property var entry
    property string objectNamePrefix
    readonly property alias popup: choices
    readonly property int paletteCount: Palette.entries.length
    readonly property string selectedColor: command && !command.indeterminate ? command.value : ""
    signal completed()

    width: LmTheme.controlHeight + 10
    height: LmTheme.controlHeight
    flatWhenIdle: true
    text: entry.label
    enabled: command.enabled
    focusPolicy: Qt.TabFocus
    icon.source: Qt.resolvedUrl("../assets/classic/colibre/" +
                                (LmTheme.effectiveDark ? "dark/" : "light/") +
                                "color.svg")
    icon.width: 16
    icon.height: 16
    Accessible.name: qsTr("Font Color")
    Accessible.description: !enabled
        ? qsTr("Font color unavailable")
        : command.indeterminate
        ? qsTr("Automatic or mixed native font color")
        : qsTr("Current font color: %1").arg(selectedColor)
    ToolTip.visible: hovered
    ToolTip.text: Accessible.name + (selectedColor ? " · " + selectedColor : "")

    function selectedIndex() {
        for (let i = 0; i < Palette.entries.length; ++i)
            if (Palette.entries[i].color === selectedColor) return i
        return 0
    }
    function focusIndex(index) {
        const item = swatches.itemAt(Math.max(0, Math.min(index, Palette.entries.length - 1)))
        if (item) item.forceActiveFocus()
    }
    function choose(color) {
        if (!commandRegistry.setValue(command.id, color)) return false
        choices.accepted = true
        choices.close()
        return true
    }

    onClicked: choices.open()
    Keys.onReturnPressed: event => { choices.open(); event.accepted = true }
    Keys.onEnterPressed: event => { choices.open(); event.accepted = true }
    onEnabledChanged: if (!enabled) choices.close()

    contentItem: Item {
        implicitWidth: 18
        implicitHeight: 20
        Image {
            objectName: "buttonIcon"
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            source: root.icon.source
            width: 16
            height: 16
            sourceSize.width: Math.ceil(width * Screen.devicePixelRatio)
            sourceSize.height: Math.ceil(height * Screen.devicePixelRatio)
            fillMode: Image.PreserveAspectFit
            opacity: root.enabled ? 1 : 0.4
        }
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            width: 16
            height: 3
            color: root.selectedColor || "transparent"
            border.color: root.selectedColor ? LmTheme.border : LmTheme.muted
            border.width: 1
        }
    }

    LmPopover {
        id: choices
        objectName: root.objectNamePrefix + "fontColorPopup"
        property bool accepted: false
        x: 0
        y: root.height + LmTheme.spacing
        width: 12 * 24 + 2 * padding
        height: 10 * 24 + 2 * padding
        onAboutToShow: accepted = false
        onOpened: root.focusIndex(root.selectedIndex())
        onClosed: {
            if (accepted) root.completed()
            else root.forceActiveFocus()
        }
        contentItem: GridLayout {
            columns: 12
            rowSpacing: 2
            columnSpacing: 2
            Repeater {
                id: swatches
                model: Palette.entries
                delegate: LmButton {
                    required property var modelData
                    required property int index
                    objectName: root.objectNamePrefix + "fontColorSwatch-" + index
                    Layout.preferredWidth: 22
                    Layout.preferredHeight: 22
                    padding: 2
                    text: ""
                    checked: !root.command.indeterminate &&
                             root.command.value === modelData.color
                    Accessible.name: modelData.name + " " + modelData.color
                    Accessible.description: qsTr("Official LibreOffice standard palette color")
                    background: Rectangle {
                        color: modelData.color
                        border.color: parent.activeFocus ? LmTheme.accent
                            : parent.checked ? LmTheme.text : LmTheme.border
                        border.width: parent.activeFocus || parent.checked ? 2 : 1
                    }
                    onClicked: root.choose(modelData.color)
                    Keys.onReturnPressed: event => { root.choose(modelData.color); event.accepted = true }
                    Keys.onEnterPressed: event => { root.choose(modelData.color); event.accepted = true }
                    Keys.onLeftPressed: event => { root.focusIndex(index - 1); event.accepted = true }
                    Keys.onRightPressed: event => { root.focusIndex(index + 1); event.accepted = true }
                    Keys.onUpPressed: event => { root.focusIndex(index - 12); event.accepted = true }
                    Keys.onDownPressed: event => { root.focusIndex(index + 12); event.accepted = true }
                }
            }
        }
    }
}

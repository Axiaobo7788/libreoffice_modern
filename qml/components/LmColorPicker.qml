import QtQuick
import QtQuick.Layouts
LmButton {
    id: root
    property color selectedColor: "#246c50"
    property var colors: ["#246c50", "#505da4", "#a32c28", "#775000", "#243044", "#ffffff"]
    signal colorSelected(color value)
    text: LmTheme.tr("Color", "颜色")
    Accessible.name: LmTheme.tr("Choose color", "选择颜色")
    onClicked: choices.open()
    LmPopover {
        id: choices
        onOpened: { const index = root.colors.indexOf(root.selectedColor.toString()); const item = swatches.itemAt(index >= 0 ? index : 0); if (item) item.forceActiveFocus() }
        onClosed: root.forceActiveFocus()
        y: root.height + LmTheme.spacing
        contentItem: GridLayout {
            columns: 3
            Repeater {
                id: swatches
                model: root.colors
                delegate: LmButton {
                    required property var modelData
                    required property int index
                    objectName: root.objectName + "-color-" + index
                    text: root.selectedColor.toString() === String(modelData) ? "✓" : "●"
                    Accessible.name: String(modelData)
                    checked: root.selectedColor.toString() === String(modelData)
                    contentItem: Text { text: parent.text; color: parent.modelData; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; style: Text.Outline; styleColor: LmTheme.border }
                    onClicked: { root.colorSelected(modelData); choices.close() }
                }
            }
        }
    }
}

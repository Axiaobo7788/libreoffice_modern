import QtQuick

Rectangle {
    id: root
    objectName: "classicVerticalRuler"

    required property var documentView
    required property var ruler

    implicitWidth: LmTheme.density === 2 ? 30 : 26
    color: LmTheme.background
    clip: true

    readonly property bool available: ruler.pageHeightMm100 > 0
    readonly property real pixelScale: available
        ? documentView.documentTwipScale * 1440 / 2540 : 0
    readonly property real pageTop: available
        ? documentView.documentOriginY + ruler.pageOffsetMm100 * pixelScale : 0
    readonly property real pageHeight: available
        ? ruler.pageHeightMm100 * pixelScale : 0
    readonly property real zeroY: available
        ? pageTop + ruler.topOffsetMm100 * pixelScale : 0
    readonly property bool metric: available && ruler.unit === "cm"
    readonly property bool imperial: available && ruler.unit === "\""
    readonly property int divisions: metric ? 4 : 8
    readonly property real tickStep: (metric ? 1000 : imperial ? 2540 : 0)
                                     * pixelScale / divisions
    readonly property int firstTick: tickStep > 0
        ? Math.ceil((Math.max(0, pageTop) - zeroY) / tickStep) : 0
    readonly property int lastTick: tickStep > 0
        ? Math.floor((Math.min(height, pageTop + pageHeight) - zeroY) / tickStep)
        : -1

    Accessible.role: Accessible.StaticText
    Accessible.name: qsTr("Vertical ruler")
    Accessible.description: available
        ? qsTr("Read-only Writer vertical ruler")
        : qsTr("Writer ruler state unavailable")

    Rectangle {
        id: band
        objectName: "classicVerticalRulerPage"
        x: 4
        y: root.pageTop
        width: Math.max(0, parent.width - 8)
        height: root.pageHeight
        visible: root.available
        color: LmTheme.surface
        border.color: LmTheme.border
        border.width: 1
    }

    Rectangle {
        x: band.x + 1
        y: band.y + 1
        width: Math.max(0, band.width - 2)
        height: root.available ? Math.max(0, root.zeroY - y
                     + root.ruler.margin1Mm100 * root.pixelScale) : 0
        color: LmTheme.elevated
    }

    Rectangle {
        x: band.x + 1
        y: root.available ? root.zeroY + root.ruler.margin2Mm100 * root.pixelScale : 0
        width: Math.max(0, band.width - 2)
        height: Math.max(0, band.y + band.height - 1 - y)
        color: LmTheme.elevated
    }

    Repeater {
        model: root.visible ? Math.max(0, root.lastTick - root.firstTick + 1) : 0
        delegate: Item {
            required property int index
            readonly property int ordinal: root.firstTick + index
            readonly property bool major: ordinal % root.divisions === 0
            x: band.x + 3
            y: Math.round(root.zeroY + ordinal * root.tickStep)
            width: Math.max(0, band.width - 6)
            height: 1

            Rectangle {
                anchors.left: parent.left
                width: parent.major ? 7 : 4
                height: 1
                color: LmTheme.muted
            }

            Text {
                visible: parent.major && parent.ordinal !== 0
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                text: Math.abs(parent.ordinal / root.divisions).toString()
                font.pixelSize: Math.max(8, LmTheme.smallSize - 2)
                color: LmTheme.muted
                rotation: -90
            }
        }
    }
}

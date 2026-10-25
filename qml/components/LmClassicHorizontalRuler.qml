import QtQuick

Rectangle {
    id: root
    objectName: "classicHorizontalRuler"

    required property var documentView
    required property var session

    implicitHeight: LmTheme.density === 2 ? 30
                                          : LmTheme.density === 1 ? 26 : 22
    color: LmTheme.background
    clip: true

    readonly property bool stateAvailable: session
                                                   && session.horizontalRulerAvailable
                                                   && session.horizontalRulerPageWidthMm100 > 0
                                                   && documentView.documentWidth > 0
    readonly property real pageX: documentView ? documentView.documentOriginX : 0
    readonly property real pageWidth: documentView ? documentView.documentWidth : 0
    readonly property real scale: stateAvailable
                                          ? pageWidth / session.horizontalRulerPageWidthMm100
                                          : 0
    readonly property real zeroX: pageX
                                      + (stateAvailable
                                         ? session.horizontalRulerLeftOffsetMm100 * scale
                                         : 0)
    readonly property bool metricUnit: stateAvailable
                                       && session.horizontalRulerUnit === "cm"
    readonly property bool inchUnit: stateAvailable
                                     && session.horizontalRulerUnit === "\""
    readonly property bool measurementUnitSupported: metricUnit || inchUnit
    readonly property real majorStepMm100: metricUnit ? 1000
                                                       : inchUnit ? 2540 : 0
    readonly property int minorDivisions: metricUnit ? 4 : inchUnit ? 8 : 0
    readonly property real minorStepMm100: measurementUnitSupported
                                           ? majorStepMm100 / minorDivisions : 0
    readonly property int firstTickOrdinal: measurementUnitSupported
                                                ? Math.ceil((-session.horizontalRulerLeftOffsetMm100)
                                                            / minorStepMm100)
                                                : 0
    readonly property int finalTickOrdinal: measurementUnitSupported
                                                ? Math.floor((session.horizontalRulerPageWidthMm100
                                                              - session.horizontalRulerLeftOffsetMm100)
                                                             / minorStepMm100)
                                                : -1
    readonly property int tickCount: measurementUnitSupported
                                             && finalTickOrdinal >= firstTickOrdinal
                                             ? finalTickOrdinal - firstTickOrdinal + 1
                                             : 0
    readonly property color tickColor: LmTheme.muted

    Accessible.role: Accessible.StaticText
    Accessible.name: qsTr("Horizontal ruler")
    Accessible.description: stateAvailable
                                ? qsTr("Read-only Writer ruler; interactive margins and tabs are not yet available")
                                : qsTr("Writer ruler state unavailable")

    Rectangle {
        id: pageBand
        objectName: "classicHorizontalRulerPage"
        z: 1
        x: root.pageX
        width: Math.max(0, root.pageWidth)
        height: parent.height
        color: LmTheme.surface
        border.color: LmTheme.border
        border.width: 1
    }

    Rectangle {
        id: leftMargin
        objectName: "classicHorizontalRulerLeftMargin"
        z: 2
        x: root.pageX + 1
        y: 1
        width: Math.max(0, root.zeroX
                           + root.session.horizontalRulerMargin1Mm100 * root.scale
                           - x)
        height: Math.max(0, root.height - 2)
        color: root.stateAvailable ? LmTheme.elevated : "transparent"
    }

    Rectangle {
        id: rightMargin
        objectName: "classicHorizontalRulerRightMargin"
        z: 2
        x: root.zeroX + root.session.horizontalRulerMargin2Mm100 * root.scale
        y: 1
        width: Math.max(0, root.pageX + root.pageWidth - 1 - x)
        height: Math.max(0, root.height - 2)
        color: root.stateAvailable ? LmTheme.elevated : "transparent"
    }

    Repeater {
        objectName: "classicHorizontalRulerTickRepeater"
        model: root.tickCount
        z: 3
        delegate: Item {
            required property int index
            readonly property int ordinal: root.firstTickOrdinal + index
            readonly property real valueMm100: ordinal * root.minorStepMm100
            readonly property bool major: ordinal % root.minorDivisions === 0
            readonly property bool middle: root.minorDivisions % 2 === 0
                                                   && Math.abs(ordinal)
                                                      % (root.minorDivisions / 2) === 0
            x: Math.round(root.zeroX + valueMm100 * root.scale)
            y: 1
            width: 1
            height: root.height - 2
            z: 3

            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                width: 1
                height: parent.major ? Math.max(6, parent.height * 0.45)
                                     : parent.middle ? Math.max(4, parent.height * 0.32)
                                                     : Math.max(3, parent.height * 0.22)
                color: root.tickColor
            }

            Text {
                visible: parent.major && parent.ordinal !== 0
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
                anchors.topMargin: 1
                text: Math.abs(parent.ordinal / root.minorDivisions).toString()
                color: root.tickColor
                font.pixelSize: Math.max(8, LmTheme.smallSize - 2)
            }
        }
    }

    Rectangle {
        z: 4
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: LmTheme.border
    }
}

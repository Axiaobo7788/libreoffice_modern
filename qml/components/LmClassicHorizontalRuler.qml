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
    readonly property bool centimetres: stateAvailable
                                        && session.horizontalRulerUnit === "cm"
    readonly property int minorStepMm100: 250
    readonly property int firstTickMm100: centimetres
                                                ? Math.ceil((-session.horizontalRulerLeftOffsetMm100)
                                                            / minorStepMm100)
                                                  * minorStepMm100
                                                : 0
    readonly property int finalTickMm100: centimetres
                                                ? Math.floor((session.horizontalRulerPageWidthMm100
                                                              - session.horizontalRulerLeftOffsetMm100)
                                                             / minorStepMm100)
                                                  * minorStepMm100
                                                : -1
    readonly property int tickCount: centimetres && finalTickMm100 >= firstTickMm100
                                             ? Math.floor((finalTickMm100 - firstTickMm100)
                                                          / minorStepMm100) + 1
                                             : 0

    Accessible.role: Accessible.StaticText
    Accessible.name: qsTr("Horizontal ruler")
    Accessible.description: stateAvailable
                                ? qsTr("Read-only Writer ruler; interactive margins and tabs are not yet available")
                                : qsTr("Writer ruler state unavailable")

    Rectangle {
        id: pageBand
        objectName: "classicHorizontalRulerPage"
        visible: root.stateAvailable
        x: root.pageX
        width: Math.max(0, root.pageWidth)
        height: parent.height
        color: LmTheme.surface
        border.color: LmTheme.border
        border.width: 1
    }

    Rectangle {
        objectName: "classicHorizontalRulerLeftMargin"
        visible: root.stateAvailable
        x: root.pageX + 1
        y: 1
        width: Math.max(0, root.zeroX
                           + root.session.horizontalRulerMargin1Mm100 * root.scale
                           - x)
        height: Math.max(0, root.height - 2)
        color: LmTheme.elevated
    }

    Rectangle {
        objectName: "classicHorizontalRulerRightMargin"
        visible: root.stateAvailable
        x: root.zeroX + root.session.horizontalRulerMargin2Mm100 * root.scale
        y: 1
        width: Math.max(0, root.pageX + root.pageWidth - 1 - x)
        height: Math.max(0, root.height - 2)
        color: LmTheme.elevated
    }

    Repeater {
        model: root.tickCount
        delegate: Item {
            required property int index
            readonly property int valueMm100: root.firstTickMm100
                                                    + index * root.minorStepMm100
            readonly property bool major: valueMm100 % 1000 === 0
            readonly property bool middle: valueMm100 % 500 === 0
            x: root.zeroX + valueMm100 * root.scale
            y: 1
            width: 1
            height: root.height - 2

            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                width: 1
                height: parent.major ? Math.max(6, parent.height * 0.45)
                                     : parent.middle ? Math.max(4, parent.height * 0.32)
                                                     : Math.max(3, parent.height * 0.22)
                color: LmTheme.muted
            }

            Text {
                visible: parent.major && parent.valueMm100 !== 0
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
                anchors.topMargin: 1
                text: Math.abs(parent.valueMm100 / 1000).toString()
                color: LmTheme.muted
                font.pixelSize: Math.max(8, LmTheme.smallSize - 2)
            }
        }
    }

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: LmTheme.border
    }
}

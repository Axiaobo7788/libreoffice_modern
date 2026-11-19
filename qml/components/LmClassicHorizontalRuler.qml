import QtQuick

Rectangle {
    id: root
    objectName: "classicHorizontalRuler"

    required property var documentView
    required property var session

    property bool platformTypography: false
    readonly property int densityHeight: LmTheme.density === 2 ? 30
                                          : LmTheme.density === 1 ? 26 : 22
    readonly property font rulerFont: platformTypography && Application.font.pixelSize > 0
        ? Qt.font({ family: Application.font.family,
                    pixelSize: Math.max(1, Math.round(Application.font.pixelSize * 0.75)) })
        : platformTypography && Application.font.pointSize > 0
        ? Qt.font({ family: Application.font.family, pointSize: Application.font.pointSize * 0.75 })
        : Qt.font({ pixelSize: Math.max(8, LmTheme.smallSize - 2) })

    // VCL sizes the ruler from numeral ink, two 3 px edge insets,
    // two 5 px label offsets and a border. Maintain a usable desktop
    // minimum while adapting the scale to a larger platform font.
    implicitHeight: platformTypography
        ? Math.max(densityHeight, 26, Math.ceil(rulerDigits.tightBoundingRect.height) + 17)
        : densityHeight
    TextMetrics {
        id: rulerDigits
        text: "0123456789"
        font: root.rulerFont
    }

    color: LmTheme.background
    clip: true

    readonly property bool stateAvailable: session
                                                   && session.horizontalRulerAvailable
                                                   && session.horizontalRulerPageWidthMm100 > 0
                                                   && documentView.documentWidth > 0
    // SvxRuler reports the physical page and the ruler's zero relative to
    // the page in hundredths of a millimetre. The rendered document extends
    // beyond that page and is only used to locate the document origin.
    readonly property real pixelScale: stateAvailable
        ? documentView.documentTwipScale * 1440 / 2540 : 0
    readonly property real pageX: stateAvailable
        ? documentView.documentOriginX
            + session.horizontalRulerPageOffsetMm100 * pixelScale : 0
    readonly property real pageWidth: stateAvailable
        ? session.horizontalRulerPageWidthMm100 * pixelScale : 0
    readonly property real zeroX: pageX
        + (stateAvailable ? session.horizontalRulerLeftOffsetMm100 * pixelScale : 0)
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
    readonly property var tabs: stateAvailable ? session.horizontalRulerTabs : []
    readonly property int tabCount: tabs.length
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
                           + root.session.horizontalRulerMargin1Mm100 * root.pixelScale
                           - x)
        height: Math.max(0, root.height - 2)
        color: root.stateAvailable ? LmTheme.elevated : "transparent"
    }

    Rectangle {
        id: rightMargin
        objectName: "classicHorizontalRulerRightMargin"
        z: 2
        x: root.zeroX + root.session.horizontalRulerMargin2Mm100 * root.pixelScale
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
            x: Math.round(root.zeroX + valueMm100 * root.pixelScale)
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
                font: root.rulerFont
            }
        }
    }

    // LibreOffice 25.8.3.2 publishes the current ruler tabs as
    // position/style records. Keep this slice read-only: the callback does not
    // expose the selector state or paragraph-indent handles needed for honest
    // interaction. svtools/ruler.hxx defines styles 0..4 as left, right,
    // centre, decimal and default, with 0x2000 marking an invisible tab.
    Repeater {
        objectName: "classicHorizontalRulerTabRepeater"
        model: root.tabs
        z: 4
        delegate: Item {
            objectName: "classicHorizontalRulerTabMarker"
            required property var modelData
            readonly property real positionMm100: Number(modelData.positionMm100)
            readonly property int tabStyle: Number(modelData.style) & 0x000f
            readonly property bool invisible: (Number(modelData.style) & 0x2000) !== 0
            readonly property bool defaultTab: tabStyle === 4
            readonly property real markerX: root.zeroX
                                                   + positionMm100 * root.pixelScale
            visible: root.stateAvailable && !invisible
                     && markerX >= root.pageX
                     && markerX <= root.pageX + root.pageWidth
            x: Math.round(markerX) - Math.floor(width / 2)
            y: root.height - (defaultTab ? 6 : 8)
            width: defaultTab ? 5 : 7
            height: defaultTab ? 5 : 7
            z: 4

            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                width: 1
                height: parent.height
                color: root.tickColor
            }

            Rectangle {
                anchors.bottom: parent.bottom
                x: parent.tabStyle === 1 ? 0
                   : parent.tabStyle === 0 || parent.defaultTab
                     ? Math.floor(parent.width / 2) : 0
                width: parent.tabStyle === 0 || parent.tabStyle === 1
                       || parent.defaultTab
                       ? Math.ceil(parent.width / 2) : parent.width
                height: 1
                color: root.tickColor
            }

            Rectangle {
                visible: parent.tabStyle === 3
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.rightMargin: 1
                anchors.bottomMargin: 2
                width: 1
                height: 1
                color: root.tickColor
            }
        }
    }

    Rectangle {
        z: 5
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: LmTheme.border
    }
}
